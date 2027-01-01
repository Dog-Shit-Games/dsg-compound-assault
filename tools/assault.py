"""Run the packaged Compound Assault mission."""
import argparse
import json
import os
import secrets
import shutil
import socket
import subprocess
import tempfile
import threading
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

from .engine import ROOT, logs, run_hidden, stage

BASE = ROOT / "build/ai"
PLAY_SETTINGS = ROOT / "local/play-profile/DSG-Compound-Assault.json"
WORKSHOP = json.loads((ROOT/"workshop.json").read_text())["requiredItems"]


def free_port():
    # DayZ silently advances the game port if a previous server owns a socket.
    for port in range(2302, 3300, 20):
        try:
            for offset in range(16):
                with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
                    probe.bind(("127.0.0.1", port + offset))
            return port
        except OSError:
            continue
    raise RuntimeError("No free loopback port range")


def stage_play_settings(profile):
    """Reuse only the operator's settings. Logs and storage stay per-run."""
    if PLAY_SETTINGS.exists():
        shutil.copyfile(PLAY_SETTINGS, profile/PLAY_SETTINGS.name)


def save_play_defaults(profile):
    """Keep the server-generated defaults on first successful startup."""
    PLAY_SETTINGS.parent.mkdir(parents=True, exist_ok=True)
    try:
        with (profile/PLAY_SETTINGS.name).open("rb") as src, PLAY_SETTINGS.open("xb") as dest:
            shutil.copyfileobj(src, dest)
    except FileExistsError:
        pass  # Never overwrite the operator's edits.


def play(game, run, args, profile, password, window, port):
    """Keep the private server alive only while its own client is running."""
    exe = game/"DayZDiag_x64.exe"
    stage_play_settings(profile)
    stop = threading.Event()
    client_profile = run/"client"
    client_profile.mkdir()
    x, y, width, height = window
    cfg = run/"client.cfg"
    cfg.write_text(f"Windowed=1;\nWinX={x};\nWinY={y};\nWindowWidth={width};\nWindowHeight={height};\n")
    client_args = [exe, args[-1], f"-profiles={client_profile}", f"-cfg={cfg}", "-window",
                   f"-x={width}", f"-y={height}", "-noSound", "-noBE", "-doLogs", "-noPause",
                   "-noSplash", "-name=DSGDefender", "-ip=127.0.0.1", "-connect=127.0.0.1",
                   f"-port={port}", f"-password={password}"]
    with ThreadPoolExecutor(1) as pool:
        server = pool.submit(run_hidden, exe, args, profile, 86400, stop)
        try:
            for _ in range(90):
                if server.done():
                    raise RuntimeError(f"AI server exited {server.result()}")
                script = logs(profile, "script*.log")
                if "Virtual Machine Exception" in script:
                    raise RuntimeError("AI server initialization failed")
                if "[DSG.AI] Ready" in script:
                    save_play_defaults(profile)
                    break
                time.sleep(1)
            else:
                raise RuntimeError("Server startup timed out")
            time.sleep(3)
            client = subprocess.Popen(client_args, cwd=game)
            print(f"DayZ client {client.pid}, exit through the game menu to stop the server", flush=True)
            while client.poll() is None:
                if server.done():
                    raise RuntimeError(f"Server stopped unexpectedly {server.result()}")
                time.sleep(1)
        finally:
            stop.set()


def server_args(run, profile, mission, cfg, password=None):
    password = password or secrets.token_hex(12)
    config = run/"serverDZ.cfg"
    port = free_port()
    print(f"Local server 127.0.0.1:{port}", flush=True)
    config.write_text(cfg +
                      f'\nBattlEye=0;\nallowFilePatching=0;\nsteamQueryPort={port+3};\ninstanceId=919;\n'
                      f'password="{password}";\n')
    args = ["-server", "-headlessMode=1", "-noSound", "-noSplash", "-noBE", "-limitFPS=50",
            "-noPause", "-noCrashDialog", "-ip=127.0.0.1", f"-port={port}", "-doLogs",
            f"-config={config}", f"-mission={mission}", f"-profiles={profile}", f"-storage={run/'storage'}"]
    return config, args, port


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("action", choices=["test", "waves", "spawns", "town", "kmuc", "play"])
    parser.add_argument("--window", type=int, nargs=4)
    options = parser.parse_args()
    game = Path(os.environ.get("DSG_DAYZ", Path(os.environ["ProgramFiles(x86)"])/"Steam/steamapps/common/DayZ"))
    if options.action == "play" and not options.window:
        parser.error("Use local.ps1 Play to select a display")
    BASE.mkdir(parents=True, exist_ok=True)
    run = Path(tempfile.mkdtemp(dir=BASE))
    print(run, flush=True)
    mod = run/"@DSG-Compound-Assault"
    mission = run/"DSG.deerisle"
    profile = run/"profile"
    profile.mkdir()
    cfg, _ = stage(ROOT/"dist/deerisle/Compound-Assault.zip", mod, mission)
    password = secrets.token_hex(12)
    config, args, port = server_args(run, profile, mission, cfg, password)
    try:
        workshop = Path(os.environ.get("DSG_WORKSHOP", game.parents[1]/"workshop/content/221100"))
        mods = [workshop/item for item in WORKSHOP] + [mod]
        for folder in mods:
            if not list((folder/"Addons").glob("*.pbo")) or ";" in str(folder):
                raise ValueError(f"Invalid mod directory {folder}")
        args.append("-mod=" + ";".join(map(str, mods)))
        if options.action == "play":
            play(game, run, args, profile, password, options.window, port)
        else:
            entry = mission/"init.c"
            script_name = "ai.c" if options.action == "test" else options.action + ".c"
            probe = (ROOT/"tests"/script_name).read_text()
            mission_class = "DSGProbe"
            if options.action == "waves":
                probe = (ROOT/"tests/ai.c").read_text() + "\n" + probe
                mission_class = "DSGWaveProbe"
            template = entry.read_text().replace("void main()", probe + "\nvoid main()")
            entry.write_text(template.replace("new DSGAssaultMission()", f"new {mission_class}()"))
            result = run_hidden(game/"DayZDiag_x64.exe", args, profile, 810)
            script = logs(profile, "script*.log")
            if ("[DSG.AI] PASS" not in script or result not in (0, 0xffffffff)
                    or "Virtual Machine Exception" in script or "[DSG.AI] FAIL" in script):
                raise RuntimeError("AI test failed")
    finally:
        for line in logs(profile, "script*.log").splitlines():
            if "[DSG" in line or "(E)" in line:
                print(line[:300])
        config.unlink(missing_ok=True)


if __name__ == "__main__":
    main()
