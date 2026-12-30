"""Sirocco geometry. Coordinates are metres east and north of the yard centre."""
import json
import math
import random
import re
from pathlib import Path

from tools.formats import paa, png, world

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "terrain"


def generate_layout(spec):
    rng = random.Random(spec["seed"])
    cx, cz = spec["centre"]
    if (cx, cz) != (512, 512):
        raise ValueError("World UVs and camera require the centre at 512,512")
    layout = {"staging": spec["staging"], "objects": []}
    occupied = []

    def add(name, x, z, yaw, w, h, label):
        if not re.fullmatch(r"(Land|StaticObj|DSG_Scrub)_\w+", name):
            raise ValueError(name)
        if abs(x)+w/2 >= cx or abs(z)+h/2 >= cz or not 0 <= yaw < 360:
            raise ValueError(f"Invalid placement {label} {x},{z}")
        for a, b, width, depth, other in occupied:
            # Adjacent perpendicular perimeter panels share a corner.
            if label in ("east", "west") and other in ("north", "south"):
                continue
            if abs(x-a) < (w+width)/2-0.01 and abs(z-b) < (h+depth)/2-0.01:
                raise ValueError(f"{label} intersects {other} at {x},{z}")
        occupied.append((x, z, w, h, label))
        layout["objects"].append(dict(kind=name, x=x+cx, z=z+cz, yaw=yaw))

    half_w, half_h = spec["courtyard"]
    for side, sign in (("north", 1), ("south", -1), ("east", 1), ("west", -1)):
        vertical = side in ("east", "west")
        span = half_h if vertical else half_w
        segments = range(-span+3, span, 6)
        gaps = spec["gates"][side]
        if not gaps or not set(gaps) <= set(segments):
            raise ValueError("Invalid gate on " + side)
        for t in segments:
            if t not in gaps:
                if vertical:
                    add(spec["wall"], sign*half_w, t, 90, 0.4, 5.98, side)
                else:
                    add(spec["wall"], t, sign*half_h, 0, 5.98, 0.4, side)
    for label, name, x, z, yaw, width, depth in spec["structures"]:
        add(name, x, z, yaw, width, depth, label)
    for name, points in spec["cover"].items():
        for x, z, yaw in points:
            size = 6 if name.endswith("_4") else 5.8 if name.endswith("_6m") else 2.8
            w, h = (1.2, size) if yaw == 90 else (size, 1.2)
            add(name, x, z, yaw, w, h, name)

    for team in ("attackers", "defenders"):
        layout[team] = []
        for x, z in spec[team]:
            if (abs(x) < half_w and abs(z) < half_h) != (team == "defenders"):
                raise ValueError("Wrong side of perimeter for " + team)
            layout[team].append([cx+x, cz+z])
        if not layout[team]:
            raise ValueError("Missing " + team)
    for x, z in layout["attackers"] + layout["defenders"] + [layout["staging"]]:
        if not 10 < x < 1014 or not 10 < z < 1014:
            raise ValueError("Bad spawn")
        for a, b, w, h, label in occupied:
            if abs(x-cx-a) < w/2+2 and abs(z-cz-b) < h/2+2:
                raise ValueError(f"Spawn {x},{z} obstructed by {label}")
        occupied.append((x-cx, z-cz, 10, 10, "spawn"))

    for _ in range(spec["brushCount"]):
        for attempt in range(100):
            x, z = rng.randint(-420, 420), rng.randint(-420, 420)
            if math.hypot(x, z) < 118 or min(abs(x-20), abs(z+20)) < 7:
                continue
            if all(abs(x-a) > w/2+3 or abs(z-b) > h/2+3 for a, b, w, h, _ in occupied):
                add(rng.choice(spec["brush"]), x, z, rng.randrange(360), 2, 2, "brush")
                break
        else:
            raise ValueError("Brush density too high")
    return layout, occupied


def ground(spec):
    rng = random.Random(spec["seed"])
    n, cell = spec["cells"], spec["cellMetres"]
    phase = rng.random()*6
    heights, rgb = [], bytearray()
    for j in range(n):
        z = (j-n//2)*cell
        row = bytearray()
        for i in range(n):
            x = (i-n//2)*cell
            # Level building pads. Dry ridges rise beyond the open approaches.
            t = min(1, max(0, (math.hypot(x, z)-265)/175))
            ridge = math.sin(x/49 + math.sin(z/43)+phase) + math.cos(z/36+x/91)
            ripple = math.cos(z/12+x/15) + math.sin(x/17-z/9+phase)
            height = spec["plateau"] + t*t*(3-2*t)*(19 + 8*ridge + 1.3*ripple)
            heights.append(round(height, 3))
            road = min(abs(x-20+max(0, -z-85)*0.25), abs(z+20)) < 5
            tone = round(6*ridge + 4*ripple) + rng.randint(-8, 8)
            if abs(x) <= 93 and abs(z) <= 73:
                tone = tone//3-13
            if road:
                tone += 18
            row.extend((188+tone, 151+tone, 103+tone))
        rgb[:0] = row
    return heights, bytes(rgb)


def preview(occupied, layout):
    parts = ['<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1120 1000">',
             '<image width="2048" height="2048" preserveAspectRatio="none" href="sat.png" x="-464" y="-524"/>',
             '<g transform="translate(560,500) scale(2,-2)">']
    for x, z, w, h, label in occupied:
        if label == "spawn":
            continue
        color = "#716737" if label == "brush" else "#443830" if h*w < 60 else "#79503a"
        parts.append(f'<rect x="{x-w/2}" y="{z-h/2}" width="{w}" height="{h}" fill="{color}" stroke="#392918" stroke-width=".55"/>')
    for team, color in (("defenders", "#66d8ef"), ("attackers", "#ed6539")):
        for x, z in layout[team]:
            parts.append(f'<circle cx="{x-512}" cy="{z-512}" r="3.6" fill="{color}" stroke="#292421"/>')
    parts += ['</g><g font-family="Arial" fill="#31281d">',
              '<text x="45" y="62" font-size="30" font-weight="bold">SIROCCO  /  COMPOUND ASSAULT</text>',
              '<text x="45" y="91" font-size="18">PLACEMENT PLAN     +     NORTH UP     /     560 × 500 m</text>',
              '<path d="M45 932v8h200v-8" stroke="#31281d" fill="none" stroke-width="3"/>',
              '<text x="45" y="966" font-size="18">100 m</text>']
    for i, (name, color) in enumerate((("Attackers", "#ed6539"), ("Defenders", "#66d8ef"))):
        parts.append(f'<circle cx="{750+i*160}" cy="942" r="8" fill="{color}" stroke="#292421"/>')
        parts.append(f'<text x="{769+i*160}" y="949" font-size="21">{name}</text>')
    return "\n".join(parts + ['</g></svg>'])


def generate(folder):
    spec = json.loads((SRC / "sirocco.json").read_text())
    layout, boxes = generate_layout(spec)
    heights, image = ground(spec)
    n = spec["cells"]
    wrp = world(n, spec["cellMetres"], heights)
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "sat.png").write_bytes(png(n, image))
    (folder / "mask.png").write_bytes(png(n, bytes([127])*n*n*3))
    (folder / "plan.svg").write_text(preview(boxes, layout), encoding="utf-8")
    with (folder / "height.asc").open("w", newline="\n") as f:
        f.write(f"ncols {n}\nnrows {n}\nxllcorner 200000\nyllcorner 0\ncellsize 2\nNODATA_value -9999\n")
        for j in reversed(range(n)):
            f.write(" ".join(map(str, heights[j*n:j*n+n])) + "\n")
    (folder / "sirocco.wrp").write_bytes(wrp)
    return layout, {
        "config.cpp": (SRC / "config.cpp").read_bytes(),
        "sirocco.wrp": wrp,
        "data/p_000-000_l00.rvmat": (SRC / "ground.rvmat").read_bytes(),
        "data/land_lco.paa": paa(n, image),
        "data/mask_lca.paa": paa(16, bytes(16*16*3)),
        "data/flat_nohq.paa": paa(16, bytes([128,128,255])*256)
    }
