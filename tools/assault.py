"""Stage the optional local AI mission without changing the PvP archive."""
import argparse
import json
import os
import secrets
import socket
import subprocess
import tempfile
import threading
import time
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
from pathlib import Path

from dayz import paths
from engine import ROOT, logs, run_hidden, stage
from formats import pbo

BASE = ROOT / "build/ai"
SOURCE = ROOT / "ai"
WORKSHOP = ("1559212036", "2545327648", "2116157322", "2291785308", "2792982069")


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


def navigation(game, tools, run, args, mod, profile, mission):
    config = (SOURCE/"config.cpp").read_bytes()
    overlay = mod/"Addons/dsg_ai.pbo"
    key = sha256(config + (mod/"Addons/dsg_sirocco.pbo").read_bytes()
                 + (mod/"Addons/dsg_assault.pbo").read_bytes()
                 + (mission/"arena.json").read_bytes()).hexdigest()
    mesh = BASE / (key + ".nm")
    if not mesh.is_file():
        overlay.write_bytes(pbo(r"dsg\ai", {"config.cpp": config}))
        generator = tools/"NavMeshGenerator/NavMeshGenerator_x64.exe"
        generated = run/"sirocco.nm"
        with ThreadPoolExecutor(1) as pool:
            server = pool.submit(run_hidden, game/"DayZDiag_x64.exe",
                                 args + ["-startNavmeshDataServer", f"-mod={mod}"], profile, 180)
            for _ in range(60):
                if server.done():
                    raise RuntimeError(f"Navigation server exited {server.result()}")
                if "[DSG] Lobby ready" in logs(profile, "script*.log"):
                    break
                time.sleep(1)
            else:
                raise RuntimeError("No navigation server")
            print("Generating Sirocco navigation", flush=True)
            subprocess.run([generator, "--console", "--kill", "--server_address", "127.0.0.1",
                            "--reconnect", "3", generated], cwd=run, check=True, timeout=150,
                           creationflags=subprocess.CREATE_NO_WINDOW)
            print("Data server exited", server.result(), flush=True)
        if generated.stat().st_size < 1024:
            raise RuntimeError("Navigation output too small")
        generated.replace(mesh)
    overlay.write_bytes(pbo(r"dsg\ai", {"config.cpp": config, "sirocco.nm": mesh.read_bytes()}))
    print(mesh, mesh.stat().st_size, flush=True)


def play(game, run, args, profile, password, window, port):
    """Keep the private server alive only while its own client is running."""
    exe = game/"DayZDiag_x64.exe"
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


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("action", choices=["nav", "test", "play"])
    parser.add_argument("--window", type=int, nargs=4)
    options = parser.parse_args()
    game, tools = paths()
    if options.action == "play" and not options.window:
        parser.error("Use local.ps1 Start -AI to select a display")
    BASE.mkdir(parents=True, exist_ok=True)
    run = Path(tempfile.mkdtemp(dir=BASE))
    print(run, flush=True)
    mod = run/"@DSG-Compound-Assault"
    mission = run/"dayzOffline.Sirocco"
    profile = run/"profile"
    profile.mkdir()
    cfg, _ = stage(ROOT/"dist/Sirocco-dev.zip", mod, mission)
    config = run/"serverDZ.cfg"
    port = free_port()
    print(f"Local server 127.0.0.1:{port}", flush=True)
    password = secrets.token_hex(12)
    config.write_text(cfg.replace("maxPlayers = 32;", "maxPlayers = 1;") +
                      f'\nBattlEye=0;\nallowFilePatching=0;\nsteamQueryPort={port+3};\ninstanceId=919;\n'
                      f'password="{password}";\n')
    args = ["-server", "-headlessMode=1", "-noSound", "-noSplash", "-noBE", "-limitFPS=50",
            "-noPause", "-noCrashDialog", "-ip=127.0.0.1", f"-port={port}", "-doLogs",
            f"-config={config}", f"-mission={mission}", f"-profiles={profile}", f"-storage={run/'storage'}"]
    try:
        navigation(game, tools, run, args, mod, profile, mission)
        if options.action == "nav":
            return
        workshop = Path(os.environ.get("DSG_WORKSHOP", game.parents[1]/"workshop/content/221100"))
        mods = [workshop/item for item in WORKSHOP] + [mod]
        for folder in mods:
            if not list((folder/"Addons").glob("*.pbo")) or ";" in str(folder):
                raise ValueError(f"Invalid mod directory {folder}")
        args.append("-mod=" + ";".join(map(str, mods)))
        settings = mission/"expansion/settings"
        settings.mkdir(parents=True, exist_ok=True)
        (settings/"AIPatrolSettings.json").write_text(json.dumps(
            {"m_Version": 32, "Enabled": 0, "Patrols": [], "LoadBalancingCategories": {}}))
        (mission/"ai-assault.json").write_bytes((SOURCE/"ai-assault.json").read_bytes())
        entry = mission/"init.c"
        template = entry.read_text()
        code = (SOURCE/"assault.c").read_text()
        if options.action == "play":
            entry.write_text(code + "\n" + template.replace("new DSGMission()", "new DSGPractice()"))
            play(game, run, args, profile, password, options.window, port)
        else:
            code += "\n" + (ROOT/"tests/ai.c").read_text()
            entry.write_text(code + "\n" + template.replace("new DSGMission()", "new DSGProbe()"))
            result = run_hidden(game/"DayZDiag_x64.exe", args, profile, 100)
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
