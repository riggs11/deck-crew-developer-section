"""Writes the hub walls looks (3D Modeler, 2026-11-21; 0.2.151, ../../lead/hub-walls/PLAN.md). Every number comes
from ../octagon/layout.json "hub_walls" (made by ../octagon/make_hub_walls.py); nothing is typed in here except look
details (rail bars, frame members, light-band height) that have no collision.

  hub_walls_<area>.glb     one per walled area: every segment as a 0.4 m box, faces in 3 m cells (hub_wall /
                           hub_wall_backstop; the rooms: hub_wall5 outside, hub_wall_interior inside with its baked
                           4.2 m light band), steel caps and gate jambs, the area-name stencil panel beside the main gate
  hub_roof_<area>.glb      particle / audio room roof: skylight slats (table ranges) 0.3 m from z 5, 5 x 5 m cells,
                           a hub_light paint strip under each slat (no emissive slot, Compiler 2026-11-21); the
                           room's walls glb also carries the hub_floor_interior floor (+1 cm)
  hub_community_wall.glb   3 walls: plaque community_1/2/3 over the whole front (UV 0..1), hub_steel frame behind,
                           0.25 m hazard base (height from the table: a taller panel is a regenerate)
  hub_tower.glb            the lookout tower: core frame, deck with railing, 5 flights with curbs and rails, landings,
                           bridge, LOOKOUT sign. (Not hub_lookout_tower.glb: that name is the area's floor marking unit.)
  hub_test_flights.glb     the 3 slope test flights with top landings and floor slope labels
  hub_walls_units.json     per glb: origin, materials, triangles, bounds (platform frame) for Backend's table check

Frame and writer: make_hub_shell.py's (platform x east, y north, z up; glTF (x, z, -y); one node "body", one
primitive per material, no physics). Origins: walls / roofs = the area rect centre, community wall = its return pad,
tower = the tower centre, test flights = the middle flight's foot; all at z 0 (walls stand on the ground).
UVs: every face is cut into cells (3 m by default) with UV 0..1 per full cell; a part cell uses part of the image.
Run: python -I make_hub_walls_glb.py
"""
import json
import math
import os
import sys

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # python -I leaves the script's folder off the path
from make_hub_shell import CELLS, HERE, LAYOUT, MISSING_LABELS, PLACEHOLDER, AREA_LABEL, Unit, write_glb, Z

HW = LAYOUT["hub_walls"]
AREAS = LAYOUT["hub_areas"]
CELL = 3.0
ROOF_CELL, GRATING_CELL = 5.0, 2.0   # the Texturer's hub_roof (5 x 5 m) and hub_grating (2 x 2 m) images
PLACEHOLDER.update({"hub_wall": [0.27, 0.28, 0.30], "hub_wall_backstop": [0.22, 0.22, 0.23],
                    "hub_roof": [0.25, 0.26, 0.27], "hub_light": [0.95, 0.93, 0.85], "hub_grating": [0.30, 0.31, 0.32],
                    "hub_ramp": [0.33, 0.33, 0.33], "hub_pad_lift": [0.85, 0.55, 0.12],
                    "hub_pad_lift_down": [0.85, 0.55, 0.12], "hub_wall5": [0.27, 0.28, 0.30],
                    "hub_wall_interior": [0.72, 0.71, 0.69], "hub_floor_interior": [0.66, 0.65, 0.63], "community_1": [0.55, 0.20, 0.18],
                    "community_2": [0.18, 0.35, 0.55], "community_3": [0.22, 0.50, 0.25]})


# ---- geometry helpers (3D, platform frame) --------------------------------------------------------------------------

def add(a, b, k=1.0):
    return tuple(x + k * y for x, y in zip(a, b))


def scale(a, k):
    return tuple(x * k for x in a)


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def norm(a):
    ln = math.sqrt(dot(a, a))
    return scale(a, 1.0 / ln), ln


def face(u, mat, o, U, V, cu=CELL, cv=CELL):
    """The parallelogram o, o + U, o + U + V, o + V, seen from the side U x V points to: U = the image's right, V =
    its up. Cut into cells of cu along U and cv along V, UV 0..1 per full cell (glTF v 0 = image top)."""
    _, lu = norm(U)
    _, lv = norm(V)
    nu, nv = max(1, math.ceil(lu / cu - 1e-6)), max(1, math.ceil(lv / cv - 1e-6))
    for i in range(nu):
        s0, s1 = i * cu / lu, min(1.0, (i + 1) * cu / lu)
        for j in range(nv):
            t0, t1 = j * cv / lv, min(1.0, (j + 1) * cv / lv)
            p = lambda s, t: add(add(o, U, s), V, t)
            us, vs = (s1 - s0) * lu / cu, (t1 - t0) * lv / cv
            corners = [p(s0, t0), p(s1, t0), p(s1, t1), p(s0, t1)]
            u.prims.setdefault(mat, []).append((
                [(x - u.ox, y - u.oy, z) for x, y, z in corners],
                [(0, 1), (us, 1), (us, 1 - vs), (0, 1 - vs)]))


def box(u, mats, p, A, B, C, skip=(), cells=None):
    """A box from corner p with edges A, B, C (right-handed: (A x B) . C > 0). mats: one material or a dict
    {"top", "bottom", "-A", "+A", "-B", "+B"} (missing keys use "side"). skip: faces to leave out. cells: {face:
    (cu, cv)} cell sizes (default 3 m)."""
    if dot(cross(A, B), C) < 0:
        raise ValueError("box edges not right-handed")
    m = (lambda k: mats) if isinstance(mats, str) else (lambda k: mats.get(k, mats.get("side")))
    cs = cells or {}
    faces = {"top": (add(p, C), A, B), "bottom": (add(p, B), A, scale(B, -1)),
             "-B": (p, A, C), "+B": (add(add(p, B), A), scale(A, -1), C),
             "-A": (add(p, B), scale(B, -1), C), "+A": (add(p, A), B, C)}
    centre = add(add(add(p, A, 0.5), B, 0.5), C, 0.5)
    for k, (o, U, V) in faces.items():
        mid = add(add(o, U, 0.5), V, 0.5)
        assert dot(cross(U, V), tuple(q - c for q, c in zip(mid, centre))) > 0, ("face not outward", k)
        if k not in skip and m(k):
            face(u, m(k), o, U, V, *cs.get(k, (CELL, CELL)))


def beam(u, mat, p0, p1, size, cells=(CELL, CELL)):
    """A square member size x size from p0 to p1 (centre line), any direction."""
    A = tuple(b - a for a, b in zip(p0, p1))
    d, _ = norm(A)
    ref = (1.0, 0.0, 0.0) if abs(d[2]) > 0.9 else (0.0, 0.0, 1.0)
    s1, _ = norm(cross(ref, d))
    s2, _ = norm(cross(d, s1))
    B, C = scale(s1, size), scale(s2, size)
    if dot(cross(A, B), C) < 0:
        B, C = C, B
    p = add(add(p0, B, -0.5), C, -0.5)
    skip = ("-A",) if p0[2] <= 0.01 and d[2] > 0.9 else ()    # a column's foot on the ground
    box(u, mat, p, A, B, C, skip, cells={k: cells for k in ("top", "bottom", "-A", "+A", "-B", "+B")})


def wall_box(u, mats, a, b, t, z0, z1, skip=(), cells=None):
    """A wall box on the ground line a -> b (centre line), thickness t, z0 .. z1. Faces: "-B" = right of a -> b,
    "+B" = left, "-A" = the a end, "+A" = the b end."""
    (dx, dy), L = norm((b[0] - a[0], b[1] - a[1]))
    n = (-dy, dx)
    p = (a[0] - n[0] * t / 2, a[1] - n[1] * t / 2, z0)
    box(u, mats, p, (dx * L, dy * L, 0.0), (n[0] * t, n[1] * t, 0.0), (0.0, 0.0, z1 - z0), skip, cells)


def standing_sign(u, text, c, facing, w, h, bottom, t=0.08, post=0.12):
    """A w x h sign face (hub_labels cell) on two posts, facing the unit vector `facing` (toward the reader)."""
    if text not in CELLS:
        MISSING_LABELS.add(text)
        return
    fx, fy = facing
    U = (-fy * w, fx * w, 0.0)                                 # the reader's right (they look along -facing)
    o = (c[0] - U[0] / 2, c[1] - U[1] / 2, bottom)
    label_quad(u, text, add(o, (fx * 0.005, fy * 0.005, 0)), U, h)
    back = (-fx * t, -fy * t, 0.0)
    box(u, "hub_steel", o, U, back, (0, 0, h), skip=("-B",))   # the -B face (toward the reader) is the label
    for s in (0.15, 0.85):                                     # two posts behind the face
        pc = add(add(o, U, s), back, 1 + post / 2 / t)
        beam(u, "hub_steel", (pc[0], pc[1], 0.0), (pc[0], pc[1], bottom), post)


def atlas_of(text):
    return CELLS[text][0]


def label_quad(u, text, o, U, h):
    """A standing label quad: corner o (reader's bottom-left), U = the reader's right (full width), h tall; it faces
    U x up. Maps the text's atlas cell."""
    if text not in CELLS:
        MISSING_LABELS.add(text)
        return
    atlas, (u0, v0, u1, v1) = CELLS[text]
    u.prims.setdefault(atlas, []).append((
        [(x - u.ox, y - u.oy, z) for x, y, z in (o, add(o, U), add(add(o, U), (0, 0, h)), add(o, (0, 0, h)))],
        [(u0, v1), (u1, v1), (u1, v0), (u0, v0)]))


# ---- walls -----------------------------------------------------------------------------------------------------------

def outward(seg, rect):
    """Unit normal of the segment pointing away from the area (rect centre)."""
    (ax, ay), (bx, by) = seg["a"], seg["b"]
    (dx, dy), _ = norm((bx - ax, by - ay))
    n = (-dy, dx)
    cx, cy = (rect[0] + rect[1]) / 2, (rect[2] + rect[3]) / 2
    mx, my = (ax + bx) / 2, (ay + by) / 2
    return n if (mx - cx) * n[0] + (my - cy) * n[1] > 0 else (-n[0], -n[1])


def end_touches(p, seg, others):
    """True if the segment end p lies against another segment's box (a corner butt joint: no end face needed)."""
    for o in others:
        if o is seg:
            continue
        (ax, ay), (bx, by) = o["a"], o["b"]
        (dx, dy), L = norm((bx - ax, by - ay))
        s = (p[0] - ax) * dx + (p[1] - ay) * dy
        q = abs((p[0] - ax) * -dy + (p[1] - ay) * dx)
        if -0.05 <= s <= L + 0.05 and q <= o["thickness"] / 2 + 0.25:
            return True
    return False


def walls(area, segs, gates, roofed):
    r = AREAS[area]["rect"]
    u = Unit(((r[0] + r[1]) / 2, (r[2] + r[3]) / 2), area)
    for s in segs:
        h, t = s["height"], s["thickness"]
        # Texturer's sets (README-hub-textures.md): one image = 3 m x the wall's height, floor = image bottom; the
        # rooms' outer faces hub_wall5, inner faces hub_wall_interior (its 4.2 m light band is baked in)
        mat = "hub_wall_backstop" if s["kind"] == "backstop" else "hub_wall5" if roofed else "hub_wall"
        inner = "hub_wall_interior" if roofed else mat
        n = outward(s, r)
        (dx, dy), _ = norm((s["b"][0] - s["a"][0], s["b"][1] - s["a"][1]))
        left_out = n[0] * -dy + n[1] * dx > 0                  # "+B" (left of a -> b) faces out
        skip = []
        for end, key in ((s["a"], "-A"), (s["b"], "+A")):
            if end_touches(end, s, segs):
                skip.append(key)
        wall_box(u, {"-B": inner if left_out else mat, "+B": mat if left_out else inner, "-A": "hub_steel",
                     "+A": "hub_steel", "top": "hub_steel"},
                 s["a"], s["b"], t, 0.0, h, skip=skip + ["bottom"],
                 cells={"-B": (CELL, h), "+B": (CELL, h), "-A": (t, h), "+A": (t, h), "top": (CELL, t)})
    for g in gates:
        if g["kind"] == "main":
            name_panel(u, g, segs, r)
    if roofed:                                                 # pale room floor between the inner faces, +1 cm
        rf = next(rf for rf in HW["roofs"] if rf["area"] == area)
        x0, x1, y0, y1 = rf["rect"]
        wt = HW["wall_thickness"]
        face(u, "hub_floor_interior", (x0 + wt, y0 + wt, 0.01), (x1 - x0 - 2 * wt, 0, 0), (0, y1 - y0 - 2 * wt, 0))
    return u


def name_panel(u, g, segs, r):
    """The area name (hub_labels 12 x 3 m cell, 4:1) as a 4 x 1 m panel at 1.2 .. 2.2 m on the outer face, 0.6 m past
    the gate's jamb on its longer neighbouring segment."""
    text = AREA_LABEL[g["area"]]
    if text not in CELLS:
        MISSING_LABELS.add(text)
        return
    horiz = g["side"] in ("S", "N")
    best = None
    for s in segs:
        if s["side"] != g["side"]:
            continue
        lo, hi = sorted((s["a"][0], s["b"][0]) if horiz else (s["a"][1], s["b"][1]))
        if abs(hi - g["from"]) < 0.3 and hi - lo >= 5.5:
            cand = (hi - lo, s, g["from"] - 0.6 - 2.0)
        elif abs(lo - g["to"]) < 0.3 and hi - lo >= 5.5:
            cand = (hi - lo, s, g["to"] + 0.6 + 2.0)
        else:
            continue
        best = max(best, cand, key=lambda c: c[0]) if best else cand
    if not best:
        print("NO ROOM FOR NAME PANEL", g)
        return
    _, s, along = best
    n = outward(s, r)
    off = s["thickness"] / 2 + 0.01
    c = (along, g["line"] + n[1] * off) if horiz else (g["line"] + n[0] * off, along)
    U = (-n[1] * 4.0, n[0] * 4.0, 0.0)                         # the reader faces -n; their right
    label_quad(u, text, (c[0] - U[0] / 2, c[1] - U[1] / 2, 1.2), U, 1.0)


def roof(rf):
    """The room roof as skylight slats (R&D's B + C, 2026-11-21): one 0.3 m slab per table slat range (along x, each
    spanning the room's full y) at z_bottom .. + thickness, with a 0.3 m hub_light paint strip along each slat's
    underside, 1 cm below it. Backend keeps one solid collision box over the whole rect."""
    x0, x1, y0, y1 = rf["rect"]
    u = Unit(((x0 + x1) / 2, (y0 + y1) / 2), rf["area"])
    zb, t = rf["z_bottom"], rf["thickness"]
    wt = HW["wall_thickness"]
    sky = rf["skylight"]
    assert sky["slats_along"] == "x", sky["slats_along"]
    for sx0, sx1 in sky["slat_ranges"]:
        box(u, "hub_roof", (sx0, y0, zb), (sx1 - sx0, 0, 0), (0, y1 - y0, 0), (0, 0, t),
            cells={"top": (ROOF_CELL, ROOF_CELL), "bottom": (ROOF_CELL, ROOF_CELL)}
            | {k: (ROOF_CELL, t) for k in ("-A", "+A", "-B", "+B")})
        cx = (sx0 + sx1) / 2                                   # strip faces down, between the walls' inner faces
        face(u, "hub_light", (cx - 0.15, y1 - wt, zb - 0.01), (0.3, 0, 0), (0, -(y1 - y0 - 2 * wt), 0), 0.3, CELL)
    return u


# ---- community wall ------------------------------------------------------------------------------------------------

PANELS = {}
if os.path.exists(os.path.join(HERE, "community_panels.json")):  # the Texturer's name-panel heights
    PANELS = {p["panel"]: p["panel_h_m"] for p in json.load(open(os.path.join(HERE, "community_panels.json"),
                                                                 encoding="utf-8"))["panels"]}


def community():
    pad = HW["community_wall"][0]["faces_toward"]
    u = Unit(tuple(pad), "community_wall")
    base = 0.25
    for w in HW["community_wall"]:
        L, H, T = w["size"]
        yaw = math.radians(w["yaw_deg"])
        f = (math.cos(yaw), math.sin(yaw), 0.0)                # the front's normal, toward the pad (the reader)
        a = (-f[1], f[0], 0.0)                                 # along the wall, the reader's right
        cx, cy = w["centre"]
        p = add(add((cx, cy, 0.0), a, -L / 2), f, T / 2)       # front-left foot corner
        # The plaque is the whole front, L x H (the Texturer's image is the full 3 x 2.5 m face with its own 4 cm rail
        # frame, UV 0..1); the steel frame is the box behind it, the 0.25 m hazard base stands 3 cm proud on the back
        # and ends (not the front, so the plaque stays whole).
        e = 0.03
        box(u, "hub_hazard", add(p, a, -e), scale(a, L + 2 * e), scale(f, -(T + e)), (0, 0, base),
            skip=("bottom", "-B"), cells={k: (4.0, base) for k in ("-A", "+A", "+B")} | {"top": (4.0, 0.5)})
        box(u, "hub_steel", p, scale(a, L), scale(f, -T), (0, 0, H), skip=("bottom", "-B"))
        face(u, w["plaque_material"], p, scale(a, L), (0, 0, H), L, H)
        if PANELS and abs(PANELS.get(w["n"], H) - H) > 0.001:
            print(f"community_{w['n']}: table height {H} m, name panel {PANELS[w['n']]} m: regenerate the table")
    return u


# ---- tower -----------------------------------------------------------------------------------------------------------

RAIL_BAR, POST, MEMBER = 0.08, 0.10, 0.3


def rail(u, p0, p1, height, posts_every=2.5, open_ends=False):
    """A railing along p0 -> p1 (3D, on the walk surface): posts every ~2.5 m, a top rail and a mid rail."""
    _, L = norm(tuple(b - a for a, b in zip(p0, p1)))
    n = max(1, math.ceil(L / posts_every))
    for k in range(n + 1):
        if open_ends and k in (0, n):
            continue
        p = add(p0, tuple(b - a for a, b in zip(p0, p1)), k / n)
        beam(u, "hub_steel", p, add(p, (0, 0, height)), POST)
    for hz in (height, height / 2):
        beam(u, "hub_steel", add(p0, (0, 0, hz)), add(p1, (0, 0, hz)), RAIL_BAR)


def slab(u, c, half_x, half_y, z_top, t=0.3, top="hub_grating"):
    x0, y0 = c[0] - half_x, c[1] - half_y
    skip = ("bottom",) if z_top - t <= 0.01 else ()
    t = min(t, z_top) if z_top > 0.01 else 0.0
    if t <= 0.0:                                               # at the ground: a grating plate 2 cm up
        face(u, top, (x0, y0, 0.02), (2 * half_x, 0, 0), (0, 2 * half_y, 0), GRATING_CELL, GRATING_CELL)
        return
    box(u, {"top": top, "bottom": "hub_steel", "side": "hub_steel"}, (x0, y0, z_top - t),
        (2 * half_x, 0, 0), (0, 2 * half_y, 0), (0, 0, t), skip=skip,
        cells={"top": (GRATING_CELL, GRATING_CELL)} | {k: (CELL, t) for k in ("-A", "+A", "-B", "+B")})


def flight(u, f0, f1, width, curb, rail_h, t=0.3):
    """One ramp flight: top surface centre line f0 -> f1 (3D), width, slab t thick under it (hub_ramp top, steel
    under / sides), 0.25 m hazard curbs on both edges, 1.1 m rails over the curbs."""
    A = tuple(b - a for a, b in zip(f0, f1))
    (dx, dy, _), _ = norm((A[0], A[1], 0.0))
    nB = (-dy, dx, 0.0)                                        # left of the run
    up, _ = norm(cross(A, nB))
    if up[2] < 0:
        nB = scale(nB, -1)
        up, _ = norm(cross(A, nB))
    B = scale(nB, width)
    p_top = add(f0, B, -0.5)
    box(u, {"top": "hub_ramp", "side": "hub_steel", "bottom": "hub_steel"}, add(p_top, up, -t), A, B, scale(up, t),
        skip=("-A", "+A") if f0[2] <= 0.01 else ("+A",), cells={"top": (2.5, 2.5), "-B": (CELL, t), "+B": (CELL, t)})
    cw = 0.2
    for side in (0.0, 1.0 - cw / width):                       # right and left curbs, on the top surface
        pc = add(p_top, B, side)
        box(u, "hub_hazard", pc, A, scale(nB, cw), scale(up, curb), skip=("bottom",),
            cells={k: (4.0, curb) for k in ("-A", "+A", "-B", "+B")} | {"top": (4.0, cw)})
        mid = add(pc, nB, cw / 2)
        rail(u, add(mid, up, curb), add(add(mid, A), up, curb), rail_h - curb)


def tower():
    T = HW["lookout_tower"]
    cx, cy = T["centre"]
    u = Unit((cx, cy), "tower")
    half, dz = T["core"]["half"], T["deck"]["z"]
    member = max(MEMBER, T["core"]["frame_member_min_m"])
    # core frame: 4 corner columns, ring beams every 6 m, one X brace per face per 6 m bay
    corners = [(cx - half, cy - half), (cx + half, cy - half), (cx + half, cy + half), (cx - half, cy + half)]
    inset = member / 2
    cc = [(x - math.copysign(inset, x - cx), y - math.copysign(inset, y - cy)) for x, y in corners]
    for x, y in cc:
        beam(u, "hub_steel", (x, y, 0.0), (x, y, dz - 0.3), 0.4)
    levels = [k * 6.0 for k in range(int(dz // 6) + 1)]
    for z in levels[1:]:
        for k in range(4):
            a, b = cc[k], cc[(k + 1) % 4]
            beam(u, "hub_steel", (a[0], a[1], z - 0.3 - member / 2 if z >= dz else z),
                 (b[0], b[1], z - 0.3 - member / 2 if z >= dz else z), member)
    bay_w, bay_h = 4.0, 3.0           # the lift bay: open in the south face's bottom bay (lookout_tower.lift_pads note)
    for z0, z1 in zip(levels, levels[1:]):
        z1 = min(z1, dz - 0.3 - member)
        for k in range(4):
            a, b = cc[k], cc[(k + 1) % 4]
            if k == 0 and z0 == 0.0:      # south face, ground bay: lintel over the bay, knee braces outside it, X above
                zl = bay_h + member / 2 + 0.05
                beam(u, "hub_steel", (a[0], a[1], zl), (b[0], b[1], zl), member)
                for c, sgn in ((a, -1), (b, 1)):
                    beam(u, "hub_steel", (c[0], c[1], 0.0), (cx + sgn * (bay_w / 2 + member), c[1], zl), member)
                beam(u, "hub_steel", (a[0], a[1], zl), (b[0], b[1], z1), member)
                beam(u, "hub_steel", (b[0], b[1], zl), (a[0], a[1], z1), member)
                continue
            beam(u, "hub_steel", (a[0], a[1], z0), (b[0], b[1], z1), member)
            beam(u, "hub_steel", (b[0], b[1], z0), (a[0], a[1], z1), member)
    # sign over the bay, on the lintel's south face (the "↑ LIFT" cell 38)
    sy = cc[0][1] - member / 2 - 0.06
    o = (cx - 1.5, sy, bay_h + member + 0.1)
    box(u, "hub_steel", o, (3.0, 0, 0), (0, 0.05, 0), (0, 0, 0.75), skip=("-B",))  # the -B (south) face is the label
    lift = next((t for t in ("↑ LIFT", "LIFT") if t in CELLS), "LIFT")   # cell 38 ("LIFT", redrawn "↑ LIFT")
    label_quad(u, lift, (o[0], sy - 0.005, o[2]), (3.0, 0, 0), 0.75)
    # wayfinding (flight 1 hides the lintel sign from the gate): a standing 2 x 1 m sign on a 1.5 m post inside the
    # south main gate, east of the path (the path runs north-west to the bay), seen through the opening and 2.6 m from
    # the east jamb, 0.7 m short of flight 1's edge, facing the gate; and a 4 x 1 m floor label in the gap between
    # flight 1 and the core, reading for a player walking north to the bay
    gate = next(g for g in HW["gates"] if g["area"] == "lookout_tower" and g["kind"] == "main")
    fl = T["ramp"]["flights"][0]
    u.name = "tower"
    u.sign(lift, gate["to"] - 0.8, fl["from"][1] - fl["width"] / 2 - 0.7, (0, -1))
    gap_y = (fl["from"][1] + fl["width"] / 2 + (cy - half)) / 2
    u.rect_quad(atlas_of(lift), cx, gap_y, 4, 1, up=(0, 1), uv=CELLS[lift][1])
    q = u.prims[atlas_of(lift)][-1]
    q[0][:] = [(x, y, 0.015) for x, y, _ in q[0]]
    # deck: grating slab, 1.2 m railing, open where the bridge meets it
    slab(u, (cx, cy), half, half, dz)
    rh = T["deck"]["railing_h"]
    br = T["bridge"]                                       # L-bridge (0.2.151 B3): north leg off the top landing, west
    bn, bwl, bz = br["north"], br["west"], br["z"]         # leg onto the deck's east edge, flush at the deck height
    o0, o1 = br["deck_opening"]["y"]
    edge_pts = [(cx - half, cy - half), (cx + half, cy - half), (cx + half, cy + half), (cx - half, cy + half)]
    for k in range(4):
        a, b = edge_pts[k], edge_pts[(k + 1) % 4]
        if k == 1:                                         # east edge: open where the west leg comes in
            if o0 > a[1] + 0.01:
                rail(u, (a[0], a[1], dz), (a[0], o0, dz), rh)
            if o1 < b[1] - 0.01:
                rail(u, (a[0], o1, dz), (b[0], b[1], dz), rh)
            continue
        rail(u, (a[0], a[1], dz), (b[0], b[1], dz), rh)
    # flights, landings
    R = T["ramp"]
    for f in R["flights"]:
        flight(u, tuple(f["from"]), tuple(f["to"]), f["width"], 0.25, R["rail_h"])
    stacks = {}
    for L in R["landings"]:
        stacks.setdefault(tuple(L["centre"]), []).append(L["z"])
        s = L["size"] / 2
        slab(u, L["centre"], s, s, L["z"])
    # landing rails: the edges no flight or bridge touches (looked up from the flights' ends at that height)
    for L in R["landings"]:
        lx, ly = L["centre"]
        s, z = L["size"] / 2, L["z"]
        if z <= 0.01:
            continue
        used = set()
        for f in R["flights"]:
            for end in (f["from"], f["to"]):
                if abs(end[2] - z) < 0.05 and abs(end[0] - lx) <= s + 0.01 and abs(end[1] - ly) <= s + 0.01:
                    used.add("W" if end[0] < lx - s + 0.01 else "E" if end[0] > lx + s - 0.01 else
                             "S" if end[1] < ly - s + 0.01 else "N")
        if abs(bz - z) < 0.05 and bn["x"][0] - 0.01 <= lx <= bn["x"][1] + 0.01 and bn["y"][0] <= ly + s:
            used.add("N")                                  # the bridge's north leg leaves the top landing's N edge
        for side, a, b in (("S", (lx - s, ly - s), (lx + s, ly - s)), ("E", (lx + s, ly - s), (lx + s, ly + s)),
                           ("N", (lx + s, ly + s), (lx - s, ly + s)), ("W", (lx - s, ly + s), (lx - s, ly - s))):
            if side in used:
                continue
            a3, b3 = (a[0], a[1], z), (b[0], b[1], z)
            rail(u, a3, b3, R["rail_h"])
    # landing columns: one at each corner stack's outer corner, ground to its highest landing
    for (lx, ly), zs in stacks.items():
        top = max(zs)
        if top <= 0.01:
            continue
        ox, oy = lx + math.copysign(1.3, lx - cx), ly + math.copysign(1.3, ly - cy)
        beam(u, "hub_steel", (ox, oy, 0.0), (ox, oy, top - 0.3), 0.4)
        for z in zs:                                           # a tie beam from each landing to the core corner
            if z <= 0.01:
                continue
            kx, ky = cx + math.copysign(half - inset, lx - cx), cy + math.copysign(half - inset, ly - cy)
            beam(u, "hub_steel", (lx, ly, z - 0.3 - member / 2), (kx, ky, z - 0.3 - member / 2), member)
    # flight columns, ground to each flight's underside, on the outer side (outside the rail), at mid-run; moved to a
    # quarter of the run where mid-run would stand in the walkway from the south gate to the core's lift bay. Stacked
    # flights (1 under 5) share one column, each with its own cross beam.
    gate = next(g for g in HW["gates"] if g["area"] == "lookout_tower" and g["kind"] == "main")
    walk = (min(gate["from"], cx - bay_w / 2) - 0.5, max(gate["to"], cx + bay_w / 2) + 0.5, gate["line"], cy - half)
    placed = {}
    for f in sorted(R["flights"], key=lambda f: -f["to"][2]):
        a, b = f["from"], f["to"]
        (dx, dy), _ = norm((b[0] - a[0], b[1] - a[1]))
        n = (-dy, dx)
        mid = [(p + q) / 2 for p, q in zip(a, b)]
        if (mid[0] + n[0] - cx) ** 2 + (mid[1] + n[1] - cy) ** 2 < (mid[0] - cx) ** 2 + (mid[1] - cy) ** 2:
            n = (-n[0], -n[1])                                 # outward
        o = f["width"] / 2 + 0.35
        for t in (0.5, 0.25):
            m = [p + (q - p) * t for p, q in zip(a, b)]
            col = (m[0] + n[0] * o, m[1] + n[1] * o)
            if not (walk[0] <= col[0] <= walk[1] and walk[2] <= col[1] <= walk[3]):
                break
        top = m[2] - 0.3 / math.cos(math.radians(f["slope_deg"]))
        key = (round(col[0], 1), round(col[1], 1))
        if key not in placed:
            placed[key] = top
            beam(u, "hub_steel", (col[0], col[1], 0.0), (col[0], col[1], top), 0.4)
        if top > 1.0:
            beam(u, "hub_steel", (col[0], col[1], top - 0.2),
                 (m[0] - n[0] * (o - 0.4), m[1] - n[1] * (o - 0.4), top - 0.2), MEMBER)
    # bridge: two grating slabs flush at the deck height, clipped where they lie over the top landing / the deck (no
    # doubled, z-fighting tops); 1.1 m rails on the open sides (lead, layout.json hub_walls.lookout_tower.bridge)
    ltop = max((L for L in R["landings"] if abs(L["z"] - bz) < 0.05), key=lambda L: L["centre"][0])
    ly1 = ltop["centre"][1] + ltop["size"] / 2                 # the top landing's north edge (124.75)
    dx1 = cx + half                                            # the deck's east edge (-164)
    nx0, nx1 = bn["x"]
    ny0, ny1 = max(bn["y"][0], ly1), bn["y"][1]
    wx0, wx1 = max(bwl["x"][0], dx1), bwl["x"][1]
    wy0, wy1 = bwl["y"]
    slab(u, ((nx0 + nx1) / 2, (ny0 + ny1) / 2), (nx1 - nx0) / 2, (ny1 - ny0) / 2, bz)
    slab(u, ((wx0 + wx1) / 2, (wy0 + wy1) / 2), (wx1 - wx0) / 2, (wy1 - wy0) / 2, bz)
    brh = br["rail_h"]
    rail(u, (nx1, ly1, bz), (nx1, ny1, bz), brh)               # east, x -156.75
    rail(u, (nx0, ly1, bz), (nx0, wy0, bz), brh)               # west, x -159.75, up to the west leg
    rail(u, (dx1, ny1, bz), (nx1, ny1, bz), brh)               # north, y 131.5
    rail(u, (dx1, wy0, bz), (nx0, wy0, bz), brh)               # south, y 129
    # lift pads (hub_walls.lifts): 3 x 3 m, text top at +y turned by yaw_deg (counter-clockwise), 1.5 cm above the
    # ground (as the hub pads) or 1 cm above the deck's grating
    for lift in HW["lifts"]:
        mat = "hub_pad_lift_down" if lift["name"].endswith("down") else "hub_pad_lift"
        x, y, z = lift["pad"]
        yaw = math.radians(lift["yaw_deg"])
        Z[mat] = (0.015 if z <= 0.01 else z + 0.01)
        u.rect_quad(mat, x, y, 3, 3, up=(-math.sin(yaw), math.cos(yaw)))
    # LOOKOUT sign at the foot, beside the ramp start (south of flight 1's foot), facing south toward the console
    f1 = R["flights"][0]
    text = "LOOKOUT" if "LOOKOUT" in CELLS else "LOOKOUT TOWER"
    standing_sign(u, text, (f1["from"][0] - 1.0, f1["from"][1] - f1["width"] / 2 - 1.2), (0, -1), 4.0, 1.0, 1.6)
    return u


def test_flights():
    TF = HW["test_flights"]
    mid = TF[len(TF) // 2]["from"]
    u = Unit((mid[0], mid[1]), "test_flights")
    for f in TF:
        a, b, w = f["from"], f["to"], f["width"]
        rise = b[2] - a[2]
        flight(u, tuple(a), tuple(b), w, 0.25, 1.1)
        # solid wedge sides under the flight (steel), so it reads as a test ramp on the ground
        (dx, dy), run = norm((b[0] - a[0], b[1] - a[1]))
        n = (-dy * (w / 2 - 0.02), dx * (w / 2 - 0.02))  # 2 cm inside the slab's sides
        for s in (-1, 1):                                      # a triangle as a quad with its last corner doubled
            foot = (a[0] + n[0] * s, a[1] + n[1] * s, 0.0)
            end = (b[0] + n[0] * s, b[1] + n[1] * s, 0.0)
            top = add(end, (0, 0, rise - 0.3))
            tri, uvs = [foot, end, top, top], [(0, 1), (1, 1), (1, 0), (1, 0)]
            if dot(cross(tuple(q - p for p, q in zip(foot, end)), tuple(q - p for p, q in zip(foot, top))),
                   (n[0] * s, n[1] * s, 0)) < 0:
                tri, uvs = [end, foot, top, top], [(0, 1), (1, 1), (0, 0), (0, 0)]
            u.prims.setdefault("hub_steel", []).append(([(x - u.ox, y - u.oy, z) for x, y, z in tri], uvs))
        # top landing: a steel block from the ground to the landing top, grating on top, 1.1 m rails on 3 sides
        s = f["top_landing"]
        lc = (b[0] + dx * s / 2, b[1] + dy * s / 2)
        box(u, {"top": "hub_grating", "side": "hub_steel"}, (lc[0] - s / 2, lc[1] - s / 2, 0.0),
            (s, 0, 0), (0, s, 0), (0, 0, rise), skip=("bottom",),
            cells={"top": (GRATING_CELL, GRATING_CELL)} | {k: (CELL, rise) for k in ("-A", "+A", "-B", "+B")})
        hs = s / 2
        for p0, p1 in (((lc[0] - hs, lc[1] + hs), (lc[0] + hs, lc[1] + hs)),
                       ((lc[0] + hs, lc[1] - hs + 0.01), (lc[0] + hs, lc[1] + hs)),
                       ((lc[0] - hs, lc[1] + hs), (lc[0] - hs, lc[1] - hs + 0.01))):
            rail(u, (p0[0], p0[1], rise), (p1[0], p1[1], rise), 1.1)
        # floor label in front of the foot, reading for a player walking up to it (image top toward the ramp)
        text = f["label"]
        if text in CELLS:
            atlas, uv = CELLS[text]
            u.rect_quad(atlas, a[0] - dx * 1.5, a[1] - dy * 1.5, 2.5, 0.625, up=(dx, dy), uv=uv)
            q = u.prims[atlas][-1]
            q[0][:] = [(x, y, 0.02) for x, y, _ in q[0]]
        else:
            MISSING_LABELS.add(text)
    return u


# ---- writing, checks -------------------------------------------------------------------------------------------------

def bounds(u):
    pts = [(x + u.ox, y + u.oy, z) for quads in u.prims.values() for corners, _ in quads for x, y, z in corners]
    xs, ys, zs = zip(*pts)
    return {"x0": round(min(xs), 3), "x1": round(max(xs), 3), "y0": round(min(ys), 3), "y1": round(max(ys), 3),
            "z0": round(min(zs), 3), "z1": round(max(zs), 3)}


def check_uvs(u):
    for mat, quads in u.prims.items():
        for corners, uvs in quads:
            for uu, vv in uvs:
                assert -1e-6 <= uu <= 1 + 1e-6 and -1e-6 <= vv <= 1 + 1e-6, (u.name, mat, uvs)


if __name__ == "__main__":
    out = []

    def emit(fname, unit, kind, extra=None):
        check_uvs(unit)
        size, tris, mats = write_glb(os.path.join(HERE, fname), unit)
        out.append({"unit": f"riggs/dev_section/hub/{os.path.splitext(fname)[0][4:]}", "glb": fname, "kind": kind,
                    "origin": [round(unit.ox, 3), round(unit.oy, 3), 0.0], "yaw_deg": 0, "materials": mats,
                    "triangles": tris, "bytes": size, "bounds": bounds(unit), **(extra or {})})
        print(f"{fname:34s} {tris:6d} tris {size:8d} B {mats}")

    roofed = {rf["area"] for rf in HW["roofs"]}
    by_area = {}
    for s in HW["segments"]:
        by_area.setdefault(s["area"], []).append(s)
    for area, segs in by_area.items():
        gates = [g for g in HW["gates"] if g["area"] == area]
        emit(f"hub_walls_{area}.glb", walls(area, segs, gates, area in roofed), "walls",
             {"segments": [s["id"] for s in segs]})
    for rf in HW["roofs"]:
        emit(f"hub_roof_{rf['area']}.glb", roof(rf), "roof", {"area": rf["area"]})
    emit("hub_community_wall.glb", community(), "community_wall",
         {"walls": [{"n": w["n"], "centre": w["centre"], "yaw_deg": w["yaw_deg"], "size": w["size"],
                     "plaque": w["plaque_material"]} for w in HW["community_wall"]]})
    emit("hub_tower.glb", tower(), "tower")
    emit("hub_test_flights.glb", test_flights(), "test_flights")
    with open(os.path.join(HERE, "hub_walls_units.json"), "w", encoding="utf-8") as f:
        json.dump({"frame": "platform coordinates, x east, y north, z up, metres; origin z 0 (on the ground); yaw 0; "
                            "no physics (Backend's boxes come from layout.json hub_walls)",
                   "source": "../octagon/layout.json hub_walls", "units": out}, f, indent=1)
    print(len(out), "units")
    if MISSING_LABELS:
        print("LABELS NOT IN THE ATLAS:", sorted(MISSING_LABELS))
