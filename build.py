"""Offline build. Does not install anything, run Steam or launch a client."""
import argparse
from hashlib import sha256
import json
from pathlib import Path
import re
from zipfile import ZIP_STORED, ZipFile, ZipInfo

from tools.formats import pbo

ROOT = Path(__file__).resolve().parent
MISSION = "mpmissions/DSG.deerisle/"
ADDONS = "@DSG-Compound-Assault/Addons/"


def validate(rules):
    for key, low, high in (
        ("seed", 0, 2147483646), ("roundSeconds", 1, 7200), ("resultSeconds", 1, 600),
        ("countdownSeconds", 1, 600)
    ):
        value = rules.get(key)
        if type(value) is not int or not low <= value <= high:
            raise ValueError(f"{key} must be an integer in {low}..{high}")
    for role in ("attackers", "defenders"):
        kits = rules.get(role)
        if not isinstance(kits, list) or not 1 <= len(kits) <= 100:
            raise ValueError(f"{role} requires 1..100 kits")
        for index, kit in enumerate(kits):
            path = f"{role}[{index}]"
            if not isinstance(kit, dict) or not isinstance(kit.get("role"), str) or not kit["role"].strip():
                raise ValueError(f"{path}.role")
            brawler = kit.get("brawler", False)
            if type(brawler) is not bool or (brawler and role != "attackers"):
                raise ValueError(f"{path}.brawler")
            if brawler and (kit.get("magazine") or kit.get("spares") or kit.get("attachments") or kit.get("mounts")):
                raise ValueError(f"{path} brawlers require a melee weapon without gun equipment")
            min_spares = 1 if role == "attackers" and not brawler else 0
            for key, low, high in (("weight", 1, 10000), ("spares", min_spares, 11)):
                if type(kit.get(key)) is not int or not low <= kit[key] <= high:
                    raise ValueError(f"{path}.{key}")
            for key in ("clothes", "attachments", "cargo"):
                items = kit.get(key)
                if not isinstance(items, list) or not all(isinstance(item, str) for item in items):
                    raise ValueError(f"{path}.{key}")
                if key == "attachments" and len(items) != len(set(items)):
                    raise ValueError(f"{path}.{key}")
            if not kit["clothes"]:
                raise ValueError(f"{path}.clothes is empty")
            parents = kit["clothes"] + kit["attachments"]
            if not isinstance(kit.get("mounts"), list):
                raise ValueError(f"{path}.mounts")
            for mount in kit["mounts"]:
                if not isinstance(mount, dict) or mount.get("parent") not in parents:
                    raise ValueError(f"{path}.mounts requires a previously equipped parent")
                parents.append(mount.get("item"))
            names = [kit.get("weapon"), *parents, *kit["cargo"]]
            if not brawler:
                names.append(kit.get("magazine"))
            if "sidearm" in kit:
                sidearm = kit["sidearm"]
                if brawler or not isinstance(sidearm, dict):
                    raise ValueError(f"{path}.sidearm")
                if type(sidearm.get("spares")) is not int or not 0 <= sidearm["spares"] <= 11:
                    raise ValueError(f"{path}.sidearm.spares")
                if "holster" in sidearm and sidearm["holster"] not in parents:
                    raise ValueError(f"{path}.sidearm.holster")
                if "suppressor" in sidearm:
                    names.append(sidearm["suppressor"])
                names.extend([sidearm.get("weapon"), sidearm.get("magazine")])
            for name in names:
                if not isinstance(name, str) or not re.fullmatch("[a-zA-Z][a-zA-Z0-9_]*", name):
                    raise ValueError(f"{path} invalid class name {name!r}")
        if all(kit.get("brawler") for kit in kits):
            raise ValueError(f"{role} needs a human kit")


def validate_rotation(config):
    arenas = config.get("arenas")
    if not isinstance(arenas, list) or len(arenas) < 2:
        raise ValueError("Rotation requires at least two arenas")
    names = set()
    for arena in arenas:
        name = arena.get("name")
        if not name or name in names:
            raise ValueError("Missing or duplicate arena name")
        names.add(name)
        if not 1 <= arena.get("cleanupRadius", 0) <= 750:
            raise ValueError(f"{name}: invalid cleanupRadius")
        points = [arena.get("center"), arena.get("staging")]
        if "flag" in arena:
            points.append(arena["flag"])
            lane = arena.get("sealLane", 0)
            if type(lane) is not int or not 0 <= lane < len(arena.get("routes", [])):
                raise ValueError(f"{name}: invalid sealLane")
        for role in ("attackers", "defenders"):
            if not arena.get(role):
                raise ValueError(f"{name}: missing {role}")
            points.extend(arena[role])
        if not 1 <= len(arena.get("routes", [])) <= 4:
            raise ValueError(f"{name}: expected 1..4 routes")
        for route in arena["routes"]:
            slot = route.get("spawn")
            if type(slot) is not int or not 0 <= slot < len(arena["attackers"]) or len(route.get("points", [])) < 2:
                raise ValueError(f"{name}: invalid route")
            if "aiStart" in route:
                points.append(route["aiStart"])
            if "spawnPool" in route:
                pool = route["spawnPool"]
                if not isinstance(pool, list) or len(pool) != 16:
                    raise ValueError(f"{name}: expected 16 attacker positions per route")
                points.extend(pool)
            points.extend(route["points"])
        for point in points:
            if not isinstance(point, list) or len(point) != 2 or not all(
                    type(v) in (int, float) and 0 < v < 16384 for v in point):
                raise ValueError(f"{name}: invalid coordinate {point}")


def build(output):
    validate(json.loads((ROOT/"mission/assault.json").read_text()))
    arenas = (ROOT/"mission/arenas.json").read_bytes()
    validate_rotation(json.loads(arenas))
    scripts = {p.relative_to(ROOT/"mod").as_posix(): p.read_bytes()
               for p in (ROOT/"mod").rglob("*") if p.suffix in (".c", ".layout", ".cpp")}
    files = {
        ADDONS + "dsg_assault.pbo": pbo(r"dsg\assault", scripts),
        MISSION + "cfgundergroundtriggers.json": b'{"Triggers":[]}',
        MISSION + "cfgeffectarea.json": b'{"Areas":[],"SafePositions":[]}',
        MISSION + "init.c": (ROOT/"ai/assault.c").read_bytes() + b"\n" + (ROOT/"mission/init.c").read_bytes(),
        MISSION + "ai-assault.json": (ROOT/"ai/ai-assault.json").read_bytes(),
        MISSION + "expansion/settings/AIPatrolSettings.json": json.dumps(
            {"m_Version": 32, "Enabled": 0, "Patrols": [], "LoadBalancingCategories": {}}).encode(),
        MISSION + "arenas.json": arenas,
        MISSION + "default-profile.json": (ROOT/"mission/default-profile.json").read_bytes(),
        MISSION + "assault.json": (ROOT/"mission/assault.json").read_bytes(),
        "serverDZ.cfg": (ROOT/"mission/serverDZ.cfg").read_bytes(),
        "SERVER.md": (ROOT/"SERVER.md").read_bytes(),
        "workshop.json": (ROOT/"workshop.json").read_bytes(),
    }
    files["SHA256SUMS"] = "".join(f"{sha256(data).hexdigest()}  {path}\n"
                               for path, data in sorted(files.items())).encode()
    output.mkdir(parents=True, exist_ok=True)
    with ZipFile(output/"Compound-Assault.zip", "w", ZIP_STORED) as archive:
        for path, data in sorted(files.items()):
            target = output/path
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)
            entry = ZipInfo(path)
            entry.create_system = 0
            archive.writestr(entry, data)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check-config", type=Path)
    args = parser.parse_args()
    if args.check_config:
        validate(json.loads(args.check_config.read_text()))
        validate_rotation(json.loads(args.check_config.with_name("arenas.json").read_text()))
        print("Configuration structure OK. DayZ resolves gear and terrain at runtime.")
    else:
        build(ROOT/"dist/deerisle")
        print("Built unsigned dist/deerisle/Compound-Assault.zip")
