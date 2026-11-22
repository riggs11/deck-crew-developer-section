"""Writes lobby_deck.glb: the lobby catwalk deck for riggs.dev-section (3D Modeler, 2026-11-15; SPEC.md here).

The rectangle x -21.919 .. 0, y -17.933 .. 0 (m from the platform centre, +y = arrival facing) as 11 x 9 tiles of
t = 1.9926 m: 83 tile quads (47 deck, 32 edge, 4 corner) + 4 pad quads of 2t x 2t, each with its own UV 0..1 (no
texture wrap). One node "body" (LOD 0), one primitive per material, 7 materials named as SPEC.md. No physics.
Origin = the rectangle centre (-10.9595, -8.9665), top face at local z 0.

UV turns (seen from above, never mirrored): each quad has an image "top" direction in game xy.
    pads, deck: top = -y (pad labels upright for a viewer on the +y side looking toward -y)
    edge:       top = the rectangle's outer side (the hazard band runs along the image top)
    corner:     top and left = the two outer sides (bands along the image top and left edges)
With top T, the image right is R = (T.y, -T.x); u = 0.5 + p.R / size, v = 0.5 - p.T / size (glTF v runs down).

Axes as model/make_floor_section.py: HellForge maps glTF (x, y, z) to game (x, -z, y), so game (x, y, z) is
written as glTF (x, z, -y).
Run: python -I make_lobby_deck.py   (writes next to this script)
"""
import json
import os
import struct

T = 1.9926                      # tile (m)
NX, NY = 11, 9                  # tiles along x (ix 0..10), along y (iy 0..8)
OX, OY = -10.9595, -8.9665     # rectangle centre as SPEC.md gives it (the grid's own centre is 0.2 mm off)

PADS = [  # material, ix of its first tile, iy of its first tile (2 x 2 tiles each)
    ("lobby_pad_armory", 1, 3),
    ("lobby_pad_stratagems", 4, 3),
    ("lobby_pad_wartable", 7, 3),
    ("lobby_pad_hellpod", 7, 6),
]
MATERIALS = ["lobby_deck", "lobby_edge", "lobby_corner"] + [p[0] for p in PADS]
PLACEHOLDER = {  # base colours only so the kinds tell apart in a viewer; the game uses its own material copies
    "lobby_deck": (0.23, 0.24, 0.25), "lobby_edge": (0.91, 0.73, 0.14), "lobby_corner": (0.12, 0.11, 0.10),
    "lobby_pad_armory": (0.78, 0.31, 0.16), "lobby_pad_stratagems": (0.18, 0.50, 0.82),
    "lobby_pad_wartable": (0.24, 0.61, 0.35), "lobby_pad_hellpod": (0.54, 0.33, 0.79),
}

# Outward directions of the rectangle's sides. ix 0 touches x = 0 (+x side), ix 10 the -x side; iy 0 touches y = 0
# (+y side), iy 8 the -y side.
PX, MX, PY, MY = (1, 0), (-1, 0), (0, 1), (0, -1)


def tile_box(ix, iy, n=1):
    """Platform-space x0, x1, y0, y1 of n x n tiles starting at (ix, iy)."""
    return -(ix + n) * T, -ix * T, -(iy + n) * T, -iy * T


def right_of(top):
    return (top[1], -top[0])


def corner_top(sides):
    """The top of a corner tile: the outer side whose left (-right) is the other outer side."""
    a, b = sides
    left_a = tuple(-c for c in right_of(a))
    return a if left_a == b else b


def tile_kind(ix, iy):
    """(material, image top) of the 1 x 1 tile at (ix, iy), or None when a pad covers it."""
    for _, px, py in PADS:
        if px <= ix <= px + 1 and py <= iy <= py + 1:
            return None
    sides = [s for s, on in ((PX, ix == 0), (MX, ix == NX - 1), (PY, iy == 0), (MY, iy == NY - 1)) if on]
    if len(sides) == 2:
        return "lobby_corner", corner_top(sides)
    if len(sides) == 1:
        return "lobby_edge", sides[0]
    return "lobby_deck", MY


quads = {m: [] for m in MATERIALS}  # material -> [(x0, x1, y0, y1, top)]
for iy in range(NY):
    for ix in range(NX):
        k = tile_kind(ix, iy)
        if k:
            quads[k[0]].append(tile_box(ix, iy) + (k[1],))
for name, px, py in PADS:
    quads[name].append(tile_box(px, py, 2) + (MY,))

counts = {m: len(q) for m, q in quads.items()}
assert counts["lobby_deck"] == 47 and counts["lobby_edge"] == 32 and counts["lobby_corner"] == 4, counts
assert all(counts[p[0]] == 1 for p in PADS), counts


def to_gltf(x, y, z):
    return (x, z, -y)


blob = bytearray()
views, accessors, primitives = [], [], []


def add_view(data, target):
    while len(blob) % 4:
        blob.append(0)
    views.append({"buffer": 0, "byteOffset": len(blob), "byteLength": len(data), "target": target})
    blob.extend(data)
    return len(views) - 1


for mi, name in enumerate(MATERIALS):
    pos, nrm, uv, idx = [], [], [], []
    for x0, x1, y0, y1, top in quads[name]:
        cx, cy, size = (x0 + x1) / 2, (y0 + y1) / 2, x1 - x0
        right = right_of(top)
        base = len(pos)
        # counter-clockwise seen from above (game +z); the axis swap is a rotation, so the order holds in glTF
        for x, y in ((x0, y0), (x1, y0), (x1, y1), (x0, y1)):
            px, py = x - cx, y - cy
            pos.append(to_gltf(x - OX, y - OY, 0.0))
            nrm.append(to_gltf(0.0, 0.0, 1.0))
            uv.append((0.5 + (px * right[0] + py * right[1]) / size, 0.5 - (px * top[0] + py * top[1]) / size))
        idx += [base, base + 1, base + 2, base, base + 2, base + 3]
    a = len(accessors)
    xs, ys, zs = zip(*pos)
    accessors += [
        {"bufferView": add_view(b"".join(struct.pack("<3f", *p) for p in pos), 34962), "componentType": 5126,
         "count": len(pos), "type": "VEC3", "min": [min(xs), min(ys), min(zs)], "max": [max(xs), max(ys), max(zs)]},
        {"bufferView": add_view(b"".join(struct.pack("<3f", *n) for n in nrm), 34962), "componentType": 5126,
         "count": len(nrm), "type": "VEC3"},
        {"bufferView": add_view(b"".join(struct.pack("<2f", *t) for t in uv), 34962), "componentType": 5126,
         "count": len(uv), "type": "VEC2"},
        {"bufferView": add_view(b"".join(struct.pack("<H", i) for i in idx), 34963), "componentType": 5123,
         "count": len(idx), "type": "SCALAR"},
    ]
    primitives.append({"attributes": {"POSITION": a, "NORMAL": a + 1, "TEXCOORD_0": a + 2},
                       "indices": a + 3, "material": mi, "mode": 4})
while len(blob) % 4:
    blob.append(0)

gltf = {
    "asset": {"version": "2.0", "generator": "riggs.dev-section make_lobby_deck.py"},
    "scene": 0,
    "scenes": [{"nodes": [0]}],
    "nodes": [{"name": "body", "mesh": 0}],
    "meshes": [{"name": "lobby_deck", "primitives": primitives}],
    "materials": [{"name": m, "pbrMetallicRoughness": {"baseColorFactor": list(PLACEHOLDER[m]) + [1.0],
                                                        "metallicFactor": 0.0, "roughnessFactor": 0.8}}
                  for m in MATERIALS],
    "buffers": [{"byteLength": len(blob)}],
    "bufferViews": views,
    "accessors": accessors,
}

js = json.dumps(gltf, separators=(",", ":")).encode()
js += b" " * (-len(js) % 4)
glb = struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(js) + 8 + len(blob))
glb += struct.pack("<II", len(js), 0x4E4F534A) + js
glb += struct.pack("<II", len(blob), 0x004E4942) + bytes(blob)

out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "lobby_deck.glb")
with open(out, "wb") as f:
    f.write(glb)
print(out, len(glb), "bytes;", ", ".join(f"{m} {counts[m]}" for m in MATERIALS))
