"""Hub walls, roofs, lookout tower, test flights and community wall (Designer lead, 2026-11-21) - 0.2.151.

Run AFTER make_layout.py (it adds the "hub_walls" block to layout.json, reading ../hub/return_pads.json).
Plan + Riggs' answers: mod/proposals/lead/hub-walls/PLAN.md. Platform coordinates, x east, y north, metres; z = floor.
Every wall segment is a straight box: centre line a->b (z 0 .. height), thickness WALL_T, collision = the same box.
"""
import json, math, os

HERE = os.path.dirname(os.path.abspath(__file__))
LP = os.path.join(HERE, "layout.json")
L = json.load(open(LP))
PADS = json.load(open(os.path.join(HERE, "..", "hub", "return_pads.json")))["pads"]

WALL_T = 0.4          # thickness; faces 1.0 .. 1.4 m outside the area rect
OFF = 1.2             # centre line offset outside the rect
GATE = 8.0
GATE_FIELD = 14.0
JAMB_MIN = 1.5        # gate edge to a corner, at least
PAD_HALF = 1.5        # return pads are 3 x 3 m
PAD_CLEAR = 1.5       # pad to any wall box, at least
WALK_MIN = 5.2        # clear walkway between two walled areas, at least

AREAS = L["hub_areas"]
HEIGHT = {k: 3.0 for k in AREAS}
HEIGHT.update({"particle_room": 5.0, "audio_room": 5.0})
BACKSTOP = {"gun_range": ("N", 6.0), "field_range": ("E", 6.0)}
WALLED = [k for k in AREAS if k != "thank_you_corner"]
OPEN_SIDES = {"race_start": {"E", "S"}}             # track side stays open
SECOND = {"gun_range": ("W", 250.0), "field_range": ("S", 250.0), "race_start": None}   # (side, centre) or None
ROOFED = ["particle_room", "audio_room"]

# poi_lineup_south's pad moved out of the 5.2 m corridor between the two POI grids (lead decision, 2026-11-21)
PAD_OVERRIDE = {"poi_lineup_south": {"pad": [90.0, -202.0], "arrival": [90.0, -210.0], "yaw_deg": 0.0}}


def pad_of(area):
    if area in PAD_OVERRIDE:
        return PAD_OVERRIDE[area]
    for p in PADS:
        if p["destination"] == area:
            return p
    return None


def side_lines(r):
    x0, x1, y0, y1 = r[0] - OFF, r[1] + OFF, r[2] - OFF, r[3] + OFF
    h = WALL_T / 2
    # N / S run the full outer length (they close the corners); W / E fit between them
    return {"S": ((x0 - h, y0), (x1 + h, y0)), "N": ((x0 - h, y1), (x1 + h, y1)),
            "W": ((x0, y0 + h), (x0, y1 - h)), "E": ((x1, y0 + h), (x1, y1 - h))}


def nearest_side(lines, p):
    best = None
    for s, (a, b) in lines.items():
        if s in ("S", "N"):
            d = abs(p[1] - a[1])
        else:
            d = abs(p[0] - a[0])
        if best is None or d < best[1]:
            best = (s, d)
    return best[0]


def cut(seg, centre, width):
    """Split a side segment around a gate (centre along the side's axis); clamp the gate inside the side."""
    (ax, ay), (bx, by) = seg
    horiz = ay == by
    lo, hi = (min(ax, bx), max(ax, bx)) if horiz else (min(ay, by), max(ay, by))
    c = min(max(centre, lo + JAMB_MIN + width / 2), hi - JAMB_MIN - width / 2)
    g0, g1 = c - width / 2, c + width / 2
    out = []
    for s0, s1 in ((lo, g0), (g1, hi)):
        if s1 - s0 > 0.05:
            out.append(((s0, ay), (s1, ay)) if horiz else ((ax, s0), (ax, s1)))
    return out, (g0, g1), c


segments, gates = [], []
for area in WALLED:
    r = AREAS[area]["rect"]
    lines = side_lines(r)
    p = pad_of(area)
    main_side = nearest_side(lines, p["pad"])
    cuts = {main_side: (p["pad"][0] if main_side in ("S", "N") else p["pad"][1],
                        GATE_FIELD if area == "field_range" else GATE, "main")}
    sec = SECOND.get(area, "auto")
    if sec == "auto":
        cx, cy = (r[0] + r[1]) / 2, (r[2] + r[3]) / 2
        cand = {"E": cx, "W": -cx, "N": cy, "S": -cy}
        for s in sorted(cand, key=lambda s: -cand[s]):
            if s != main_side and s not in OPEN_SIDES.get(area, set()):
                sec = (s, (r[0] + r[1]) / 2 if s in ("S", "N") else (r[2] + r[3]) / 2)
                break
    if sec:
        cuts[sec[0]] = (sec[1], GATE, "second")
    for s, seg in lines.items():
        if s in OPEN_SIDES.get(area, set()):
            continue
        h = HEIGHT[area]
        kind = "wall"
        if area in BACKSTOP and BACKSTOP[area][0] == s:
            h, kind = BACKSTOP[area][1], "backstop"
        if s in cuts:
            parts, (g0, g1), c = cut(seg, *cuts[s][:2])
            if cuts[s][2] == "main" and abs(c - cuts[s][0]) > 0.01:
                # the gate had to move away from a corner: slide the pad (and its arrival) along the side with it
                old = dict(pad_of(area))
                np_ = list(old["pad"])
                k = 0 if s in ("S", "N") else 1
                shift = c - np_[k]
                np_[k] = round(c, 3)
                arr = old.get("arrival")
                if arr:
                    arr = list(arr); arr[k] = round(arr[k] + shift, 3)
                PAD_OVERRIDE[area] = {"pad": np_, "arrival": arr, "yaw_deg": old.get("yaw_deg"),
                                      "why": "slid %.2f m along the %s wall to the gate centre (gate kept %.1f m from the corner)"
                                             % (shift, s, JAMB_MIN)}
            gates.append({"area": area, "side": s, "kind": cuts[s][2], "from": round(g0, 3), "to": round(g1, 3),
                          "line": round(seg[0][1] if s in ("S", "N") else seg[0][0], 3), "width": cuts[s][1]})
        else:
            parts = [seg]
        for (a, b) in parts:
            segments.append({"id": "%s_%s%d" % (area, s, len([q for q in segments if q["area"] == area and q["side"] == s])),
                             "area": area, "side": s, "kind": kind, "a": [round(a[0], 3), round(a[1], 3)],
                             "b": [round(b[0], 3), round(b[1], 3)], "height": h, "thickness": WALL_T,
                             "length": round(math.hypot(b[0] - a[0], b[1] - a[1]), 3)})

roofs = []
for area in ROOFED:
    r = AREAS[area]["rect"]
    e = OFF + WALL_T / 2
    rr = [r[0] - e, r[1] + e, r[2] - e, r[3] + e]
    # skylight slats (lead + R&D, 2026-11-21): 3 m solid / 2 m open, across the SHORT span, solid at both ends.
    # VISUAL ONLY; collision stays one solid roof box over the whole rect (Backend).
    long_x = (rr[1] - rr[0]) >= (rr[3] - rr[2])
    lo, hi = (rr[0], rr[1]) if long_x else (rr[2], rr[3])
    n = max(1, int(round((hi - lo - 3.0) / 5.0)))
    pitch = (hi - lo - 3.0) / n          # solid 3 m slats, open gaps of (pitch - 3) ~ 2 m
    slats = []
    for i in range(n + 1):
        s0 = lo + i * pitch
        slats.append([round(s0, 3), round(s0 + 3.0, 3)])
    roofs.append({"area": area, "rect": rr, "z_bottom": HEIGHT[area], "thickness": 0.3,
                  "skylight": {"slats_along": "x" if long_x else "y", "slat_ranges": slats, "solid_m": 3.0,
                               "open_m": round(pitch - 3.0, 3), "collision": "one solid box over the whole rect"},
                  "interior": "pale: walls #B9B7B1, floor #A8A6A0 inside the room (own art)",
                  "light_strips": "hub_light paint strips 0.3 m on the slat undersides + a band on each inner wall at 4.2 m; "
                                  "emissive-ready mask kept (no emissive slot yet)"})

# lookout tower: square spiral ramp around a 12 x 12 m core, deck at 30 m (lead design, Riggs approved)
TX, TY = (AREAS["lookout_tower"]["rect"][0] + AREAS["lookout_tower"]["rect"][1]) / 2, \
         (AREAS["lookout_tower"]["rect"][2] + AREAS["lookout_tower"]["rect"][3]) / 2
RC = 11.75            # ramp centre line, half-side of its square
corner = {"SW": (-RC, -RC), "SE": (RC, -RC), "NE": (RC, RC), "NW": (-RC, RC)}
order = ["SW", "SE", "NE", "NW", "SW", "SE"]
flights, landings = [], []
for i in range(5):
    a, b = corner[order[i]], corner[order[i + 1]]
    z0, z1 = 6.0 * i, 6.0 * (i + 1)
    # flight runs between landing edges (landings 3 x 3 centred on the corners)
    dx, dy = (b[0] - a[0]) / abs(b[0] - a[0] or b[1] - a[1]), (b[1] - a[1]) / abs(b[1] - a[1] or b[0] - a[0])
    dx, dy = (math.copysign(1, b[0] - a[0]) if b[0] != a[0] else 0), (math.copysign(1, b[1] - a[1]) if b[1] != a[1] else 0)
    s = (a[0] + dx * 1.5, a[1] + dy * 1.5)
    e = (b[0] - dx * 1.5, b[1] - dy * 1.5)
    run = math.hypot(e[0] - s[0], e[1] - s[1])
    flights.append({"n": i + 1, "from": [round(TX + s[0], 3), round(TY + s[1], 3), z0],
                    "to": [round(TX + e[0], 3), round(TY + e[1], 3), z1], "width": 2.5, "run": round(run, 3),
                    "slope_deg": round(math.degrees(math.atan2(z1 - z0, run)), 2)})
for i, k in enumerate(order[:6]):
    landings.append({"corner": k, "centre": [round(TX + corner[k][0], 3), round(TY + corner[k][1], 3)],
                     "z": 6.0 * i, "size": 3.0})
tower = {"centre": [TX, TY], "core": {"half": 6.0, "frame_member_min_m": 0.3},
         "deck": {"z": 30.0, "half": 6.0, "railing_h": 1.2, "floor": "grating"},
         "ramp": {"flights": flights, "landings": landings, "curb": "0.25 m hazard-striped", "rail_h": 1.1},
         # B3 fix (Tester, 0.2.151): the old diagonal bridge cut flight 5's top (0.30 m lip), crossed its north rail and
         # met the deck at the railed SE corner. Now an L, flush at z 30: north off landing 5 (its full 3 m width), then
         # west into the deck's east edge, where the deck railing is opened for it.
         "bridge": {"z": 30.0, "width": 2.5, "rail_h": 1.1,
                    "north": {"x": [TX + RC - 1.5, TX + RC + 1.5], "y": [TY - RC + 1.5, TY - 6.0 + 2.5]},
                    "west": {"x": [TX + 6.0 - 0.5, TX + RC - 1.5], "y": [TY - 6.0, TY - 6.0 + 2.5]},
                    "deck_opening": {"side": "E", "y": [TY - 6.0, TY - 6.0 + 2.5]}},
         "lift_pads": {"foot": [TX, TY], "deck": [TX, TY],
                       "note": "foot pad on the ground INSIDE the core, under the deck (a lift shaft); the core's south face keeps a 4 m open bay at ground level (no bracing below 3 m); reached by walking under flight 1 (>= 3 m headroom)"},
         "sign": "LOOKOUT at the foot, beside the ramp start"}
tests = []
for i, deg in enumerate((16.7, 18.0, 25.0)):
    x = -190.0 + 10.0 * i
    run = 20.5
    tests.append({"slope_deg": deg, "from": [x, 160.0, 0.0], "to": [x, 160.0 + run, round(run * math.tan(math.radians(deg)), 3)],
                  "width": 2.5, "top_landing": 3.0, "label": "%g DEG" % deg})

pad = PADS and next(p for p in PADS if p["destination"] == "thank_you_corner")["pad"]
community = []
for i, bear in enumerate((112.0, 90.0, 68.0)):  # 1-2-3 left to right; r 9.2 m, 22 deg apart -> 0.5 m gaps (Review 9)
    cx = pad[0] + 9.2 * math.cos(math.radians(bear))
    cy = pad[1] + 9.2 * math.sin(math.radians(bear))
    community.append({"n": i + 1, "centre": [round(cx, 3), round(cy, 3)], "faces_toward": pad,
                      "yaw_deg": round(bear + 180.0, 3), "size": [3.0, 2.5, 0.3],
                      "plaque_material": "community_%d" % (i + 1), "placeholder": "COMMUNITY %d" % (i + 1),
                      "height_rule": "2.5 m (v1); grows with the name count (name-panel script), segment table follows"})

# checks
def seg_box_dist(seg, px, py):
    (ax, ay), (bx, by) = seg["a"], seg["b"]
    t = max(0.0, min(1.0, ((px - ax) * (bx - ax) + (py - ay) * (by - ay)) / max(1e-9, (bx - ax) ** 2 + (by - ay) ** 2)))
    return math.hypot(px - (ax + t * (bx - ax)), py - (ay + t * (by - ay))) - seg["thickness"] / 2


def square_dist(seg, c, half):
    # min distance from a square's points (sampled border) to the segment box
    pts = [(c[0] + half * u, c[1] + half * v) for u in (-1, -0.5, 0, 0.5, 1) for v in (-1, -0.5, 0, 0.5, 1)]
    return min(seg_box_dist(seg, *q) for q in pts)


problems = []
for area in WALLED:
    p = pad_of(area)
    for seg in segments:
        d = square_dist(seg, p["pad"], PAD_HALF)
        if d < PAD_CLEAR:
            problems.append("%s pad %.2f m from %s" % (area, d, seg["id"]))
for i, a in enumerate(WALLED):
    for b in WALLED[i + 1:]:
        ra, rb = AREAS[a]["rect"], AREAS[b]["rect"]
        dx = max(0.0, ra[0] - rb[1], rb[0] - ra[1])
        dy = max(0.0, ra[2] - rb[3], rb[2] - ra[3])
        gap = math.hypot(dx, dy)
        clear = gap - 2 * (OFF + WALL_T / 2)
        if gap < 40 and clear < WALK_MIN - 1e-6:
            problems.append("walkway %s / %s only %.2f m" % (a, b, clear))
clear_platform = min(abs(AREAS[a]["rect"][k] - L["platform"][k ^ 1]) for a in ("gun_range",) for k in (2,)) - OFF - WALL_T / 2

# ---- Backend's reading format (boxes / entrances / looks / lifts / test_pieces), derived from the tables above ----
CT = 0.5  # collision thickness minimum (Backend)


def wall_box(bid, area, kind, a, b, h, t):
    mx, my = (a[0] + b[0]) / 2, (a[1] + b[1]) / 2
    return {"id": bid, "area": area, "kind": kind, "centre": [round(mx, 3), round(my, 3), 0.0],
            "size": [round(math.hypot(b[0] - a[0], b[1] - a[1]), 3), max(t, CT), h],
            "yaw_deg": round(math.degrees(math.atan2(b[1] - a[1], b[0] - a[0])), 3), "pitch_deg": 0.0, "z_ref": "bottom"}


def flight_box(bid, area, f, look_t=0.3):
    (x0, y0, z0), (x1, y1, z1) = f["from"], f["to"]
    run = math.hypot(x1 - x0, y1 - y0)
    return {"id": bid, "area": area, "kind": "flight",
            "centre": [round((x0 + x1) / 2, 3), round((y0 + y1) / 2, 3), round((z0 + z1) / 2, 3)],
            "size": [round(math.hypot(run, z1 - z0), 3), f["width"], CT], "run": round(run, 3),
            "top_from": f["from"], "top_to": f["to"],
            "yaw_deg": round(math.degrees(math.atan2(y1 - y0, x1 - x0)), 3),
            "pitch_deg": round(math.degrees(math.atan2(z1 - z0, run)), 3), "z_ref": "top"}


def flat_box(bid, area, kind, c, sx, sy, z, yaw=0.0, h=CT, z_ref="top"):
    return {"id": bid, "area": area, "kind": kind, "centre": [round(c[0], 3), round(c[1], 3), z],
            "size": [sx, sy, h], "yaw_deg": yaw, "pitch_deg": 0.0, "z_ref": z_ref}


boxes = [wall_box(s["id"], s["area"], s["kind"], s["a"], s["b"], s["height"], s["thickness"]) for s in segments]
for r in roofs:
    x0, x1, y0, y1 = r["rect"]
    boxes.append(flat_box("%s_roof" % r["area"], r["area"], "roof", ((x0 + x1) / 2, (y0 + y1) / 2), round(x1 - x0, 3),
                          round(y1 - y0, 3), r["z_bottom"], h=r["thickness"], z_ref="bottom"))
for f in flights:
    boxes.append(flight_box("tower_flight%d" % f["n"], "lookout_tower", f))
for i, g in enumerate(landings):
    boxes.append(flat_box("tower_landing%d" % i, "lookout_tower", "landing", g["centre"], g["size"], g["size"], g["z"]))
boxes.append(flat_box("tower_deck", "lookout_tower", "deck", (TX, TY), 12.0, 12.0, 30.0))
BR = tower["bridge"]
for nm in ("north", "west"):
    (x0, x1), (y0, y1) = BR[nm]["x"], BR[nm]["y"]
    boxes.append(flat_box("tower_bridge_%s" % nm, "lookout_tower", "deck", ((x0 + x1) / 2, (y0 + y1) / 2),
                          round(x1 - x0, 3), round(y1 - y0, 3), 30.0))
for k, (dx, dy, yaw) in {"S": (0, -6, 0), "N": (0, 6, 0), "W": (-6, 0, 90)}.items():
    boxes.append(flat_box("tower_railing_%s" % k, "lookout_tower", "railing", (TX + dx, TY + dy), 12.0, CT, 30.0,
                          yaw=float(yaw), h=1.2, z_ref="bottom"))
# east railing opened where the bridge enters (y TY-6 .. TY-3.5)
ey0, ey1 = BR["deck_opening"]["y"][1], TY + 6.0
boxes.append(flat_box("tower_railing_E", "lookout_tower", "railing", (TX + 6.0, (ey0 + ey1) / 2), round(ey1 - ey0, 3), CT,
                      30.0, yaw=90.0, h=1.2, z_ref="bottom"))
# bridge rails (outer edges only; the inner edges join the landing and the deck)
nx0, nx1 = BR["north"]["x"]
ny0, ny1 = BR["north"]["y"]
wx0, wx1 = BR["west"]["x"]
wy0, wy1 = BR["west"]["y"]
lnd_n = TY - RC + 1.5   # landing 5's north edge
for bid, c, sx, sy in (
        ("tower_bridge_railE", (nx1, (lnd_n + wy1) / 2), CT, wy1 - lnd_n),          # east side, landing edge to the L's top
        ("tower_bridge_railW", (nx0, (lnd_n + wy0) / 2), CT, wy0 - lnd_n),          # west side of the north leg, up to the west leg
        ("tower_bridge_railN", ((TX + 6.0 + nx1) / 2, wy1), nx1 - (TX + 6.0), CT),  # top of the L, deck edge to the east rail
        ("tower_bridge_railS", ((TX + 6.0 + nx0) / 2, wy0), nx0 - (TX + 6.0), CT)): # under the west leg, deck edge to the north leg
    boxes.append(flat_box(bid, "lookout_tower", "railing", c, round(sx, 3), round(sy, 3), 30.0, h=BR["rail_h"],
                          z_ref="bottom"))
for i, f in enumerate(tests):
    tf = {"from": f["from"], "to": f["to"], "width": f["width"]}
    boxes.append(flight_box("test_flight_%g" % f["slope_deg"], "test_flights", tf))
    top = f["to"]
    boxes.append(flat_box("test_landing_%g" % f["slope_deg"], "test_flights", "landing",
                          (top[0], top[1] + f["top_landing"] / 2), 3.0, f["top_landing"], top[2]))
for c in community:
    boxes.append({"id": "community_%d" % c["n"], "area": "thank_you_corner", "kind": "community",
                  "centre": [c["centre"][0], c["centre"][1], 0.0], "size": [c["size"][0], max(c["size"][2], CT), c["size"][1]],
                  "yaw_deg": round(c["yaw_deg"] - 90.0, 3), "pitch_deg": 0.0, "z_ref": "bottom"})

# side rails as collision (Backend asked; the look already has 1.1 m rails): both sides of every flight, the outer
# edges of every raised landing, three sides of each test-flight top landing
RAIL_H = 1.1


def flight_rails(prefix, area, f):
    (x0, y0, z0), (x1, y1, z1) = f["from"], f["to"]
    run = math.hypot(x1 - x0, y1 - y0)
    ux, uy = (x1 - x0) / run, (y1 - y0) / run
    nx, ny = -uy, ux
    out = []
    for side, sgn in (("L", 1), ("R", -1)):
        off = sgn * (f["width"] / 2)
        out.append({"id": "%s_rail%s" % (prefix, side), "area": area, "kind": "railing",
                    "centre": [round((x0 + x1) / 2 + nx * off, 3), round((y0 + y1) / 2 + ny * off, 3), round((z0 + z1) / 2, 3)],
                    "size": [round(math.hypot(run, z1 - z0), 3), CT, RAIL_H],
                    "yaw_deg": round(math.degrees(math.atan2(y1 - y0, x1 - x0)), 3),
                    "pitch_deg": round(math.degrees(math.atan2(z1 - z0, run)), 3), "z_ref": "bottom",
                    "note": "bottom face on the flight's top surface, along the flight's pitch"})
    return out


for f in flights:
    boxes += flight_rails("tower_flight%d" % f["n"], "lookout_tower", f)
for i, g in enumerate(landings):
    if g["z"] <= 0.0:
        continue
    cx, cy = g["centre"]
    q = g["size"] / 2
    sx = 1 if cx > TX else -1
    sy = 1 if cy > TY else -1
    boxes.append(flat_box("tower_landing%d_railX" % i, "lookout_tower", "railing", (cx + sx * q, cy), CT, g["size"], g["z"],
                          h=RAIL_H, z_ref="bottom"))
    boxes.append(flat_box("tower_landing%d_railY" % i, "lookout_tower", "railing", (cx, cy + sy * q), g["size"], CT, g["z"],
                          h=RAIL_H, z_ref="bottom"))
for f in tests:
    tf = {"from": f["from"], "to": f["to"], "width": f["width"]}
    boxes += flight_rails("test_flight_%g" % f["slope_deg"], "test_flights", tf)
    top = f["to"]
    L3 = f["top_landing"]
    yN = top[1] + L3
    boxes.append(flat_box("test_landing_%g_railN" % f["slope_deg"], "test_flights", "railing", (top[0], yN), 3.0, CT, top[2],
                          h=RAIL_H, z_ref="bottom"))
    for sgn, nm in ((-1, "W"), (1, "E")):
        boxes.append(flat_box("test_landing_%g_rail%s" % (f["slope_deg"], nm), "test_flights", "railing",
                              (top[0] + sgn * 1.5, top[1] + L3 / 2), CT, L3, top[2], h=RAIL_H, z_ref="bottom"))

# length axis first (Tester B2 / B3 sweep): every flat railing / deck piece gets size[0] >= size[1], turning it 90 deg
# when swapped, so a walk or face ray along the box's own axis follows its length
for b in boxes:
    if b["kind"] in ("railing", "deck") and b["pitch_deg"] == 0.0 and b["size"][0] < b["size"][1]:
        b["size"] = [b["size"][1], b["size"][0], b["size"][2]]
        b["yaw_deg"] = round((b["yaw_deg"] + 90.0) % 360.0, 3)

entrances = []
for g in gates:
    mid = (g["from"] + g["to"]) / 2
    c = [mid, g["line"]] if g["side"] in ("S", "N") else [g["line"], mid]
    kind = "road" if g["kind"] == "second" else ("vehicle" if g["area"] == "field_range" else "main")
    entrances.append({"area": g["area"], "side": g["side"], "centre": [round(c[0], 3), round(c[1], 3)], "width": g["width"],
                      "kind": kind})
rs = AREAS["race_start"]["rect"]
entrances.append({"area": "race_start", "side": "E", "centre": [rs[1] + OFF, (rs[2] + rs[3]) / 2], "width": rs[3] - rs[2] + 2 * OFF, "kind": "track"})
entrances.append({"area": "race_start", "side": "S", "centre": [(rs[0] + rs[1]) / 2, rs[2] - OFF], "width": rs[1] - rs[0] + 2 * OFF, "kind": "track"})

looks = []
for area in WALLED:
    r = AREAS[area]["rect"]
    looks.append({"unit": "riggs/dev_section/hub/walls_%s" % area, "glb": "hub_walls_%s.glb" % area, "area": area,
                  "origin": [(r[0] + r[1]) / 2, (r[2] + r[3]) / 2, 0.0], "yaw_deg": 0.0})
for r in roofs:
    x0, x1, y0, y1 = r["rect"]
    looks.append({"unit": "riggs/dev_section/hub/roof_%s" % r["area"], "glb": "hub_roof_%s.glb" % r["area"], "area": r["area"],
                  "origin": [(x0 + x1) / 2, (y0 + y1) / 2, 0.0], "yaw_deg": 0.0})
looks.append({"unit": "riggs/dev_section/hub/tower", "glb": "hub_tower.glb", "area": "lookout_tower",
              "origin": [TX, TY, 0.0], "yaw_deg": 0.0})
looks.append({"unit": "riggs/dev_section/hub/test_flights", "glb": "hub_test_flights.glb", "area": "test_flights",
              "origin": [-180.0, 160.0, 0.0], "yaw_deg": 0.0})
looks.append({"unit": "riggs/dev_section/hub/community_wall", "glb": "hub_community_wall.glb", "area": "thank_you_corner",
              "origin": [pad[0], pad[1], 0.0], "yaw_deg": 0.0})
lifts = [{"name": "tower_up", "pad": tower["lift_pads"]["foot"] + [0.0], "yaw_deg": 0.0, "to": "tower_deck",
          "look": "3 x 3 m pad, material hub_pad_lift (LIFT UP)"},
         {"name": "tower_down", "pad": tower["lift_pads"]["deck"] + [30.0], "yaw_deg": 180.0, "to": "tower_foot",
          "look": "3 x 3 m pad, material hub_pad_lift_down (LIFT DOWN)"}]

block = {"z_reference": "z 0 = the 2 km ground top in the hub (= the walk surface outside the platform; hub markings "
                        "sit +1.5 cm on it); every look origin and every box z is relative to it",
         "note":"generated by make_hub_walls.py; walls = boxes (centre line a->b, thickness, z 0..height); "
                 "collision boxes = the same boxes (Backend)",
         "wall_thickness": WALL_T, "offset_outside_rect": OFF, "segments": segments, "gates": gates, "roofs": roofs,
         "lookout_tower": tower, "test_flights": tests, "community_wall": community,
         "pad_overrides": PAD_OVERRIDE,
         "boxes": boxes, "entrances": entrances, "looks": looks, "lifts": lifts,
         "test_pieces": [b["id"] for b in boxes if b["area"] == "test_flights"],
         "counts": {"segments": len(segments), "gates": len(gates), "community_walls": len(community), "boxes": len(boxes)},
         "checks": problems or ["every return pad at least %.1f m clear of every wall; every walkway between walled areas "
                                "at least %.1f m clear" % (PAD_CLEAR, WALK_MIN)]}
L["hub_walls"] = block
json.dump(L, open(LP, "w"), indent=1)
print(block["counts"])
print("\n".join(block["checks"]))
for f in flights:
    print("flight", f["n"], f["slope_deg"], "deg run", f["run"])
