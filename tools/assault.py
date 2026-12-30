"""Build navigation and run the packaged Compound Assault mission."""
import argparse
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

from .dayz import paths
from .engine import ROOT, logs, run_hidden, stage
from .formats import pbo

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


def navigation(files, addons, mission_prefix):
    """Use a private terrain-only bootstrap before the navigation PBO exists."""
    config_bytes = (SOURCE/"config.cpp").read_bytes()
    key = sha256(config_bytes + files[addons+"dsg_sirocco.pbo"]
                 + files[addons+"dsg_assault.pbo"] + files[mission_prefix+"arena.json"]).hexdigest()
    mesh = BASE / (key + ".nm")
    if mesh.is_file() and mesh.stat().st_size >= 1024:
        return mesh.read_bytes()
    running = subprocess.check_output(["tasklist", "/fo", "csv", "/nh"], creationflags=subprocess.CREATE_NO_WINDOW)
    if any(line.lower().startswith(b'"dayz') for line in running.splitlines()):
        raise RuntimeError("Close DayZ before generating navigation")
    BASE.mkdir(parents=True, exist_ok=True)
    run = Path(tempfile.mkdtemp(dir=BASE))
    mod = run/"@DSG-Compound-Assault"
    mission = run/"dayzOffline.Sirocco"
    profile = run/"profile"
    profile.mkdir()
    for name, data in files.items():
        if name.startswith(addons) or name.startswith(mission_prefix):
            target = run/name.removeprefix("mpmissions/")
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)
    template = (ROOT/"mission/init.c").read_text()
    (mission/"init.c").write_text(template.replace("new DSGAssaultMission()", "new DSGMissionBase()"))
    config, args, _ = server_args(run, profile, mission, files["serverDZ.cfg"].decode())
    try:
        return generate_mesh(*paths(), run, args, mod, profile, mesh, config_bytes)
    finally:
        config.unlink(missing_ok=True)


def generate_mesh(game, tools, run, args, mod, profile, mesh, config):
    overlay = mod/"Addons/dsg_ai.pbo"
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
    print(mesh, mesh.stat().st_size, flush=True)
    return mesh.read_bytes()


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
    parser.add_argument("action", choices=["test", "play"])
    parser.add_argument("--window", type=int, nargs=4)
    options = parser.parse_args()
    game, _ = paths()
    if options.action == "play" and not options.window:
        parser.error("Use local.ps1 Play to select a display")
    BASE.mkdir(parents=True, exist_ok=True)
    run = Path(tempfile.mkdtemp(dir=BASE))
    print(run, flush=True)
    mod = run/"@DSG-Compound-Assault"
    mission = run/"dayzOffline.Sirocco"
    profile = run/"profile"
    profile.mkdir()
    cfg, _ = stage(ROOT/"dist/Sirocco-dev.zip", mod, mission)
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
            probe = (ROOT/"tests/ai.c").read_text()
            template = entry.read_text().replace("void main()", probe + "\nvoid main()")
            entry.write_text(template.replace("new DSGAssaultMission()", "new DSGProbe()"))
            result = run_hidden(game/"DayZDiag_x64.exe", args, profile, 150)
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
