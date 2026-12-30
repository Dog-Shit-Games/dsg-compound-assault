import hashlib
import json
import os
import shutil
import struct
import subprocess
from pathlib import Path
import tempfile
import unittest
import zipfile

import numpy as np
from PIL import Image, ImageDraw

from build import ADDONS, MISSION, ROOT, build, package, validate
from tools.terrain import generate_layout, generate
from tools.engine import stage, verify
from tools.dayz import source_files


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
    def setUp(self):
        self.spec = json.loads((ROOT/"terrain/sirocco.json").read_text())
        self.rules = json.loads((ROOT/"mission/assault.json").read_text())

    def test_bad_placement(self):
        for point in ([0, 0], [-58, 44], [5000, 12]):
            self.spec["attackers"][0] = point
            with self.assertRaises(ValueError):
                generate_layout(self.spec)
        self.spec["attackers"][0] = [-164, -73]
        self.spec["defenders"][0] = [-58, 44]
        with self.assertRaisesRegex(ValueError, "Dispatch"):
            generate_layout(self.spec)

    def test_assault_positions(self):
        settings = json.loads((ROOT/"ai/ai-assault.json").read_text())
        self.assertEqual(settings["minimumDefenders"], 4)
        self.assertEqual(settings["additionalPlayerAttackerPercentage"], 50)
        self.assertEqual(settings["groupSize"], 4)
        self.assertCountEqual([route["gate"] for route in settings["routes"]],
                              ["north", "south", "east", "west"])
        layout, occupied = generate_layout(self.spec)
        cx, cz = self.spec["centre"]
        # All five rotating slots per origin, including the human attacker offset.
        positions = set()
        for team, shift in (("defenders", 0), ("attackers", 6)):
            self.assertGreaterEqual(5 * len(layout[team]), 32)
            for x, z in layout[team]:
                for dx, dz in ((0, 0), (2, 0), (-2, 0), (0, 2), (0, -2)):
                    px, pz = x + dx, z + dz + shift
                    self.assertNotIn((px, pz), positions)
                    positions.add((px, pz))
                    for a, b, w, h, label in occupied:
                        if label != "spawn":
                            self.assertTrue(abs(px-cx-a) >= w/2+1 or abs(pz-cz-b) >= h/2+1,
                                            (px, pz, label))
        for route in settings["routes"]:
            x, z = layout["attackers"][route["spawn"]]
            for n in range(settings["groupSize"]):
                self.assertGreaterEqual(min(np.hypot(px-x-1.2*n, pz-z) for px, pz in positions), 4)
                for a, b, w, h, label in occupied:
                    if label != "spawn":
                        self.assertTrue(abs(x+1.2*n-cx-a) >= w/2+1 or abs(z-cz-b) >= h/2+1,
                                        (route["gate"], n, label))

    def test_compound_lanes(self):
        self.assertEqual(self.spec["courtyard"], [90, 72])
        layout, occupied = generate_layout(self.spec)
        kinds = [part["kind"] for part in layout["objects"]]
        self.assertEqual(kinds.count("Land_Tenement_Small"), 2)
        self.assertIn("Land_House_2B01", kinds)
        self.assertIn("Land_House_2W01", kinds)
        routes = json.loads((ROOT/"ai/ai-assault.json").read_text())["routes"]
        for route in routes:
            path = [layout["attackers"][route["spawn"]], *route["points"]]
            path = np.array(path) - self.spec["centre"]
            # Test the entire leader path against each footprint expanded by
            # one metre. Separating axes are X, Z and the segment normal.
            for start, end in zip(path, path[1:]):
                dx, dz = (end - start) / 2
                x, z = (start + end) / 2
                for a, b, w, h, label in occupied:
                    if label == "spawn":
                        continue
                    rx, rz = w/2 + 1, h/2 + 1
                    if abs(a-x) >= rx + abs(dx) or abs(b-z) >= rz + abs(dz):
                        continue
                    self.assertGreaterEqual(abs((a-x)*dz - (b-z)*dx), rx*abs(dz) + rz*abs(dx),
                                            (route["gate"], start, end, label, a, b))

    def test_holding_field(self):
        layout, occupied = generate_layout(self.spec)
        sx, sz = layout["staging"]
        cx, cz = self.spec["centre"]
        lanes = Image.new("L", (1024, 1024))
        routes = json.loads((ROOT/"ai/ai-assault.json").read_text())["routes"]
        for route in routes:
            path = [layout["attackers"][route["spawn"]], *route["points"]]
            ImageDraw.Draw(lanes).line(list(map(tuple, path)), fill=255, width=20)
        self.assertIsNone(lanes.crop((sx-3, sz-3, sx+25, sz+13)).getbbox())
        for i in range(32):
            x, z = sx + 3*(i%8), sz + 3*(i//8)
            self.assertLess(z + 3, cz - self.spec["courtyard"][1])
            for a, b, w, h, label in occupied:
                if label != "spawn":
                    self.assertTrue(abs(x-cx-a) >= w/2+3 or abs(z-cz-b) >= h/2+3, (i, label))
            for a, b in layout["attackers"]:
                self.assertGreater(np.hypot(x-a, z-b), 40)
        # A prop at slot 31 must fail even when the origin is unobstructed.
        self.spec["details"]["StaticObj_Misc_Pallets2"] = [[sx+21-cx, sz+9-cz, 0]]
        with self.assertRaisesRegex(ValueError, "Staging obstructed"):
            generate_layout(self.spec)

    def test_engine_failures_cannot_pass(self):
        rpt = "Loading landscape 'Sirocco'\nTermination successfully completed"
        for failure in ("Virtual Machine Exception", "SCRIPT    (E): Bad mission", "[DSG.TEST] FAIL step=2"):
            with self.subTest(failure=failure), self.assertRaisesRegex(RuntimeError, "script error"):
                verify(failure + "\n[DSG.TEST] PASS", rpt, 0)
        with self.assertRaisesRegex(RuntimeError, "shutdown"):
            verify("[DSG.TEST] PASS", rpt, 1)
        with self.assertRaisesRegex(RuntimeError, "world load"):
            verify("[DSG.TEST] PASS", "Termination successfully completed", 0)
        with self.assertRaisesRegex(RuntimeError, "mod resource"):
            verify("", rpt + "\nCannot load dsg/sirocco/data/land_lco.paa", 0)
        with self.assertRaisesRegex(RuntimeError, "Missing evidence"):
            verify("[DSG.TEST] PASS", rpt, 0)

    def test_layout(self):
        a, _ = generate_layout(self.spec)
        b, _ = generate_layout(self.spec)
        self.assertEqual(a,b)
        self.assertEqual(len(a["objects"]), 1044)
        self.spec["seed"] += 1
        self.assertNotEqual(a, generate_layout(self.spec)[0])

    def test_settings(self):
        validate(self.rules)
        for key, bad in (("respawnMode", "now"), ("countdownSeconds", 0),
                         ("respawnSeconds", 0), ("seed", True), ("attackers", [])):
            with self.assertRaisesRegex(ValueError, key):
                validate(dict(self.rules, **{key: bad}))
        for field, value in (("weight", 0), ("clothes", []), ("magazine", "a b"), ("spares", -1)):
            with self.subTest(field=field), self.assertRaises(ValueError):
                validate(dict(self.rules, defenders=[dict(self.rules["defenders"][0], **{field: value})]))

    def test_bad_route(self):
        self.spec["roads"][0] = [5, [[0,0],[0,0]]]
        with self.assertRaisesRegex(ValueError, "Road segments"):
            generate_layout(self.spec)

    def test_landscape(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            layout, source = generate(folder)
            heights = np.loadtxt(folder/"height.asc", skiprows=6)[::-1]
            self.assertEqual(heights.shape, (512,512))
            self.assertGreater(heights.max(), 95)
            self.assertGreater(heights.min(), 0)
            self.assertTrue(np.all(heights[220:293,211:302] == 38))
            sx, sz = layout["staging"]
            field = heights[(sz-3)//2:(sz+13)//2+1, (sx-3)//2:(sx+25)//2+1]
            self.assertLess(np.max(np.abs(field - self.spec["plateau"])), 0.5)
            for x,z in layout["attackers"] + layout["defenders"]:
                self.assertEqual(heights[z//2,x//2],38)
            with Image.open(folder/"mask.png") as mask:
                self.assertEqual(mask.size, (2048,2048))
                self.assertEqual(len(mask.getcolors()),4)
                for x,z in [(533,440),(602,548),(422,491),(476,584)]:
                    self.assertEqual(mask.getpixel((2*x,2048-2*z)),(255,0,255))
            wrp = (source/"sirocco.wrp").read_bytes()
            self.assertEqual(wrp[:4], b"8WVR")
            layers = source/"data/layers"
            self.assertEqual(len(list(layers.glob("*.rvmat"))),25)
            self.assertEqual(len(list(layers.glob("*.png"))),75)
            self.assertEqual(struct.unpack_from("<II",wrp,4), (128,128))
            grid = np.frombuffer(wrp,"<u2",128*128,24+4*512*512).reshape(128,128)
            self.assertEqual(set(grid.ravel()),set(range(1,26)))
            self.assertEqual([grid[-1,0],grid[0,-1]],[1,25])
            with Image.open(layers/"m_002_002_lca.png") as tile:
                # The south gate lies in tile (2,2), 8 m inside the overlap.
                self.assertEqual(tile.getpixel(((533-480)*2+16,(584-480)*2+16)),(0,255,0,255))
            with Image.open(layers/"s_001_002_lco.png") as a, Image.open(layers/"s_002_002_lco.png") as b:
                self.assertEqual(a.crop((480,0,512,512)).tobytes(), b.crop((0,0,32,512)).tobytes())
            self.assertEqual(struct.unpack_from("<II",wrp,12), (512,512))
            self.assertTrue(np.allclose(np.frombuffer(wrp, "<f4", 512*512, 24).reshape(512,512), heights))
            digest = hashlib.sha256((folder/"sat.png").read_bytes()).digest()
            generate(folder)
            self.assertEqual(hashlib.sha256((folder/"sat.png").read_bytes()).digest(),digest)
            self.assertEqual(len(source_files(source)),105)
            (layers/"m_000_000_lca.paa").touch()
            self.assertEqual(len(source_files(source)), 105)
            (layers/"stale.png").touch()
            with self.assertRaisesRegex(ValueError, "stale.png"):
                source_files(source)

    def test_portable_packaging(self):
        layout, _ = generate_layout(self.spec)
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            # Keep real archive, manifest and mission coverage on non-Windows CI.
            fixture = {"sirocco.wrp": b"packaging fixture"}
            for name in ("a", "b"):
                package(folder/name, layout, fixture, mesh=b"navigation fixture")
            source = folder/"a/Sirocco-dev.zip"
            self.assertEqual(source.read_bytes(),(folder/"b/Sirocco-dev.zip").read_bytes())
            mod = folder/"@DSG-Compound-Assault"
            mission = folder/"dayzOffline.Sirocco"
            stage(source,mod,mission)
            self.assertEqual(json.loads((mission/"arena.json").read_bytes()), layout)
            entry = (mission/"init.c").read_text()
            self.assertIn("return new DSGAssaultMission();", entry)
            self.assertIn("class DSGAssaultMission : DSGMissionBase", entry)
            options = json.loads((mission/"ai-assault.json").read_bytes())
            self.assertEqual((options["minimumDefenders"], options["additionalPlayerAttackerPercentage"]), (4, 50))
            self.assertEqual(len(options["routes"]) * options["groupSize"], 16)
            _, nav = read_pbo((mod/"Addons/dsg_ai.pbo").read_bytes())
            self.assertEqual(nav["sirocco.nm"], b"navigation fixture")
            _, scripts = read_pbo((mod/"Addons/dsg_assault.pbo").read_bytes())
            self.assertIn(r"scripts\5_Mission\Server.c", scripts)
            self.assertFalse(any("PREVIEW" in data.decode() for data in scripts.values()))

    @unittest.skipUnless(os.environ.get("DSG_TEST_SDK") == "1", "Requires the DayZ Tools compiler")
    def test_package(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            build(folder/"out", folder/"inspect")
            source = folder/"out/Sirocco-dev.zip"
            mod = folder/"staged/@DSG-Compound-Assault"
            mission = folder/"staged/dayzOffline.Sirocco"
            _, manifest = stage(source, mod, mission)
            self.assertNotIn("DSGAcceptance", (mission/"init.c").read_text())
            self.assertEqual(len(list(mod.rglob("*.pbo"))), 3)
            self.assertIn(ADDONS + "dsg_sirocco.pbo", manifest)
            with zipfile.ZipFile(source) as z:
                names = set(z.namelist())
                self.assertEqual(names, {ADDONS+"dsg_sirocco.pbo", ADDONS+"dsg_assault.pbo",
                    ADDONS+"dsg_ai.pbo", MISSION+"ai-assault.json", MISSION+"expansion/settings/AIPatrolSettings.json",
                    MISSION+"init.c", MISSION+"arena.json", MISSION+"assault.json",
                    MISSION+"cfgundergroundtriggers.json", MISSION+"cfgeffectarea.json",
                    "LOCAL.md", "serverDZ.cfg", "SHA256SUMS"})
                for line in z.read("SHA256SUMS").decode().splitlines():
                    digest, path = line.split("  ")
                    self.assertEqual(hashlib.sha256(z.read(path)).hexdigest(), digest)
                self.assertEqual(json.loads(z.read(MISSION+"arena.json")), generate_layout(self.spec)[0])
                prefix, terrain = read_pbo(z.read(ADDONS+"dsg_sirocco.pbo"))
                self.assertEqual(prefix, r"dsg\sirocco")
                self.assertEqual(terrain["sirocco.wrp"], (folder/"inspect/compiled/sirocco.wrp").read_bytes())
                self.assertEqual(terrain["sirocco.wrp"][:8], b"OPRW\x20\0\0\0")
                self.assertEqual(sum(n.endswith(".rvmat") for n in terrain),25)
                self.assertEqual(sum(n.endswith(".paa") for n in terrain),78)
                self.assertEqual(len(terrain),105)
                self.assertTrue(terrain["config.bin"].startswith(b"\x00raP"))
                for name, raw in terrain.items():
                    if name.endswith(".paa"):
                        index = raw.index(b"GGATSFFO")
                        offsets = struct.unpack_from("<16I", raw, index+12)
                        for offset in filter(None, offsets):
                            w,h = struct.unpack_from("<HH", raw, offset)
                            self.assertEqual(w & 0x7fff,h)
                            length = int.from_bytes(raw[offset+4:offset+7], "little")
                            self.assertGreater(length,0)
                            self.assertLessEqual(offset+7+length,len(raw))
                            if not (w & 0x8000):
                                self.assertEqual(max(w,4)**2 // (2 if raw[:2]==b"\x01\xff" else 1), length)
                prefix, mode = read_pbo(z.read(ADDONS+"dsg_assault.pbo"))
                self.assertEqual(prefix, r"dsg\assault")
                self.assertIn(r"gui\assault.layout", mode)
                for script in ("Config", "Rules", "Server", "Hud"):
                    self.assertIn("scripts\\5_Mission\\"+script+".c", mode)
            build(folder/"out2", folder/"inspect")
            self.assertEqual(source.read_bytes(), (folder/"out2/Sirocco-dev.zip").read_bytes())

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
