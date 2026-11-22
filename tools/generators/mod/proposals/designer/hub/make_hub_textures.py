"""Texturer: hub shell textures (SPEC.md, Designer lead, 2026-11-21). Our own procedural art (hub = outside the biomes).

Family: copies of m_sign_metal 0xCCCD68522D7E714E (Albedo 0xAC652E43, Mra 0x756F6FA6, Normal 0xCAED6CD6).
MRA: R = metal 0.05, G = roughness 0.8 (paint 0.7), B = AO 1. Normal: tangent space, Y+ (R = +X image right,
G = +Y image up, B = +Z), nearly flat: only a tiny step at the paint edges. All opaque (no alpha); every quad UV 0..1.
Images are drawn upright: image top = the far side for a reader standing at the image bottom.

  hub_hazard_*_128x1024      0.5 m across (u) x 4 m along (v), 45 deg #E8B923 / #1E1C1A, 1 m period, tileable along v
  hub_line_*_128x512         solid white #E6E4DE paint (the quad sets the 0.30 / 0.5 m width), tileable both ways
  hub_slot_*_512             1 x 1 m slot mark: 4 white corner brackets (0.25 m strokes) + a 0.25 m centre dot on the
                             ground colour #6A6864 (floor2k ground), so the quad blends into the floor
  hub_labels_*_2048          atlas, 4 x 16 cells of 512 x 128 (4:1): white stencil on a dark #2A2B2D plate
  hub_plots_*_2048           second atlas, same cells: P01..P60
  hub_pad_teleport_*_1024    4 x 4 m teal #1FA7A0 pad, 0.25 m hazard frame, TELEPORT + STAND HERE (lobby-pad style)
  hub_pad_return_*_1024      3 x 3 m, same teal, RETURN TO HUB + STAND HERE
  hub_board_*_1536x1024      3:2 destination board face (6 x 4 m), dark plate, teal header, white stencil list
  hub_steel_*_512            light grey painted steel #8C9094, bolted 0.5 m plates, edge wear, dirt (about 0.21 linear),
                             metal 0.03 (wear up to 0.6), tileable over 1 m
Cell layouts (cell index -> word, UV rect): hub_atlas_cells.json.
Usage: OPENBLAS_NUM_THREADS=1 python -I make_hub_textures.py [out dir] [--next]
"""
def _font(name):  # public tree: the font folder comes from DS_FONT_DIR (Stencil, Bahnschrift, Arial Bold; not bundled)
    import os as _os
    d = _os.environ.get("DS_FONT_DIR")
    if not d:
        raise SystemExit("set DS_FONT_DIR to a folder holding " + name)
    return _os.path.join(d, name)


import json
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ARGS = [x for x in sys.argv[1:] if not x.startswith("--")]
OUT = ARGS[0] if ARGS else os.path.dirname(os.path.abspath(__file__))
NEXT = "--next" in sys.argv                          # next set after FINAL-SET-2 (real albedo, lead 2026-11-21)
RNG = np.random.default_rng(1121)
FONT = _font("STENCIL.TTF")
hexc = lambda s: np.array([int(s[i:i + 2], 16) for i in (1, 3, 5)], np.float32) / 255
YEL, BLK, WHITE = hexc("#E8B923"), hexc("#1E1C1A"), hexc("#E6E4DE")
PLATE, GROUND, TEAL = hexc("#2A2B2D"), hexc("#6A6864"), hexc("#1FA7A0")
OUTLINE = (30, 28, 26)
if NEXT:                                             # black paint / plates up to real paint (about 0.035 linear),
    BLK, PLATE, OUTLINE = hexc("#373431"), hexc("#333537"), (0x37, 0x34, 0x31)   # hue kept (audit section F)
SS = 4                                               # supersampling for every drawn shape / letter


def save(a, name):
    Image.fromarray(np.clip(np.rint(a * 255), 0, 255).astype(np.uint8), "RGB").save(os.path.join(OUT, name))


def grain(h, w, amp):
    """Very faint paint / plate variation, periodic (safe on tileable textures)."""
    fy, fx = np.meshgrid(np.fft.fftfreq(h) * h, np.fft.fftfreq(w) * w, indexing="ij")
    r = np.hypot(fx, fy)
    n = np.real(np.fft.ifft2(np.fft.fft2(RNG.normal(0, 1, (h, w))) * ((r >= 3) & (r <= max(h, w) / 3))))
    return (1 + amp * np.tanh(n / n.std())).astype(np.float32)


def write_set(name, albedo, paint):
    """albedo (h, w, 3), paint mask (h, w) 0..1 -> albedo / MRA / normal PNGs."""
    h, w = paint.shape
    save(albedo, f"{name}_albedo_{SIZE[name]}.png")
    save(np.dstack([np.full((h, w), 0.05, np.float32), 0.8 - 0.1 * paint, np.ones((h, w), np.float32)]),
         f"{name}_mra_{SIZE[name]}.png")
    gx = (np.roll(paint, -1, 1) - np.roll(paint, 1, 1)) / 2
    gy = (np.roll(paint, -1, 0) - np.roll(paint, 1, 0)) / 2
    n = np.dstack([-gx * 0.3, gy * 0.3, np.ones((h, w), np.float32)])
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    save(n * 0.5 + 0.5, f"{name}_normal_{SIZE[name]}.png")


def stripes(h, w, metres_w, metres_h, period):
    """45 deg hazard stripes, 4 x 4 supersampled; continuous wherever period divides the image's length."""
    y, x = np.mgrid[0:h, 0:w].astype(np.float32)
    acc = np.zeros((h, w), np.float32)
    for oy in (0.125, 0.375, 0.625, 0.875):
        for ox in (0.125, 0.375, 0.625, 0.875):
            s = ((x + ox) * metres_w / w + (y + oy) * metres_h / h) / period
            acc += (s % 1.0) < 0.5
    c = acc / 16
    return YEL * c[..., None] + BLK * (1 - c[..., None])


def text_mask(w, h, lines, max_frac_w=0.86, height_frac=None, outline=0):
    """White-on-black mask of centred text lines (list of (text, relative size)), plus an outline mask."""
    W, H = w * SS, h * SS
    img = Image.new("L", (W, H), 0)
    ol = Image.new("L", (W, H), 0)
    d, do = ImageDraw.Draw(img), ImageDraw.Draw(ol)
    fonts = []
    base = int(H * (height_frac or 0.62) / sum(s for _, s in lines) / 1.15)
    for t, s in lines:
        size = int(base * s)
        f = ImageFont.truetype(FONT, size)
        while f.getlength(t) > W * max_frac_w and size > 8:
            size -= 4
            f = ImageFont.truetype(FONT, size)
        fonts.append(f)
    boxes = [f.getbbox(t) for f, (t, _) in zip(fonts, lines)]
    gaps = [int(f.size * 0.3) for f in fonts]
    total = sum(b[3] - b[1] for b in boxes) + sum(gaps[:-1])
    y = (H - total) // 2
    for f, (t, _), b, g in zip(fonts, lines, boxes, gaps):
        x = (W - (b[2] - b[0])) // 2 - b[0]
        if outline:
            do.text((x, y - b[1]), t, font=f, fill=255, stroke_width=outline * SS, stroke_fill=255)
        d.text((x, y - b[1]), t, font=f, fill=255)
        y += b[3] - b[1] + g
    m = np.asarray(img.resize((w, h), Image.BOX), np.float32) / 255
    o = np.asarray(ol.resize((w, h), Image.BOX), np.float32) / 255
    return m, o


SIZE = {"hub_hazard": "128x1024", "hub_line": "128x512", "hub_slot": "512", "hub_labels": "2048",
        "hub_plots": "2048", "hub_pad_teleport": "1024", "hub_pad_return": "1024", "hub_board": "1536x1024"}

# ---- hazard strip: 0.5 m x 4 m, 1 m period, 4 periods per tile -> tileable along v
haz = stripes(1024, 128, 0.5, 4.0, 1.0) * grain(1024, 128, 0.02)[..., None]
write_set("hub_hazard", haz, np.ones((1024, 128), np.float32))

# ---- line: solid white paint, tileable both ways
write_set("hub_line", WHITE * grain(512, 128, 0.015)[..., None], np.ones((512, 128), np.float32))

# ---- slot mark: 1 x 1 m, corner brackets 0.25 m thick, arms 0.45 m, centre dot 0.25 m, on the ground colour
S = 512
img = Image.new("L", (S * SS, S * SS), 0)
d = ImageDraw.Draw(img)
m_px = S * SS                                        # px per metre (the quad is 1 m)
t, arm, inset = 0.25 * m_px, 0.45 * m_px, 0.02 * m_px
for cx, cy in ((0, 0), (1, 0), (0, 1), (1, 1)):
    x0 = inset if cx == 0 else m_px - inset - arm
    y0 = inset if cy == 0 else m_px - inset - arm
    xs = inset if cx == 0 else m_px - inset - t
    ys = inset if cy == 0 else m_px - inset - t
    d.rectangle([x0, ys, x0 + arm, ys + t], fill=255)
    d.rectangle([xs, y0, xs + t, y0 + arm], fill=255)
r = 0.125 * m_px
d.ellipse([m_px / 2 - r, m_px / 2 - r, m_px / 2 + r, m_px / 2 + r], fill=255)
sm = np.asarray(img.resize((S, S), Image.BOX), np.float32) / 255
write_set("hub_slot", (GROUND * (1 - sm[..., None]) + WHITE * sm[..., None]) * grain(S, S, 0.015)[..., None], sm)

# ---- label atlases: 2048, 4 columns x 16 rows of 512 x 128 cells
WORDS = ["GUN RANGE", "VEHICLE RANGE", "ENEMY LINE-UP", "TERMINIDS", "AUTOMATONS", "ILLUMINATE", "SPARE",
         "FRIENDLY LINE-UP", "SMALL", "MEDIUM", "LARGE", "POI LINE-UP", "POI SPAWN", "PARTICLE ROOM", "AUDIO ROOM",
         "LOOKOUT TOWER", "THANK YOU", "RACE START", "TELEPORT", "FIRING LINE", "START LINE", "SHORT", "LONG",
         "10 M", "25 M", "50 M", "75 M", "100 M", "150 M", "200 M",
         "5 M", "15 M", "30 M", "55 M",                # added 2026-11-21 (audio room); appended so no cell moves
         "LOOKOUT", "16.7 DEG", "18 DEG", "25 DEG",    # added 2026-11-21 (tower, test flights), cells 34-37
         "↑ LIFT",                                 # added 2026-11-21 (tower lift bay sign), cell 38: up arrow + LIFT
         "20 M", "195 M"]                              # added 2026-11-21 (0.2.152a range floor markings), cells 39-40
PLOTS = [f"P{i:02d}" for i in range(1, 61)]
CW, CH, COLS = 512, 128, 4
cells = {}


def arrow_text_mask(word):
    """An up arrow (drawn, the stencil font has no arrow glyph) as tall as the caps, then the word; centred together."""
    tm, _ = text_mask(CW, CH, [(word, 1.0)], max_frac_w=0.88, height_frac=0.70)
    rows, cols = np.nonzero(tm > 0.5)
    r0, r1, c0, c1 = rows.min(), rows.max() + 1, cols.min(), cols.max() + 1
    cap = r1 - r0
    aw, gap = 0.9 * cap, 0.35 * cap
    x0 = (CW - (aw + gap + (c1 - c0))) / 2
    tm = np.roll(tm, int(round(x0 + aw + gap - c0)), axis=1)
    img = Image.new("L", (CW * SS, CH * SS), 0)
    pts = [(0.0, 0.5), (0.5, 0.0), (1.0, 0.5), (0.68, 0.5), (0.68, 1.0), (0.32, 1.0), (0.32, 0.5)]
    ImageDraw.Draw(img).polygon([((x0 + px * aw) * SS, (r0 + py * cap) * SS) for px, py in pts], fill=255)
    return np.maximum(tm, np.asarray(img.resize((CW, CH), Image.BOX), np.float32) / 255)


def atlas(name, words):
    A = 2048
    alb = np.broadcast_to(PLATE, (A, A, 3)).copy()
    paint = np.zeros((A, A), np.float32)
    table = []
    for i, word in enumerate(words):
        c, rrow = i % COLS, i // COLS
        m = arrow_text_mask(word[2:]) if word.startswith("↑ ") else             text_mask(CW, CH, [(word, 1.0)], max_frac_w=0.88, height_frac=0.70)[0]
        y0, x0 = rrow * CH, c * CW
        paint[y0:y0 + CH, x0:x0 + CW] = m
        table.append({"cell": i, "text": word, "col": c, "row": rrow, "px": [x0, y0, x0 + CW, y0 + CH],
                      "uv": [x0 / A, y0 / A, (x0 + CW) / A, (y0 + CH) / A]})
    alb = alb * (1 - paint[..., None]) + WHITE * paint[..., None]
    write_set(name, alb * grain(A, A, 0.015)[..., None], paint)
    cells[name] = {"file": f"{name}_albedo_2048.png", "size_px": [A, A], "cell_px": [CW, CH], "columns": COLS,
                   "rows_used": (len(words) + COLS - 1) // COLS, "unused_cells": "plain plate",
                   "uv_note": "uv = [u0, v0, u1, v1], glTF convention (origin at the image's top-left); text is "
                              "upright with the image top as the far side",
                   "cells": table}


atlas("hub_labels", WORDS)
atlas("hub_plots", PLOTS)


# ---- pads (lobby-pad style): plate, 0.25 m hazard frame, white stencil label + STAND HERE with a 3 px dark outline
def pad(name, metres, label, periods):
    P = 1024
    fr = round(0.25 * P / metres)
    y, x = np.mgrid[0:P, 0:P]
    frame = (x < fr) | (y < fr) | (x >= P - fr) | (y >= P - fr)
    st = stripes(P, P, metres, metres, metres / periods)
    plate = TEAL * grain(P, P, 0.04)[..., None]
    alb = np.where(frame[..., None], st, plate)
    inner = P - 2 * fr
    m, o = text_mask(inner, inner, [(label, 1.0), ("STAND HERE", 0.55)], max_frac_w=0.86, height_frac=0.34,
                     outline=3)
    # the label block sits in the front (lower) half, as the lobby pads
    blk_m, blk_o = np.zeros((P, P), np.float32), np.zeros((P, P), np.float32)
    shift = inner // 4
    blk_m[fr:fr + inner, fr:fr + inner] = np.roll(m, shift, axis=0)
    blk_o[fr:fr + inner, fr:fr + inner] = np.roll(o, shift, axis=0)
    outline_only = np.clip(blk_o - blk_m, 0, 1)
    alb = alb * (1 - outline_only[..., None]) + np.array(OUTLINE, np.float32) / 255 * outline_only[..., None]
    alb = alb * (1 - blk_m[..., None]) + WHITE * blk_m[..., None]
    write_set(name, alb, np.clip(blk_m + outline_only, 0, 1))


pad("hub_pad_teleport", 4.0, "TELEPORT", 12)        # 0.333 m stripe period, as the lobby pads
pad("hub_pad_return", 3.0, "RETURN TO HUB", 9)

# ---- destination board: 6 x 4 m face (1536 x 1024, 256 px per m)
BW, BH = 1536, 1024
board = np.broadcast_to(PLATE, (BH, BW, 3)).copy()
paint = np.zeros((BH, BW), np.float32)
head_h = 160                                         # 0.625 m teal header
board[:head_h] = TEAL
hm, _ = text_mask(BW, head_h, [("TELEPORT DESTINATIONS", 1.0)], max_frac_w=0.9, height_frac=0.6)
board[:head_h] = board[:head_h] * (1 - hm[..., None]) + WHITE * hm[..., None]
paint[:head_h] = np.maximum(paint[:head_h], hm)
HUB = ["HUB SPAWN", "GUN RANGE", "VEHICLE RANGE", "ENEMY LINE-UP", "FRIENDLY LINE-UP", "POI SPAWN", "POI LINE-UP",
       "RACE START", "PARTICLE ROOM", "AUDIO ROOM", "LOOKOUT TOWER", "THANK YOU"]
BIOMES = ["N  ICY GLACIER", "NE  TUNDRA", "E  FOREST", "SE  SWAMP", "S  VOLCANIC JUNGLE", "SW  MAGMA DESERT",
          "W  DESERT DUNES", "NW  CITY"]
col_w = BW // 2
row_h = (BH - head_h - 40) // 13                     # 13 rows: a column title + 12 entries (about 0.25 m letters)
for ci, (title, items) in enumerate((("HUB", HUB), ("BIOMES", BIOMES))):
    x0 = ci * col_w
    for ri, txt in enumerate([title] + items):
        y0 = head_h + 20 + ri * row_h
        m, _ = text_mask(col_w - 80, row_h, [(txt, 1.0)], max_frac_w=0.96, height_frac=0.72 if ri else 0.8)
        if ri == 0:                                  # column title in teal
            board[y0:y0 + row_h, x0 + 40:x0 + col_w - 40] = (board[y0:y0 + row_h, x0 + 40:x0 + col_w - 40]
                                                           * (1 - m[..., None]) + TEAL * m[..., None])
        else:
            board[y0:y0 + row_h, x0 + 40:x0 + col_w - 40] = (board[y0:y0 + row_h, x0 + 40:x0 + col_w - 40]
                                                           * (1 - m[..., None]) + WHITE * m[..., None])
        paint[y0:y0 + row_h, x0 + 40:x0 + col_w - 40] = np.maximum(paint[y0:y0 + row_h, x0 + 40:x0 + col_w - 40], m)
board[head_h:, col_w - 3:col_w + 3] = TEAL * 0.6     # 2.3 cm divider (on a 6 m board at reading distance: fine)
write_set("hub_board", board * grain(BH, BW, 0.015)[..., None], paint)

# ---- steel (added 2026-11-21; FINAL-SET-2 2026-11-21, Visual's value rule for the dark sky): light grey painted
# steel, bolted plates, edge wear and dirt; tileable over 1 m (512 px/m); tower frame, console post, board back, posts.
# 2 x 2 plates of 0.5 m (1 cm seams on the plate edges, wrapping), 4 bolts per plate (2.4 cm heads, 4 cm in from each
# corner), soft bare-metal wear along the seams, broad dirt (>= 0.25 m, no fine high-contrast detail: moire rule) and
# grime in the seams. Albedo mean about 0.21 linear (target 0.18-0.25).
# The two RNG grains are still drawn first, so every texture after the steel keeps its exact pixels; all new noise
# comes from RNG2.
SIZE["hub_steel"] = "512"
T = 512
fine = grain(T, T, 0.03)
broad = grain(T, T, 0.02)
RNG2 = np.random.default_rng(2153)


def blotch(n, min_wave_px):
    fy, fx = np.meshgrid(np.fft.fftfreq(n) * n, np.fft.fftfreq(n) * n, indexing="ij")
    w = np.real(np.fft.ifft2(np.fft.fft2(RNG2.normal(0, 1, (n, n))) * ((np.hypot(fx, fy) >= 1) &
                                                                       (np.hypot(fx, fy) <= n / min_wave_px))))
    return np.tanh(w / w.std()).astype(np.float32)


def gauss(d, fwhm):
    return np.exp(-0.5 * (d / (fwhm / 2.355)) ** 2)


cm = (np.arange(T, dtype=np.float32) + 0.5) / T                     # metres in the 1 m tile
U, V = np.meshgrid(cm, cm)
du, dv = np.abs(((U + 0.25) % 0.5) - 0.25), np.abs(((V + 0.25) % 0.5) - 0.25)   # metres to the nearest plate edge
seam_d = np.minimum(du, dv)
seam = gauss(seam_d, 0.010)                                          # 1 cm groove
bu, bv = np.abs(((U % 0.5) - 0.25)) - 0.21, np.abs(((V % 0.5) - 0.25)) - 0.21   # bolt centres 4 cm in from corners
bolt_r = np.hypot(bu, bv)
bolt = np.sqrt(np.clip(1 - (bolt_r / 0.012) ** 2, 0, 1))            # 2.4 cm domed heads
bolt_ring = gauss(bolt_r - 0.013, 0.006)
low, mid = blotch(T, 0.5 * T), blotch(T, 0.25 * T)
wear = np.clip(1.8 * blotch(T, 0.25 * T) - 0.8, 0, 1) * gauss(seam_d, 0.05) + 0.6 * bolt * np.clip(mid, 0, 1)
wear = np.clip(wear, 0, 1)
dirt = np.clip(0.5 + 0.5 * low, 0, 1) * 0.10 + 0.25 * gauss(seam_d, 0.03)
PAINT, BARE = hexc("#8C9094"), hexc("#A4A6A8")
steel = (PAINT * (1 - wear[..., None]) + BARE * wear[..., None]) * (1 - dirt)[..., None]     * (1 - 0.12 * seam - 0.05 * bolt_ring)[..., None] * (fine * broad)[..., None]
save(steel, "hub_steel_albedo_512.png")
save(np.dstack([0.03 + 0.57 * wear,
                np.clip(0.70 + 0.06 * low + 0.03 * mid + 0.10 * dirt - 0.30 * wear, 0.35, 0.95),
                np.clip(1 - 0.30 * seam - 0.20 * bolt_ring - 0.04 * (1 + low) / 2, 0.6, 1)]).astype(np.float32),
     "hub_steel_mra_512.png")
hh = -1.0 * seam + 1.2 * bolt + 0.15 * low                              # seams in, bolt heads out, faint plate warp
gx = (np.roll(hh, -1, 1) - np.roll(hh, 1, 1)) / 2
gy = (np.roll(hh, -1, 0) - np.roll(hh, 1, 0)) / 2
nn = np.dstack([-gx * 6, gy * 6, np.ones((T, T), np.float32)])
nn /= np.linalg.norm(nn, axis=2, keepdims=True)
save(nn * 0.5 + 0.5, "hub_steel_normal_512.png")


# ---- tower lift pads (added 2026-11-21): 3 x 3 m, pad style in amber (not teleport teal), 0.25 m hazard frame,
# a white arrow in the far (upper) half pointing up (image top) or down (image bottom), the label + STAND HERE in the
# front half, all with the 3 px dark outline. Drawn after the steel so every texture above keeps its pixels.
AMBER = hexc("#E8A623")


def lift_pad(name, label, up):
    P, metres = 1024, 3.0
    SIZE[name] = "1024"
    fr = round(0.25 * P / metres)
    y, x = np.mgrid[0:P, 0:P]
    frame = (x < fr) | (y < fr) | (x >= P - fr) | (y >= P - fr)
    alb = np.where(frame[..., None], stripes(P, P, metres, metres, metres / 9), AMBER * grain(P, P, 0.04)[..., None])
    inner = P - 2 * fr
    m, o = text_mask(inner, inner, [(label, 1.0), ("STAND HERE", 0.55)], max_frac_w=0.86, height_frac=0.34,
                     outline=3)
    blk_m, blk_o = np.zeros((P, P), np.float32), np.zeros((P, P), np.float32)
    shift = inner // 4
    blk_m[fr:fr + inner, fr:fr + inner] = np.roll(m, shift, axis=0)
    blk_o[fr:fr + inner, fr:fr + inner] = np.roll(o, shift, axis=0)
    # arrow: 1.0 m wide head, 0.36 m shaft, 0.95 m tall, centred in the far half
    k = P * SS / metres                              # supersampled px per metre
    cx, cy = P * SS / 2, (fr + inner / 4) * SS
    s = 1 if up else -1                              # pts point up (image y grows downward); flip for down
    pts = [(-0.5, 0.0), (0.0, -0.475), (0.5, 0.0), (0.18, 0.0), (0.18, 0.475), (-0.18, 0.475), (-0.18, 0.0)]
    poly = [(cx + px * k, cy + s * py * k) for px, py in pts]
    img = Image.new("L", (P * SS, P * SS), 0)
    ImageDraw.Draw(img).polygon(poly, fill=255)
    am = np.asarray(img.resize((P, P), Image.BOX), np.float32) / 255
    ao = np.asarray(img.filter(ImageFilter.MaxFilter(2 * 3 * SS + 1)).resize((P, P), Image.BOX), np.float32) / 255
    blk_m, blk_o = np.maximum(blk_m, am), np.maximum(blk_o, ao)
    outline_only = np.clip(blk_o - blk_m, 0, 1)
    alb = alb * (1 - outline_only[..., None]) + np.array(OUTLINE, np.float32) / 255 * outline_only[..., None]
    alb = alb * (1 - blk_m[..., None]) + WHITE * blk_m[..., None]
    write_set(name, alb, np.clip(blk_m + outline_only, 0, 1))


lift_pad("hub_pad_lift", "LIFT UP", True)
lift_pad("hub_pad_lift_down", "LIFT DOWN", False)

with open(os.path.join(OUT, "hub_atlas_cells.json"), "w", encoding="utf-8") as fh:
    json.dump(cells, fh, indent=1)
print("ok")
