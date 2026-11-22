"""Writes road_junction_hub.glb and road_junction_outer.glb (3D Modeler, 2026-11-17) and road_junction.json.

At every octagon corner the 24 m ring road bends 135 deg and a 24 m radial road joins along the corner bisector
(designer/octagon/layout.json "roads"). The junction piece is the flat pad where the three roads meet; the straight
tiles of each road stop at the pad's cut line, `d` metres from the corner point.
Two shapes, not one: at a HUB-ring corner the radial leaves on the outside of the bend (ring arms at +-112.5 deg from
the radial), at an OUTER-ring corner it comes in on the inside (ring arms at +-67.5 deg).

Local frame: origin = the corner point on the road centre lines, +x = along the radial road away from the corner,
+y = 90 deg counter-clockwise from +x, z up; pad top at z 0. Written to glTF as (x, z, -y) (HellForge's axis rule,
as model/floor_section.glb). One node "body", no physics. Materials (glTF names):
    road_plain        the pad: plain asphalt, cut into 24 x 24 m cells on the local grid, UV 0..1 per cell
    road_edge_strip   1.5 m strips inside every pad edge that is not a cut line (the image's TOP row on the outer
                      edge), mitred at corners, u along (0..len/24, never past 1), v across
    road_stopband     0.6 m white band across the radial road just inside its cut (roads.md: "0.6 m solid across
                      the radial"); u along the band (24 m = 0..1), v across
Strips and band are overlays 1 cm above the pad (no cut-out); every UV stays in 0..1 (no texture wrap).
Pad geometry: each arm is the strip |y'| <= 12 m along its direction; between two neighbouring arms the boundary
corner is the crossing of their facing edge lines; each arm is cut at d = the largest distance (along that arm) of
its two corner crossings in front of the corner point.
Run: python -I make_road_junction.py   (writes next to this script)
"""
import json
import math
import os
import struct

HERE = os.path.dirname(os.path.abspath(__file__))
LAYOUT = os.path.join(os.path.dirname(HERE), "octagon", "layout.json")
W = 12.0            # half road width
CELL = 24.0         # plain asphalt tile
EDGE_W = 1.5        # edge strip across
STOP_D = 0.6        # stop band across
LIFT = 0.01         # overlays above the pad
SHAPES = {"hub": 112.5, "outer": 67.5}  # ring arms at +-this angle from the radial


def v(a):
    return (math.cos(math.radians(a)), math.sin(math.radians(a)))


def add(p, q, s=1.0):
    return (p[0] + q[0] * s, p[1] + q[1] * s)


def dot(p, q):
    return p[0] * q[0] + p[1] * q[1]


def cross(p, q):
    return p[0] * q[1] - p[1] * q[0]


def line_cross(p, d, q, e):
    """Crossing of the lines p + t d and q + s e."""
    t = cross((q[0] - p[0], q[1] - p[1]), e) / cross(d, e)
    return add(p, d, t)


def pad_outline(ring_angle):
    """Arms (angle, d, cut ends) and the pad polygon counter-clockwise, as [(point, kind of the edge that LEAVES it)]:
    kind 'cut' (along a cut line) or 'edge' (a road edge: gets an edge strip)."""
    angles = sorted([0.0, ring_angle, -ring_angle])
    n = len(angles)
    crossings = []  # between arm i and arm i+1: arm i's left edge line x arm i+1's right edge line
    for i in range(n):
        a, b = angles[i], angles[(i + 1) % n]
        ua, ub = v(a), v(b)
        la = add((0, 0), (-ua[1], ua[0]), W)   # a point on arm a's left edge
        rb = add((0, 0), (ub[1], -ub[0]), W)   # a point on arm b's right edge
        crossings.append(line_cross(la, ua, rb, ub))
    arms = []
    for i, a in enumerate(angles):
        u = v(a)
        front = [dot(c, u) for c in (crossings[i - 1], crossings[i]) if dot(c, u) > 0]
        d = max(front + [0.0])
        right = add(add((0, 0), u, d), (u[1], -u[0]), W)
        left = add(add((0, 0), u, d), (-u[1], u[0]), W)
        arms.append({"angle": a, "d": d, "right": right, "left": left, "u": u})
    poly = []
    for i, arm in enumerate(arms):
        poly.append((crossings[i - 1], "edge"))   # arm's right edge from the previous crossing out to its cut
        poly.append((arm["right"], "cut"))
        poly.append((arm["left"], "edge"))        # arm's left edge back in to the next crossing
    # drop zero-length edges (when d equals a crossing's distance the edge has no length)
    clean = []
    for k, (p, kind) in enumerate(poly):
        q = poly[(k + 1) % len(poly)][0]
        if math.dist(p, q) < 1e-6:
            continue
        clean.append((p, kind))
    return arms, clean


def clip(poly, x0, y0, x1, y1):
    """Sutherland-Hodgman: polygon (list of points) clipped to the box."""
    def edge(pts, inside, inter):
        out = []
        for k in range(len(pts)):
            p, q = pts[k - 1], pts[k]
            if inside(q):
                if not inside(p):
                    out.append(inter(p, q))
                out.append(q)
            elif inside(p):
                out.append(inter(p, q))
        return out

    def lerp_x(x):
        return lambda p, q: (x, p[1] + (q[1] - p[1]) * (x - p[0]) / (q[0] - p[0]))

    def lerp_y(y):
        return lambda p, q: (p[0] + (q[0] - p[0]) * (y - p[1]) / (q[1] - p[1]), y)

    pts = poly
    for inside, inter in ((lambda p: p[0] >= x0, lerp_x(x0)), (lambda p: p[0] <= x1, lerp_x(x1)),
                          (lambda p: p[1] >= y0, lerp_y(y0)), (lambda p: p[1] <= y1, lerp_y(y1))):
        if not pts:
            break
        pts = edge(pts, inside, inter)
    return pts


def triangulate(pts):
    """Ear clipping of a simple counter-clockwise polygon; returns index triples."""
    idx = list(range(len(pts)))
    tris = []
    guard = 0
    while len(idx) > 3 and guard < 10000:
        guard += 1
        for k in range(len(idx)):
            i0, i1, i2 = idx[k - 1], idx[k], idx[(k + 1) % len(idx)]
            a, b, c = pts[i0], pts[i1], pts[i2]
            if cross((b[0] - a[0], b[1] - a[1]), (c[0] - a[0], c[1] - a[1])) <= 1e-12:
                continue  # reflex or flat
            if any(_inside(pts[j], a, b, c) for j in idx if j not in (i0, i1, i2)):
                continue
            tris.append((i0, i1, i2))
            idx.pop(k)
            break
        else:
            break
    if len(idx) == 3:
        tris.append(tuple(idx))
    return tris


def _inside(p, a, b, c):
    s = [cross((q[0] - o[0], q[1] - o[1]), (p[0] - o[0], p[1] - o[1])) for o, q in ((a, b), (b, c), (c, a))]
    return all(x > 1e-9 for x in s)


def area(pts):
    return 0.5 * sum(cross(pts[k - 1], pts[k]) for k in range(len(pts)))


def build(shape):
    arms, poly = pad_outline(SHAPES[shape])
    pts = [p for p, _ in poly]
    assert area(pts) > 0
    prims = {"road_plain": [], "road_edge_strip": [], "road_stopband": []}  # lists of (positions, uvs, triangles)

    # pad: 24 m cells on the local grid
    xs, ys = [p[0] for p in pts], [p[1] for p in pts]
    for cx in range(math.floor(min(xs) / CELL), math.ceil(max(xs) / CELL)):
        for cy in range(math.floor(min(ys) / CELL), math.ceil(max(ys) / CELL)):
            x0, y0 = cx * CELL, cy * CELL
            piece = clip(pts, x0, y0, x0 + CELL, y0 + CELL)
            if len(piece) < 3 or area(piece) < 1e-6:
                continue
            uvs = [((p[0] - x0) / CELL, 1.0 - (p[1] - y0) / CELL) for p in piece]
            prims["road_plain"].append(([(p[0], p[1], 0.0) for p in piece], uvs, triangulate(piece)))

    # edge strips: inside every 'edge' edge, mitred against the neighbouring edges' inner offset lines
    m = len(poly)
    for k, (p, kind) in enumerate(poly):
        if kind != "edge":
            continue
        q = poly[(k + 1) % m][0]
        d = ((q[0] - p[0]) / math.dist(p, q), (q[1] - p[1]) / math.dist(p, q))
        n_in = (-d[1], d[0])                      # interior is to the left (counter-clockwise polygon)
        prev_p, prev_kind = poly[k - 1]
        next_q, _ = poly[(k + 2) % m]

        def inner_end(at, other_from, other_to, other_kind):
            od = (other_to[0] - other_from[0], other_to[1] - other_from[1])
            if other_kind == "cut":           # square end along the cut line
                return line_cross(add(p, n_in, EDGE_W), d, at, od)
            on = (-od[1] / math.hypot(*od), od[0] / math.hypot(*od))
            return line_cross(add(p, n_in, EDGE_W), d, add(other_from, on, EDGE_W), od)

        p_in = inner_end(p, prev_p, p, prev_kind)
        q_in = inner_end(q, q, next_q, poly[(k + 1) % m][1])
        quad = [p, q, q_in, p_in]
        s = [dot((c[0] - p[0], c[1] - p[1]), d) for c in quad]
        s0 = min(s)
        assert max(s) - s0 <= CELL + 1e-6, "edge longer than one strip image; split it"
        uvs = [((si - s0) / CELL, 0.0 if c in (p, q) else 1.0) for si, c in zip(s, quad)]  # image top = outer edge
        prims["road_edge_strip"].append(([(c[0], c[1], LIFT) for c in quad], uvs, [(0, 1, 2), (0, 2, 3)]))

    # stop band across the radial (arm at angle 0), just inside its cut line
    radial = next(a for a in arms if a["angle"] == 0.0)
    dd = radial["d"]
    quad = [(dd - STOP_D, -W), (dd, -W), (dd, W), (dd - STOP_D, W)]
    uvs = [(0.0, 1.0), (0.0, 0.0), (1.0, 0.0), (1.0, 1.0)]  # u along the band (24 m), v across
    prims["road_stopband"].append(([(x, y, LIFT) for x, y in quad], uvs, [(0, 1, 2), (0, 2, 3)]))
    return arms, poly, prims


def to_gltf(x, y, z):
    return (x, z, -y)


def write_glb(path, prims):
    blob = bytearray()
    views, accessors, primitives, materials = [], [], [], []

    def add_view(data, target):
        while len(blob) % 4:
            blob.append(0)
        views.append({"buffer": 0, "byteOffset": len(blob), "byteLength": len(data), "target": target})
        blob.extend(data)
        return len(views) - 1

    for name, pieces in prims.items():
        pos, uv, idx = [], [], []
        for p3, uvs, tris in pieces:
            base = len(pos)
            pos += [to_gltf(*p) for p in p3]
            uv += uvs
            for t in tris:  # counter-clockwise from above stays counter-clockwise (the axis swap is a rotation)
                idx += [base + t[0], base + t[1], base + t[2]]
        if not idx:
            continue
        nrm = [to_gltf(0, 0, 1)] * len(pos)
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
                           "indices": a + 3, "material": len(materials), "mode": 4})
        materials.append({"name": name, "pbrMetallicRoughness": {"baseColorFactor": [0.25, 0.25, 0.26, 1.0],
                                                                   "metallicFactor": 0.0, "roughnessFactor": 0.85}})
    while len(blob) % 4:
        blob.append(0)
    gltf = {"asset": {"version": "2.0", "generator": "riggs.dev-section make_road_junction.py"},
            "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"name": "body", "mesh": 0}],
            "meshes": [{"name": os.path.splitext(os.path.basename(path))[0], "primitives": primitives}],
            "materials": materials, "buffers": [{"byteLength": len(blob)}], "bufferViews": views, "accessors": accessors}
    js = json.dumps(gltf, separators=(",", ":")).encode()
    js += b" " * (-len(js) % 4)
    glb = struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(js) + 8 + len(blob))
    glb += struct.pack("<II", len(js), 0x4E4F534A) + js + struct.pack("<II", len(blob), 0x004E4942) + bytes(blob)
    with open(path, "wb") as f:
        f.write(glb)
    return len(glb)


def placements():
    """The 16 poses from layout.json: position = the corner point, yaw = the radial's direction away from it."""
    roads = json.load(open(LAYOUT, encoding="utf-8"))["roads"]
    out = []
    for shape, key, sign in (("hub", "hub_ring_centreline", 1.0), ("outer", "outer_ring_centreline", -1.0)):
        for k, (x, y) in enumerate(roads[key]):
            yaw = math.degrees(math.atan2(sign * y, sign * x))  # hub: outward; outer: inward, toward the hub
            out.append({"piece": f"road_junction_{shape}", "corner": k, "x": x, "y": y, "yaw_deg": round(yaw, 4)})
    return out


if __name__ == "__main__":
    report = {"frame": "origin = corner point on the road centre lines; +x along the radial away from the corner; "
                       "+y 90 deg counter-clockwise; z up, pad top z 0; overlays z +0.01",
              "shapes": {}, "placements": placements()}
    for shape in SHAPES:
        arms, poly, prims = build(shape)
        size = write_glb(os.path.join(HERE, f"road_junction_{shape}.glb"), prims)
        report["shapes"][shape] = {
            "glb": f"road_junction_{shape}.glb", "bytes": size,
            "arms": [{"angle_deg": a["angle"], "cut_d_m": round(a["d"], 4),
                      "cut_right": [round(c, 4) for c in a["right"]], "cut_left": [round(c, 4) for c in a["left"]]}
                     for a in arms],
            "pad_outline": [[round(p[0], 4), round(p[1], 4), kind] for p, kind in poly],
            "triangles": {k: sum(len(t) for _, _, t in v_) for k, v_ in prims.items()}}
        print(shape, size, "bytes;", report["shapes"][shape]["triangles"],
              "cuts", [round(a["d"], 3) for a in arms])
    with open(os.path.join(HERE, "road_junction.json"), "w", encoding="utf-8") as f:
        json.dump(report, f, indent=1)
