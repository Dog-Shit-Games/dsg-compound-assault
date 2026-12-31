import hashlib
import json
import shutil
import struct
import subprocess
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import zipfile

from build import ADDONS, MISSION, ROOT, build, validate, validate_rotation
from tools.engine import stage
from tools import assault


def read_pbo(data):
    assert data[-21] == 0 and hashlib.sha1(data[:-21]).digest() == data[-20:]
    assert data[:21] == b"\x00sreV" + bytes(16)
    prefix, name, empty, rest = data[21:-21].split(b"\0", 3)
    assert prefix == b"prefix" and not empty
    entries = {}
    while True:
        filename, rest = rest.split(b"\0", 1)
        kind, original, reserved, stamp, length = struct.unpack_from("<5I", rest)
        assert not any((kind, original, reserved, stamp))
        rest = rest[20:]
        if not filename:
            break
        assert filename not in entries
        entries[filename] = length
    extracted = {}
    for path, size in entries.items():
        assert len(rest) >= size
        extracted[path.decode()] = rest[:size]
        rest = rest[size:]
    assert not rest
    return name.decode(), extracted


class BuildTests(unittest.TestCase):
    def test_play_profile(self):
        with tempfile.TemporaryDirectory() as tmp:
            settings = Path(tmp)/"play-profile"/"DSG-Compound-Assault.json"
            first, second = Path(tmp)/"first", Path(tmp)/"second"
            first.mkdir()
            second.mkdir()
            with patch.object(assault, "PLAY_SETTINGS", settings):
                assault.stage_play_settings(first)
                self.assertFalse((first/settings.name).exists())
                defaults = b'{"ai":{"enable":1}}'
                (first/settings.name).write_bytes(defaults)
                assault.save_play_defaults(first)
                self.assertEqual(settings.read_bytes(), defaults)
                custom = b'{"ai":{"enable":false}}'
                settings.write_bytes(custom)
                assault.stage_play_settings(second)
                self.assertEqual((second/settings.name).read_bytes(), custom)
                assault.save_play_defaults(first)
                self.assertEqual(settings.read_bytes(), custom)

    def setUp(self):
        self.rules = json.loads((ROOT/"mission/assault.json").read_text())
        self.rotation = json.loads((ROOT/"mission/arenas.json").read_text())

    def test_rotation(self):
        validate_rotation(self.rotation)
        arenas = self.rotation["arenas"]
        self.assertEqual([a["name"] for a in arenas], [
            "Military", "Fairgrounds", "Dairy Farm", "Apartments",
            "Industrial", "Red Church", "Rail Station", "Hospital",
            "Prison", "Sawmill", "Hotel", "Radio Hill",
            "Airfield", "Schoolyard", "Power Station", "Castle Gates",
        ])
        self.assertEqual(len({tuple(a["center"]) for a in arenas}), 16)
        for a in arenas:
            self.assertEqual({r["spawn"] for r in a["routes"]}, set(range(4)))
            self.assertEqual(len(set(map(tuple, a["defenders"]))), 8)
            self.assertEqual(len(set(map(tuple, a["attackers"]))), 4)
            self.assertEqual(len({tuple(r["aiStart"]) for r in a["routes"]}), 4)
            for route in a["routes"]:
                self.assertEqual(route["points"][-1], a["center"])
                for x, z in route["points"]:
                    self.assertLess((x-a["center"][0])**2 + (z-a["center"][1])**2, a["cleanupRadius"]**2)
            for x, z in a["attackers"] + a["defenders"] + [a["staging"]]:
                self.assertLess((x-a["center"][0])**2 + (z-a["center"][1])**2, a["cleanupRadius"]**2)

    def test_ai_starts(self):
        for arena in self.rotation["arenas"]:
            cx, cz = arena["center"]
            for route in arena["routes"]:
                with self.subTest(arena=arena["name"], lane=route["gate"]):
                    x, z = arena["attackers"][route["spawn"]]
                    ax, az = route["aiStart"]
                    self.assertEqual((ax-cx, az-cz), (1.5*(x-cx), 1.5*(z-cz)))
                    for n in range(4):
                        self.assertLess((ax+1.2*n-cx)**2 + (az-cz)**2, arena["cleanupRadius"]**2)
        route["aiStart"] = [0, 1]
        with self.assertRaises(ValueError):
            validate_rotation(self.rotation)
        del route["aiStart"]
        validate_rotation(self.rotation)

    def test_bad_rotation(self):
        for bad in ({"name": "Military"}, {"staging": [0, 1]}, {"cleanupRadius": -1},
                    {"attackers": []}, {"routes": []}, {"center": [16384, 15]},
                    {"routes": [{"spawn": -1, "points": [[2, 3], [3, 4]]}]}):
            with self.subTest(bad=bad), self.assertRaises(ValueError):
                first, second = self.rotation["arenas"][:2]
                validate_rotation({"arenas": [first, dict(second, **bad)]})

    def test_package(self):
        with tempfile.TemporaryDirectory() as tmp:
            out = Path(tmp)
            build(out)
            archive = out/"Compound-Assault.zip"
            data = archive.read_bytes()
            build(out)
            self.assertEqual(data, archive.read_bytes())
            mod = out/"check"/"@DSG-Compound-Assault"
            mission = out/"check"/"DSG.deerisle"
            cfg, _ = stage(archive, mod, mission)
            self.assertIn('template = "DSG.deerisle"', cfg)
            self.assertEqual(json.loads((mission/"arenas.json").read_bytes()), self.rotation)
            self.assertEqual(json.loads((mission/"assault.json").read_bytes()), self.rules)
            self.assertIn("new DSGAssaultMission()", (mission/"init.c").read_text())
            with zipfile.ZipFile(archive) as package:
                ids = json.loads(package.read("workshop.json"))["requiredItems"]
                self.assertEqual(set(ids), {"1559212036", "2545327648", "2116157322",
                                            "2291785308", "2792982069", "1602372402",
                                            "2443122116", "2931560672"})
                self.assertEqual(package.read(MISSION+"ai-assault.json"), (ROOT/"ai/ai-assault.json").read_bytes())
                prefix, files = read_pbo(package.read(ADDONS+"dsg_assault.pbo"))
                self.assertEqual(prefix, r"dsg\assault")
                for patch in (b"deerisle", b"JM_CF_Scripts", b"DF_Scripts", b"DayZExpansion_Vehicles_Data",
                              b"DayZExpansion_Core_Scripts", b"DayZExpansion_AI_Scripts",
                              b"FOG_MOD_Clothes", b"SNAFU_Guns", b"GCGN_Guns"):
                    self.assertIn(patch, files["config.cpp"])
                for file in (ROOT/"mod").rglob("*"):
                    if file.is_file():
                        key = file.relative_to(ROOT/"mod").as_posix().replace("/", "\\")
                        self.assertEqual(files[key], file.read_bytes())

    def test_packaged_hud_contract(self):
        # Synthetic DayZ players have no network identity. Check both ends
        # of the targeted RPC in the shipped PBO independently of the cache.
        with tempfile.TemporaryDirectory() as tmp:
            build(Path(tmp))
            with zipfile.ZipFile(Path(tmp)/"Compound-Assault.zip") as package:
                _, files = read_pbo(package.read(ADDONS+"dsg_assault.pbo"))
        server = files[r"scripts\5_Mission\Server.c"].decode()
        client = files[r"scripts\5_Mission\Hud.c"].decode()
        layout = files[r"gui\assault.layout"].decode()
        self.assertIn("PlayerIdentity recipient = seat.body.GetIdentity()", server)
        self.assertIn("RPCSingleParam(null, DSG_STATUS_RPC, new Param2<string, string>(label, kills), true, recipient)",
                      " ".join(server.split()))
        self.assertIn("rpcType != DSG_STATUS_RPC", client)
        self.assertIn("Param2<string, string> message", client)
        self.assertIn("ctx.Read(message)", client)
        self.assertIn('CreateWidgets("dsg/assault/gui/assault.layout")', client)
        for widget, field, param in [("Status", "m_DSGText", 1), ("Kills", "m_DSGKills", 2)]:
            self.assertIn(f"TextWidgetClass {widget} {{", layout)
            self.assertIn(f'{field} = TextWidget.Cast(m_DSGRoot.FindAnyWidget("{widget}"))', client)
            self.assertIn(f"{field}.SetText(message.param{param})", client)

    def test_faction_presets(self):
        # SHA-256 of sorted, newline-joined items (including duplicates) from
        # jsirianni/dayz_config@3058045b59af9ffcd7cf2ebc872d451c9cfbde61/loadouts_kits.
        presets = {
            "attackers": {  # OpFor
                "Heavy": "949f92292d2646a9d760dfb7adb6eac8df5b4f380e9372f8fd75df1619704572",
                "Marksman": "a48fa94fc1ad0db8d00bdec2a66e862c30ee720eb88334608652c761e1579188",
                "Medic": "efc72757c122052e54fd51027852dd0837c1923e0d43042f2085ec456f10dd84",
                "Rifleman": "82c7e59d4ac2208062b2c265e504ee08a8c8a9636f638fdd520a13c8b4dd3d51",
            },
            "defenders": {  # Operators
                "Heavy": "e263c8729cbb7f4d2103b9194bc34e9523da74a3d8c2cbe9c6c76daeab594aad",
                "Marksman": "ba2a33961f37ac0f3fbeb3eb98565c7f1f6956797ba5587726a7b310bdebf4f1",
                "Medic": "fcd5f75df2c7213cfb5d4f0c64ea220e8e3d9f9a1327ccb6ffc5a988a7c7eeb6",
                "Rifleman": "51cd1715b9da02e5275acd0975ad4a803cc285072605f390b120c415683f1792",
            },
        }
        for team, expected in presets.items():
            firearms = [kit for kit in self.rules[team] if not kit.get("brawler")]
            self.assertCountEqual([kit["role"] for kit in firearms], expected.keys())
            self.assertEqual({kit["weight"] for kit in self.rules[team]}, {1})
            for kit in firearms:
                with self.subTest(team=team, role=kit["role"]):
                    items = [kit["weapon"], *kit["clothes"], *kit["attachments"], *kit["cargo"]]
                    items += [kit["magazine"]] * (1 + kit["spares"])
                    items += [part["item"] for part in kit["mounts"]]
                    # Undo only the approved supply changes before comparing to the source kits.
                    role = kit["role"]
                    if role == "Medic" and team == "defenders":
                        self.assertNotIn("BloodBagIV", items)
                        items.extend(["BloodBagIV"] * 2)
                    if role == "Heavy":
                        items.remove("Ammo_40mm_Explosive")
                        for _ in range(2 if team == "defenders" else 1):
                            items.remove("Ammo_40mm_Smoke_Green")
                    if role == "Rifleman" and team == "defenders":
                        items.remove("M18SmokeGrenade_Green")
                    elif role != "Medic":
                        items.remove("BandageDressing")
                    extra_mags = 3 if team == "attackers" and role in ("Rifleman", "Heavy") else 2
                    for _ in range(extra_mags):
                        items.remove(kit["magazine"])
                    digest = hashlib.sha256("\n".join(sorted(items)).encode()).hexdigest()
                    self.assertEqual(digest, expected[kit["role"]])

    def test_brawlers(self):
        kits = [k for k in self.rules["attackers"] if k.get("brawler")]
        self.assertCountEqual([k["weapon"] for k in kits], ["BaseballBat", "FirefighterAxe", "SledgeHammer", "Sword"])
        for kit in kits:
            self.assertEqual(kit["cargo"], ["BandageDressing"])
            if kit["weapon"] == "Sword":
                self.assertTrue({"GreatHelm", "Chestplate", "Chainmail", "Chainmail_Leggings", "MedievalBoots"}
                                <= set(kit["clothes"]))
            else:
                self.assertEqual([item.split("_")[0] for item in kit["clothes"]], ["TShirt", "Jeans", "AthleticShoes"])
        with self.assertRaises(ValueError):
            validate(dict(self.rules, attackers=kits))
        with self.assertRaises(ValueError):
            validate(dict(self.rules, defenders=kits))
        with self.assertRaises(ValueError):
            validate(dict(self.rules, attackers=[self.rules["attackers"][0], dict(kits[0], spares=1)]))

    def test_bad_loadouts(self):
        kit = self.rules["attackers"][0]
        for field, value in (("spares", 0), ("spares", 9), ("role", ""), ("cargo", ["bad name"]),
                             ("mounts", list(reversed(kit["mounts"]))), ("mounts", [None]),
                             ("attachments", ["part", "part"])):
            with self.subTest(field=field), self.assertRaises(ValueError):
                validate(dict(self.rules, attackers=[dict(kit, **{field: value})]))

    def test_settings(self):
        validate(self.rules)
        for key, bad in (("countdownSeconds", 0),
                         ("resultSeconds", 0), ("seed", True), ("attackers", [])):
            with self.assertRaisesRegex(ValueError, key):
                validate(dict(self.rules, **{key: bad}))
        for field, value in (("weight", 0), ("clothes", []), ("magazine", "a b"), ("spares", -1)):
            with self.subTest(field=field), self.assertRaises(ValueError):
                validate(dict(self.rules, defenders=[dict(self.rules["defenders"][0], **{field: value})]))

    @unittest.skipUnless(shutil.which("g++"), "g++ needed for portable rule harness")
    def test_server_rules(self):
        with tempfile.TemporaryDirectory() as tmp:
            text = (ROOT/"mod/scripts/5_Mission/Rules.c").read_text()
            (Path(tmp)/"Rules.generated.hpp").write_text(text.replace("\n}", "\n};"))
            exe = Path(tmp)/"rules.exe"
            subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-I", tmp,
                            str(ROOT/"tests/rules.cpp"), "-o", str(exe)], check=True)
            subprocess.run([str(exe)], check=True)


if __name__ == "__main__":
    unittest.main()
