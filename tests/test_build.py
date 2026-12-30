import hashlib
import json
import shutil
import struct
import subprocess
from pathlib import Path
import tempfile
import unittest
import zipfile

from build import ADDONS, MISSION, ROOT, build, validate
from tools.terrain import generate_layout
from tools.engine import stage, verify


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
        self.assertEqual(len(a["objects"]), 347)
        self.spec["seed"] += 1
        self.assertNotEqual(a, generate_layout(self.spec)[0])

    def test_settings(self):
        validate(self.rules)
        for key, bad in (("respawnMode", "now"), ("smallRatio", 1),
                         ("respawnSeconds", 0), ("seed", True), ("attackers", [])):
            with self.assertRaisesRegex(ValueError, key):
                validate(dict(self.rules, **{key: bad}))
        for field, value in (("weight", 0), ("clothes", []), ("magazine", "a b"), ("spares", -1)):
            with self.subTest(field=field), self.assertRaises(ValueError):
                validate(dict(self.rules, defenders=[dict(self.rules["defenders"][0], **{field: value})]))

    def test_package(self):
        with tempfile.TemporaryDirectory() as tmp:
            folder = Path(tmp)
            build(folder/"out", folder/"inspect")
            source = folder/"out/Sirocco-dev.zip"
            mod = folder/"staged/@DSG-Compound-Assault"
            mission = folder/"staged/dayzOffline.Sirocco"
            _, manifest = stage(source, mod, mission)
            self.assertNotIn("DSGAcceptance", (mission/"init.c").read_text())
            self.assertEqual(len(list(mod.rglob("*.pbo"))), 2)
            self.assertIn(ADDONS + "dsg_sirocco.pbo", manifest)
            with zipfile.ZipFile(source) as z:
                names = set(z.namelist())
                self.assertEqual(names, {ADDONS+"dsg_sirocco.pbo", ADDONS+"dsg_assault.pbo",
                    MISSION+"init.c", MISSION+"arena.json", MISSION+"assault.json",
                    MISSION+"cfgundergroundtriggers.json", MISSION+"cfgeffectarea.json",
                    "LOCAL.md", "serverDZ.cfg", "SHA256SUMS"})
                for line in z.read("SHA256SUMS").decode().splitlines():
                    digest, path = line.split("  ")
                    self.assertEqual(hashlib.sha256(z.read(path)).hexdigest(), digest)
                self.assertEqual(json.loads(z.read(MISSION+"arena.json")), generate_layout(self.spec)[0])
                prefix, terrain = read_pbo(z.read(ADDONS+"dsg_sirocco.pbo"))
                self.assertEqual(prefix, r"dsg\sirocco")
                self.assertEqual(terrain["sirocco.wrp"], (folder/"inspect/sirocco.wrp").read_bytes())
                self.assertEqual(terrain["sirocco.wrp"][:8], b"OPRW\x20\0\0\0")
                for name, raw in terrain.items():
                    if name.endswith(".paa"):
                        index = raw.index(b"GGATSFFO")
                        offsets = struct.unpack_from("<16I", raw, index+12)
                        for offset in filter(None, offsets):
                            w,h = struct.unpack_from("<HH", raw, offset)
                            self.assertEqual(w,h)
                            self.assertEqual(w*h//2, int.from_bytes(raw[offset+4:offset+7], "little"))
                prefix, mode = read_pbo(z.read(ADDONS+"dsg_assault.pbo"))
                self.assertEqual(prefix, r"dsg\assault")
                self.assertIn(r"gui\assault.layout", mode)
                for script in ("Config", "Rules", "Server", "Hud"):
                    self.assertIn("scripts\\5_Mission\\"+script+".c", mode)
            build(folder/"out2", folder/"inspect2")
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
