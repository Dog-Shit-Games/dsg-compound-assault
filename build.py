"""Offline build. Does not install anything, run Steam or launch a client."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import re
from zipfile import ZIP_STORED, ZipFile, ZipInfo

from tools.assault import navigation
from tools.dayz import compile_world
from tools.formats import pbo
from tools.terrain import ROOT, generate

MISSION = "mpmissions/dayzOffline.Sirocco/"
ADDONS = "@DSG-Compound-Assault/Addons/"


def validate(rules):
    for key, low, high in (
        ("seed", 0, 2147483646), ("roundSeconds", 1, 7200), ("resultSeconds", 1, 600),
        ("countdownSeconds", 1, 600), ("respawnSeconds", 1, 600)
    ):
        value = rules.get(key)
        if type(value) is not int or not low <= value <= high:
            raise ValueError(f"{key} must be an integer in {low}..{high}")
    if rules.get("respawnMode") not in ("wave", "cooldown"):
        raise ValueError("respawnMode must be wave or cooldown")
    for role in ("attackers", "defenders"):
        kits = rules.get(role)
        if not isinstance(kits, list) or not 1 <= len(kits) <= 100:
            raise ValueError(f"{role} requires 1..100 kits")
        for index, kit in enumerate(kits):
            path = f"{role}[{index}]"
            for key, low, high in (("weight", 1, 10000), ("spares", 0, 6)):
                if type(kit.get(key)) is not int or not low <= kit[key] <= high:
                    raise ValueError(f"{path}.{key}")
            for key in ("clothes", "attachments"):
                items = kit.get(key)
                if not isinstance(items, list) or len(items) != len(set(items)):
                    raise ValueError(f"{path}.{key}")
            if not kit["clothes"]:
                raise ValueError(f"{path}.clothes is empty")
            for name in [kit.get("weapon"), kit.get("magazine"), *kit["clothes"], *kit["attachments"]]:
                if not isinstance(name, str) or not re.fullmatch("[a-zA-Z][a-zA-Z0-9_]*", name):
                    raise ValueError(f"{path} invalid class name {name!r}")


def build(output, inspection):
    rules = json.loads((ROOT/"mission/assault.json").read_text())
    validate(rules)
    layout, source = generate(inspection)
    terrain = compile_world(inspection, source)
    return package(output, layout, terrain)


def package(output, layout, terrain, *, mesh=None):
    """Pack the assault mission. Portable tests supply a navigation fixture."""
    scripts = {p.relative_to(ROOT/"mod").as_posix(): p.read_bytes()
               for p in (ROOT/"mod").rglob("*") if p.suffix in (".c", ".layout", ".cpp")}
    files = {
        ADDONS + "dsg_sirocco.pbo": pbo(r"dsg\sirocco", terrain),
        ADDONS + "dsg_assault.pbo": pbo(r"dsg\assault", scripts),
        MISSION + "cfgundergroundtriggers.json": b'{"Triggers":[]}',
        MISSION + "cfgeffectarea.json": b'{"Areas":[],"SafePositions":[]}',
        MISSION + "init.c": (ROOT/"ai/assault.c").read_bytes() + b"\n" + (ROOT/"mission/init.c").read_bytes(),
        MISSION + "ai-assault.json": (ROOT/"ai/ai-assault.json").read_bytes(),
        MISSION + "expansion/settings/AIPatrolSettings.json": json.dumps(
            {"m_Version": 32, "Enabled": 0, "Patrols": [], "LoadBalancingCategories": {}}).encode(),
        MISSION + "arena.json": json.dumps(layout, indent=2).encode(),
        MISSION + "assault.json": (ROOT/"mission/assault.json").read_bytes(),
        "serverDZ.cfg": (ROOT/"mission/serverDZ.cfg").read_bytes(),
        "LOCAL.md": (ROOT/"LOCAL.md").read_bytes(),
    }
    if mesh is None:
        mesh = navigation(files, ADDONS, MISSION)
    files[ADDONS + "dsg_ai.pbo"] = pbo(r"dsg\ai", {
        "config.cpp": (ROOT/"ai/config.cpp").read_bytes(), "sirocco.nm": mesh})
    files["SHA256SUMS"] = "".join(f"{sha256(data).hexdigest()}  {path}\n"
                               for path, data in sorted(files.items())).encode()
    output.mkdir(parents=True, exist_ok=True)
    with ZipFile(output/"Sirocco-dev.zip", "w", ZIP_STORED) as archive:
        for path, data in sorted(files.items()):
            target = output/path
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)
            entry = ZipInfo(path)
            entry.create_system = 0
            archive.writestr(entry, data)
    return len(layout["objects"])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check-config", type=Path)
    parser.add_argument("--source-only", action="store_true")
    args = parser.parse_args()
    if args.source_only:
        generate(ROOT/"build/sirocco")
    elif args.check_config:
        validate(json.loads(args.check_config.read_text()))
        print("Configuration structure OK. DayZ resolves class and slot compatibility at runtime.")
    else:
        count = build(ROOT/"dist", ROOT/"build/sirocco")
        print(f"Built dist/Sirocco-dev.zip with {count} placements. No DayZ runtime test performed.")
