"""Writes wall_panel.glb: one visible piece of the octagon perimeter wall (3D Modeler, 2026-11-16; SPEC.md here).

Local axes: x along the wall, y across (+y = INWARD, toward the octagon centre), z up. Origin = the centre of the
footprint at floor level. Footprint x -138.071 .. +138.071 (276.142 m, no end overlap), y -1 .. +1 (2 m), z 0 .. 30.
Faces: inner (y +1), outer (y -1), top (z 30), two end caps (x +-138.071); no bottom; normals outward. No physics.
One node "body" (LOD 0), one material "wall_panel".

UVs: the wall is 9 texture cells of 30.682 m along its length. Each cell is its OWN quad with u 0..1, so nothing
relies on texture wrap (unverified on this material); with wrap it looks the same as u 0..9 on one quad.
    inner / outer face: u 0..1 per cell, increasing to the right as seen from in front of that face (never
        mirrored), v 0 at z 0 .. v 1 at z 30 (glTF v runs down the image, so the image TOP is z 30).
    top cap: the same 9 cells along x, v 0.4667 .. 0.5333 (2 m of the 30 m image, in the plain-panel band, between
        the z 10 and z 20 seams), so the top reads at the faces' scale.
    end caps: 2 m across = u 0.4675 .. 0.5325 (the faces' metres per u), v 0.4 .. 0.6 (SPEC: plain-panel area).
Axes as model/make_floor_section.py: game (x, y, z) is written as glTF (x, z, -y).
Run: python -I make_wall_panel.py   (writes next to this script)
Length variants (2026-11-22, the game ignores the panels' x scale; Modeler): everything the same except the length
and the cell count, spawned at scale 1:
    python -I make_wall_panel.py --length 96.578 --cells 3 --name wall_panel_r097
    python -I make_wall_panel.py --length 239.515 --cells 8 --name wall_panel_r240
    python -I make_wall_panel.py --length 260.525 --cells 9 --name wall_panel_r261
"""
import json
import os
import struct
import sys

ARGS = sys.argv[1:]


def _opt(k, d):
    return type(d)(ARGS[ARGS.index(k) + 1]) if k in ARGS else d


NAME = _opt("--name", "wall_panel")                     # the glb file name; the mesh / material names stay
HALF_L, HALF_T, H = _opt("--length", 276.142) / 2, 1.0, 30.0
CELLS = _opt("--cells", 9)
CELL = 2 * HALF_L / CELLS          # 30.682 m of wall per texture cell
CAP_V = (0.5 - HALF_T / H, 0.5 + HALF_T / H)            # 2 m of the image's height around its middle
CAP_U = (0.5 - HALF_T / CELL, 0.5 + HALF_T / CELL)      # 2 m of a cell's width around its middle
END_V = (0.4, 0.6)


def img_v(z):
    """Image v (glTF: 0 = top) for height z: the image's top is the wall's top."""
    return 1.0 - z / H


quads = []  # (corners [4 x (x, y, z)] counter-clockwise seen from outside, uvs [4 x (u, v)], normal)
for k in range(CELLS):
    x0, x1 = -HALF_L + k * CELL, -HALF_L + (k + 1) * CELL
    # outer face (y -1), seen from -y: right is +x
    quads.append(([(x0, -HALF_T, 0), (x1, -HALF_T, 0), (x1, -HALF_T, H), (x0, -HALF_T, H)],
                  [(0, img_v(0)), (1, img_v(0)), (1, img_v(H)), (0, img_v(H))], (0, -1, 0)))
    # inner face (y +1), seen from +y: right is -x
    quads.append(([(x1, HALF_T, 0), (x0, HALF_T, 0), (x0, HALF_T, H), (x1, HALF_T, H)],
                  [(0, img_v(0)), (1, img_v(0)), (1, img_v(H)), (0, img_v(H))], (0, 1, 0)))
    # top cap: u along +x per cell, v across (outer edge = lower v of the strip = image further down)
    quads.append(([(x0, -HALF_T, H), (x1, -HALF_T, H), (x1, HALF_T, H), (x0, HALF_T, H)],
                  [(0, CAP_V[1]), (1, CAP_V[1]), (1, CAP_V[0]), (0, CAP_V[0])], (0, 0, 1)))
# end caps: +x end seen from +x (right is +y), -x end seen from -x (right is -y)
quads.append(([(HALF_L, -HALF_T, 0), (HALF_L, HALF_T, 0), (HALF_L, HALF_T, H), (HALF_L, -HALF_T, H)],
              [(CAP_U[0], END_V[1]), (CAP_U[1], END_V[1]), (CAP_U[1], END_V[0]), (CAP_U[0], END_V[0])], (1, 0, 0)))
quads.append(([(-HALF_L, HALF_T, 0), (-HALF_L, -HALF_T, 0), (-HALF_L, -HALF_T, H), (-HALF_L, HALF_T, H)],
              [(CAP_U[0], END_V[1]), (CAP_U[1], END_V[1]), (CAP_U[1], END_V[0]), (CAP_U[0], END_V[0])], (-1, 0, 0)))


def to_gltf(x, y, z):
    return (x, z, -y)


pos, nrm, uv, idx = [], [], [], []
for corners, uvs, normal in quads:
    a, b, c = corners[0], corners[1], corners[2]
    e1 = [b[i] - a[i] for i in range(3)]
    e2 = [c[i] - a[i] for i in range(3)]
    cross = (e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0])
    assert sum(cross[i] * normal[i] for i in range(3)) > 0, (corners, normal)  # counter-clockwise from outside
    base = len(pos)
    for p, t in zip(corners, uvs):
        pos.append(to_gltf(*p))
        nrm.append(to_gltf(*normal))
        uv.append(t)
    idx += [base, base + 1, base + 2, base, base + 2, base + 3]

blob = bytearray()
views = []


def add_view(data, target):
    while len(blob) % 4:
        blob.append(0)
    views.append({"buffer": 0, "byteOffset": len(blob), "byteLength": len(data), "target": target})
    blob.extend(data)
    return len(views) - 1


xs, ys, zs = zip(*pos)
accessors = [
    {"bufferView": add_view(b"".join(struct.pack("<3f", *p) for p in pos), 34962), "componentType": 5126,
     "count": len(pos), "type": "VEC3", "min": [min(xs), min(ys), min(zs)], "max": [max(xs), max(ys), max(zs)]},
    {"bufferView": add_view(b"".join(struct.pack("<3f", *n) for n in nrm), 34962), "componentType": 5126,
     "count": len(nrm), "type": "VEC3"},
    {"bufferView": add_view(b"".join(struct.pack("<2f", *t) for t in uv), 34962), "componentType": 5126,
     "count": len(uv), "type": "VEC2"},
    {"bufferView": add_view(b"".join(struct.pack("<H", i) for i in idx), 34963), "componentType": 5123,
     "count": len(idx), "type": "SCALAR"},
]
while len(blob) % 4:
    blob.append(0)

gltf = {
    "asset": {"version": "2.0", "generator": "riggs.dev-section make_wall_panel.py"},
    "scene": 0,
    "scenes": [{"nodes": [0]}],
    "nodes": [{"name": "body", "mesh": 0}],
    "meshes": [{"name": "wall_panel", "primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1, "TEXCOORD_0": 2},
                                                     "indices": 3, "material": 0, "mode": 4}]}],
    # placeholder colour only; HellForge maps the material NAME to the spec's material copy
    "materials": [{"name": "wall_panel", "pbrMetallicRoughness": {"baseColorFactor": [0.45, 0.45, 0.43, 1.0],
                                                                    "metallicFactor": 0.1, "roughnessFactor": 0.8}}],
    "buffers": [{"byteLength": len(blob)}],
    "bufferViews": views,
    "accessors": accessors,
}

js = json.dumps(gltf, separators=(",", ":")).encode()
js += b" " * (-len(js) % 4)
glb = struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(js) + 8 + len(blob))
glb += struct.pack("<II", len(js), 0x4E4F534A) + js
glb += struct.pack("<II", len(blob), 0x004E4942) + bytes(blob)

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), NAME + ".glb")
with open(out, "wb") as f:
    f.write(glb)
print(out, len(glb), "bytes;", len(quads), "quads,", len(idx) // 3, "triangles,", len(pos), "vertices")
