"""Run the packaged mission on an isolated, silent Windows DayZ diagnostic server."""
import ctypes as ct
from ctypes import wintypes as w
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import secrets
from zipfile import ZipFile
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


class Startup(ct.Structure):
    _fields_ = [('size', w.DWORD), ('reserved', w.LPWSTR), ('desktop', w.LPWSTR),
                ('title', w.LPWSTR), ('geometry', w.DWORD * 7), ('flags', w.DWORD),
                ('show', w.WORD), ('length', w.WORD), ('data', ct.c_void_p),
                ('stdio', w.HANDLE * 3)]


class Child(ct.Structure):
    _fields_ = [('process', w.HANDLE), ('thread', w.HANDLE), ('pid', w.DWORD), ('tid', w.DWORD)]


def run_hidden(exe, args, profile, timeout=75, stop=None):
    """Private non-input desktop, as in the DSG vehicle bench. No visible fallback."""
    user = ct.WinDLL('user32', use_last_error=True)
    kernel = ct.WinDLL('kernel32', use_last_error=True)
    user.CreateDesktopW.restype = w.HANDLE
    user.CreateDesktopW.argtypes = [w.LPCWSTR, w.LPCWSTR, ct.c_void_p, w.DWORD, w.DWORD, ct.c_void_p]
    user.CloseDesktop.argtypes = [w.HANDLE]
    kernel.CreateProcessW.argtypes = [w.LPCWSTR, w.LPWSTR, ct.c_void_p, ct.c_void_p, w.BOOL,
                                      w.DWORD, ct.c_void_p, w.LPCWSTR, ct.POINTER(Startup), ct.POINTER(Child)]
    kernel.WaitForSingleObject.argtypes = [w.HANDLE, w.DWORD]
    kernel.WaitForSingleObject.restype = w.DWORD
    kernel.TerminateProcess.argtypes = [w.HANDLE, w.UINT]
    kernel.GetExitCodeProcess.argtypes = [w.HANDLE, ct.POINTER(w.DWORD)]
    kernel.CloseHandle.argtypes = [w.HANDLE]
    name = 'Sirocco_' + secrets.token_hex(12)
    desk = user.CreateDesktopW(name, None, None, 0, 0x1ff, None)
    if not desk:
        raise ct.WinError(ct.get_last_error())
    try:
        startup = Startup(size=ct.sizeof(Startup), desktop=name, flags=1, show=0)
        child = Child()
        cmd = ct.create_unicode_buffer(subprocess.list2cmdline([str(exe), *args]))
        flags = subprocess.CREATE_NO_WINDOW | subprocess.BELOW_NORMAL_PRIORITY_CLASS
        if not kernel.CreateProcessW(str(exe), cmd, None, None, False, flags, None, str(exe.parent),
                                     ct.byref(startup), ct.byref(child)):
            raise ct.WinError(ct.get_last_error())
        try:
            for _ in range(timeout):
                if kernel.WaitForSingleObject(child.process, 1000) == 0:
                    code = w.DWORD()
                    if not kernel.GetExitCodeProcess(child.process, ct.byref(code)):
                        raise ct.WinError(ct.get_last_error())
                    return code.value
                if stop and stop.is_set():
                    return None
                if (not stop or _ < 60) and "Can't compile" in logs(profile, "script*.log"):
                    raise RuntimeError("Enforce compilation failed")
            raise TimeoutError("DayZ did not terminate")
        finally:
            if kernel.WaitForSingleObject(child.process, 0) == 258:
                kernel.TerminateProcess(child.process, 1)
                kernel.WaitForSingleObject(child.process, 5000)
            kernel.CloseHandle(child.thread)
            kernel.CloseHandle(child.process)
    finally:
        user.CloseDesktop(desk)


def logs(profile, pattern):
    return "\n".join(p.read_text(errors="replace") for p in profile.glob(pattern))


def stage(package, mod, mission):
    """Only load the allowlisted files from the archive being tested."""
    paths = {f"{mod.name}/Addons/{name}.pbo": mod/"Addons"/f"{name}.pbo"
             for name in ("dsg_assault", "dsg_sirocco", "dsg_ai")}
    for filename in ("arena.json", "assault.json", "ai-assault.json", "expansion/settings/AIPatrolSettings.json", "cfgundergroundtriggers.json", "cfgeffectarea.json", "init.c"):
        paths[f"mpmissions/{mission.name}/{filename}"] = mission/filename
    with ZipFile(package) as archive:
        allowed = set(paths) | {"serverDZ.cfg", "LOCAL.md", "SHA256SUMS"}
        if set(archive.namelist()) != allowed or len(archive.namelist()) != len(allowed):
            raise ValueError("Unexpected development archive contents")
        manifest = {name: digest for digest, name in
                    (line.split("  ", 1) for line in archive.read("SHA256SUMS").decode().splitlines())}
        for name in allowed - {"SHA256SUMS"}:
            data = archive.read(name)
            if sha256(data).hexdigest() != manifest.get(name):
                raise ValueError("Digest mismatch for " + name)
            if name in paths:
                paths[name].parent.mkdir(parents=True, exist_ok=True)
                paths[name].write_bytes(data)
        return archive.read("serverDZ.cfg").decode(), manifest


def verify(script, rpt, code):
    if code not in (0, 0xffffffff) or "Termination successfully completed" not in rpt:
        raise RuntimeError("Unclean DayZ shutdown")
    if "Loading landscape 'Sirocco'" not in rpt:
        raise RuntimeError("Missing Sirocco world load")
    # These two diagnostic-only traces also occur on a clean ChernarusPlus server.
    errors = "\n".join(line.split("(E):", 1)[1].strip() for line in script.splitlines()
                       if "SCRIPT" in line and "(E):" in line)
    errors = re.sub(r"(?m)^-- Stack trace --\nGetPlugin\(\) scripts/4_World/plugins/pluginmanager.c : \d+\n"
                    r"OnInit\(\) scripts/4_World/plugins/pluginbase/pluginitemdiagnostic.c : \d+\n"
                    r"PluginsInit\(\) [^\n]+\nPluginManagerInit\(\) [^\n]+\nMissionBase\(\) [^\n]+\n"
                    r"CreateCustomMission\(\) [^\n]+\n-+$", "", errors)
    errors = errors.replace("Leaked 'BunkerBroadcastManager' script instance (1x)!\n==== Total Leaks (1x)! ====", "")
    if errors.strip() or re.search(r"Virtual Machine Exception|Can't compile|\[DSG.TEST\] FAIL", script):
        raise RuntimeError("Unexpected script error in private profile")
    for line in rpt.splitlines():
        if re.search(r"(dsg[\\/]|sirocco\.|DSG_Scrub|dayzoffline\.sirocco)", line, re.I) and re.search(
                r"no entry|cannot (load|open)|failed to load|missing addon|bad version", line, re.I):
            raise RuntimeError("Missing mod resource in RPT")
    markers = re.findall(r"\[DSG(?:\.TEST)?\] [^\r\n]+", script)
    required = ["Loaded arena objects: 1044", "Lobby ready.", "world=Sirocco y=38 ready=1",
                "panel hits=327", "walls=109 blocked=0 apartments=2 brick=1 wood=1", "countdown, tie and team rules passed",
                "six deployed, 5 defenders and 1 attacker", "converted and redeployed on wave", "door=Land_Mil_Guardhouse1 open=1",
                "elimination win", "survivor health restored", "round two, cleanup and reassignment",
                "disconnected defender returned as attacker", "late join and reconnect retained cooldown",
                "timeout win", "[DSG.TEST] PASS"]
    for marker in required:
        if not any(marker in m for m in markers):
            raise RuntimeError("Missing evidence for " + marker)
    if script.count("[DSG.TEST] kit ") != 6:
        raise RuntimeError("Incomplete equipment checks")
    ticks = re.findall(r"\[DSG.TEST\] round=(\d+) frames=(\d+) elapsed_ms=(\d+)", script)
    if [r for r, _, _ in ticks] != ["1", "2"]:
        raise RuntimeError("Missing round measurements")
    return {"version": re.search(r"Version ([\d.]+)", rpt).group(1), "checks": markers,
            "server_updates_per_second": [round(int(n)*1000/int(ms), 2) for _, n, ms in ticks],
            "client_connections": 0, "frame_limit": 50, "clean_shutdown": True}


def main():
    if os.name != "nt":
        raise SystemExit("DayZDiag needs Windows")
    game = Path(os.environ.get("DSG_DAYZ", Path(os.environ["ProgramFiles(x86)"])/"Steam/steamapps/common/DayZ"))
    exe = game/"DayZDiag_x64.exe"
    if not exe.is_file():
        raise FileNotFoundError(exe)
    running = subprocess.check_output(["tasklist", "/fo", "csv", "/nh"], creationflags=subprocess.CREATE_NO_WINDOW)
    if re.search(rb'^"DayZ[^"]*\.exe"', running, re.I | re.M):
        raise RuntimeError("Another DayZ process is running")
    dist = ROOT/"dist"
    base = ROOT/"build/engine"
    base.mkdir(exist_ok=True, parents=True)
    run = Path(tempfile.mkdtemp(dir=base))
    if ";" in str(run):
        raise ValueError("Mod paths must not contain semicolons")
    print(run, flush=True)
    mission = run/"dayzOffline.Sirocco"
    profile = run/"profile"
    profile.mkdir()
    mod = run/"@DSG-Compound-Assault"
    package = dist/"Sirocco-dev.zip"
    digest = sha256(package.read_bytes()).hexdigest()
    cfg, manifest = stage(package, mod, mission)
    config = run/"serverDZ.cfg"
    config.write_text(cfg + '\nBattlEye=0;\nallowFilePatching=0;\n'
                      'steamQueryPort=24583;\ninstanceId=913;\npassword="' + secrets.token_hex(24) + '";\n')
    init = mission/"init.c"
    # Isolate the lifecycle fixture from live bot damage.
    _, main_entry, body = init.read_text().partition("void main()")
    template = main_entry + body
    if not main_entry or template.count("new DSGAssaultMission()") != 1:
        raise RuntimeError("Mission entry point changed")
    fixture = (ROOT/"tests/engine.c").read_text()
    init.write_text(fixture + "\n" + template.replace("new DSGAssaultMission()", "new DSGAcceptance()"))
    args = ["-server", "-headlessMode=1", "-noSound", "-noSplash", "-noBE", "-limitFPS=50",
            "-noPause", "-noCrashDialog", "-ip=127.0.0.1", "-port=24582", "-doLogs",
            f"-config={config}", f"-mission={mission}", f"-profiles={profile}",
            f"-storage={run/'storage'}", f"-mod={mod}"]
    try:
        code = run_hidden(exe, args, profile)
    finally:
        config.unlink(missing_ok=True)
        script = logs(profile, "script*.log")
        rpt = logs(profile, "*.RPT")
        for line in script.splitlines():
            if "[DSG" in line or "Reason:" in line or "Can't compile" in line:
                print(line[:300])
    print(f"code={code:#x}")
    result = verify(script, rpt, code)
    for pbo in mod.rglob("*.pbo"):
        if sha256(pbo.read_bytes()).hexdigest() != manifest[pbo.relative_to(run).as_posix()]:
            raise RuntimeError("Staged PBO changed")
    if digest != sha256(package.read_bytes()).hexdigest():
        raise RuntimeError("Archive changed during test")
    result.update(zip_sha256=digest, files=manifest)
    (run/"results.json").write_text(json.dumps(result, indent=2))
    print("Verified", digest, result["server_updates_per_second"])


if __name__ == "__main__":
    main()
