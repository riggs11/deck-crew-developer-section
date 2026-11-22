"""Texturer: kit_wear decal atlas (WORLD-BUILDING.md, Level Design + lead, 2026-11-21). Our own procedural art.

Alpha-clip copy of m_barbwire_01 0x23AF75943ED7A675 (same layout as kit_camonet; channel order a GUESS from the slot
names, verify in game):
  kit_wear_basecolormetal_512.png   BaseColorMetalMap   RGB = albedo (sRGB), A = metal 0            -> bc3
  kit_wear_opacity_512.png          OpacityClipMap      mask (white = decal) in all 4 channels      -> bc4
  kit_wear_normalxyaorough_64.png   NormalXyAoRoughMap  FLAT: normal (0, 0), AO 1, roughness 0.75   -> bc3
OpacityThreshold 0.5: a hard clip, so stains get ragged noise edges (no soft fades). Outside each shape the albedo is
the dilated shape colour (no dark fringe in the mips). Grounded and worn, desaturated; hazard yellow / red only on
safety marks. The sector map is our own invented terrain (no real place).
Layout: 512 px; rows 0-160 are three strips that tile left / right (tyre track, cable run, worn-path dust); below is a
64 px grid (8 x 5 units, y 160-480): 2 x 2 cells for the big decals, 1 x 1 for the small ones. Cell table (px / uv,
glTF top-left origin): kit_wear_cells.json. Decal size in the world is the Modeler's (quad size per vignette).
Usage: OPENBLAS_NUM_THREADS=1 python -I make_wear_atlas.py
"""
def _font(name):  # public tree: the font folder comes from DS_FONT_DIR (Stencil, Bahnschrift, Arial Bold; not bundled)
    import os as _os
    d = _os.environ.get("DS_FONT_DIR")
    if not d:
        raise SystemExit("set DS_FONT_DIR to a folder holding " + name)
    return _os.path.join(d, name)


import json
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "textures")
N, SS = 512, 4
B = N * SS                                              # 2048 drawing canvas
RNG = np.random.default_rng(20261121)
STENCIL = _font("STENCIL.TTF")
hexc = lambda s: np.array([int(s[i:i + 2], 16) for i in (1, 3, 5)], np.float32) / 255

col = np.zeros((B, B, 3), np.float32)
alpha = np.zeros((B, B), np.float32)
cells = []


def noise(h, w, scale, seed_shift=0):
    """Smooth noise in 0..1 (gaussian-blurred white noise), scale = blur radius in canvas px."""
    n = RNG.random((h, w)).astype(np.float32)
    im = Image.fromarray(np.uint8(n * 255)).filter(ImageFilter.GaussianBlur(scale))
    a = np.asarray(im, np.float32)
    return (a - a.min()) / max(a.max() - a.min(), 1)


def put(box, mask, rgb, shade=None):
    """Composite a 0..1 mask (cell-sized, canvas px) with colour rgb (+ optional per-pixel shade) into the canvas."""
    x0, y0, x1, y1 = box
    m = mask.astype(np.float32)
    c = np.broadcast_to(rgb, m.shape + (3,)).copy()
    if shade is not None:
        c *= shade[..., None]
    sub = col[y0:y1, x0:x1]
    sub[:] = sub * (1 - m[..., None]) + c * m[..., None]
    alpha[y0:y1, x0:x1] = np.maximum(alpha[y0:y1, x0:x1], m)


def cell(name, x, y, w, h, tiling=False, note=""):
    """Register a cell in final px; returns its canvas box and size."""
    cells.append({"cell": len(cells), "name": name, "px": [x, y, x + w, y + h],
                  "uv": [x / N, y / N, (x + w) / N, (y + h) / N], "tiling_u": tiling, "note": note})
    return (x * SS, y * SS, (x + w) * SS, (y + h) * SS), w * SS, h * SS


def draw(w, h):
    im = Image.new("L", (w, h), 0)
    return im, ImageDraw.Draw(im)


def arr(im):
    return np.asarray(im, np.float32) / 255


def ragged(m, w, h, amount=0.35, scale=6):
    """Hard-clip-friendly ragged edge: blur the shape, perturb by noise, threshold."""
    soft = arr(Image.fromarray(np.uint8(m * 255)).filter(ImageFilter.GaussianBlur(scale)))
    return (soft + (noise(h, w, scale) - 0.5) * amount > 0.5).astype(np.float32)


# ------------------------------------------------------------------ tiling strips (u wraps: periods divide 512 px)
box, w, h = cell("tyre_track", 0, 0, 512, 64, True, "two tread bands, 8 cm chevron pitch at 1 tile = 4 m")
im, d = draw(w, h)
for band_y in (int(h * 0.12), int(h * 0.58)):
    bh = int(h * 0.30)
    for i in range(0, w, 64):                           # 32 chevrons per tile (64 canvas px each)
        d.polygon([(i, band_y), (i + 40, band_y + bh // 2), (i, band_y + bh), (i + 22, band_y + bh),
                   (i + 62, band_y + bh // 2), (i + 22, band_y)], fill=255)
m = arr(im) * (noise(h, w, 10) > 0.25)                 # worn: patchy
put(box, m, hexc("#2B2722"), 0.85 + 0.3 * noise(h, w, 30))

box, w, h = cell("cable_run", 0, 64, 512, 32, True, "two cables, gentle wave, period 128 px")
im, d = draw(w, h)
for k, (amp, ph, off) in enumerate(((10, 0.0, 0.38), (8, 1.7, 0.66))):
    pts = [(x, h * off + amp * math.sin(2 * math.pi * x / 512 + ph)) for x in range(0, w + 1, 4)]
    d.line(pts, fill=255, width=14 - 3 * k)
put(box, arr(im), hexc("#151515"), 0.9 + 0.2 * noise(h, w, 4))

box, w, h = cell("worn_path", 0, 96, 512, 64, True, "dusty worn band; tiles left / right")
yy = np.linspace(-1, 1, h)[:, None]
n = np.roll(noise(h, w, 18), 0, 1)
n = (n + np.roll(n, w // 2, 1)) / 2                     # soften the wrap seam
m = ((1 - yy ** 2) * 0.9 + (n - 0.5) * 0.9 > 0.45).astype(np.float32)
put(box, m, hexc("#9C8F74"), 0.9 + 0.2 * noise(h, w, 8))

# ------------------------------------------------------------------ grid cells (64 px units from y 160)
U, Y0 = 64, 160
g = lambda cx, cy, cw=1, ch=1: (cx * U, Y0 + cy * U, cw * U, ch * U)


def blob(w, h, r=0.42, lobes=5, seed_scale=1.0):
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    cx, cy = w / 2, h / 2
    ang = np.arctan2(yy - cy, xx - cx)
    rad = np.hypot((xx - cx) / w, (yy - cy) / h)
    wob = sum(RNG.uniform(0.03, 0.08) * np.cos(k * ang + RNG.uniform(0, 6.3)) for k in range(2, 2 + lobes))
    return (rad < r * seed_scale + wob).astype(np.float32), rad


box, w, h = cell("oil_puddle", *g(0, 0, 2, 2), note="dark puddle with a dull rim")
m, rad = blob(w, h, 0.40)
m = ragged(m, w, h, 0.3, 5)
put(box, m, hexc("#16140F"), 0.8 + 0.5 * np.clip(rad / 0.45, 0, 1) + 0.15 * noise(h, w, 20))

box, w, h = cell("scorch_crater", *g(2, 0, 2, 2), note="soot ring around a dark pit")
m, rad = blob(w, h, 0.46, 6)
m = ragged(m, w, h, 0.5, 10) * (noise(h, w, 12) > 0.2 + 0.6 * np.clip(rad / 0.5, 0, 1) ** 2)
put(box, m, hexc("#1B1814"), 0.6 + 1.2 * np.clip(rad / 0.5, 0, 1) + 0.2 * noise(h, w, 14))

box, w, h = cell("scorch_fan", *g(4, 0, 2, 2), note="blast fan, origin at the cell bottom")
yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
ang = np.arctan2(xx - w / 2, h - yy)
rad = np.hypot(xx - w / 2, h - yy) / h
m = ((np.abs(ang) < 0.55 + 0.15 * (noise(h, w, 20) - 0.5)) & (rad < 0.95)).astype(np.float32)
m *= noise(h, w, 10) > 0.15 + 0.7 * rad ** 2
put(box, m, hexc("#1E1A16"), 0.7 + 0.9 * rad + 0.2 * noise(h, w, 10))

box, w, h = cell("acid_burn", *g(6, 0, 2, 2), note="Terminid acid: sickly etch with a dark rim")
m, rad = blob(w, h, 0.38, 6)
m = ragged(m, w, h, 0.5, 8)
rim = np.clip(1 - np.abs(rad - 0.33) / 0.06, 0, 1)
shade = 0.85 + 0.3 * noise(h, w, 9)
put(box, m, hexc("#6A6B45"), shade * (1 - 0.55 * rim))

box, w, h = cell("sector_map", *g(0, 2, 2, 2), note="our own invented terrain: grid, contours, red string pins")
yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
paper = np.ones((h, w), np.float32)
put(box, paper * (np.minimum(np.minimum(xx, w - 1 - xx), np.minimum(yy, h - 1 - yy)) > 6), hexc("#C9BC98"),
    0.9 + 0.15 * noise(h, w, 30))
hgt = noise(h, w, 40)
cont = (np.abs(((hgt * 9) % 1) - 0.5) < 0.06).astype(np.float32)
grid = ((xx % 64 < 3) | (yy % 64 < 3)).astype(np.float32)
put(box, np.clip(cont + grid, 0, 1) * (paper > 0) * (np.minimum(np.minimum(xx, w - xx), np.minimum(yy, h - yy)) > 14),
    hexc("#6B5E45"))
im, d = draw(w, h)
pins = [(70, 90), (190, 60), (300, 170), (420, 120), (360, 400), (150, 380)]
d.line(pins + [pins[0]], fill=255, width=5)
for p in pins:
    d.ellipse([p[0] - 11, p[1] - 11, p[0] + 11, p[1] + 11], fill=255)
put(box, arr(im), hexc("#8E2A22"))

box, w, h = cell("tarp_tools", *g(2, 2, 2, 2), note="olive tarp with laid-out parts / tools")
yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
m = ((xx > 12) & (xx < w - 12) & (yy > 12) & (yy < h - 12)).astype(np.float32)
put(box, m, hexc("#4E5236"), 0.85 + 0.25 * noise(h, w, 24))
im, d = draw(w, h)
d.rectangle([60, 60, 220, 92], fill=255); d.ellipse([200, 44, 262, 108], fill=255)          # wrench
d.ellipse([222, 62, 240, 90], fill=0)
d.rectangle([300, 70, 450, 88], fill=255); d.rectangle([420, 40, 460, 118], fill=255)       # hammer
for i in range(5):                                                                            # bolts / parts
    cx, cy = 90 + i * 70, 300 + (i % 2) * 40
    d.ellipse([cx - 18, cy - 18, cx + 18, cy + 18], fill=255)
d.rectangle([300, 380, 460, 440], fill=255)                                                  # part box
put(box, arr(im), hexc("#5E5E5A"), 0.85 + 0.3 * noise(h, w, 6))

smalls = [
    ("oil_stain", "small dark drip stain"), ("skid_arc", "curved double skid mark"),
    ("glassed_scorch", "Illuminate: fused dark glassy patch"), ("scrap_scuff", "Automaton: oil / scrap scuffs"),
    ("brass_scatter", "spent casings (few, not dense)"), ("survey_cross", "orange survey spray X"),
    ("boot_scuff", "two boot prints"), ("paint_drip", "safety-yellow paint drips"),
    ("pallet_jack", "two parallel wheel tracks"), ("drag_marks", "parallel drag scrapes"),
    ("playing_cards", "scattered cards"), ("pinned_notes", "notes / photos on a board"),
    ("welcome_mat", "worn WELCOME mat"), ("anchor_square", "painted restraint square, hazard yellow"),
    ("foam_panel", "acoustic foam panel (wedges)"),
]
slots = [(c, 2) for c in range(4, 8)] + [(c, 3) for c in range(4, 8)] + [(c, 4) for c in range(8)]
for (name, note), (cx, cy) in zip(smalls, slots):
    box, w, h = cell(name, *g(cx, cy), note=note)
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    im, d = draw(w, h)
    if name == "oil_stain":
        m, rad = blob(w, h, 0.30, 5)
        put(box, ragged(m, w, h, 0.4, 4), hexc("#1A1712"), 0.8 + 0.6 * rad + 0.1 * noise(h, w, 8))
    elif name == "skid_arc":
        for r0 in (150, 190):
            d.arc([-r0 + 40, 20, r0 + 40, 2 * r0 + 20], 280, 360, fill=255, width=22)
        put(box, arr(im) * (noise(h, w, 4) > 0.2), hexc("#1E1B18"))
    elif name == "glassed_scorch":
        m, rad = blob(w, h, 0.40, 6)
        m = ragged(m, w, h, 0.4, 6)
        put(box, m, hexc("#2A2D31"), 0.7 + 0.6 * (1 - np.clip(rad / 0.4, 0, 1)) + 0.1 * noise(h, w, 5))
    elif name == "scrap_scuff":
        for i in range(7):
            y = RNG.uniform(30, h - 30); x = RNG.uniform(10, 60)
            d.line([(x, y), (x + RNG.uniform(120, 200), y + RNG.uniform(-25, 25))], fill=255, width=int(RNG.uniform(5, 12)))
        put(box, arr(im) * (noise(h, w, 3) > 0.25), hexc("#3C3A36"), 0.8 + 0.4 * noise(h, w, 6))
    elif name == "brass_scatter":
        for i in range(9):
            cx_, cy_, a = RNG.uniform(30, w - 30), RNG.uniform(30, h - 30), RNG.uniform(0, math.pi)
            dx, dy = 16 * math.cos(a), 16 * math.sin(a)
            d.line([(cx_ - dx, cy_ - dy), (cx_ + dx, cy_ + dy)], fill=255, width=9)
        put(box, arr(im), hexc("#A88A4A"), 0.8 + 0.4 * noise(h, w, 2))
    elif name == "survey_cross":
        d.line([(50, 50), (w - 50, h - 50)], fill=255, width=26); d.line([(w - 50, 50), (50, h - 50)], fill=255, width=26)
        put(box, arr(im) * (noise(h, w, 3) > 0.15), hexc("#C8642A"))
    elif name == "boot_scuff":
        for (bx, by, rot) in ((70, 60, -10), (150, 120, 8)):
            sole = Image.new("L", (60, 130), 0); sd = ImageDraw.Draw(sole)
            sd.rounded_rectangle([4, 4, 56, 84], 20, fill=255); sd.rounded_rectangle([8, 92, 52, 126], 16, fill=255)
            im.paste(255, (bx, by), sole.rotate(rot, expand=False))
        put(box, arr(im) * (noise(h, w, 4) > 0.3), hexc("#3A332A"))
    elif name == "paint_drip":
        for i in range(6):
            x = 30 + i * 36 + RNG.uniform(-6, 6); L = RNG.uniform(80, 200)
            d.line([(x, 20), (x, 20 + L)], fill=255, width=int(RNG.uniform(8, 14)))
            d.ellipse([x - 10, 20 + L - 10, x + 10, 20 + L + 10], fill=255)
        d.rectangle([10, 10, w - 10, 30], fill=255)
        put(box, arr(im), hexc("#C9A227"), 0.85 + 0.2 * noise(h, w, 6))
    elif name == "pallet_jack":
        for x in (80, 170):
            d.line([(x, 0), (x, h)], fill=255, width=18)
        put(box, arr(im) * (noise(h, w, 5) > 0.3), hexc("#2C2925"))
    elif name == "drag_marks":
        for x in (50, 90, 130, 190):
            d.line([(x, 0), (x + RNG.uniform(-12, 12), h)], fill=255, width=int(RNG.uniform(6, 10)))
        put(box, arr(im) * (noise(h, w, 3) > 0.3), hexc("#3E3A33"))
    elif name == "playing_cards":
        for i, (cx_, cy_, a) in enumerate(((70, 80, 15), (150, 100, -25), (110, 170, 40), (190, 190, -5))):
            card = Image.new("L", (60, 84), 255)
            im.paste(255, (cx_ - 42, cy_ - 42), card.rotate(a, expand=True).resize((84, 84)))
        put(box, arr(im), hexc("#DDD8C8"))
        pip, pd = draw(w, h)
        for i, (cx_, cy_) in enumerate(((70, 80), (150, 100), (110, 170), (190, 190))):
            pd.ellipse([cx_ - 9, cy_ - 9, cx_ + 9, cy_ + 9], fill=255)
            put(box, arr(pip) * 0, hexc("#000000"))
        reds, blacks = arr(pip) * 0, arr(pip) * 0
        for i, (cx_, cy_) in enumerate(((70, 80), (150, 100), (110, 170), (190, 190))):
            t, td = draw(w, h); td.ellipse([cx_ - 9, cy_ - 9, cx_ + 9, cy_ + 9], fill=255)
            put(box, arr(t), hexc("#8E2A22") if i % 2 else hexc("#1E1E1E"))
    elif name == "pinned_notes":
        for (x, y, a, c) in ((20, 20, 4, "#D9CFAE"), (130, 30, -6, "#CFC6A8"), (40, 130, -3, "#8D8F86"), (140, 140, 7, "#D2C79F")):
            note_ = Image.new("L", (100, 100), 255)
            t, td = draw(w, h); t.paste(255, (x, y), note_.rotate(a, expand=False))
            put(box, arr(t), hexc(c), 0.9 + 0.1 * noise(h, w, 10))
        t, td = draw(w, h)
        for (x, y) in ((70, 26), (180, 36), (90, 136), (190, 146)):
            td.ellipse([x - 7, y - 7, x + 7, y + 7], fill=255)
        for k in range(3):
            for (x, y) in ((30, 60), (140, 70), (150, 180)):
                td.line([(x, y + k * 18), (x + 70, y + k * 18)], fill=255, width=3)
        put(box, arr(t), hexc("#5A3A2E"))
    elif name == "welcome_mat":
        m = ((xx > 10) & (xx < w - 10) & (yy > 40) & (yy < h - 40)).astype(np.float32)
        put(box, m, hexc("#5A4A36"), 0.85 + 0.25 * noise(h, w, 4))
        f = ImageFont.truetype(STENCIL, 40)
        t, td = draw(w, h); td.text((w / 2, h / 2), "WELCOME", font=f, fill=255, anchor="mm")
        put(box, arr(t) * (noise(h, w, 3) > 0.35), hexc("#B8A57E"))
    elif name == "anchor_square":
        frame = ((np.minimum(np.minimum(xx, w - 1 - xx), np.minimum(yy, h - 1 - yy)) < 26)).astype(np.float32)
        put(box, frame * (noise(h, w, 3) > 0.12), hexc("#C9A227"), 0.85 + 0.2 * noise(h, w, 10))
        for (x, y) in ((60, 60), (w - 60, 60), (60, h - 60), (w - 60, h - 60)):
            t, td = draw(w, h); td.ellipse([x - 14, y - 14, x + 14, y + 14], fill=255)
            put(box, arr(t), hexc("#4A4A48"))
    elif name == "foam_panel":
        put(box, np.ones((h, w), np.float32), hexc("#2C2D30"),
            0.85 + 0.25 * (np.abs(((xx + yy) % 64) - 32) / 32))      # low-contrast wedges (0.25 m+ in world)

# ------------------------------------------------------------------ page-3 stencils (Concept, lead 2026-11-21): the 12
# alpha stencils from signs/signs3_albedo_1024x512.png ("hub_signs_p3") at 1/3 size in the free bottom strip
# (y 480-512, 32 px tall): digits 21 x 32, POI- 64 x 32, PROTOTYPE / DO NOT FIRE 85 x 32. Colour is alpha-weighted
# when scaled (no background bleed); the worn holes stay in the clip mask.
P3 = os.path.join(HERE, "..", "signs", "signs3_albedo_1024x512.png")
p3cells = {c["id"]: c["px"] for c in json.load(open(os.path.join(HERE, "..", "signs", "signs_cells.json"),
                                                     encoding="utf-8"))["hub_signs_p3"]["cells"]}
page3 = Image.open(P3).convert("RGBA")
x = 0
for sid, w_ in [(f"digit_{i}", 21) for i in range(10)] + [("poi_prefix", 64), ("prototype_crate", 85)]:
    src = page3.crop(tuple(p3cells[sid]))
    box, w, h = cell("stencil_" + sid, x, 480, w_, 32, note="page-3 stencil at 1/3 size (" + sid + ")")
    a_ = np.asarray(src, np.float32) / 255
    pre = Image.fromarray(np.uint8(np.clip(a_[..., :3] * a_[..., 3:4], 0, 1) * 255)).resize((w, h), Image.BOX)
    aa = np.asarray(Image.fromarray(np.uint8(a_[..., 3] * 255)).resize((w, h), Image.BOX), np.float32) / 255
    rgb = np.asarray(pre, np.float32) / 255 / np.maximum(aa[..., None], 1e-3)
    m = (aa >= 0.5).astype(np.float32)
    x0, y0, x1, y1 = box
    col[y0:y1, x0:x1] = col[y0:y1, x0:x1] * (1 - m[..., None]) + np.clip(rgb, 0, 1) * m[..., None]
    alpha[y0:y1, x0:x1] = np.maximum(alpha[y0:y1, x0:x1], m)
    x += w_ + (1 if sid.startswith("digit") else 2)

# ------------------------------------------------------------------ write
# --p1 (P1 texture option, lead 2026-11-22: decals 32 -> 64 px/m): the same 2048 canvas reduced to 1024 instead of 512,
# staged in next_set/textures/ (same cell UVs, so kit_wear_cells.json stays; it is not rewritten)
P1 = "--p1" in sys.argv
if P1:
    N, OUT = 1024, os.path.join(HERE, "..", "next_set", "textures")
alb = np.asarray(Image.fromarray(np.uint8(np.clip(col, 0, 1) * 255)).resize((N, N), Image.BOX), np.float32) / 255
op = np.asarray(Image.fromarray(np.uint8(np.clip(alpha, 0, 1) * 255)).resize((N, N), Image.BOX), np.float32) / 255
solid = op >= 0.5
# dilate the decal colour outward (no dark fringe in the mips / at the clip)
acc, wa = alb * solid[..., None], solid.astype(np.float32)
for _ in range(16 * N // 512):
    nb = sum(np.roll(acc, s, ax) for s in (1, -1) for ax in (0, 1))
    nw = sum(np.roll(wa, s, ax) for s in (1, -1) for ax in (0, 1))
    fill = (wa == 0) & (nw > 0)
    acc[fill] = nb[fill] / nw[fill][:, None]
    wa[fill] = 1
acc[wa == 0] = alb[solid].mean(0)
alb = np.where(solid[..., None], alb, acc)
save = lambda a, n, mode: Image.fromarray(np.clip(np.rint(a * 255), 0, 255).astype(np.uint8), mode).save(os.path.join(OUT, n))
save(np.dstack([alb, np.zeros((N, N), np.float32)]), f"kit_wear_basecolormetal_{N}.png", "RGBA")
save(np.dstack([op] * 4), f"kit_wear_opacity_{N}.png", "RGBA")
if P1:
    print("P1 1024 staged; decal coverage %.2f" % solid.mean())
    sys.exit(0)
save(np.broadcast_to(np.array([0.5, 0.5, 1.0, 0.75], np.float32), (64, 64, 4)), "kit_wear_normalxyaorough_64.png", "RGBA")
with open(os.path.join(OUT, "kit_wear_cells.json"), "w", encoding="utf-8") as fh:
    json.dump({"kit_wear": {"files": ["kit_wear_basecolormetal_512.png", "kit_wear_opacity_512.png",
                                      "kit_wear_normalxyaorough_64.png"],
                            "uv_note": "uv = [u0, v0, u1, v1], glTF (origin top-left); tiling_u cells repeat along u",
                            "cells": cells}}, fh, indent=1)
print(len(cells), "cells; decal coverage %.2f" % solid.mean())
