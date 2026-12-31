import hashlib
import json
import math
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
            self.assertEqual(len(set(map(tuple, a["attackers"]))), 4)
            self.assertEqual(len({tuple(r["aiStart"]) for r in a["routes"]}), 4)
            for route in a["routes"]:
                self.assertEqual(route["points"][-1], a["center"])
                for x, z in route["points"]:
                    self.assertLess((x-a["center"][0])**2 + (z-a["center"][1])**2, a["cleanupRadius"]**2)
            for x, z in a["attackers"] + a["defenders"] + [a["staging"]]:
                self.assertLess((x-a["center"][0])**2 + (z-a["center"][1])**2, a["cleanupRadius"]**2)

    def test_defender_pools(self):
        for arena in self.rotation["arenas"]:
            pool = arena["defenders"]
            with self.subTest(arena=arena["name"]):
                self.assertEqual(len(pool), 40)  # 32 players plus eight alternates
                for i, point in enumerate(pool):
                    self.assertLessEqual(math.dist(point, arena["center"]), 22)
                    self.assertTrue(all(math.dist(point, other) >= 2 for other in pool[:i]))

    def test_attacker_ranges(self):
        for arena in self.rotation["arenas"]:
            center = arena["center"]
            ranges = []
            for route in arena["routes"]:
                with self.subTest(arena=arena["name"], lane=route["gate"]):
                    start = route["aiStart"]
                    self.assertEqual(start, arena["attackers"][route["spawn"]])
                    self.assertIn(start, route["spawnPool"])
                    distance = math.dist(center, start)
                    target = 60 if distance < 80 else 100
                    ranges.append(target)
                    self.assertAlmostEqual(distance, target, delta=0.5)
                    for point in route["spawnPool"]:
                        self.assertAlmostEqual(math.dist(center, point), target, delta=4)
                        self.assertLess(math.dist(center, route["points"][0]), math.dist(center, point))
            self.assertIn(ranges, ([60, 100, 60, 100], [100, 60, 100, 60]))

        route["aiStart"] = [0, 1]
        with self.assertRaises(ValueError):
            validate_rotation(self.rotation)
        del route["aiStart"]
        validate_rotation(self.rotation)

    def test_spawn_pools(self):
        for arena in self.rotation["arenas"]:
            positions = []
            center = arena["center"]
            for route in arena["routes"]:
                pool = route["spawnPool"]
                self.assertEqual(len(pool), 16)
                for point in pool:
                    with self.subTest(arena=arena["name"], route=route["gate"], point=point):
                        self.assertLess(math.dist(center, point), arena["cleanupRadius"])
                        self.assertTrue(all(math.dist(point, other) >= 2 for other in positions))
                        self.assertTrue(all(math.dist(point, other) <= 14 for other in pool))
                    positions.append(point)

        for bad in (None, [], pool[:-1], pool + [pool[0]], [[0, 0]] + pool[1:]):
            route["spawnPool"] = bad
            with self.assertRaises(ValueError):
                validate_rotation(self.rotation)
        del route["spawnPool"]
        validate_rotation(self.rotation)

    def test_default_missions(self):
        defense, town = json.loads((ROOT/"mission/default-profile.json").read_text())["missions"]
        self.assertEqual([defense["type"], town["type"]], ["CompoundDefense", "TownAssault"])
        self.assertEqual([defense["roundsPerRotation"], town["roundsPerRotation"]], [2, 1])
        self.assertTrue(defense["enabled"] and town["enabled"] and defense["ai"]["enable"])
        self.assertEqual(defense["arenas"], [])
        self.assertNotIn("ai", town)
        self.assertEqual(town["minimumPlayers"], 2)
        self.assertEqual(town["attackDelaySeconds"], 120)
        self.assertEqual(town["flag"]["holdSeconds"], 120)
        self.assertEqual(town["arenas"], ["Red Church", "Schoolyard", "Rail Station", "Power Station"])
        eligible = {a["name"]: a for a in self.rotation["arenas"] if "flag" in a}
        self.assertEqual(set(eligible), set(town["arenas"]))
        for arena in eligible.values():
            self.assertIn(arena["flag"], arena["defenders"])
            self.assertGreaterEqual(sum(math.dist(arena["flag"], d) >= 3 for d in arena["defenders"]), 16)
            self.assertGreaterEqual(len(arena["routes"]), 2)
            self.assertGreaterEqual(len(arena["routes"][arena["sealLane"]]["spawnPool"]), 16)
            self.assertGreaterEqual(math.dist(arena["center"], arena["routes"][arena["sealLane"]]["aiStart"]), 90)

    def test_bad_rotation(self):
        for bad in ({"name": "Military"}, {"flag": [0, 1]}, {"staging": [0, 1]}, {"cleanupRadius": -1},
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
            self.assertEqual((mission/"default-profile.json").read_bytes(), (ROOT/"mission/default-profile.json").read_bytes())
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
        self.assertNotIn("m_DSGRoot.Show(false)", client)
        self.assertIn("SERVER UPDATE DELAYED", client)
        self.assertIn("MISSION UNRESPONSIVE", client)
        self.assertIn("m_DSGKills.SetColor(m_DSGNormalColor)", client)
        self.assertIn('CreateWidgets("dsg/assault/gui/assault.layout")', client)
        for widget, field, param in [("Status", "m_DSGText", 1), ("Kills", "m_DSGKills", 2)]:
            self.assertIn(f"TextWidgetClass {widget} {{", layout)
            self.assertIn(f'{field} = TextWidget.Cast(m_DSGRoot.FindAnyWidget("{widget}"))', client)
            self.assertIn(f"{field}.SetText(message.param{param})", client)

    def test_updated_weapon_slots(self):
        for team, role, weapon, magazine, spares, parts in (
            ("defenders", "Heavy", "SNAFU_M60", "SNAFU_M60_100rdMag", 5,
             ["SNAFU_M60_Handguard_E4", "SNAFU_EOTech_EXPS3"]),
            ("attackers", "Heavy", "Snafu_PKP_NBlack_GUN", "Snafu_PKP_250RND_Mag", 4, []),
            ("attackers", "Marksman", "SNAFU_FRF2", "SNAFU_FRF2_Mag", 7, ["SNAFU_HHuntingOptic"]),
        ):
            with self.subTest(team=team, role=role):
                kit = next(k for k in self.rules[team] if k["role"] == role)
                self.assertEqual((kit["weapon"], kit["magazine"], kit["spares"]), (weapon, magazine, spares))
                self.assertCountEqual(kit["attachments"], parts)
        rifleman = next(k for k in self.rules["defenders"] if k["role"] == "Rifleman")
        self.assertEqual(rifleman["sidearm"]["holster"], "FOG_RTGFB_Holster_MC")

    def test_faction_presets(self):
        # SHA-256 of sorted, newline-joined items (including duplicates) from
        # jsirianni/dayz_config@12be2a17abb30dcbb4d62c1d36f77f2458ee1eb9/loadouts_kits.
        # Seal and Habibi variants come from 0d1fb5644c5ad328019ad1b07faee1e8eaaa53cf.
        presets = {
            "attackers": {  # OpFor
                "Habibi 2": "30946664d08223ec08360bb329b5bfd1d3534017afb2f68c4d8753c468a8aaa9",
                "Habibi 3": "f6bb66c4c1232306b07779dd8b9ea3cf761fcd9f1e9f2345574d9d0dda340169",
                "Habibi 4": "1769339431312ce7d5beebb89d6ec05e2a6d7d609a62132c8a21f88a31352c44",
                "Habibi": "31a7899dfd0d751329b59cae5e460077ba5c3fcec9f5cda4c581897a473ed0ca",
                "Heavy": "7d23feedb08d7fae0454a5d6b7196114a5d5f38c7d9cc944ad2a147054c44e74",
                "Marksman": "21ae990228fe1750305bb7f4b8604b782317260ca3c214eb862d8c6f76f4e82e",
                "Medic": "efc72757c122052e54fd51027852dd0837c1923e0d43042f2085ec456f10dd84",
                "Rifleman": "82c7e59d4ac2208062b2c265e504ee08a8c8a9636f638fdd520a13c8b4dd3d51",
            },
            "defenders": {  # Operators
                "Seal": "9c7c35cb3a01ab04a3754100478b6471bb57aa1c8ee6d1e14f011670f38180e5",
                "DMR": "8fba0a99c40f0edb333a5c55dabb2b40b9d6df0f8e9f672e4bd4012f948c3d2e",
                "Doorkicker": "1f733da5b71552359b7e1fe5d37a18b663e1e768dd394c3a7ae2a9c0971ae768",
                "Engineer": "597a84a5d760242bb5a34ea79be89d322d84d22d7c9d1fd9b0b37ca8511a9224",
                "Heavy": "4c01d1a45887e6c992f72e721f51e318663f8e2bce5acffb35c9996b7a3c87fd",
                "Marksman": "ce73122cece3e87d421b2ea7b47513b477f7131cc2b45c62d058aec5ad05c8af",
                "Medic": "4e1ffc837ce9c415ff3ac2b50d80ce5583dd542803749727ed39563b27daab49",
                "Rifleman": "462965837cd47c35549961f6f8e0fafed0e9601d2f80c11e44b01c25d273af7a",
            },
        }
        for team, expected in presets.items():
            firearms = [kit for kit in self.rules[team] if not kit.get("brawler")]
            self.assertCountEqual([kit["role"] for kit in firearms], expected.keys())
            self.assertEqual({kit["weight"] for kit in self.rules[team]}, {1})
            for kit in firearms:
                with self.subTest(team=team, role=kit["role"]):
                    items = [kit["weapon"], *kit["clothes"], *kit["attachments"], *kit["cargo"]]
                    fitted = not kit["magazine"].startswith("Ammo_")
                    items += [kit["magazine"]] * (fitted + kit["spares"])
                    items += [part["item"] for part in kit["mounts"]]
                    role = kit["role"]
                    self.assertNotIn("BloodBagIV", items)
                    self.assertIn("BandageDressing", kit["cargo"])
                    if team == "defenders":
                        pistol = kit["sidearm"]
                        if role == "Seal":
                            self.assertEqual(pistol["holster"], "FOG_RTGFB_Holster_Black")
                            self.assertEqual(pistol["spares"], 7)
                            items.append(pistol["suppressor"])
                        else:
                            self.assertEqual(pistol["weapon"], "Glock19")
                            self.assertEqual(pistol["magazine"], "Mag_Glock_15Rnd")
                            self.assertEqual(pistol["spares"], 4 if role in ("Rifleman", "Marksman") else 5)
                        items.append(pistol["weapon"])
                        items += [pistol["magazine"]] * (1 + pistol["spares"])
                        for _ in range(3 if role == "Seal" else 2):
                            items.remove(pistol["magazine"])
                    else:
                        self.assertNotIn("sidearm", kit)
                    # Reverse only the Compound Assault additions for source comparison.
                    if team == "defenders":
                        if role == "Medic":
                            items.extend(["BloodBagIV"] * 2)
                        if role == "Marksman":
                            items.remove("FOG_Bag_CommsBag_MC")  # retained from #40
                        if role in ("Heavy", "Engineer", "Doorkicker"):
                            items.remove("BandageDressing")
                        extra_mags = {"DMR": 3, "Engineer": 3, "Doorkicker": 4, "Seal": 3}.get(role, 2)
                        for _ in range({"Rifleman": 1, "Engineer": 3}.get(role, 0)):
                            items.remove("M18SmokeGrenade_Green")
                    else:
                        if role in ("Habibi", "Habibi 2", "Habibi 3", "Habibi 4"):
                            self.assertEqual(kit["cargo"][-2:], ["Flashlight", "Roadflare"])
                            self.assertLess(kit["cargo"].index("OrientalMachete"), len(kit["cargo"]) - 2)
                            for supply in ("Flashlight", "Roadflare"):
                                self.assertEqual(kit["cargo"].count(supply), 1)
                                items.remove(supply)
                        if role not in ("Medic", "Habibi 4"):
                            items.remove("BandageDressing")
                        if role == "Marksman":
                            # Restore the two incompatible rail optics from the source list.
                            items.extend(["SNAFU_HuntingOptic"] * 2)
                        extra_mags = 3 if role in ("Rifleman", "Marksman") else 2
                    if role == "Seal":
                        items.remove("M18SmokeGrenade_White")
                        items.remove("M18SmokeGrenade_White")
                    if role == "Heavy":
                        items.remove("Ammo_40mm_Explosive")
                        for _ in range(2 if team == "defenders" else 1):
                            items.remove("Ammo_40mm_Smoke_Green")
                    for _ in range(extra_mags):
                        items.remove(kit["magazine"])
                    digest = hashlib.sha256("\n".join(sorted(items)).encode()).hexdigest()
                    self.assertEqual(digest, expected[kit["role"]])

    def test_brawlers(self):
        kits = [k for k in self.rules["attackers"] if k.get("brawler")]
        self.assertEqual([(k["role"], k["weapon"]) for k in kits], [("Knight", "Sword")])
        self.assertEqual(kits[0]["cargo"], ["BandageDressing"])
        self.assertTrue({"GreatHelm", "Chestplate", "Chainmail", "Chainmail_Leggings", "MedievalBoots"}
                        <= set(kits[0]["clothes"]))
        with self.assertRaises(ValueError):
            validate(dict(self.rules, attackers=kits))
        with self.assertRaises(ValueError):
            validate(dict(self.rules, defenders=kits))
        with self.assertRaises(ValueError):
            validate(dict(self.rules, attackers=[self.rules["attackers"][0], dict(kits[0], spares=1)]))

    def test_bad_sidearms(self):
        kit = next(k for k in self.rules["defenders"] if k["role"] == "Marksman")
        for change in ({"weapon": ""}, {"magazine": "bad name"}, {"holster": "missing"}, {"suppressor": "bad name"},
                       {"spares": -1}, {"spares": 12}, {"spares": True}):
            with self.subTest(change=change), self.assertRaises(ValueError):
                validate(dict(self.rules, defenders=[dict(kit, sidearm=dict(kit["sidearm"], **change))]))
        brawler = next(k for k in self.rules["attackers"] if k.get("brawler"))
        with self.assertRaises(ValueError):
            validate(dict(self.rules, attackers=self.rules["attackers"] + [dict(brawler, sidearm=kit["sidearm"])]))

    def test_bad_loadouts(self):
        kit = self.rules["attackers"][0]
        for field, value in (("spares", 0), ("spares", 12), ("role", ""), ("cargo", ["bad name"]),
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
