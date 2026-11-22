"""Writes models/ground_corner.glb for riggs/dev_section/floor/ground_corner (R&D Compiler, 2026-11-16): the octagon's
NE corner ground, no physics, spawned 4 times at yaw 0 / 90 / 180 / 270 about the platform centre.

Origin (Backend's spec, mod/proposals/backend/octagon/ground_corner_cells.json): the NE frame's point (750, 750);
Backend spawns it at R(yaw) * (750, 750) from the platform centre. --origin 0 0 puts it at the platform centre
instead. Top face at local z 0, normal +z, as ground_250. Footprint: the 5 ground_250 quads (250 m) the diagonal x + y = APOTHEM + SIDE_HALF cuts,
centred (375, 875) (625, 625) (875, 375) (625, 875) (875, 625), clipped to x + y <= that line; the quad at (875, 875)
lies fully outside. Built from 50 m cells, each with its OWN vertices and LOCAL UVs 0..5 (u = (y - y0) / 10 along +y,
v = (x - x0) / 10 along +x, from the cell's (-x, -y) corner): ground_250's own layout, so the texture lines up across
the joins. Cells the diagonal cuts are clipped (triangle or pentagon, fan-triangulated); their diagonal vertices carry
fractional UVs, in 0..5.

The octagon numbers come from mod/proposals/designer/octagon/layout.json (checked here).
glTF is Y-up; HellForge turns it into the game's Z-up, (x, y, z) -> (x, -z, y), so game (X, Y, Z) is written (X, Z, -Y).
Usage: python -I make_ground_corner.py <out models dir> [--origin <x> <y>] [--cells-json <file>]
--cells-json writes the cells (vertices relative to the origin, local UVs as (x part, y part)) for comparing with
Backend's file.
"""
import json
import math
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
LAYOUT = os.path.join(HERE, "..", "..", "designer", "octagon", "layout.json")
oc = json.load(open(LAYOUT, encoding="utf-8"))["outer_octagon"]
APOTHEM = oc["across_flats"] / 2
SIDE_HALF = oc["side"] / 2
if abs(SIDE_HALF - APOTHEM * math.tan(math.pi / 8)) > 1e-3 or [1000.0, 414.214] not in oc["corners"]:
    sys.exit("layout.json's outer_octagon is not the regular octagon this script expects")
LINE = APOTHEM + APOTHEM * math.tan(math.pi / 8)  # x + y on the NE diagonal edge: 1414.2136
QUAD, CELL, TILE = 250.0, 50.0, 10.0
OX, OY = (float(sys.argv[sys.argv.index("--origin") + 1]), float(sys.argv[sys.argv.index("--origin") + 2]))     if "--origin" in sys.argv else (750.0, 750.0)
QUADS = [(375, 875), (625, 625), (875, 375), (625, 875), (875, 625)]


def g(x, y, z):  # game -> glTF
    return (x, z, -y)


def clip(poly):
    """Sutherland-Hodgman against x + y <= LINE."""
    out = []
    for i, a in enumerate(poly):
        b = poly[(i + 1) % len(poly)]
        ia, ib = a[0] + a[1] <= LINE, b[0] + b[1] <= LINE
        if ia:
            out.append(a)
        if ia != ib:
            t = (LINE - a[0] - a[1]) / ((b[0] - a[0]) + (b[1] - a[1]))
            out.append((a[0] + t * (b[0] - a[0]), a[1] + t * (b[1] - a[1])))
    return out


pos, uv, idx, cells, dump = [], [], [], {"full": 0, "cut": 0, "outside": 0}, []
for qx, qy in QUADS:
    for i in range(5):
        for j in range(5):
            x0, y0 = qx - QUAD / 2 + i * CELL, qy - QUAD / 2 + j * CELL
            poly = clip([(x0, y0), (x0 + CELL, y0), (x0 + CELL, y0 + CELL), (x0, y0 + CELL)])
            if len(poly) < 3 or abs(sum(poly[k][0] * poly[(k + 1) % len(poly)][1] - poly[(k + 1) % len(poly)][0] * poly[k][1]
                                        for k in range(len(poly)))) < 1e-6:
                cells["outside"] += 1
                continue
            cells["full" if len(poly) == 4 and x0 + y0 + 2 * CELL <= LINE else "cut"] += 1
            b = len(pos)
            dump.append({"min": [x0 - OX, y0 - OY], "vertices": [[x - OX, y - OY] for x, y in poly],
                         "uv": [[(x - x0) / TILE, (y - y0) / TILE] for x, y in poly]})
            for x, y in poly:
                pos.append(g(x - OX, y - OY, 0.0))
                uv.append(((y - y0) / TILE, (x - x0) / TILE))
            for k in range(1, len(poly) - 1):  # counter-clockwise seen from above, as the cell corners
                idx += [b, b + k, b + k + 1]

for t in range(0, len(idx), 3):  # glTF front faces up (+Y)
    a, b2, c = (pos[k] for k in idx[t:t + 3])
    if (b2[2] - a[2]) * (c[0] - a[0]) - (b2[0] - a[0]) * (c[2] - a[2]) <= 0:
        sys.exit(f"triangle {t // 3} faces down")
area = sum(0.5 * abs((pos[idx[t + 1]][0] - pos[idx[t]][0]) * (pos[idx[t + 2]][2] - pos[idx[t]][2])
                     - (pos[idx[t + 2]][0] - pos[idx[t]][0]) * (pos[idx[t + 1]][2] - pos[idx[t]][2])) for t in range(0, len(idx), 3))
# exact footprint: 5 quads (312,500 m2) minus what lies beyond the line
expect = 0.0
for qx, qy in QUADS:
    lo = qx + qy - QUAD  # x + y at the quad's (-x, -y) corner
    over = max(0.0, (lo + 2 * QUAD) - LINE)  # how far the far corner passes the line
    beyond = over * over / 2 if over <= QUAD else QUAD * QUAD - (2 * QUAD - over) ** 2 / 2
    expect += QUAD * QUAD - beyond
if abs(area - expect) > 1e-2:
    sys.exit(f"area {area} != expected {expect}")

if "--cells-json" in sys.argv:
    json.dump({"origin": [OX, OY], "cells": dump}, open(sys.argv[sys.argv.index("--cells-json") + 1], "w"), indent=1)
out_dir = sys.argv[1]
os.makedirs(out_dir, exist_ok=True)
bin_ = b"".join(struct.pack("<3f", *p) for p in pos)
o_n = len(bin_)
bin_ += struct.pack("<3f", *g(0, 0, 1)) * len(pos)
o_u = len(bin_)
bin_ += b"".join(struct.pack("<2f", *u) for u in uv)
o_i = len(bin_)
bin_ += b"".join(struct.pack("<H", k) for k in idx)
while len(bin_) % 4:
    bin_ += b"\0"
mn = [min(p[k] for p in pos) for k in range(3)]
mx = [max(p[k] for p in pos) for k in range(3)]
doc = {
    "asset": {"version": "2.0", "generator": "devsec make_ground_corner.py"},
    "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"name": "body", "mesh": 0}],
    "materials": [{"name": "Ground"}],
    "meshes": [{"primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1, "TEXCOORD_0": 2}, "indices": 3,
                                "material": 0, "mode": 4}]}],
    "buffers": [{"byteLength": len(bin_)}],
    "bufferViews": [
        {"buffer": 0, "byteOffset": 0, "byteLength": o_n, "target": 34962},
        {"buffer": 0, "byteOffset": o_n, "byteLength": o_u - o_n, "target": 34962},
        {"buffer": 0, "byteOffset": o_u, "byteLength": o_i - o_u, "target": 34962},
        {"buffer": 0, "byteOffset": o_i, "byteLength": 2 * len(idx), "target": 34963},
    ],
    "accessors": [
        {"bufferView": 0, "componentType": 5126, "count": len(pos), "type": "VEC3", "min": mn, "max": mx},
        {"bufferView": 1, "componentType": 5126, "count": len(pos), "type": "VEC3"},
        {"bufferView": 2, "componentType": 5126, "count": len(uv), "type": "VEC2"},
        {"bufferView": 3, "componentType": 5123, "count": len(idx), "type": "SCALAR"},
    ],
}
js = json.dumps(doc, separators=(",", ":")).encode()
while len(js) % 4:
    js += b" "
open(os.path.join(out_dir, "ground_corner.glb"), "wb").write(
    struct.pack("<III", 0x46546C67, 2, 28 + len(js) + len(bin_)) + struct.pack("<II", len(js), 0x4E4F534A) + js
    + struct.pack("<II", len(bin_), 0x004E4942) + bin_)
print(f"ground_corner.glb: cells {cells}, {len(pos)} vertices, {len(idx) // 3} triangles, area {area:.3f} m2 "
      f"(expected {expect:.3f}), line x + y = {LINE:.4f}, origin ({OX:g}, {OY:g})")
