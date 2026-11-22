"""Military-base sign sheet for the hub re-dress (Designer (Concept), 2026-11-21).

Run: python -I make_signs.py
Writes signs_albedo_1024.png (1024 x 1024) and signs_cells.json (cell / px / uv per sign, the same shape as
hub/hub_atlas_cells.json). Brief: MILITARY-BASE-REDRESS.md ("our own art: signs (our wording), chalkboard, striped
booms"). All wording is ours; no third-party text or logos. Stencil caps, tan / olive / red / white, weathered.
The boom strip (bottom row) tiles left-right. Source only, not built; MRA / normal are the Texturer's call.
"""
def _font(name):  # public tree: the font folder comes from DS_FONT_DIR (Stencil, Bahnschrift, Arial Bold; not bundled)
    import os as _os
    d = _os.environ.get("DS_FONT_DIR")
    if not d:
        raise SystemExit("set DS_FONT_DIR to a folder holding " + name)
    return _os.path.join(d, name)


import json
import os

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
FONTS = _font("")
S = 1024

TAN, OLIVE, RED, WHITE = (196, 178, 136), (88, 98, 56), (164, 48, 40), (232, 228, 214)
INK, METAL, RUST = (32, 30, 26), (120, 116, 106), (108, 64, 34)
BOARD, CHALK, WOOD = (38, 50, 42), (222, 222, 210), (118, 88, 54)

rng = np.random.default_rng(20261121)


def stencil(size):
    return ImageFont.truetype(FONTS + "STENCIL.TTF", size)


def pnoise(beta, seed):
    """Periodic 1/f^beta noise over the whole sheet, 0..1 (tiles in x and y, so the boom strip stays seamless)."""
    r = np.random.default_rng(seed)
    fy = np.fft.fftfreq(S)[:, None]
    fx = np.fft.fftfreq(S)[None, :]
    f = np.hypot(fx, fy)
    f[0, 0] = 1.0
    spec = (r.normal(size=(S, S)) + 1j * r.normal(size=(S, S))) / f ** beta
    spec[0, 0] = 0
    n = np.real(np.fft.ifft2(spec))
    return ((n - n.min()) / (n.max() - n.min())).astype(np.float32)


GRIME, CHIPS, DUST = pnoise(1.6, 1), pnoise(0.9, 2), pnoise(2.2, 3)

# ---------------------------------------------------------------- layout (px boxes, like the label atlas)
CELLS = [
    ("gate_restricted", (0, 0, 512, 256), "RESTRICTED AREA / AUTHORISED PERSONNEL ONLY", "gates (all 21), jamb or fence"),
    ("gate_halt", (512, 0, 1024, 256), "HALT / WAIT FOR THE GUARD'S SIGNAL", "4 main gates, beside the guard booth"),
    ("range_live_fire", (0, 256, 512, 512), "LIVE FIRE / STAY BEHIND THE LINE", "gun range firing line, vehicle range"),
    ("range_eye_ear", (512, 256, 1024, 512), "EYE AND EAR PROTECTION / WORN PAST THIS POINT", "range entries, booths"),
] + [(f"lane_{n}", (128 * (n - 1), 512, 128 * n, 640), f"LANE {n}", "divider tops, gantry boards, vehicle lane posts")
     for n in range(1, 9)] + [
    ("race_course_times", (0, 640, 512, 960), "COURSE TIMES (empty ruled lines)", "race start chalkboard"),
    ("road_speed_15", (512, 640, 768, 960), "SPEED LIMIT 15", "hub roads"),
    ("road_slow_camp", (768, 640, 1024, 960), "SLOW / CAMP AREA", "roads past the tents and huts"),
    ("boom_stripe", (0, 960, 1024, 1024), "red / white boom stripe, tiles in u", "gate booms (raised)"),
]

img = Image.new("RGB", (S, S), TAN)
d = ImageDraw.Draw(img)
paint = np.zeros((S, S), bool)       # True where a painted coat sits on metal (chips show metal there)


def fit(text, box, size, pad=0):
    """Largest stencil font <= size whose text fits the box width."""
    w = box[2] - box[0] - 2 * pad
    while size > 10 and d.textlength(text, font=stencil(size)) > w:
        size -= 2
    return stencil(size)


def centre(box, text, font, fill):
    l, t, r, b = d.textbbox((0, 0), text, font=font)
    x0, y0, x1, y1 = box
    d.text(((x0 + x1 - (r - l)) / 2 - l, (y0 + y1 - (b - t)) / 2 - t), text, font=font, fill=fill)


def plate(box, fill, border=None, bw=10):
    d.rectangle(box, fill=fill)
    if border:
        x0, y0, x1, y1 = box
        d.rectangle((x0 + 12, y0 + 12, x1 - 13, y1 - 13), outline=border, width=bw)
    x0, y0, x1, y1 = box
    paint[y0:y1, x0:x1] = True
    for bx, by in ((x0 + 22, y0 + 22), (x1 - 23, y0 + 22), (x0 + 22, y1 - 23), (x1 - 23, y1 - 23)):
        d.ellipse((bx - 6, by - 6, bx + 6, by + 6), fill=METAL, outline=INK, width=2)


def two_band(box, top_fill, top_text, top_ink, body_fill, lines, body_ink, split=0.42):
    x0, y0, x1, y1 = box
    plate(box, body_fill)
    ys = y0 + int((y1 - y0) * split)
    d.rectangle((x0, y0, x1, ys), fill=top_fill)
    d.rectangle((x0, ys - 4, x1, ys + 4), fill=INK)
    tb = (x0 + 30, y0 + 8, x1 - 30, ys - 4)
    centre(tb, top_text, fit(top_text, tb, 78), top_ink)
    n = len(lines)
    h = (y1 - 18 - (ys + 10)) / n
    for i, s in enumerate(lines):
        lb = (x0 + 34, int(ys + 10 + i * h), x1 - 34, int(ys + 10 + (i + 1) * h))
        centre(lb, s, fit(s, lb, int(h * 0.82)), body_ink)


# gates
x0, y0, x1, y1 = CELLS[0][1]
two_band(CELLS[0][1], RED, "RESTRICTED AREA", WHITE, WHITE, ["AUTHORISED", "PERSONNEL ONLY"], INK)
x0, y0, x1, y1 = CELLS[1][1]
plate(CELLS[1][1], TAN, border=INK)
d.regular_polygon((x0 + 120, (y0 + y1) // 2, 78), 8, rotation=22.5, fill=RED, outline=WHITE)
centre((x0 + 42, y0 + 80, x0 + 198, y1 - 80), "HALT", stencil(46), WHITE)
for i, s in enumerate(["WAIT FOR THE", "GUARD'S SIGNAL"]):
    lb = (x0 + 214, y0 + 52 + i * 76, x1 - 34, y0 + 52 + (i + 1) * 76)
    centre(lb, s, fit(s, lb, 60), INK)

# ranges
two_band(CELLS[2][1], RED, "LIVE FIRE", WHITE, TAN, ["STAY BEHIND", "THE LINE"], INK)
two_band(CELLS[3][1], OLIVE, "EYE AND EAR", WHITE, WHITE, ["PROTECTION WORN", "PAST THIS POINT"], INK)

# lane boards
for name, box, _, _ in CELLS[4:12]:
    x0, y0, x1, y1 = box
    plate(box, OLIVE)
    d.rectangle((x0 + 6, y0 + 6, x1 - 7, y1 - 7), outline=WHITE, width=6)
    centre((x0, y0 + 14, x1, y0 + 42), "LANE", stencil(26), WHITE)
    centre((x0, y0 + 40, x1, y1 - 10), name.split("_")[1], stencil(74), WHITE)

# chalkboard: wooden frame, chalk header, empty ruled lines
x0, y0, x1, y1 = CELLS[12][1]
d.rectangle((x0, y0, x1, y1), fill=WOOD)
d.rectangle((x0 + 20, y0 + 20, x1 - 21, y1 - 21), fill=BOARD)
centre((x0 + 20, y0 + 26, x1 - 20, y0 + 84), "COURSE TIMES", stencil(50), CHALK)
d.rectangle((x0 + 44, y0 + 88, x1 - 44, y0 + 93), fill=CHALK)
heads = [("#", x0 + 44), ("DRIVER", x0 + 96), ("TIME", x0 + 352)]
for s, hx in heads:
    d.text((hx, y0 + 100), s, font=stencil(24), fill=CHALK)
for i in range(7):
    ly = y0 + 148 + i * 24
    d.line((x0 + 44, ly, x1 - 44, ly), fill=CHALK, width=3)
d.line((x0 + 84, y0 + 100, x0 + 84, y1 - 34), fill=CHALK, width=3)
d.line((x0 + 340, y0 + 100, x0 + 340, y1 - 34), fill=CHALK, width=3)

# road signs
x0, y0, x1, y1 = CELLS[13][1]
plate(CELLS[13][1], WHITE, border=INK, bw=9)
centre((x0 + 30, y0 + 40, x1 - 30, y0 + 100), "SPEED", stencil(52), INK)
centre((x0 + 30, y0 + 96, x1 - 30, y0 + 156), "LIMIT", stencil(52), INK)
centre((x0 + 30, y0 + 150, x1 - 30, y1 - 40), "15", stencil(130), INK)
x0, y0, x1, y1 = CELLS[14][1]
plate(CELLS[14][1], TAN, border=INK, bw=9)
cx = (x0 + x1) // 2
d.polygon([(cx, y0 + 38), (x1 - 40, y0 + 150), (x0 + 40, y0 + 150)], fill=RED, outline=INK)
centre((cx - 50, y0 + 92, cx + 50, y0 + 146), "!", stencil(56), WHITE)
centre((x0 + 30, y0 + 166, x1 - 30, y0 + 226), "SLOW", stencil(58), INK)
centre((x0 + 30, y0 + 228, x1 - 30, y1 - 34), "CAMP AREA", fit("CAMP AREA", (x0 + 30, 0, x1 - 30, 0), 40), INK)

# boom: 45 deg red / white stripes, period 128 px (8 per 1024, so it tiles in u)
x0, y0, x1, y1 = CELLS[15][1]
d.rectangle((x0, y0, x1, y1), fill=WHITE)
for x in range(x0 - 128, x1 + 128, 128):
    d.polygon([(x, y1), (x + 64, y1), (x + 128, y0), (x + 64, y0)], fill=RED)
paint[y0:y1, :] = True

# ---------------------------------------------------------------- weathering
def weather(img, paint, cells, tile_rows=(), no_rust=(), boards=()):
    """Grime, edge dirt, dust, paint chips (metal shows through), rust streaks, chalk smears."""
    a = np.asarray(img, np.float32) / 255
    yy, xx = np.mgrid[0:S, 0:S].astype(np.float32)

    edge = np.ones((S, S), np.float32)          # 0 at a cell edge, 1 from 40 px in (dirt gathers at the edges)
    for _, (cx0, cy0, cx1, cy1), _, _ in cells:
        sub = np.minimum.reduce([xx - cx0, cx1 - 1 - xx, yy - cy0, cy1 - 1 - yy])[cy0:cy1, cx0:cx1]
        edge[cy0:cy1, cx0:cx1] = np.clip(sub / 40, 0, 1)
    for bx0, by0, bx1, by1 in tile_rows:
        edge[by0:by1, :] = np.clip(np.minimum(yy - by0, by1 - 1 - yy)[by0:by1, :] / 14, 0, 1)   # boom: no x edges (tiles)

    shade = 0.80 + 0.20 * GRIME
    shade *= 0.78 + 0.22 * edge
    a *= shade[..., None]

    dust = np.clip((DUST - 0.45) * 2.2, 0, 1) * 0.30
    a = a * (1 - dust[..., None]) + np.array(TAN, np.float32) / 255 * 0.85 * dust[..., None]

    chip = paint & (CHIPS > 0.80) & (GRIME > 0.42)
    rim = paint & (CHIPS > 0.77) & ~chip
    a[rim] *= 0.62
    a[chip] = np.array(METAL, np.float32) / 255 * (0.85 + 0.25 * DUST[chip, None])

    # rust streaks below the bolts / top edges of metal plates (not the chalkboard, not the boom)
    streak = np.zeros((S, S), np.float32)
    for name, (cx0, cy0, cx1, cy1), _, _ in cells:
        if name in no_rust:
            continue
        for _ in range(max(2, (cx1 - cx0) // 90)):
            sx = int(rng.integers(cx0 + 10, cx1 - 10))
            w = int(rng.integers(3, 8))
            ln = int(rng.integers((cy1 - cy0) // 4, (cy1 - cy0) // 2))
            fall = np.linspace(0.55, 0, ln, dtype=np.float32)[:, None]
            streak[cy0 + 14:cy0 + 14 + ln, sx - w:sx + w] = np.maximum(streak[cy0 + 14:cy0 + 14 + ln, sx - w:sx + w], fall)
    streak *= 0.6 + 0.4 * CHIPS
    a = a * (1 - streak[..., None]) + np.array(RUST, np.float32) / 255 * streak[..., None]

    # chalk smudges (eraser wipes) on the board only
    board = np.zeros((S, S), bool)
    for cx0, cy0, cx1, cy1 in boards:
        board[cy0 + 20:cy1 - 21, cx0 + 20:cx1 - 21] = True
    smear = np.clip((GRIME - 0.55) * 1.6, 0, 1) * 0.22 * board
    a = a * (1 - smear[..., None]) + np.array(CHALK, np.float32) / 255 * smear[..., None]

    return Image.fromarray((np.clip(a, 0, 1) * 255).astype(np.uint8))


weather(img, paint, CELLS, tile_rows=[CELLS[15][1]], no_rust=("race_course_times", "boom_stripe"),
        boards=[CELLS[12][1]]).save(os.path.join(HERE, "signs_albedo_1024.png"))

# ---------------------------------------------------------------- page 2: 0.2.152a range art (Modeler's ids)
STEEL_DK, TEAL = (21, 25, 29), (60, 200, 184)
DISTS = [10, 20, 25, 30, 50, 100, 150, 195]
CELLS2 = [(f"panel_lane_{n}", (256 * ((n - 1) % 4), 200 * ((n - 1) // 4), 256 * ((n - 1) % 4 + 1), 200 * ((n - 1) // 4 + 1)),
           f"[E] TARGETS UP / DOWN, LANE {n}", "booth button panels (0.45 x 0.35 m): 15 gun panels + 4 vehicle posts")
          for n in range(1, 9)] + [
    (f"dist_{m}", (256 * (k % 4), 400 + 128 * (k // 4), 256 * (k % 4 + 1), 528 + 128 * (k // 4)), f"{m} M",
     "distance boards (1.2 x 0.6 m)") for k, m in enumerate(DISTS)] + [
    ("proving_ground", (0, 656, 512, 912), "SUPER EARTH PROVING GROUND + our emblem", "big board at the gun island (2.4 x 1.2 m)"),
    ("veh_range", (512, 656, 768, 784), "VEHICLE RANGE", "vehicle range board (1.4 x 0.7 m)"),
    ("veh_hot", (768, 656, 1024, 784), "HOT RANGE WHEN LAMP IS RED", "vehicle range board (1.4 x 0.7 m)"),
    ("range_status", (512, 784, 768, 912), "RANGE STATUS: GREEN = SAFE / RED = HOT", "under the island's status lamp (1.0 x 0.5 m)"),
    ("console_header", (0, 912, 512, 976), "TARGET DEPLOYMENT (lit header bar)", "console header (1.2 x 0.15 m)"),
    ("target_paint", (768, 784, 960, 912), "painted target rings on weathered steel (no number)",
     "vehicle range steel target walls (6 x 4 m face), rest of the wall kit_kb_metal"),
    ("floor_e_deploy", (512, 912, 1024, 1024), "[E] TARGET DEPLOYMENT", "floor stencil decal by the consoles (2.0 x 0.44 m)"),
]
FREE2 = [(960, 784, 1024, 912), (0, 976, 512, 1024)]

img = Image.new("RGB", (S, S), TAN)
d = ImageDraw.Draw(img)
paint = np.zeros((S, S), bool)

for name, box, _, _ in CELLS2[:8]:                  # lane panels: dark band with the key prompt, olive body
    x0, y0, x1, y1 = box
    plate(box, OLIVE)
    d.rectangle((x0, y0, x1, y0 + 62), fill=INK)
    d.rectangle((x0 + 14, y0 + 12, x0 + 54, y0 + 50), fill=WHITE)
    centre((x0 + 14, y0 + 12, x0 + 54, y0 + 50), "E", stencil(30), INK)
    tb = (x0 + 62, y0 + 6, x1 - 10, y0 + 56)
    centre(tb, "TARGETS UP / DOWN", fit("TARGETS UP / DOWN", tb, 30), WHITE)
    centre((x0, y0 + 66, x1, y0 + 104), "LANE", stencil(34), WHITE)
    centre((x0, y0 + 98, x1, y1 - 12), name.split("_")[2], stencil(92), WHITE)

for name, box, text, _ in CELLS2[8:16]:             # distance boards: white, black border
    x0, y0, x1, y1 = box
    plate(box, WHITE, border=INK, bw=8)
    centre((x0 + 30, y0 + 20, x1 - 30, y1 - 20), text, fit(text, (x0 + 40, 0, x1 - 40, 0), 76), INK)

x0, y0, x1, y1 = CELLS2[16][1]                      # proving ground: emblem left, wording right
plate(CELLS2[16][1], OLIVE, border=WHITE, bw=8)
ex, ey, er = x0 + 128, (y0 + y1) // 2, 92
d.ellipse((ex - er, ey - er, ex + er, ey + er), fill=TAN, outline=WHITE, width=10)
for rr in (64, 36):
    d.ellipse((ex - rr, ey - rr, ex + rr, ey + rr), outline=INK, width=8)
d.rectangle((ex - er + 12, ey - 4, ex + er - 12, ey + 4), fill=INK)
d.rectangle((ex - 4, ey - er + 12, ex + 4, ey + er - 12), fill=INK)
star = [(ex + (30 if k % 2 == 0 else 12) * np.sin(np.pi * k / 5), ey - (30 if k % 2 == 0 else 12) * np.cos(np.pi * k / 5))
        for k in range(10)]
d.polygon(star, fill=RED, outline=WHITE)
for k, s_ in enumerate(["SUPER EARTH", "PROVING", "GROUND"]):
    lb = (x0 + 236, y0 + 34 + k * 64, x1 - 30, y0 + 34 + (k + 1) * 64)
    centre(lb, s_, fit(s_, lb, 58), WHITE)

x0, y0, x1, y1 = CELLS2[17][1]
plate(CELLS2[17][1], OLIVE, border=WHITE, bw=6)
for k, s_ in enumerate(["VEHICLE", "RANGE"]):
    lb = (x0 + 30, y0 + 16 + k * 48, x1 - 30, y0 + 16 + (k + 1) * 48)
    centre(lb, s_, fit(s_, lb, 46), WHITE)
two_band(CELLS2[18][1], RED, "HOT RANGE", WHITE, TAN, ["WHEN LAMP", "IS RED"], INK, split=0.34)

x0, y0, x1, y1 = CELLS2[19][1]
two_band(CELLS2[19][1], OLIVE, "RANGE STATUS", WHITE, WHITE, ["", ""], INK, split=0.36)
for k, (col, s_) in enumerate([((70, 150, 70), "GREEN = SAFE"), (RED, "RED = HOT")]):
    ry = y0 + 54 + k * 34
    d.ellipse((x0 + 40, ry, x0 + 68, ry + 28), fill=col, outline=INK, width=3)
    centre((x0 + 78, ry - 2, x1 - 36, ry + 30), s_, fit("GREEN = SAFE", (x0 + 78, 0, x1 - 36, 0), 26), INK)

x0, y0, x1, y1 = CELLS2[20][1]                      # lit header: teal on dark steel with a soft glow
d.rectangle((x0, y0, x1, y1), fill=STEEL_DK)
d.rectangle((x0, y0, x1, y0 + 4), fill=TEAL)
d.rectangle((x0, y1 - 5, x1, y1), fill=TEAL)
glow = Image.new("L", (x1 - x0, y1 - y0), 0)
gd = ImageDraw.Draw(glow)
hf = fit("TARGET DEPLOYMENT", (x0 + 24, 0, x1 - 24, 0), 44)
l_, t_, r_, b_ = gd.textbbox((0, 0), "TARGET DEPLOYMENT", font=hf)
tx, ty = ((x1 - x0) - (r_ - l_)) / 2 - l_, ((y1 - y0) - (b_ - t_)) / 2 - t_
gd.text((tx, ty), "TARGET DEPLOYMENT", font=hf, fill=255)
halo = glow.filter(ImageFilter.GaussianBlur(6)).point(lambda v: min(255, v * 2))
img.paste(Image.new("RGB", glow.size, (30, 110, 100)), (x0, y0), halo)
img.paste(Image.new("RGB", glow.size, TEAL), (x0, y0), glow)

x0, y0, x1, y1 = CELLS2[21][1]                      # painted target on bare steel: white / red rings, no number
d.rectangle((x0, y0, x1, y1), fill=METAL)
cx, cy = (x0 + x1) // 2, (y0 + y1) // 2
for r_, col in ((58, WHITE), (47, RED), (36, WHITE), (25, RED), (14, WHITE), (6, RED)):
    d.ellipse((cx - r_, cy - r_, cx + r_, cy + r_), fill=col)
pm = Image.new("L", (S, S), 0)
ImageDraw.Draw(pm).ellipse((cx - 58, cy - 58, cx + 58, cy + 58), fill=255)
paint |= np.asarray(pm) > 0                         # chips only in the painted rings; the steel around stays bare

x0, y0, x1, y1 = CELLS2[22][1]                      # floor stencil: [E] key box + words, white on a dark plate
d.rectangle((x0, y0, x1, y1), fill=STEEL_DK)
d.rectangle((x0 + 6, y0 + 6, x1 - 7, y1 - 7), outline=WHITE, width=5)
d.rectangle((x0 + 22, y0 + 22, x0 + 90, y1 - 22), fill=WHITE)
centre((x0 + 22, y0 + 22, x0 + 90, y1 - 22), "E", stencil(52), STEEL_DK)
tb = (x0 + 104, y0 + 16, x1 - 22, y1 - 16)
centre(tb, "TARGET DEPLOYMENT", fit("TARGET DEPLOYMENT", tb, 60), WHITE)
paint[y0:y1, x0:x1] = True                          # foot-worn: chips show the steel

for box in FREE2:                                   # unused: plain tan plate
    d.rectangle(box, fill=TAN)

weather(img, paint, CELLS2, no_rust=("console_header", "floor_e_deploy")).save(os.path.join(HERE, "signs2_albedo_1024.png"))


# ---------------------------------------------------------------- page 3 (1024 x 512, RGBA): hub micro-detail
# (level designer, worldbuild/WORLD-BUILDING.md). Stencil cells (crate, POI prefix, digits) are white paint with an
# alpha cut-out (worn holes); under alpha 0 they keep a plain background so they also work on an opaque material.
H3 = 512
GOLD, CONCRETE = (214, 170, 52), (128, 126, 118)
CELLS3 = [
    ("test_log", (0, 0, 384, 256), "TEST LOG: DAYS WITHOUT INCIDENT: 0 (rewritten many times)", "gun range chalkboard"),
    ("poster_ministry_thanks", (384, 0, 576, 288), "THE MINISTRY OF SCIENCE THANKS YOU FOR YOUR SERVICE",
     "walking plaza propaganda board (2:3)"),
    ("poster_malfunction_treason", (576, 0, 768, 288), "REPORT ALL MALFUNCTIONS. MALFUNCTIONS ARE TREASON.",
     "walking plaza propaganda board (2:3)"),
    ("inspection_ready", (768, 0, 1024, 192), "INSPECTION READY + gold star", "friendly line-up board (4:3)"),
    ("prototype_crate", (768, 192, 1024, 288), "PROTOTYPE - DO NOT FIRE (stencil, alpha)", "crate side stencil (8:3)"),
    ("eye_protection", (0, 288, 256, 416), "EYE PROTECTION BEYOND THIS POINT", "particle room / lab (2:1)"),
    ("specimen_line", (256, 288, 512, 416), "SPECIMEN LINE - HANDLERS ONLY", "enemy line-up (2:1)"),
    ("specimen_feed", (512, 288, 768, 416), "DO NOT FEED THE SPECIMENS", "enemy line-up (2:1)"),
] + [(f"digit_{k}", (64 * k, 416, 64 * (k + 1), 512), f"{k} (stencil, alpha)",
      "slot numbers 1-29 and POI codes: one quad per digit (2:3)") for k in range(10)] + [
    ("poi_prefix", (640, 416, 832, 512), "POI- (stencil, alpha)", "POI codes: POI- + two digit cells, e.g. POI-07 (2:1)"),
    ("floor_assembly_area", (768, 288, 1024, 416), "CONSTRUCT ASSEMBLY AREA (floor stencil, alpha)",
     "POI spawn / line-up floor (2:1)"),
    ("start_line_checker", (0, 256, 384, 288), "black / white chequered start line, tiles in u (32 px period)",
     "race start floor strip (12:1 per tile)"),
]
FREE3 = [(832, 416, 1024, 512)]
ALPHA3 = {"prototype_crate", "poi_prefix", "floor_assembly_area"} | {f"digit_{k}" for k in range(10)}

img = Image.new("RGB", (S, S), TAN)
d = ImageDraw.Draw(img)
paint = np.zeros((S, S), bool)
amask = Image.new("L", (S, S), 255)                 # page alpha; stencil cells get their paint mask
am = ImageDraw.Draw(amask)


def chalk_ghost(box, text, font, a):
    """Faint erased chalk text (a = 0..1), blended toward the chalk colour."""
    lay = Image.new("L", img.size, 0)
    ld = ImageDraw.Draw(lay)
    l_, t_, r_, b_ = ld.textbbox((0, 0), text, font=font)
    x0, y0, x1, y1 = box
    ld.text(((x0 + x1 - (r_ - l_)) / 2 - l_, (y0 + y1 - (b_ - t_)) / 2 - t_), text, font=font, fill=int(255 * a))
    img.paste(Image.new("RGB", img.size, CHALK), (0, 0), lay.filter(ImageFilter.GaussianBlur(1.5)))


# test log: chalkboard like COURSE TIMES; the count box carries the ghosts of earlier numbers under a crisp 0
x0, y0, x1, y1 = CELLS3[0][1]
d.rectangle((x0, y0, x1, y1), fill=WOOD)
d.rectangle((x0 + 16, y0 + 16, x1 - 17, y1 - 17), fill=BOARD)
centre((x0 + 16, y0 + 22, x1 - 16, y0 + 66), "TEST LOG", stencil(42), CHALK)
d.rectangle((x0 + 36, y0 + 70, x1 - 36, y0 + 74), fill=CHALK)
centre((x0 + 30, y0 + 82, x1 - 30, y0 + 112), "DAYS WITHOUT INCIDENT:",
       fit("DAYS WITHOUT INCIDENT:", (x0 + 30, 0, x1 - 30, 0), 30), CHALK)
nb = (x0 + 132, y0 + 120, x1 - 132, y1 - 30)
for k, (g, a) in enumerate([("14", 0.30), ("3", 0.34), ("27", 0.26), ("1", 0.38), ("9", 0.28), ("2", 0.32)]):
    ox, oy = (k % 3 - 1) * 10, (k // 3) * 8 - 4
    chalk_ghost((nb[0] + ox, nb[1] + oy, nb[2] + ox, nb[3] + oy), g, stencil(84), a)
d.rectangle(nb, outline=CHALK, width=4)
centre(nb, "0", stencil(92), CHALK)
for k in range(5):                                  # tally of resets beside the box, struck through
    tx = x0 + 44 + k * 14
    d.line((tx, y0 + 140, tx, y0 + 196), fill=CHALK, width=4)
d.line((x0 + 36, y0 + 186, x0 + 116, y0 + 150), fill=CHALK, width=4)
centre((x0 + 30, y0 + 200, x0 + 128, y0 + 226), "RESETS", stencil(20), CHALK)


def sunburst(box, c0, c1, cx, cy, n=18):
    x0, y0, x1, y1 = box
    d.rectangle(box, fill=c0)
    R = 2 * (x1 - x0 + y1 - y0)
    lay = Image.new("L", img.size, 0)
    ld = ImageDraw.Draw(lay)
    for k in range(n):
        a0, a1 = 2 * np.pi * k / n, 2 * np.pi * (k + 0.5) / n
        ld.polygon([(cx, cy), (cx + R * np.cos(a0), cy + R * np.sin(a0)), (cx + R * np.cos(a1), cy + R * np.sin(a1))], fill=255)
    clip = Image.new("L", img.size, 0)
    ImageDraw.Draw(clip).rectangle(box, fill=255)
    img.paste(Image.new("RGB", img.size, c1), (0, 0), Image.fromarray(np.minimum(np.asarray(lay), np.asarray(clip))))


def flask(cx, cy, sc, fill, line):
    pts = [(-0.22, -1), (0.22, -1), (0.22, -0.35), (0.75, 0.75), (0.75, 1), (-0.75, 1), (-0.75, 0.75), (-0.22, -0.35)]
    d.polygon([(cx + x * sc, cy + y * sc) for x, y in pts], fill=fill, outline=line, width=5)
    star = [(cx + (0.38 if k % 2 == 0 else 0.15) * sc * np.sin(np.pi * k / 5),
             cy + 0.45 * sc - (0.38 if k % 2 == 0 else 0.15) * sc * np.cos(np.pi * k / 5)) for k in range(10)]
    d.polygon(star, fill=RED, outline=line)


# propaganda posters: paper, sunburst, our own emblems (a flask with a star / a cog with a warning mark)
for idx, bg, ray, head_ink, head, foot in ((1, (226, 214, 184), (236, 200, 120), INK, ["THE MINISTRY", "OF SCIENCE"],
                                              ["THANKS YOU FOR", "YOUR SERVICE"]),
                                             (2, (36, 34, 30), (70, 62, 40), GOLD, ["REPORT ALL", "MALFUNCTIONS."],
                                              ["MALFUNCTIONS", "ARE TREASON."])):
    box = CELLS3[idx][1]
    x0, y0, x1, y1 = box
    cx = (x0 + x1) // 2
    sunburst(box, bg, ray, cx, y0 + 136)
    d.rectangle((x0, y0, x1, y0 + 74), fill=bg)
    for k, s_ in enumerate(head):
        lb = (x0 + 12, y0 + 8 + k * 32, x1 - 12, y0 + 8 + (k + 1) * 32)
        centre(lb, s_, fit(s_, lb, 30), head_ink)
    if idx == 1:
        flask(cx, y0 + 138, 52, WHITE, INK)
    else:
        for k in range(10):
            a_ = 2 * np.pi * k / 10
            px_, py_ = cx + 52 * np.cos(a_), y0 + 136 + 52 * np.sin(a_)
            d.rectangle((px_ - 9, py_ - 9, px_ + 9, py_ + 9), fill=GOLD)
        d.ellipse((cx - 50, y0 + 86, cx + 50, y0 + 186), fill=GOLD, outline=INK, width=5)
        centre((cx - 40, y0 + 96, cx + 40, y0 + 176), "!", stencil(70), INK)
    d.rectangle((x0, y1 - 82, x1, y1), fill=RED)
    for k, s_ in enumerate(foot):
        lb = (x0 + 12, y1 - 76 + k * 34, x1 - 12, y1 - 76 + (k + 1) * 34)
        centre(lb, s_, fit(s_, lb, 30), WHITE)
    d.rectangle((x0 + 3, y0 + 3, x1 - 4, y1 - 4), outline=(200, 190, 160) if idx == 1 else (90, 84, 70), width=6)

# inspection ready: white board, olive header, gold star
x0, y0, x1, y1 = CELLS3[3][1]
plate(CELLS3[3][1], WHITE)
d.rectangle((x0, y0, x1, y0 + 56), fill=OLIVE)
centre((x0 + 30, y0 + 6, x1 - 30, y0 + 52), "INSPECTION", stencil(40), WHITE)
centre((x0 + 30, y0 + 60, x1 - 30, y0 + 96), "READY", stencil(36), INK)
cx, cy = (x0 + x1) // 2, y0 + 140
star = [(cx + (46 if k % 2 == 0 else 19) * np.sin(np.pi * k / 5), cy - (46 if k % 2 == 0 else 19) * np.cos(np.pi * k / 5))
        for k in range(10)]
d.polygon(star, fill=GOLD, outline=INK, width=4)

# 2:1 signs
two_band(CELLS3[5][1], OLIVE, "EYE PROTECTION", WHITE, WHITE, ["BEYOND", "THIS POINT"], INK, split=0.36)
two_band(CELLS3[6][1], RED, "SPECIMEN LINE", WHITE, TAN, ["HANDLERS", "ONLY"], INK, split=0.36)
two_band(CELLS3[7][1], INK, "DO NOT FEED", WHITE, TAN, ["THE", "SPECIMENS"], INK, split=0.36)


def stencil_cell(box, lines, bg, sizes):
    """White paint, alpha = paint; bg is what shows if the material is opaque."""
    x0, y0, x1, y1 = box
    d.rectangle(box, fill=bg)
    am.rectangle(box, fill=0)
    h = (y1 - y0) / len(lines)
    for k, (s_, sz) in enumerate(zip(lines, sizes)):
        lb = (x0 + 6, int(y0 + k * h), x1 - 6, int(y0 + (k + 1) * h))
        f = fit(s_, lb, sz)
        centre(lb, s_, f, WHITE)
        l_, t_, r_, b_ = am.textbbox((0, 0), s_, font=f)
        am.text(((lb[0] + lb[2] - (r_ - l_)) / 2 - l_, (lb[1] + lb[3] - (b_ - t_)) / 2 - t_), s_, font=f, fill=255)


stencil_cell(CELLS3[4][1], ["PROTOTYPE", "DO NOT FIRE"], OLIVE, [50, 34])
for name, box, _, _ in CELLS3[8:18]:
    stencil_cell(box, [name.split("_")[1]], CONCRETE, [86])
stencil_cell(CELLS3[18][1], ["POI-"], CONCRETE, [80])
stencil_cell(CELLS3[19][1], ["CONSTRUCT", "ASSEMBLY AREA"], CONCRETE, [48, 40])
x0, y0, x1, y1 = CELLS3[20][1]                      # chequer: 16 px squares, 2 rows, period 32 px in u
for cx in range(x0, x1, 16):
    for r in range(2):
        d.rectangle((cx, y0 + 16 * r, cx + 15, y0 + 16 * r + 15), fill=INK if ((cx - x0) // 16 + r) % 2 else WHITE)
paint[y0:y1, x0:x1] = True

for box in FREE3:
    d.rectangle(box, fill=TAN)

out3 = weather(img, paint, CELLS3, boards=[CELLS3[0][1]], tile_rows=[CELLS3[20][1]],
               no_rust=("test_log", "poster_ministry_thanks", "poster_malfunction_treason", "start_line_checker")
               + tuple(sorted(ALPHA3)))
alpha = np.asarray(amask, np.float32)
worn = (CHIPS > 0.74) & (GRIME > 0.40)              # paint worn off the stencils -> holes in the cut-out
stencil_box = np.zeros((S, S), bool)
for name, (cx0, cy0, cx1, cy1), _, _ in CELLS3:
    if name in ALPHA3:
        stencil_box[cy0:cy1, cx0:cx1] = True
alpha = np.where(stencil_box & worn, 0, alpha)
rgba = np.dstack([np.asarray(out3), alpha.astype(np.uint8)])[:H3]
Image.fromarray(rgba, "RGBA").save(os.path.join(HERE, "signs3_albedo_1024x512.png"))


def cell_list(cells, file, h=S):
    return [{"cell": i, "id": name, "file": file, "text": text, "use": use, "px": list(box),
             "uv": [round(box[0] / S, 6), round(box[1] / h, 6), round(box[2] / S, 6), round(box[3] / h, 6)]}
            for i, (name, box, text, use) in enumerate(cells)]


UV_NOTE = "uv = [u0, v0, u1, v1], glTF convention (origin at the image's top-left), same as hub_atlas_cells.json"
meta = {"hub_signs": {
    "file": "signs_albedo_1024.png", "size_px": [S, S],
    "about": "military-base re-dress sign set, our own wording, stencil caps; Designer (Concept) 2026-11-21",
    "uv_note": UV_NOTE,
    "tiling": "boom_stripe tiles left-right (stripe period 128 px, weathering noise is periodic); others are single plates",
    "cells": cell_list(CELLS, "signs_albedo_1024.png")},
    "hub_signs_p2": {
    "file": "signs2_albedo_1024.png", "size_px": [S, S],
    "about": "page 2, 0.2.152a range art (Modeler's ids); Designer (Concept) 2026-11-21",
    "uv_note": UV_NOTE + "; uv is on this page's own image (see each cell's file)",
    "unused_px": [list(b) for b in FREE2],
    "cells": cell_list(CELLS2, "signs2_albedo_1024.png")},
    "hub_signs_p3": {
    "file": "signs3_albedo_1024x512.png", "size_px": [S, H3],
    "about": "page 3, hub micro-detail (level designer, WORLD-BUILDING.md); Designer (Concept) 2026-11-21",
    "uv_note": UV_NOTE + "; uv is on this page's own image (1024 x 512, so v = px_y / 512)",
    "alpha": "RGBA. Opaque (255) everywhere except the stencil cells (prototype_crate, poi_prefix, digit_0..9): white "
             "paint, alpha = paint with worn holes, for an alpha-clip material; their RGB under alpha 0 is a plain "
             "background (olive / concrete) so they also read on an opaque material",
    "compose": "POI-07 = poi_prefix + digit_0 + digit_7 (all 96 px tall); slot 23 = digit_2 + digit_3",
    "tiling": "start_line_checker tiles left-right (period 32 px; weathering noise is periodic over 1024 px, so repeat the 384 px cell, not a sub-part)",
    "unused_px": [list(b) for b in FREE3],
    "cells": cell_list(CELLS3, "signs3_albedo_1024x512.png", H3)}}
with open(os.path.join(HERE, "signs_cells.json"), "w", encoding="utf-8", newline="\n") as f:
    json.dump(meta, f, indent=1)
print(f"wrote signs_albedo_1024.png, signs2_albedo_1024.png, signs3_albedo_1024x512.png, signs_cells.json "
      f"({len(CELLS)} + {len(CELLS2)} + {len(CELLS3)} cells)")
