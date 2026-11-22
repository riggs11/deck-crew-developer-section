"""Writes the two floor2k models (R&D Compiler, 2026-11-16), as Backend's floor2k README asks:

models/floor_collider.glb, for riggs/dev_section/floor/collider (the unit takes il_ruin_floor's physics 0xBA3B19B108D09758):
  node `body` = one 1 cm triangle at local (0, 0, -0.9), facing DOWN (-z): it sits 1.9 m under the walk surface, inside
  the collision box, and is back-face culled from above. Nodes `collision` and `navigation` at the origin, as in
  models/floor_section.glb. Material `Hidden`.
models/ground_250.glb, for riggs/dev_section/floor/ground_250 (no physics):
  node `body` = one quad 250 x 250 m, origin at its centre, top face at local z 0, normal +z. Material `Ground`.
  UVs follow floor_section.glb's own convention (read from it: u runs along +y, v along +x, (0,0) at (-x, -y)), so
  the 1024 x 1280 checker keeps the sections' orientation: v 0..12 along x (a tile every 20.833 m), u 0..16 along y
  (every 15.625 m). Whole numbers only (HellForge writes half-float UVs; integers to 2048 are exact).
  For the final art, rerun with --uv 25 25: a square repeat every 10 m.
  --cells N (Main's rule for the final ground, 2026-11-16): N x N cells, each with its OWN 4 vertices and UVs 0..(uv/N)
  (5 cells of 50 m at --uv 25 25: UV 0..5 per cell, 100 vertices, 50 triangles). Every UV is a whole number.

glTF is Y-up; HellForge turns it into the game's Z-up, (x, y, z) -> (x, -z, y), so game (X, Y, Z) is written (X, Z, -Y).
Usage: python -I make_floor2k_units.py <out models dir> [--uv <v along x> <u along y>] [--cells N]
"""
import json
import os
import struct
import sys

out_dir = sys.argv[1]
UV_X, UV_Y = (int(sys.argv[sys.argv.index("--uv") + 1]), int(sys.argv[sys.argv.index("--uv") + 2])) \
    if "--uv" in sys.argv else (12, 16)
HALF = 125.0
CELLS = int(sys.argv[sys.argv.index("--cells") + 1]) if "--cells" in sys.argv else 1
if UV_X % CELLS or UV_Y % CELLS:
    sys.exit("--uv must divide by --cells, so every UV stays a whole number")


def g(x, y, z):  # game -> glTF
    return (x, z, -y)


def glb(nodes, material, pos, nrm, uv, idx, path):
    bin_ = b"".join(struct.pack("<3f", *p) for p in pos)
    o_n = len(bin_)
    bin_ += b"".join(struct.pack("<3f", *n) for n in nrm)
    o_u = len(bin_)
    bin_ += b"".join(struct.pack("<2f", *u) for u in uv)
    o_i = len(bin_)
    bin_ += b"".join(struct.pack("<H", i) for i in idx)
    while len(bin_) % 4:
        bin_ += b"\0"
    mn = [min(p[k] for p in pos) for k in range(3)]
    mx = [max(p[k] for p in pos) for k in range(3)]
    doc = {
        "asset": {"version": "2.0", "generator": "devsec make_floor2k_units.py"},
        "scene": 0, "scenes": [{"nodes": list(range(len(nodes)))}],
        "nodes": nodes,
        "materials": [{"name": material}],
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
            {"bufferView": 1, "componentType": 5126, "count": len(nrm), "type": "VEC3"},
            {"bufferView": 2, "componentType": 5126, "count": len(uv), "type": "VEC2"},
            {"bufferView": 3, "componentType": 5123, "count": len(idx), "type": "SCALAR"},
        ],
    }
    js = json.dumps(doc, separators=(",", ":")).encode()
    while len(js) % 4:
        js += b" "
    data = struct.pack("<III", 0x46546C67, 2, 28 + len(js) + len(bin_)) + struct.pack("<II", len(js), 0x4E4F534A) \
        + js + struct.pack("<II", len(bin_), 0x004E4942) + bin_
    open(path, "wb").write(data)


def check_facing(pos, idx, want_y):
    """Each triangle's glTF front (counter-clockwise) normal must point along want_y (+1 up, -1 down in glTF Y)."""
    for t in range(0, len(idx), 3):
        a, b, c = (pos[i] for i in idx[t:t + 3])
        ny = (b[2] - a[2]) * (c[0] - a[0]) - (b[0] - a[0]) * (c[2] - a[2])
        if ny * want_y <= 0:
            sys.exit(f"{t // 3}: triangle faces the wrong way")


os.makedirs(out_dir, exist_ok=True)

# collider: a 1 cm triangle at game (0, 0, -0.9), facing down
s = 0.01
tri = [g(0, 0, -0.9), g(0, s, -0.9), g(s, 0, -0.9)]
check_facing(tri, [0, 1, 2], -1)
glb([{"name": "body", "mesh": 0}, {"name": "collision"}, {"name": "navigation"}], "Hidden",
    tri, [g(0, 0, -1)] * 3, [(0, 0), (0, 1), (1, 0)], [0, 1, 2], os.path.join(out_dir, "floor_collider.glb"))

# ground: 250 m in CELLS x CELLS cells, each with its own corners (-x,-y) (+x,-y) (+x,+y) (-x,+y);
# u along +y, v along +x (floor_section.glb's convention), whole numbers 0..UV/CELLS per cell
pos, uv, idx = [], [], []
step = 2 * HALF / CELLS
for i in range(CELLS):
    for j in range(CELLS):
        x0, y0 = -HALF + i * step, -HALF + j * step
        b = len(pos)
        for x, y in ((x0, y0), (x0 + step, y0), (x0 + step, y0 + step), (x0, y0 + step)):
            pos.append(g(x, y, 0.0))
            uv.append((round((y - y0) / step * UV_Y / CELLS), round((x - x0) / step * UV_X / CELLS)))
        idx += [b, b + 1, b + 2, b, b + 2, b + 3]
check_facing(pos, idx, +1)
glb([{"name": "body", "mesh": 0}], "Ground", pos, [g(0, 0, 1)] * len(pos), uv, idx, os.path.join(out_dir, "ground_250.glb"))
print(f"floor_collider.glb: 1 triangle (1 cm) at z -0.9 facing down + collision / navigation nodes; "
      f"ground_250.glb: 250 m in {CELLS} x {CELLS} cells, {len(pos)} vertices, {len(idx) // 3} triangles, "
      f"uv per cell 0..{UV_Y // CELLS} x 0..{UV_X // CELLS}")
