"""Run the packaged mission on an isolated, silent Windows DayZ diagnostic server."""
import ctypes as ct
from ctypes import wintypes as w
from hashlib import sha256
import json
import os
from pathlib import Path
import secrets
from zipfile import ZipFile
import subprocess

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
    name = 'DSG_' + secrets.token_hex(12)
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
    paths = {f"{mod.name}/Addons/dsg_assault.pbo": mod/"Addons/dsg_assault.pbo"}
    for filename in ("arenas.json", "default-profile.json", "assault.json", "ai-assault.json", "expansion/settings/AIPatrolSettings.json",
                     "cfgundergroundtriggers.json", "cfgeffectarea.json", "init.c"):
        paths[f"mpmissions/{mission.name}/{filename}"] = mission/filename
    with ZipFile(package) as archive:
        allowed = set(paths) | {"serverDZ.cfg", "SERVER.md", "workshop.json", "SHA256SUMS"}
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
