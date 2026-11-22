"""Writes the hub shell (3D Modeler, 2026-11-21; SPEC.md here): one flat no-physics glb per hub area, the teleporter
and the return pad, plus hub_units.json (return_pads.json is frozen: read, never written). Reads ../octagon/layout.json (rects, consoles, biome
teleport targets); the marking rules are SPEC.md's "Markings per area".

Axes: platform coordinates, x east, y north (arrival facing), metres. Every unit's origin is its rect centre (the
teleporter: its pad centre), top face at local z 0, yaw 0. Written to glTF as (x, z, -y), HellForge's axis rule
(as model/floor_section.glb). One node "body" per glb, one primitive per material, no physics.
Every quad has its own UV 0..1 (no texture wrap); long strips are cut into pieces of one image length.
Layering inside a unit (all coplanar marks would z-fight): hazard z 0, line +2 mm, slot +4 mm, label +6 mm.

Texture layout assumed until the Texturer's notes say otherwise (constants below):
    hub_hazard  u across the 0.5 m strip, v along, one image = HAZ_LEN m
    hub_line    solid white, u across, v along, one image = LINE_LEN m (tileable both ways, so the length is free)
    hub_slot    a 1 x 1 m mark, u = x, v = y
    hub_labels  atlas of words and distances, hub_plots atlas of P01..P60 (Texturer's hub_atlas_cells.json); a label
                quad maps its cell's uv box, image top toward the reader's far side
    hub_pad_*   one image per pad; image top = far side (text up), like the lobby pads
Run: python -I make_hub_shell.py   (writes next to this script)
"""
import json
import math
import os
import re
import struct

HERE = os.path.dirname(os.path.abspath(__file__))
LAYOUT = json.load(open(os.path.join(HERE, "..", "octagon", "layout.json"), encoding="utf-8"))
HAZ_W, HAZ_LEN = 0.5, 4.0
LINE_W, LINE_LEN = 0.30, 4.0
Z = {"hub_hazard": 0.0, "hub_line": 0.002, "hub_slot": 0.004, "hub_labels": 0.006, "hub_plots": 0.006, "kit_signs2": 0.006,
     "hub_pad_teleport": 0.0, "hub_pad_return": 0.0, "hub_board": 0.0, "hub_steel": 0.0}
ATLAS_PX, CELL_W, CELL_H = 2048, 512, 128
LABELS = ["GUN RANGE", "VEHICLE RANGE", "ENEMY LINE-UP", "TERMINIDS", "AUTOMATONS", "ILLUMINATE", "SPARE",
          "FRIENDLY LINE-UP", "SMALL", "MEDIUM", "LARGE", "POI LINE-UP", "POI SPAWN", "PARTICLE ROOM", "AUDIO ROOM",
          "LOOKOUT TOWER", "THANK YOU", "RACE START", "TELEPORT", "FIRING LINE", "START LINE", "SHORT", "LONG",
          "10 M", "25 M", "50 M", "75 M", "100 M", "150 M", "200 M"] + [f"P{i:02d}" for i in range(1, 61)]
AREA_LABEL = {"gun_range": "GUN RANGE", "field_range": "VEHICLE RANGE", "enemy_lineup": "ENEMY LINE-UP",
              "friendly_lineup": "FRIENDLY LINE-UP", "poi_spawn": "POI SPAWN", "poi_lineup": "POI LINE-UP",
              "poi_lineup_south": "POI LINE-UP", "particle_room": "PARTICLE ROOM", "audio_room": "AUDIO ROOM",
              "lookout_tower": "LOOKOUT TOWER", "thank_you_corner": "THANK YOU", "race_start": "RACE START"}
MISSING_LABELS = set()
SIGNS = {}  # unit name -> standing range signs (for hub_units.json)


def label_cells():
    """Label text -> (material, (u0, v0, u1, v1) in glTF UV, v 0 = image top). From the Texturer's
    hub_atlas_cells.json (two atlases: hub_labels for words and distances, hub_plots for P01..P60), else the SPEC
    order on a 4 x 16 grid (placeholder)."""
    path = os.path.join(HERE, "hub_atlas_cells.json")
    if os.path.exists(path):
        cells = {}
        for atlas, info in json.load(open(path, encoding="utf-8")).items():
            for c in info["cells"]:
                if c.get("text"):
                    cells[c["text"]] = (atlas, tuple(c["uv"]))
        return cells, "hub_atlas_cells.json"
    cells = {}
    for i, name in enumerate(LABELS[:64]):
        col, row = i % 4, i // 4
        cells[name] = ("hub_labels", (col * CELL_W / ATLAS_PX, row * CELL_H / ATLAS_PX,
                                      (col + 1) * CELL_W / ATLAS_PX, (row + 1) * CELL_H / ATLAS_PX))
    return cells, "placeholder 4 x 16 grid in SPEC order"


CELLS, CELL_SOURCE = label_cells()


class Unit:
    """Flat quads in a unit's local frame, grouped by material."""

    def __init__(self, origin, name=""):
        self.ox, self.oy = origin
        self.name = name
        self.prims = {}

    def quad(self, mat, corners, uvs, z=None):
        """corners: 4 platform points (x, y) counter-clockwise from above; uvs: glTF uvs (v 0 = image top)."""
        zz = Z[mat] if z is None else z
        self.prims.setdefault(mat, []).append(([(x - self.ox, y - self.oy, zz) for x, y in corners], uvs))

    def box_side(self, mat, p0, p1, z0, z1, uv=(0, 0, 1, 1)):
        """A vertical quad from ground point p0 to p1, z0 .. z1, facing to the right of p0 -> p1; the image's left
        edge at p0, its top at z1; uv = (u0, v0, u1, v1) of the image part."""
        (x0, y0), (x1, y1) = p0, p1
        u0, v0, u1, v1 = uv
        self.prims.setdefault(mat, []).append(([(x0 - self.ox, y0 - self.oy, z0), (x1 - self.ox, y1 - self.oy, z0),
                                                (x1 - self.ox, y1 - self.oy, z1), (x0 - self.ox, y0 - self.oy, z1)],
                                               [(u0, v1), (u1, v1), (u1, v0), (u0, v0)]))

    def sign(self, text, cx, cy, facing):
        """A standing 2 x 1 m sign (Visual Review 8): face on top of a 1.5 m post, facing the unit vector `facing`
        (toward the reader); the face shows the label's atlas cell, the back, edges and post are hub_steel."""
        atlas, uv = CELLS[text]
        fx, fy = facing
        dx, dy = -fy, fx                         # along the face, from the reader's left to right
        z0, z1, t, post = 1.5, 2.5, 0.08, 0.10
        left, right = (cx - dx, cy - dy), (cx + dx, cy + dy)
        bl, br = (left[0] - fx * t, left[1] - fy * t), (right[0] - fx * t, right[1] - fy * t)
        self.box_side(atlas, left, right, z0, z1, uv)            # face (right of left -> right = facing)
        self.box_side("hub_steel", br, bl, z0, z1)               # back
        self.box_side("hub_steel", bl, left, z0, z1)             # reader's-left edge
        self.box_side("hub_steel", right, br, z0, z1)            # reader's-right edge
        top = [left, right, br, bl] if (dx * -fy - dy * -fx) > 0 else [bl, br, right, left]
        self.quad("hub_steel", top, [(0, 1), (1, 1), (1, 0), (0, 0)], z=z1)
        bottom = top[::-1]
        self.quad("hub_steel", bottom, [(0, 1), (1, 1), (1, 0), (0, 0)], z=z0)
        px, py = cx - fx * (t + post / 2), cy - fy * (t + post / 2)   # the post behind the face's middle
        h = post / 2
        pc = [(px - h, py - h), (px + h, py - h), (px + h, py + h), (px - h, py + h)]
        for k in range(4):
            self.box_side("hub_steel", pc[k], pc[(k + 1) % 4], 0.0, z0)
        SIGNS.setdefault(self.name, []).append({"text": text, "x": round(cx, 3), "y": round(cy, 3),
                                                "facing": [fx, fy], "face_m": [2, 1], "face_bottom_m": z0})

    def strip(self, mat, a, b, width, piece_len, side=0.0):
        """A strip along a -> b, `width` wide, centred on the line (side 0) or offset; cut into pieces of piece_len.
        u across (0 = left of a -> b), v along (0 at the piece start)."""
        L = math.dist(a, b)
        if L < 1e-6:
            return
        d = ((b[0] - a[0]) / L, (b[1] - a[1]) / L)
        left = (-d[1], d[0])
        c = side
        n = max(1, math.ceil(L / piece_len - 1e-9))
        for k in range(n):
            s0, s1 = k * piece_len, min(L, (k + 1) * piece_len)
            p = lambda s, o: (a[0] + d[0] * s + left[0] * o, a[1] + d[1] * s + left[1] * o)
            hw = width / 2
            # left-near, right-near, right-far, left-far: counter-clockwise from above
            corners = [p(s0, c + hw), p(s0, c - hw), p(s1, c - hw), p(s1, c + hw)]
            v1 = (s1 - s0) / piece_len
            self.quad(mat, corners, [(0, 0), (1, 0), (1, v1), (0, v1)])

    def rect_quad(self, mat, cx, cy, w, h, up=(0, 1), uv=(0, 0, 1, 1)):
        """A w x h quad centred at (cx, cy); the image top points `up`; uv = (u0, v0, u1, v1) of the image part."""
        ux, uy = up
        rx, ry = uy, -ux  # image right
        hw, hh = w / 2, h / 2
        c = lambda sx, sy: (cx + rx * sx * hw + ux * sy * hh, cy + ry * sx * hw + uy * sy * hh)
        u0, v0, u1, v1 = uv
        self.quad(mat, [c(-1, -1), c(1, -1), c(1, 1), c(-1, 1)], [(u0, v1), (u1, v1), (u1, v0), (u0, v0)])

    def label(self, text, cx, cy, w, h, up=(0, 1)):
        if text not in CELLS:
            MISSING_LABELS.add(text)
            return
        atlas, uv = CELLS[text]
        self.rect_quad(atlas, cx, cy, w, h, up, uv)

    def hazard_outline(self, rect):
        x0, x1, y0, y1 = rect
        hw = HAZ_W / 2
        # south and north strips full width; west and east strips between them (butt joints, no overlap)
        self.strip("hub_hazard", (x0, y0 + hw), (x1, y0 + hw), HAZ_W, HAZ_LEN)
        self.strip("hub_hazard", (x1, y1 - hw), (x0, y1 - hw), HAZ_W, HAZ_LEN)
        self.strip("hub_hazard", (x1 - hw, y0 + HAZ_W), (x1 - hw, y1 - HAZ_W), HAZ_W, HAZ_LEN)
        self.strip("hub_hazard", (x0 + hw, y1 - HAZ_W), (x0 + hw, y0 + HAZ_W), HAZ_W, HAZ_LEN)

    def hazard_fill(self, rect, along_x=True):
        x0, x1, y0, y1 = rect
        if along_x:
            n = round((y1 - y0) / HAZ_W)
            for k in range(n):
                y = y0 + (k + 0.5) * HAZ_W
                self.strip("hub_hazard", (x0, y), (x1, y), HAZ_W, HAZ_LEN)
        else:
            n = round((x1 - x0) / HAZ_W)
            for k in range(n):
                x = x0 + (k + 0.5) * HAZ_W
                self.strip("hub_hazard", (x, y0), (x, y1), HAZ_W, HAZ_LEN)

    def line(self, a, b, width=LINE_W):
        self.strip("hub_line", a, b, width, LINE_LEN)

    def square(self, cx, cy, size, width=LINE_W):
        h = size / 2 - width / 2
        self.line((cx - h - width / 2, cy - h), (cx + h + width / 2, cy - h), width)
        self.line((cx + h + width / 2, cy + h), (cx - h - width / 2, cy + h), width)
        self.line((cx + h, cy - h + width / 2), (cx + h, cy + h - width / 2), width)
        self.line((cx - h, cy + h - width / 2), (cx - h, cy - h + width / 2), width)

    def slot(self, cx, cy, size=1.0):
        self.rect_quad("hub_slot", cx, cy, size, size)


def facing_edge(rect):
    """The rect edge nearest the platform centre, as (label centre, up vector into the area)."""
    x0, x1, y0, y1 = rect
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    if abs(cx) > abs(cy):
        return ((x0 + HAZ_W + 1.5 + 0.5, cy), (1, 0)) if cx > 0 else ((x1 - HAZ_W - 2.0, cy), (-1, 0))
    return ((cx, y0 + HAZ_W + 2.0), (0, 1)) if cy > 0 else ((cx, y1 - HAZ_W - 2.0), (0, -1))


def consoles(area):
    """Every 'console at (x, y)' in the area's parts text."""
    text = json.dumps(area.get("parts", {}))
    return [(float(a), float(b)) for a, b in re.findall(r"console[^(]*\((-?\d+(?:\.\d+)?), (-?\d+(?:\.\d+)?)\)", text)]


# ---- per-area markings (SPEC "Markings per area") -----------------------------------------------------------------

SIGN2 = {c["id"]: tuple(c["uv"]) for c in json.load(open(os.path.join(HERE, "..", "kitbash", "convert", "signs",   # the
         "signs_cells.json"), encoding="utf-8"))["hub_signs_p2"]["cells"]}   # range panel cells (kit_signs2, Concept)
def console_stencils(u, rng):
    """'[E] TARGET DEPLOYMENT' floor stencil at the console's interact zone (ranges.json console.zones, lead
    0.2.152): Concept's floor_e_deploy cell (512 x 112), or the console_header cell until it exists."""
    for z in RANGES["console"].get("zones", []):
        if z["range"] != rng:
            continue
        a = math.radians(z["reads_toward_yaw_deg"])
        cid, h = ("floor_e_deploy", 2.0 * 112 / 512) if "floor_e_deploy" in SIGN2 else ("console_header", 0.25)
        u.rect_quad("kit_signs2", z["stencil_at"][0], z["stencil_at"][1], 2.0, h, (round(math.cos(a), 6),
                    round(math.sin(a), 6)), SIGN2[cid])


RANGES = json.load(open(os.path.join(HERE, "..", "ranges", "ranges.json"), encoding="utf-8"))   # 0.2.152a layout


def gun_range(u, r):
    """0.2.152a (ranges.json): firing line y 80, lane lines downrange, a distance line at each pop-up distance per
    section. The distance boards are the range art's (kitbash/convert/ranges), not standing signs here."""
    G = RANGES["gun_range"]
    x0, x1, y0, y1 = r
    fy = G["firing_line_y"]
    u.line((x0 + HAZ_W, fy), (x1 - HAZ_W, fy), 0.5)                       # firing line
    u.label("FIRING LINE", sum(G["island"]["x"]) / 2, fy + 1.2, 4, 1)      # just downrange, on the island's line
    for sec, ends in (("short", G["sections"]["short"]["mid_berm"]["y"][0]), ("long", 276)):
        sx0, sx1 = G["sections"][sec]["x"]
        for e in sorted({e for l in G["lanes"][sec] for e in l}):
            if x0 + HAZ_W < e < x1 - HAZ_W:                               # lane edges (the outer walls carry the
                u.line((e, fy + 0.25), (e, ends), LINE_W)                 # hazard outline)
        for dist in G["sections"][sec]["popups_m"]:
            y = fy + dist
            u.line((max(sx0, x0 + HAZ_W), y), (min(sx1, x1 - HAZ_W), y), LINE_W)
            u.label(f"{dist} M", max(sx0, x0 + HAZ_W) + 2.5, y + 0.9, 4, 1)
        for n, (a, b) in enumerate(G["lanes"][sec], 1):                 # 0.2.152: the E zone is the whole booth floor
            u.rect_quad("kit_signs2", (a + b) / 2, 77.0, 1.1, 1.1 / 1.28, (0, 1), SIGN2[f"panel_lane_{n}"])   # (lead)
        lane = G["lanes"][sec][len(G["lanes"][sec]) // 2 - 1]
        u.label(sec.upper(), sum(lane) / 2, fy + 2.5, 4, 1)
    console_stencils(u, "gun")
    u.hazard_fill((x0 + HAZ_W, x1 - HAZ_W, 276, 282 - HAZ_W))             # berm strip (inside the outline)


def field_range(u, r):
    """0.2.152a (ranges.json): firing line x 110, lane lines y -36 / 0 / 36 downrange, distance lines 25 / 50 / 100 /
    150 m. The distance boards are the range art's (kitbash/convert/ranges)."""
    V = RANGES["vehicle_range"]
    x0, x1, y0, y1 = r
    fx = V["firing_line_x"]
    u.line((fx, y0 + HAZ_W), (fx, y1 - HAZ_W), 0.5)                       # firing line
    u.label("FIRING LINE", fx + 1.2, -27.0, 4, 1, up=(1, 0))
    for e in sorted({e for l in V["lanes"] for e in l["y"]}):
        if y0 + HAZ_W < e < y1 - HAZ_W:
            u.line((fx + 0.25, e), (V["berm_x"], e), LINE_W)
    for dist in V["distances_m"]:
        x = fx + dist
        u.line((x, y0 + HAZ_W), (x, y1 - HAZ_W), LINE_W)
        u.label(f"{dist} M", x + 0.9, y0 + HAZ_W + 2.5, 4, 1, up=(1, 0))
    console_stencils(u, "vehicle")
    u.hazard_fill((V["berm_x"], x1 - HAZ_W, y0 + HAZ_W, y1 - HAZ_W), along_x=False)  # berm


def enemy_lineup(u, r):
    x0, x1, y0, y1 = r
    for y, name in ((60, "TERMINIDS"), (5, "AUTOMATONS"), (-50, "ILLUMINATE"), (-100, "SPARE")):
        u.line((-74, y), (x0 + HAZ_W, y), LINE_W)
        u.label(name, -74 - 2.5, y + 1.2, 4, 1)
        x = -74.0
        for pitch, count in ((6, 12), (10, 6), (25, 99)):                   # small, medium, giant slots
            for _ in range(count):
                if x - pitch < x0 + HAZ_W + 0.5:
                    break
                u.slot(x - pitch / 2, y - 2.0, 1.0 if pitch < 25 else 2.0)
                x -= pitch


def friendly_lineup(u, r):
    for (yb0, yb1), start, pitch, count, name in (((96, 104), 64, 5.5, 29, "SMALL"), ((110, 126), 61, 12, 14, "MEDIUM"),
                                                  ((132, 172), 65, 40, 4, "LARGE")):
        end = start + pitch * count
        u.line((start, yb0), (end, yb0))
        u.line((end, yb1), (start, yb1))
        for i in range(count + 1):                                         # slot dividers
            x = start + pitch * i
            u.line((x, yb0 + LINE_W / 2), (x, yb1 - LINE_W / 2))
        for i in range(count):
            u.slot(start + pitch * (i + 0.5), (yb0 + yb1) / 2, min(1.0 + pitch / 12, 3.0))
        u.label(name, start + 2.0, yb0 - 0.75, 4, 1)


def poi_grid(u, r, x_first, rows, first_number):
    n = first_number
    for yc in rows:
        for col in range(10):
            cx = x_first + 10 + col * 24
            u.square(cx, yc, 20)
            for sx in (-1, 1):
                for sy in (-1, 1):
                    u.slot(cx + sx * 9.0, yc + sy * 9.0)
            u.label(f"P{n:02d}", cx, yc - 8.0, 4, 1)
            n += 1


def poi_lineup(u, r):
    poi_grid(u, r, -198, (-134, -158, -182), 1)


def poi_lineup_south(u, r):
    poi_grid(u, r, -118, (-222, -246, -270), 31)


def poi_spawn(u, r):
    u.line((114, -145), (126, -145))
    u.line((120, -151), (120, -139))


def particle_room(u, r):
    for i in (-1, 0, 1):
        for j in (-1, 0, 1):
            u.square(-105 + 20 * i, 135 + 20 * j, 6)
    for i in (-1, 0, 1):                                                   # distance ticks between pads
        for j in (-0.5, 0.5):
            u.line((-105 + 20 * i - 1.0, 135 + 20 * j), (-105 + 20 * i + 1.0, 135 + 20 * j))
            u.line((-105 + 20 * j - 0.0, 135 + 20 * i - 1.0), (-105 + 20 * j, 135 + 20 * i + 1.0))


def audio_room(u, r):
    lx, ly = -205.0, 111.0
    u.slot(lx, ly, 3.0)                                                    # listening spot ring
    for dist in (5, 15, 30, 55):
        u.square(lx - dist, ly, 3)
        u.label(f"{dist} M", lx - dist, ly - 2.5, 4, 1)


def nothing(u, r):
    pass


def race_start(u, r):
    x0, x1, y0, y1 = r
    for k in range(4):                                                     # 4 apron boxes, 6 x 10 m
        bx = x0 + 3 + k * 6.5
        u.square(bx + 3, y0 + 8, 6)  # square uses one size; boxes are drawn as 6 m squares stacked twice
        u.square(bx + 3, y0 + 14, 6)


# The ranges' facing edge is the 2 m firing / start step: their big name labels go just inside the long lane.
NAME_SPOT = {"gun_range": ((24.0, 74.0), (0, 1)),             # 0.2.152a: in the ready area (firing line now y 80) "field_range": ((80.0, -40.0), (1, 0)),
             # moved off their return pads (EXTRA_PADS): THANK YOU above the pad, RACE START between pad and boxes
             "thank_you_corner": ((92.0, 196.0), (0, 1)), "race_start": ((185.0, -184.5), (0, -1))}

# Return pads for areas without a console in layout.json (Backend, via the Designer lead, 2026-11-21):
# destination -> (pad centre, arrival point 3 m into the area).
EXTRA_PADS = {"poi_lineup_south": ((0.0, -204.0), (0.0, -211.0)),   # the 8 m aisle, in the gap between plot columns
              "thank_you_corner": ((92.0, 190.0), (92.0, 193.0)),   # just inside the open south side
              "race_start": ((185.0, -179.0), (185.0, -182.0))}     # just inside the north edge

# Hub walls (0.2.151, layout.json "hub_walls"): pads moved clear of the new walls; the thank-you corner's marking unit is
# dropped (the community wall replaces it), its pad stays.
WALLS = LAYOUT.get("hub_walls", {})
PAD_OVERRIDES = WALLS.get("pad_overrides", {})
NO_UNIT = {"thank_you_corner"} if "community_wall" in WALLS else set()

MARKS = {"gun_range": gun_range, "field_range": field_range, "enemy_lineup": enemy_lineup,
         "friendly_lineup": friendly_lineup, "poi_spawn": poi_spawn, "poi_lineup": poi_lineup,
         "poi_lineup_south": poi_lineup_south, "particle_room": particle_room, "audio_room": audio_room,
         "lookout_tower": nothing, "thank_you_corner": nothing, "race_start": race_start}


# ---- glb writing -------------------------------------------------------------------------------------------------

def to_gltf(x, y, z):
    return (x, z, -y)


EMISSIVE = {}  # material -> emissiveFactor (make_hub_walls_glb.py's hub_light)


def write_glb(path, unit, normals=None):
    blob = bytearray()
    views, accessors, primitives, materials = [], [], [], []

    def add_view(data, target):
        while len(blob) % 4:
            blob.append(0)
        views.append({"buffer": 0, "byteOffset": len(blob), "byteLength": len(data), "target": target})
        blob.extend(data)
        return len(views) - 1

    tris = 0
    for name, quads in unit.prims.items():
        pos, nrm, uv, idx = [], [], [], []
        for corners, uvs in quads:
            base = len(pos)
            a, b, c = corners[0], corners[1], corners[2]
            e1 = [b[i] - a[i] for i in range(3)]
            e2 = [c[i] - a[i] for i in range(3)]
            n = (e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0])
            ln = math.sqrt(sum(x * x for x in n)) or 1.0
            n = tuple(x / ln for x in n)
            if all(abs(p[2]) < 0.01 for p in corners):  # ground marks must face up
                assert n[2] > 0.99, ("flat quad not facing up", name, corners)
            pos += [to_gltf(*p) for p in corners]
            nrm += [to_gltf(*n)] * 4
            uv += uvs
            idx += [base, base + 1, base + 2, base, base + 2, base + 3]
        assert len(pos) < 65536, name
        tris += len(idx) // 3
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
        materials.append({"name": name, "pbrMetallicRoughness": {"baseColorFactor": PLACEHOLDER.get(name, [0.5] * 3)
                                                                   + [1.0], "metallicFactor": 0.05,
                                                                   "roughnessFactor": 0.8}})
        if name in EMISSIVE:
            materials[-1]["emissiveFactor"] = EMISSIVE[name]
    while len(blob) % 4:
        blob.append(0)
    gltf = {"asset": {"version": "2.0", "generator": "riggs.dev-section make_hub_shell.py"},
            "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"name": "body", "mesh": 0}],
            "meshes": [{"name": os.path.splitext(os.path.basename(path))[0], "primitives": primitives}],
            "materials": materials, "buffers": [{"byteLength": len(blob)}], "bufferViews": views,
            "accessors": accessors}
    js = json.dumps(gltf, separators=(",", ":")).encode()
    js += b" " * (-len(js) % 4)
    glb = struct.pack("<III", 0x46546C67, 2, 12 + 8 + len(js) + 8 + len(blob))
    glb += struct.pack("<II", len(js), 0x4E4F534A) + js + struct.pack("<II", len(blob), 0x004E4942) + bytes(blob)
    with open(path, "wb") as f:
        f.write(glb)
    return len(glb), tris, [m["name"] for m in materials]


PLACEHOLDER = {"hub_hazard": [0.91, 0.73, 0.14], "hub_line": [0.9, 0.89, 0.87], "hub_slot": [0.9, 0.9, 0.9],
               "hub_labels": [0.17, 0.17, 0.18], "hub_plots": [0.17, 0.17, 0.18], "hub_pad_teleport": [0.12, 0.65, 0.63],
               "hub_pad_return": [0.12, 0.65, 0.63], "hub_board": [0.15, 0.15, 0.16], "hub_steel": [0.12, 0.12, 0.13]}


def teleporter():
    cx, cy = LAYOUT["teleporter"]["console"]
    u = Unit((cx, cy))
    # pad text reads for a player arriving from the north, facing south toward the board (as the lobby pads)
    u.rect_quad("hub_pad_teleport", cx, cy, 4, 4, up=(0, -1))
    # console post 0.4 x 0.4 x 1.1 m just south of the pad
    px, py, h = cx, cy - 2.0 - 0.2, 1.1
    corners = [(px - 0.2, py - 0.2), (px + 0.2, py - 0.2), (px + 0.2, py + 0.2), (px - 0.2, py + 0.2)]
    for k in range(4):
        u.box_side("hub_steel", corners[k], corners[(k + 1) % 4], 0.0, h)
    u.quad("hub_steel", corners, [(0, 1), (1, 1), (1, 0), (0, 0)], z=h)
    # destination board: 6 x 4 m face, bottom at 1 m, 0.1 m thick, 3 m south of the pad, facing north (+y)
    by = cy - 2.0 - 3.0
    bx0, bx1, bz0, bz1, t = cx - 3.0, cx + 3.0, 1.0, 5.0, 0.1
    u.box_side("hub_board", (bx1, by), (bx0, by), bz0, bz1)               # front, facing +y
    u.box_side("hub_steel", (bx0, by - t), (bx1, by - t), bz0, bz1)       # back, facing -y
    u.box_side("hub_steel", (bx0, by), (bx0, by - t), bz0, bz1)           # west end
    u.box_side("hub_steel", (bx1, by - t), (bx1, by), bz0, bz1)           # east end
    u.quad("hub_steel", [(bx0, by - t), (bx1, by - t), (bx1, by), (bx0, by)], [(0, 1), (1, 1), (1, 0), (0, 0)], z=bz1)
    u.prims["hub_steel"].append(([(bx0 - cx, by - cy, bz0), (bx1 - cx, by - cy, bz0), (bx1 - cx, by - t - cy, bz0),
                                  (bx0 - cx, by - t - cy, bz0)], [(0, 1), (1, 1), (1, 0), (0, 0)]))  # underside
    for sx in (bx0 + 0.15, bx1 - 0.15):                                    # two 0.3 m posts behind the face
        pc = [(sx - 0.15, by - t - 0.3), (sx + 0.15, by - t - 0.3), (sx + 0.15, by - t), (sx - 0.15, by - t)]
        for k in range(4):
            u.box_side("hub_steel", pc[k], pc[(k + 1) % 4], 0.0, bz1)
        u.quad("hub_steel", pc, [(0, 1), (1, 1), (1, 0), (0, 0)], z=bz1)
    u.label("TELEPORT", cx, cy + 2.0 + 0.9, 4, 1, up=(0, -1))
    return u, {"x0": cx - 3.15, "x1": cx + 3.15, "y0": by - t - 0.3, "y1": cy + 3.4}


def pad_yaw(tx, ty):
    """Yaw (deg, counter-clockwise about +z) that turns the pad's text top (+y at yaw 0) to point along (tx, ty): the
    text then reads upright for a player walking to the pad along that direction (from the side they arrive from):
    hub areas: from the console out toward the platform; extra pads: from the arrival point to the pad; biomes: from
    the biome back toward the hub."""
    return round(math.degrees(math.atan2(-tx, ty)), 3)


def return_pads():
    out = []
    for name, area in LAYOUT["hub_areas"].items():
        cons = consoles(area)
        if not cons:
            continue
        x, y = cons[0]
        d = math.hypot(x, y) or 1.0
        x0, x1, y0, y1 = area["rect"]
        off = 4.0  # SPEC: 4 m toward the open side; then further until the 3 x 3 m pad clears the area (0.5 m margin)
        while True:
            px, py = x - off * x / d, y - off * y / d
            if px + 1.5 + 0.5 <= x0 or px - 1.5 - 0.5 >= x1 or py + 1.5 + 0.5 <= y0 or py - 1.5 - 0.5 >= y1:
                break
            off += 0.5
        pad = {"destination": name, "console": [x, y], "pad": [round(px, 3), round(py, 3)],
               "offset_m": off, "yaw_deg": pad_yaw(-x / d, -y / d),
               "rule": "from the console toward the platform centre (the side players arrive from): 4 m, or "
                       "further until the 3 x 3 m pad lies outside the area rect with a 0.5 m margin"}
        if name in PAD_OVERRIDES:
            o = PAD_OVERRIDES[name]
            pad.update({"pad": o["pad"], "yaw_deg": o["yaw_deg"], "offset_m": None,
                        "rule": "hub_walls.pad_overrides: " + o.get("why", "moved for the walls")})
        out.append(pad)
    for name, (pad, arrival) in EXTRA_PADS.items():
        rule = "no console in layout.json: pad and arrival point given by Backend (via the lead)"
        if name in PAD_OVERRIDES:
            o = PAD_OVERRIDES[name]
            pad, arrival, rule = o["pad"], o["arrival"], "hub_walls.pad_overrides (moved for the walls)"
        ax, ay = pad[0] - arrival[0], pad[1] - arrival[1]
        out.append({"destination": name, "console": None, "pad": list(pad), "arrival": list(arrival),
                    "yaw_deg": pad_yaw(ax, ay), "rule": rule})
    for b in LAYOUT["biomes"]:
        tx, ty = b["teleport_target"]
        out.append({"destination": f"biome {b['compass']} {b['name']}", "console": b.get("console"),
                    "pad": b["teleport_target"], "yaw_deg": pad_yaw(-tx, -ty), "rule": "the biome's teleport_target"})
    return out


if __name__ == "__main__":
    units = []
    for name, area in LAYOUT["hub_areas"].items():
        if name in NO_UNIT:
            stale = os.path.join(HERE, f"hub_{name}.glb")
            if os.path.exists(stale):
                os.remove(stale)
            continue
        r = area["rect"]
        u = Unit(((r[0] + r[1]) / 2, (r[2] + r[3]) / 2), name)
        u.hazard_outline(r)
        (lx, ly), up = NAME_SPOT.get(name) or facing_edge(r)
        u.label(AREA_LABEL[name], lx, ly, 12, 3, up)
        MARKS[name](u, r)
        size, tris, mats = write_glb(os.path.join(HERE, f"hub_{name}.glb"), u)
        units.append({"unit": f"riggs/dev_section/hub/{name}", "glb": f"hub_{name}.glb",
                      "origin": [u.ox, u.oy, 0.015], "yaw_deg": 0,
                      "footprint": {"x0": r[0], "x1": r[1], "y0": r[2], "y1": r[3]},
                      "materials": mats, "triangles": tris, "bytes": size,
                      "signs": SIGNS.get(name, [])})
        print(f"{name:18s} {tris:6d} tris {size:8d} B {mats}")
    u, fp = teleporter()
    size, tris, mats = write_glb(os.path.join(HERE, "hub_teleporter.glb"), u)
    units.append({"unit": "riggs/dev_section/hub/teleporter", "glb": "hub_teleporter.glb",
                  "origin": [u.ox, u.oy, 0.015], "yaw_deg": 0, "footprint": fp, "materials": mats,
                  "triangles": tris, "bytes": size})
    print(f"{'teleporter':18s} {tris:6d} tris {size:8d} B {mats}")
    r = Unit((0.0, 0.0))
    r.rect_quad("hub_pad_return", 0, 0, 3, 3)
    size, tris, mats = write_glb(os.path.join(HERE, "hub_return_pad.glb"), r)
    print(f"{'return_pad':18s} {tris:6d} tris {size:8d} B {mats}")
    pads = return_pads()
    with open(os.path.join(HERE, "hub_units.json"), "w", encoding="utf-8") as f:
        json.dump({"frame": "platform coordinates, x east, y north, metres; origin = rect centre, z = 1.5 cm above "
                            "the ground (top face at local z 0); yaw 0; no physics",
                   "label_cells": CELL_SOURCE, "units": units,
                   "return_pad": {"unit": "riggs/dev_section/hub/return_pad", "glb": "hub_return_pad.glb",
                                  "size_m": [3, 3], "materials": mats, "placements": "return_pads.json (pad + yaw_deg)"}}, f, indent=1)
    # return_pads.json is FROZEN (Backend's v0.2.151f input; lead 2026-11-21): this script never writes it again (a
    # re-run moved friendly_lineup / audio_room). It only reports where its own computed pads would differ.
    frozen = {p["destination"]: p for p in json.load(open(os.path.join(HERE, "return_pads.json"), encoding="utf-8"))["pads"]}
    for p in pads:
        f_ = frozen.get(p["destination"])
        if f_ is None or [round(v, 3) for v in f_["pad"]] != [round(v, 3) for v in p["pad"]]:
            print("RETURN PAD differs from the frozen return_pads.json (not written):", p["destination"],
                  f_ and f_["pad"], "->", p["pad"])
    print(len(pads), "return pads computed (return_pads.json untouched);", "label cells:", CELL_SOURCE)
    if MISSING_LABELS:
        print("LABELS NOT IN THE ATLAS:", sorted(MISSING_LABELS))
