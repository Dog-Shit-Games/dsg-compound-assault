"""Sirocco geometry. Coordinates are metres east and north of the yard centre."""
import json
import math
import random
import re
from pathlib import Path

import numpy as np
from tools.formats import editable_world
from tools.landscape import raster, relief, road_map

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "terrain"


def generate_layout(spec):
    rng = random.Random(spec["seed"])
    cx, cz = spec["centre"]
    if (cx, cz) != (512, 512):
        raise ValueError("World UVs and camera require the centre at 512,512")
    if (spec["cells"], spec["cellMetres"]) != (512, 2):
        raise ValueError("Texture cells require a 512 by 512 grid at 2 m")
    for width, points in spec["roads"]:
        if not 2 <= width <= 16 or len(points) < 2:
            raise ValueError("Invalid road width or point count")
        for x, z in points:
            if not (-512 <= x <= 512 and -512 <= z <= 512):
                raise ValueError("Road outside map")
        if any(math.dist(a, b) < 2 for a, b in zip(points, points[1:])):
            raise ValueError("Road segments must be at least 2 m")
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
    for label, name, x, z, yaw, width, depth in spec["structures"] + spec["vehicles"]:
        add(name, x, z, yaw, width, depth, label)
    for name, points in spec["cover"].items():
        for x, z, yaw in points:
            size = 6 if name.endswith("_4") else 5.8 if name.endswith("_6m") else 2.8
            w, h = (1.2, size) if yaw == 90 else (size, 1.2)
            add(name, x, z, yaw, w, h, name)

    for name, points in spec["details"].items():
        for x,z,yaw in points:
            add(name,x,z,yaw,0.95,0.95,name)
    for team in ("attackers", "defenders"):
        layout[team] = []
        for x, z in spec[team]:
            if (abs(x) < half_w and abs(z) < half_h) != (team == "defenders"):
                raise ValueError("Wrong side of perimeter for " + team)
            layout[team].append([cx+x, cz+z])
        if not layout[team]:
            raise ValueError("Missing " + team)
    for x, z in layout["attackers"] + layout["defenders"]:
        if not 10 < x < 1014 or not 10 < z < 1014:
            raise ValueError("Bad spawn")
        for a, b, w, h, label in occupied:
            if abs(x-cx-a) < w/2+2 and abs(z-cz-b) < h/2+2:
                raise ValueError(f"Spawn {x},{z} obstructed by {label}")
        occupied.append((x-cx, z-cz, 10, 10, "spawn"))

    lanes = road_map(spec, 1024, 7)
    # HoldingPoint starts at the southwest corner. Reserve all 8 x 4 slots
    # at 3 m intervals and a margin for the 2 m movement allowance.
    sx, sz = layout["staging"]
    if not (10 < sx and sx + 21 < 1014 and 10 < sz and sz + 9 < 1014):
        raise ValueError("Staging outside map")
    left, right = sx-3, sx+21+3
    south, north = sz-3, sz+9+3
    if left < cx+half_w and right > cx-half_w and south < cz+half_h and north > cz-half_h:
        raise ValueError("Staging inside perimeter")
    if lanes.crop((left, 1024-north, right+1, 1024-south+1)).getbbox():
        raise ValueError("Staging on approach road")
    x, z = (left+right)/2-cx, (south+north)/2-cz
    width, depth = right-left, north-south
    for a, b, w, h, label in occupied:
        if abs(x-a) < (w+width)/2 and abs(z-b) < (h+depth)/2:
            raise ValueError(f"Staging obstructed by {label}")
    occupied.append((x, z, width, depth, "spawn"))

    islands = [(rng.randint(-435,435),rng.randint(-435,435)) for _ in range(145)]
    for i in range(spec["brushCount"]):
        for attempt in range(100):
            x,z = rng.choice(islands)
            x += round(rng.gauss(0,10))
            z += round(rng.gauss(0,10))
            if abs(x)>487 or abs(z)>487 or (abs(x)<99 and abs(z)<81) or lanes.getpixel((512+x,512-z)):
                continue
            if all(abs(x-a) > w/2+3 or abs(z-b) > h/2+3 for a, b, w, h, _ in occupied):
                kind = rng.choice(spec["brush"])
                if i%7 == 0 and math.hypot(x,z)>170:
                    kind = rng.choice(["DSG_Scrub_Outcrop","DSG_Scrub_Boulder"])
                elif i%11 == 0:
                    kind = "DSG_Scrub_Orchard"
                add(kind, x, z, rng.randrange(360), 2, 2, "brush")
                break
        else:
            raise ValueError("Brush density too high")
    return layout, occupied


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
    spec = json.loads((SRC/"sirocco.json").read_text())
    layout, boxes = generate_layout(spec)
    source = folder/"dsg/sirocco"
    layers = source/"data/layers"
    layers.mkdir(parents=True, exist_ok=True)
    heights = relief(spec)
    if not np.isfinite(heights).all() or heights.min() < 1:
        raise ValueError("Invalid heightfield")
    materials = raster(spec, heights, folder, layers, (SRC/"ground.rvmat").read_text())
    (folder/"plan.svg").write_text(preview(boxes, layout), encoding="utf-8")
    np.savetxt(folder/"height.asc", heights[::-1], fmt="%.3f", comments="",
               header="ncols 512\nnrows 512\nxllcorner 200000\nyllcorner 0\ncellsize 2\nNODATA_value -9999")
    (source/"config.cpp").write_bytes((SRC/"config.cpp").read_bytes())
    (source/"sirocco.wrp").write_bytes(editable_world(spec["cells"], spec["cellMetres"], heights, materials))
    return layout, source
