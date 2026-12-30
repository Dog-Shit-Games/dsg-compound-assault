"""Compile the editable world with DayZ Tools. Never distribute extracted game files."""
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def paths():
    if os.name != "nt":
        raise RuntimeError("Use Windows with DayZ Tools to compile the terrain or --source-only to generate inputs")
    base = Path(os.environ["ProgramFiles(x86)"])/"Steam/steamapps/common"
    game = Path(os.environ.get("DSG_DAYZ", base/"DayZ"))
    tools = Path(os.environ.get("DSG_DAYZ_TOOLS", base/"DayZ Tools"))/"Bin"
    for file in [game/"Dta/bin.pbo", game/"Addons/surfaces.pbo", tools/"Binarize/binarize.exe",
                 tools/"PboUtils/BankRev.exe", tools/"ImageToPAA/ImageToPAA.exe", tools/"CfgConvert/CfgConvert.exe"]:
        if not file.is_file():
            raise FileNotFoundError(file)
    return game, tools


def source_files(source):
    """Reject old layers and unrelated files left in a reused staging directory."""
    names = {"config.cpp", "sirocco.wrp", "data/global_nohq.png", "data/outside_lco.png",
             "data/sirocco_mco.png"}
    for x in range(5):
        for y in range(5):
            names.add(f"data/layers/p_{x:03}-{y:03}_l00_l01_l02_l03.rvmat")
            for prefix, channel in (("s", "lco"), ("m", "lca"), ("n", "nohq")):
                names.add(f"data/layers/{prefix}_{x:03}_{y:03}_{channel}.png")
    actual = {p.relative_to(source).as_posix() for p in source.rglob("*") if p.is_file()}
    # Binarize can leave converted terrain tiles next to their PNGs.
    # Only the PNGs are build inputs. ImageToPAA regenerates every packed tile.
    actual -= {name[:-4] + ".paa" for name in names
               if name.startswith("data/layers/") and name.endswith(".png")}
    if names != actual:
        raise ValueError(f"Unexpected terrain staging contents: {sorted(names ^ actual)}")
    return sorted(source/name for name in names)


def compile_world(folder, source):
    game, tools = paths()
    folder = folder.resolve()
    source = source.resolve()
    if source != folder/"dsg/sirocco":
        raise ValueError("Terrain source must live under dsg/sirocco in the work directory")
    compiler = tools/"Binarize/binarize.exe"
    digest = sha256(compiler.read_bytes())
    sources = source_files(source)
    for path in sources:
        digest.update(path.relative_to(source).as_posix().encode())
        digest.update(sha256(path.read_bytes()).digest())
    for archive in (game/"Dta/bin.pbo", game/"Addons/surfaces.pbo"):
        digest.update(sha256(archive.read_bytes()).digest())
    cache = folder/"compiled"
    cache.mkdir(exist_ok=True)
    world = cache/"sirocco.wrp"
    stamp = cache/"world.sha256"
    def valid(path):
        return path.is_file() and path.stat().st_size > 1024 and path.read_bytes()[:8] == b"OPRW\x20\0\0\0"
    def signature():
        return digest.hexdigest() + " " + sha256(world.read_bytes()).hexdigest()
    if not (valid(world) and stamp.is_file() and stamp.read_text() == signature()):
        for archive in (game/"Dta/bin.pbo", game/"Addons/surfaces.pbo"):
            subprocess.run([tools/"PboUtils/BankRev.exe", "-f", folder, "-prefix", archive],
                           check=True, timeout=120, cwd=folder)
        print("Running DayZ Binarize, see", folder/"binarize.log", flush=True)
        with TemporaryDirectory(dir=folder) as tmp, (folder/"binarize.log").open("wb") as log:
            subprocess.run([compiler, "-silent", "-always", "-maxProcesses=1", "-binpath=bin", "-addon=DZ",
                            r"dsg\sirocco", Path(tmp).name, "*.wrp"], cwd=folder, stdout=log,
                           stderr=subprocess.STDOUT, timeout=600, check=True)
            output = Path(tmp)/"sirocco.wrp"
            if not valid(output):
                raise RuntimeError("Binarize did not emit a DayZ world, inspect binarize.log")
            output.replace(world)
            stamp.write_text(signature())

    def convert(path):
        name = path.relative_to(source)
        with TemporaryDirectory(dir=cache) as tmp:
            if path.suffix == ".png":
                name = name.with_suffix(".paa")
                dest = Path(tmp)/name.name
                cmd = [tools/"ImageToPAA/ImageToPAA.exe", path, dest]
            else:
                if path.suffix == ".cpp":
                    name = name.with_suffix(".bin")
                else:
                    temp = Path(tmp)/"source.rvmat"
                    temp.write_bytes(path.read_bytes().replace(b".png", b".paa"))
                    path = temp
                dest = Path(tmp)/name.name
                cmd = [tools/"CfgConvert/CfgConvert.exe", "-bin", "-dst", dest, path]
            result = subprocess.run(cmd, cwd=folder, capture_output=True, timeout=90)
            if result.returncode or not dest.is_file() or not dest.stat().st_size:
                raise RuntimeError(f"Failed to convert {name}: {(result.stdout+result.stderr)[-600:]!r}")
            return name.as_posix(), dest.read_bytes()

    inputs = [f for f in sources if f.suffix != ".wrp"]
    with ThreadPoolExecutor(4) as pool:
        files = dict(pool.map(convert, inputs))
    files["sirocco.wrp"] = world.read_bytes()
    return files
