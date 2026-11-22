"""Writes the road units for objective 6 (R&D Compiler, 2026-11-16) and their placement table, from layout.json and
the Designer's road set (mod/proposals/designer/roads/: README.md, road_junction.json, the two junction glbs, the
Texturer's textures; look rules designer/biomes/roads.md).

Units (all no physics; every UV in 0..1, no wrap; glTF V is image-top 0):
- road_strip_hub / _outer / _radial (unit names riggs/dev_section/roads/strip_*, agreed with Backend): one strip per road length between the junction cut lines, cut into a whole
  number of equal cells of about 24 m (23.25 / 23.71 / 23.96 m), each cell its own 4 vertices at UV 0 or 1.
  Local frame: origin = the road centre line at the strip's start cut; +x along the road; +y = the driver's left;
  top z 0. Material "road" (the main tile: u across from the driver's left edge, v along with the image top at the
  far end, as the Designer's previews lay it).
- road_junction_hub / _outer: the Designer's glbs, copied unchanged (their frame: origin = the corner point, +x along
  the radial away from the corner; materials road_plain, road_edge_strip, road_stopband; overlays at +1 cm).
- road_startfinish: the START / FINISH stencil band (x -2..0) then the chequer (x 0..2), 24 m across, 1 cm up;
  origin = the band pair's centre on the road centre line; letters upright for a driver heading +x.
- road_kerb_hub: the 8 race corners' kerb paint, in the hub junction's own frame (place it exactly as the hub junction):
  the two ring arms' inside edges from the inner corner, 20 m each in 4 m pieces, 1 m wide, the first piece of each
  running to the mitre point (Designer's render_junction_preview.py, Visual Review 7), 1.5 cm up.
The outer ring is at apothem 985 (Backend's gen_roads.py: clear of the built wall), not layout.json's 988.
Placements: placements.json (for reference; Backend's ds_roads_table.h is the one used) (x, y in platform metres, yaw in degrees about z, counter-clockwise from +x east; z for all
pieces = walk surface - 0.02 m, over the ground quads at -0.03 m and under the walk surface).
Usage: python -I make_roads.py
"""
import json
import math
import os
import shutil
import struct

HERE = os.path.dirname(os.path.abspath(__file__))
DES = os.path.join(HERE, "..", "..", "designer", "roads")
L = json.load(open(os.path.join(HERE, "..", "..", "designer", "octagon", "layout.json"), encoding="utf-8"))
J = json.load(open(os.path.join(DES, "road_junction.json"), encoding="utf-8"))
W, CELL = 24.0, 24.0
OUTER_APOTHEM = 998.0 - 1.0 - 12.0  # Backend (gen_roads.py): the road's outer edge 1 m inside the wall's inner face


def ring(apothem):
    rr = apothem / math.cos(math.radians(22.5))
    return [(rr * math.cos(math.radians(22.5 + 45 * k)), rr * math.sin(math.radians(22.5 + 45 * k))) for k in range(8)]


HUB = ring(300.0)            # exact (layout.json rounds its corners to 1 mm)
OUT = ring(OUTER_APOTHEM)    # 985, not layout.json's 988
D_HUB = J["shapes"]["hub"]["arms"][0]["cut_d_m"]
D_OUT = J["shapes"]["outer"]["arms"][0]["cut_d_m"]
os.makedirs(os.path.join(HERE, "models"), exist_ok=True)


def g(x, y, z):  # game -> glTF
    return (x, z, -y)


def write_glb(path, prims):
    """prims: [(material name, [(pos3 game), ...], [(u, v) glTF], [indices])]"""
    bin_, views, accs, gprims, mats = b"", [], [], [], []

    def add(data, target, comp, count, typ, mn=None, mx=None):
        nonlocal bin_
        views.append({"buffer": 0, "byteOffset": len(bin_), "byteLength": len(data), "target": target})
        a = {"bufferView": len(views) - 1, "componentType": comp, "count": count, "type": typ}
        if mn is not None:
            a["min"], a["max"] = mn, mx
        accs.append(a)
        bin_ += data
        while len(bin_) % 4:
            bin_ += b"\0"
        return len(accs) - 1

    for name, P, UV, I in prims:
        gp = [g(*p) for p in P]
        pa = add(b"".join(struct.pack("<3f", *p) for p in gp), 34962, 5126, len(gp), "VEC3",
                 [min(p[k] for p in gp) for k in range(3)], [max(p[k] for p in gp) for k in range(3)])
        na = add(struct.pack("<3f", *g(0, 0, 1)) * len(gp), 34962, 5126, len(gp), "VEC3")
        ua = add(b"".join(struct.pack("<2f", *u) for u in UV), 34962, 5126, len(UV), "VEC2")
        ia = add(b"".join(struct.pack("<H", i) for i in I), 34963, 5123, len(I), "SCALAR")
        mats.append({"name": name})
        gprims.append({"attributes": {"POSITION": pa, "NORMAL": na, "TEXCOORD_0": ua}, "indices": ia,
                       "material": len(mats) - 1, "mode": 4})
    doc = {"asset": {"version": "2.0", "generator": "devsec make_roads.py"}, "scene": 0, "scenes": [{"nodes": [0]}],
           "nodes": [{"name": "body", "mesh": 0}], "materials": mats, "meshes": [{"primitives": gprims}],
           "buffers": [{"byteLength": len(bin_)}], "bufferViews": views, "accessors": accs}
    js = json.dumps(doc, separators=(",", ":")).encode()
    while len(js) % 4:
        js += b" "
    open(path, "wb").write(struct.pack("<III", 0x46546C67, 2, 28 + len(js) + len(bin_))
                           + struct.pack("<II", len(js), 0x4E4F534A) + js + struct.pack("<II", len(bin_), 0x004E4942)
                           + bin_)


def quad_up(P, UV, I, corners, uvs):
    """Adds a quad with its front face up (+z), whatever the corner order."""
    (ax, ay, _), (bx, by, _), (cx, cy, _) = corners[:3]
    if (bx - ax) * (cy - ay) - (by - ay) * (cx - ax) < 0:
        corners, uvs = corners[::-1], uvs[::-1]
    b = len(P)
    P += corners
    UV += uvs
    I += [b, b + 1, b + 2, b, b + 2, b + 3]


def straight(name, length):
    """A whole number of equal cells (length / round(length / 24)): every UV is 0 or 1, the tile stretched by under
    3 % (dash period 5.8..6.0 m instead of 6 m); the dash phase restarts at each junction cut anyway."""
    P, UV, I = [], [], []
    cells = max(1, round(length / CELL))
    step = length / cells
    for k in range(cells):
        x, x1 = k * step, (k + 1) * step
        # u: 0 at the driver's left edge (y +12) .. 1 at the right (y -12); v: image top (0) at the far end
        quad_up(P, UV, I, [(x, 12.0, 0.0), (x, -12.0, 0.0), (x1, -12.0, 0.0), (x1, 12.0, 0.0)],
                [(0.0, 1.0), (1.0, 1.0), (1.0, 0.0), (0.0, 0.0)])
    write_glb(os.path.join(HERE, "models", name + ".glb"), [("road", P, UV, I)])
    return cells, len(P), step


def dist(a, b):
    return math.hypot(b[0] - a[0], b[1] - a[1])


len_hub = dist(HUB[0], HUB[1]) - 2 * D_HUB
len_out = dist(OUT[0], OUT[1]) - 2 * D_OUT
len_rad = dist(HUB[0], OUT[0]) - D_HUB - D_OUT
info = {}
for name, ln in (("road_strip_hub", len_hub), ("road_strip_outer", len_out), ("road_strip_radial", len_rad)):
    c, v, st = straight(name, ln)
    info[name] = {"length_m": round(ln, 4), "cells": c, "cell_m": round(st, 4), "vertices": v}

# start / finish: stencil band x -2..0, chequer x 0..2, 1 cm up
P, UV, I = [], [], []
quad_up(P, UV, I, [(-2.0, 12.0, 0.01), (-2.0, -12.0, 0.01), (0.0, -12.0, 0.01), (0.0, 12.0, 0.01)],
        [(0.0, 1.0), (1.0, 1.0), (1.0, 0.0), (0.0, 0.0)])
P2, UV2, I2 = [], [], []
quad_up(P2, UV2, I2, [(0.0, 12.0, 0.01), (0.0, -12.0, 0.01), (2.0, -12.0, 0.01), (2.0, 12.0, 0.01)],
        [(0.0, 1.0), (1.0, 1.0), (1.0, 0.0), (0.0, 0.0)])
write_glb(os.path.join(HERE, "models", "road_startfinish.glb"),
          [("road_startfinish", P, UV, I), ("road_chequer", P2, UV2, I2)])
info["road_startfinish"] = {"vertices": 8}

# kerb, hub junction frame (Designer's render_junction_preview.py, Blender v -> glTF 1 - v)
inner = tuple(J["shapes"]["hub"]["pad_outline"][0][:2])
arms = []
for sign in (1, -1):
    a = math.radians(sign * 112.5)
    u = (math.cos(a), math.sin(a))
    arms.append((u, (u[1] * sign, -u[0] * sign)))
(u1, t1), (u2, t2) = arms
p1 = (inner[0] + t1[0], inner[1] + t1[1])
p2 = (inner[0] + t2[0], inner[1] + t2[1])
cr = lambda a, b: a[0] * b[1] - a[1] * b[0]  # noqa: E731
s = cr((p2[0] - p1[0], p2[1] - p1[1]), u2) / cr(u1, u2)
mitre = (p1[0] + u1[0] * s, p1[1] + u1[1] * s)
P, UV, I = [], [], []
for u, to_road in arms:
    for k in range(5):
        e0 = (inner[0] + u[0] * 4.0 * k, inner[1] + u[1] * 4.0 * k)
        e1 = (inner[0] + u[0] * 4.0 * (k + 1), inner[1] + u[1] * 4.0 * (k + 1))
        start_in = mitre if k == 0 else (e0[0] + to_road[0], e0[1] + to_road[1])
        corners = [(e0[0], e0[1], 0.015), (e1[0], e1[1], 0.015),
                   (e1[0] + to_road[0], e1[1] + to_road[1], 0.015), (start_in[0], start_in[1], 0.015)]
        quad_up(P, UV, I, corners, [(0.0, 1.0), (0.0, 0.0), (1.0, 0.0), (1.0, 1.0)])
write_glb(os.path.join(HERE, "models", "road_kerb_hub.glb"), [("road_kerb", P, UV, I)])
info["road_kerb_hub"] = {"vertices": len(P), "mitre_point": [round(c, 4) for c in mitre]}

for n in ("road_junction_hub", "road_junction_outer"):
    shutil.copyfile(os.path.join(DES, n + ".glb"), os.path.join(HERE, "models", n + ".glb"))


# placements
def yaw(a, b):
    return math.degrees(math.atan2(b[1] - a[1], b[0] - a[0]))


def along(a, b, d):
    L_ = dist(a, b)
    return (a[0] + (b[0] - a[0]) * d / L_, a[1] + (b[1] - a[1]) * d / L_)


pl = []
for k in range(8):
    a, b = HUB[k], HUB[(k + 1) % 8]
    pl.append({"unit": "road_strip_hub", "side": k, "xy": along(a, b, D_HUB), "yaw": yaw(a, b)})
    a, b = OUT[k], OUT[(k + 1) % 8]
    pl.append({"unit": "road_strip_outer", "side": k, "xy": along(a, b, D_OUT), "yaw": yaw(a, b)})
    a, b = HUB[k], OUT[k]
    pl.append({"unit": "road_strip_radial", "side": k, "xy": along(a, b, D_HUB), "yaw": yaw(a, b)})
for p in J["placements"]:
    unit = p["piece"]
    pl.append({"unit": unit, "corner": p["corner"], "xy": (p["x"], p["y"]), "yaw": p["yaw_deg"]})
    if unit == "road_junction_hub":
        pl.append({"unit": "road_kerb_hub", "corner": p["corner"], "xy": (p["x"], p["y"]), "yaw": p["yaw_deg"]})
sf = [p for p in L.get("roads", {}).get("start_finish", [])] if isinstance(L["roads"].get("start_finish"), list) else []
mid = ((HUB[6][0] + HUB[7][0]) / 2, (HUB[6][1] + HUB[7][1]) / 2)  # roads.md: the SE flat midpoint (212.132, -212.132)
pl.append({"unit": "road_startfinish", "xy": mid, "yaw": yaw(HUB[6], HUB[7])})
for p in pl:
    p["xy"] = [round(c, 4) for c in p["xy"]]
    p["yaw"] = round(p["yaw"], 4)
json.dump({"frame": "x east, y north, metres from the platform centre; yaw deg about z, counter-clockwise from +x; "
                    "z = walk surface - 0.02 m for every piece",
           "units": info, "placements": pl}, open(os.path.join(HERE, "placements.json"), "w"), indent=1)
print(json.dumps(info, indent=1))
print(len(pl), "placements; start/finish at", [round(c, 3) for c in mid])
