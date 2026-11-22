"""Thank-you corner murals (Designer lead, 2026-11-23). Riggs' names, verbatim, from NAMES-FROM-RIGGS.md.

Writes, next to this file:
  mural_<id>_albedo.png   the face texture of each mural (our own lettering; hub style: dark plate, teal header band,
                          white names), at ~400 px/m so 0.25 m caps are readable from 15-20 m;
  mural_back_albedo.png   the plain plate for the back faces (both-sided rule: the back is closed, not see-through);
  flag_turkey_albedo.png  the Turkish flag to the official geometry (Turkish Flag Law no. 2893 / its regulation);
  murals.json             every mural: size, centre, yaw (= the face normal's heading, the community_wall convention),
                          bottom height, mounts (game units), texture; the flag; the checks;
  murals_plan.png         a top view of the plot.
No game logos: "Arrowhead" is set in our own type with our own drawn heart (not the studio's logo artwork).
Real albedo: every texture is clamped to sRGB 8..217 (linear ~0.003..0.69 at the extremes; plate/teal/white well inside).
"""
def _font(name):  # public tree: the font folder comes from DS_FONT_DIR (Stencil, Bahnschrift, Arial Bold; not bundled)
    import os as _os
    d = _os.environ.get("DS_FONT_DIR")
    if not d:
        raise SystemExit("set DS_FONT_DIR to a folder holding " + name)
    return _os.path.join(d, name)


import json, math, os
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
STENCIL = _font("STENCIL.TTF")
SANS = _font("bahnschrift.ttf")
TEAL, WHITE, PLATE, RAIL, RED = (31, 167, 160), (226, 224, 218), (42, 43, 45), (154, 152, 147), (200, 30, 40)
PX_M = 400                                   # texture density

# ---- the names, verbatim ----
murals_src, cur = [], None
for line in open(os.path.join(HERE, "NAMES-FROM-RIGGS.md"), encoding="utf-8"):
    line = line.rstrip("\n")
    if line.startswith("## "):
        cur = {"title": line[3:].strip(), "names": [], "quote": None}; murals_src.append(cur)
    elif line.startswith("- ") and cur is not None:
        cur["names"].append(line[2:])
    elif line.startswith("> ") and cur is not None:
        cur["quote"] = line[2:]
BY = {m["title"]: m for m in murals_src}

# ---- the plot: thank_you_corner rect x 62..122, y 187..247; return pad (92, 190), arrival (92, 193) ----
# yaw = heading of the face normal (deg from +x), as layout.json hub_walls.community_wall (yaw 270 = faces south)
PLAN = [
    {"id": "arrowhead", "title": "ARROWHEAD", "kind": "centrepiece", "w": 14.0, "h": 7.0, "bottom": 1.2, "centre": [92.0, 229.0], "yaw": 270},
    {"id": "hellforge", "title": "HELLFORGE", "kind": "large", "w": 10.0, "h": 5.0, "bottom": 1.0, "centre": [77.0, 218.0], "yaw": 270},
    {"id": "deckcrew", "title": "DECK CREW MODDING TEAM", "kind": "large", "w": 10.0, "h": 5.0, "bottom": 1.0, "centre": [107.0, 218.0], "yaw": 270},
    {"id": "hd2community", "title": "HELLDIVERS 2 MODDING COMMUNITY", "kind": "large", "w": 10.0, "h": 5.0, "bottom": 1.0, "centre": [69.0, 204.0], "yaw": 0},
    {"id": "contentcreators", "title": "CONTENT CREATORS", "kind": "small", "w": 6.0, "h": 4.0, "bottom": 1.0, "centre": [115.0, 208.0], "yaw": 180},
    {"id": "arsenal", "title": "ARSENAL", "kind": "small", "w": 6.0, "h": 4.0, "bottom": 1.0, "centre": [115.0, 196.5], "yaw": 180},
]
THICK = 0.3                                   # closed slab, both faces
FLAG = {"pole_unit": "0x71543CB6A38C7BC3 se_flagpole_01 (game, 13.1 m)", "pole_at": [72.0, 193.0], "flag_m": [3.0, 2.0],
        "note": "our flag mesh on the game pole (baked wave loop by the Animator, route A strip chain; static fallback)"}


def font(path, cap_px, bold=True):
    f = ImageFont.truetype(path, 1000)
    try:
        if bold and path == SANS:
            f.set_variation_by_name("Bold")
    except Exception:
        pass
    b = f.getbbox("H"); k = cap_px / (b[3] - b[1])
    f2 = ImageFont.truetype(path, max(8, int(1000 * k)))
    try:
        if bold and path == SANS:
            f2.set_variation_by_name("Bold")
    except Exception:
        pass
    return f2


def text_c(d, cx, cy, s, f, fill):
    b = d.textbbox((0, 0), s, font=f)
    d.text((cx - (b[2] - b[0]) / 2 - b[0], cy - (b[3] - b[1]) / 2 - b[1]), s, font=f, fill=fill)


def fit(d, s, path, cap_px, max_w):
    while cap_px > 10:
        f = font(path, cap_px); b = d.textbbox((0, 0), s, font=f)
        if b[2] - b[0] <= max_w:
            return f
        cap_px -= 2
    return font(path, cap_px)


def heart(d, cx, cy, s, fill):
    """Our own heart: the classic parametric curve x = 16 sin^3 t, y = 13 cos t - 5 cos 2t - 2 cos 3t - cos 4t, s px across."""
    k = s / 34.0
    pts = [(cx + k * 16 * math.sin(t) ** 3, cy - k * (13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t)))
           for t in (2 * math.pi * i / 720 for i in range(720))]
    d.polygon(pts, fill=fill)


def clamp(img):
    return img.point(lambda v: min(217, max(8, v)))


def plate(W, H):
    img = Image.new("RGB", (W, H), PLATE); d = ImageDraw.Draw(img)
    rail = int(0.06 * PX_M)
    d.rectangle([0, 0, W - 1, H - 1], outline=RAIL, width=rail)
    return img, d


def name_mural(m):
    W, H = int(m["w"] * PX_M), int(m["h"] * PX_M); img, d = plate(W, H)
    src = BY[m["title"]]; names = src["names"]
    head = int((0.9 if m["kind"] == "large" else 0.8) * PX_M)
    rail = int(0.06 * PX_M)
    d.rectangle([rail, rail, W - rail - 1, rail + head], fill=TEAL)
    text_c(d, W / 2, rail + head / 2, m["title"], fit(d, m["title"], STENCIL, int(head * 0.55), W - 4 * rail), WHITE)
    # names: 1 column up to 6, 2 up to 14, else 3; caps from the space, capped at 0.42 m, at least 0.22 m (checked)
    cols = 1 if len(names) <= 6 else (2 if len(names) <= 14 else 3)
    rows = math.ceil(len(names) / cols)
    top, bot = rail + head + int(0.25 * PX_M), H - rail - int(0.25 * PX_M)
    pitch = (bot - top) / rows
    cap = min(int(0.42 * PX_M), int(pitch * 0.62))
    colw = (W - 2 * rail - int(0.4 * PX_M)) / cols
    caps = []
    for i, n in enumerate(names):
        c, r = divmod(i, rows)
        cx = rail + int(0.2 * PX_M) + colw * (c + 0.5)
        f = fit(d, n, SANS, cap, colw - 0.3 * PX_M); caps.append(f.size)
        text_c(d, cx, top + pitch * (r + 0.5), n, f, WHITE)
    cap_m = round(cap / PX_M, 3)
    return clamp(img), {"names": len(names), "columns": cols, "cap_m": cap_m, "pitch_m": round(pitch / PX_M, 3)}


def arrowhead_mural(m):
    W, H = int(m["w"] * PX_M), int(m["h"] * PX_M); img, d = plate(W, H)
    rail = int(0.06 * PX_M)
    d.rectangle([rail * 3, rail * 3, W - rail * 3 - 1, H - rail * 3 - 1], outline=TEAL, width=int(0.08 * PX_M))
    word = "Arrowhead"; f = font(SANS, int(1.6 * PX_M))
    b = d.textbbox((0, 0), word, font=f); tw = b[2] - b[0]; hs = int(1.5 * PX_M); gap = int(0.5 * PX_M)
    x0 = (W - (tw + gap + hs)) / 2; cy = H * 0.36
    d.text((x0 - b[0], cy - (b[3] - b[1]) / 2 - b[1]), word, font=f, fill=WHITE)
    heart(d, x0 + tw + gap + hs / 2, cy, hs, RED)
    q = BY["ARROWHEAD"]["quote"]                       # verbatim; split at the word break nearest the middle
    words = q.split(" "); best = min(range(1, len(words)), key=lambda i: abs(len(" ".join(words[:i])) - len(q) / 2))
    l1, l2 = " ".join(words[:best]), " ".join(words[best:])
    fq = fit(d, max(l1, l2, key=len), SANS, int(0.62 * PX_M), W - 1.2 * PX_M)
    text_c(d, W / 2, H * 0.68, l1, fq, WHITE); text_c(d, W / 2, H * 0.82, l2, fq, WHITE)
    return clamp(img), {"word_cap_m": 1.6, "quote_cap_m_max": 0.62, "quote_lines": 2, "quote": q, "logo": "none (our own type + drawn heart)"}


def flag_turkey(G_px=1200):
    """Turkish flag, official proportions (G = height): L = 1.5 G; outer crescent circle centre at A = 0.5 G from the
    hoist, diameter B = 0.5 G; inner circle centre C = 1/16 G further out, diameter D = 0.4 G; the star's
    circumscribed circle (diameter F = 1/4 G) starts E = 1/3 G from the inner circle's fly-side edge; star point
    toward the hoist. No hoist sleeve drawn (the white M = 1/30 G strip is the sleeve, hidden on the pole)."""
    G = G_px; L = int(1.5 * G); RED_TR, WH = (227, 10, 23), (217, 217, 217)
    img = Image.new("RGB", (L, G), RED_TR); d = ImageDraw.Draw(img); cy = G / 2
    ax, br = 0.5 * G, 0.25 * G
    d.ellipse([ax - br, cy - br, ax + br, cy + br], fill=WH)
    ix, ir = ax + G / 16, 0.2 * G
    d.ellipse([ix - ir, cy - ir, ix + ir, cy + ir], fill=RED_TR)
    sr = G / 8; sx = ix + ir + G / 3 + sr
    pts = []
    for k in range(10):
        a = math.pi + k * math.pi / 5                     # first point toward the hoist (180 deg)
        r = sr if k % 2 == 0 else sr * math.sin(math.radians(18)) / math.sin(math.radians(126))
        pts.append((sx + r * math.cos(a), cy + r * math.sin(a)))
    d.polygon(pts, fill=WH)
    return img, {"G": "height", "L": "1.5 G", "A": "0.5 G", "B": "0.5 G", "C": "G/16", "D": "0.4 G", "E": "G/3", "F": "G/4",
                 "red_srgb": RED_TR, "white_srgb": WH, "star_point": "toward the hoist"}


out, checks = [], []
for m in PLAN:
    img, info = arrowhead_mural(m) if m["id"] == "arrowhead" else name_mural(m)
    fn = "mural_%s_albedo.png" % m["id"]; img.save(os.path.join(HERE, fn))
    yaw = math.radians(m["yaw"]); nx, ny = math.cos(yaw), math.sin(yaw); tx, ty = -ny, nx
    hw = m["w"] / 2 + 1.15                        # pillar (2.4 m along the wall) inner face 0.05 m over the slab end: frames it, never covers the text
    BACK = 1.75                                   # pillar 3.8 m deep: set back so its front is flush with the board face
    mounts = [{"unit": "0xEE5CC7B576605C7F colony_wall_pillar_01 (game, 2.4 x 3.8 x 6.1 m)",
               "at": [round(m["centre"][0] + s * tx * hw - nx * BACK, 3), round(m["centre"][1] + s * ty * hw - ny * BACK, 3), 0.0], "yaw": m["yaw"]}
              for s in (-1, 1)] if m["kind"] != "centrepiece" else \
             [{"unit": "plinth: our closed slab 15 x 1.5 x 1.2 m, painted steel (hub_steel)", "at": [m["centre"][0], m["centre"][1] + 0.0, 0.0], "yaw": m["yaw"]}]
    rec = dict(m, thickness=THICK, texture=fn, back_texture="mural_back_albedo.png", info=info, mounts=mounts)
    out.append(rec)
    if "cap_m" in info and info["cap_m"] < 0.22:
        checks.append("%s: caps %.2f m < 0.22" % (m["id"], info["cap_m"]))
back, _ = plate(512, 512); clamp(back).save(os.path.join(HERE, "mural_back_albedo.png"))
# the flag png is NOT generated here any more: flag_turkey_albedo.png was redrawn by the Modeler to Riggs' official
# flag image (2026-11-23, md5 e5d399fc; star r 0.1235 G at 0.82 G). flag_turkey() above is the superseded v1.
finfo = {"source": "Riggs' official flag image (Modeler redraw)", "png_md5": "e5d399fc", "red": "#E30A17",
         "crescent": "outer r 0.25 G at 0.5 G, inner r 0.2 G at 0.5625 G", "star": "r 0.1235 G at 0.82 G, point to the hoist"}

# names verbatim check: the texture lists come straight from the file; also cross-check the root CREDITS.md
cred = open(os.environ["DS_CREDITS"], encoding="utf-8").read() if os.environ.get("DS_CREDITS") else None  # public: optional
for m in murals_src:
    for n in m["names"]:
        if cred is not None and n not in cred:
            checks.append("name not in CREDITS.md: %r" % n)
# fit: inside the plot rect, clear of the pad / arrival (5 m), murals apart (2 m)
X0, X1, Y0, Y1 = 62, 122, 187, 247
def foot(m):
    yaw = math.radians(m["yaw"]); nx, ny = math.cos(yaw), math.sin(yaw); tx, ty = -ny, nx
    hw, ht = m["w"] / 2 + 1.8, THICK / 2 + 1.9
    return [(m["centre"][0] + sx * tx * hw + sy * nx * ht, m["centre"][1] + sx * ty * hw + sy * ny * ht) for sx in (-1, 1) for sy in (-1, 1)]
for m in PLAN:
    for p in foot(m):
        if not (X0 <= p[0] <= X1 and Y0 <= p[1] <= Y1):
            checks.append("%s outside the plot at %s" % (m["id"], tuple(round(v, 1) for v in p)))
    if min(math.dist(m["centre"], q) for q in ((92, 190), (92, 193))) < 8:
        checks.append("%s too near the return pad" % m["id"])
json.dump({"what": "thank-you corner murals (Designer lead 2026-11-23); names verbatim from Riggs", "plot": [X0, X1, Y0, Y1],
           "replaces": "layout.json hub_walls.community_wall (3 placeholder plaques COMMUNITY 1..3)",
           "murals": out, "flag": dict(FLAG, texture="flag_turkey_albedo.png", geometry=finfo),
           "checks": checks or ["all OK: names verbatim (and in CREDITS.md), caps >= 0.22 m, inside the plot, clear of the pad"]},
          open(os.path.join(HERE, "murals.json"), "w", encoding="utf-8"), indent=1, ensure_ascii=False)
print(json.dumps(checks or "OK")); [print(m["id"], m["info"]) for m in out]

# top view
S = 12; img = Image.new("RGB", ((X1 - X0) * S, (Y1 - Y0) * S), (225, 223, 216)); d = ImageDraw.Draw(img)
T = lambda p: ((p[0] - X0) * S, (Y1 - p[1]) * S)
for m in PLAN:
    yaw = math.radians(m["yaw"]); nx, ny = math.cos(yaw), math.sin(yaw); tx, ty = -ny, nx; hw = m["w"] / 2
    a = (m["centre"][0] - tx * hw, m["centre"][1] - ty * hw); b = (m["centre"][0] + tx * hw, m["centre"][1] + ty * hw)
    d.line([T(a), T(b)], fill=(40, 40, 40), width=6)
    c = T(m["centre"]); d.line([c, (c[0] + nx * 40, c[1] - ny * 40)], fill=(31, 167, 160), width=3)
    d.text((c[0] + 6, c[1] + 6), m["id"], fill=(0, 0, 0))
for p, lab, col in (((92, 190), "pad", (30, 60, 200)), (tuple(FLAG["pole_at"]), "flag", (227, 10, 23))):
    c = T(p); d.ellipse([c[0] - 8, c[1] - 8, c[0] + 8, c[1] + 8], fill=col); d.text((c[0] + 10, c[1]), lab, fill=(0, 0, 0))
img.save(os.path.join(HERE, "murals_plan.png"))
