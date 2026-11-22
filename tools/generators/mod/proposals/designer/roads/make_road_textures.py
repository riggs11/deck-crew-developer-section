"""Texturer: road paint (Designer lead, 2026-11-16; look rules ../biomes/roads.md). Our own procedural art.

Material family: copy of m_sign_metal 0xCCCD68522D7E714E. MRA: R = metal, G = roughness, B = AO. Normal: tangent
space, R = +X (image right), G = +Y (image up), B = +Z (Y+).

Main tile (2048 x 2048): u (image x) = ACROSS the full 24 m road, v (image y) = 24 m ALONG it; about 1.17 cm per px;
seamless along the length (v). Across, from the image's left edge (mirrored on the right):
  0 .. 0.5 m concrete edge band #5A5A58 | 1.0 .. 1.3 m white edge line | lane line centred 6 m (0.25 m, 6 m dash /
  6 m gap, 2 periods per tile) | double yellow 11.625-11.875 and 12.125-12.375 m.
  Asphalt #3C3D3F with faint low-contrast grain (roughness 0.85, metal 0); paint roughness 0.7 and a tiny normal step.
Chequer (1024 x 128): 24 m across x 2 m along, 1 m black / white squares; plus a START / FINISH stencil band of the
same size (white letters on asphalt) to lay next to it.
Kerb (128 x 512): 1 m wide x 4 m along, red #B8322A / white 2 m blocks, tileable along.
Every edge is box-filtered (exact pixel coverage), so lines are smooth; nothing thinner than 0.25 m.
Usage: python -I make_road_textures.py [out dir]
"""
def _font(name):  # public tree: the font folder comes from DS_FONT_DIR (Stencil, Bahnschrift, Arial Bold; not bundled)
    import os as _os
    d = _os.environ.get("DS_FONT_DIR")
    if not d:
        raise SystemExit("set DS_FONT_DIR to a folder holding " + name)
    return _os.path.join(d, name)


import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.abspath(__file__))
RNG = np.random.default_rng(1116)
hexc = lambda s: np.array([int(s[i:i + 2], 16) for i in (1, 3, 5)], np.float32) / 255
ASPHALT, CONCRETE = hexc("#3C3D3F"), hexc("#5A5A58")
WHITE, YELLOW, BLACK = hexc("#E6E4DE"), hexc("#E8B923"), hexc("#1E1C1A")
RED = hexc("#B8322A")
FONT = _font("STENCIL.TTF")


def save(a, name):
    Image.fromarray(np.clip(np.rint(a * 255), 0, 255).astype(np.uint8), "RGB").save(os.path.join(OUT, name))


def cover(n, size_m, a, b, period=None):
    """Exact fraction of each of n pixels (spanning size_m metres) inside [a, b] metres (optionally repeating)."""
    e = np.arange(n + 1, dtype=np.float64) * size_m / n
    x0, x1 = e[:-1], e[1:]
    if period is None:
        return (np.clip(np.minimum(x1, b) - np.maximum(x0, a), 0, None) / (x1 - x0)).astype(np.float32)
    c = np.zeros(n)
    for k in range(-1, int(size_m / period) + 2):
        c += np.clip(np.minimum(x1, b + k * period) - np.maximum(x0, a + k * period), 0, None)
    return (c / (x1 - x0)).astype(np.float32)


def periodic_noise(h, w, lo, hi):
    fy, fx = np.meshgrid(np.fft.fftfreq(h) * h, np.fft.fftfreq(w) * w, indexing="ij")
    r = np.hypot(fx, fy)
    spec = np.fft.fft2(RNG.normal(0, 1, (h, w))) * ((r >= lo) & (r <= hi))
    n = np.real(np.fft.ifft2(spec)).astype(np.float32)
    return n / n.std()


def normal_from(h, k):
    gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) / 2
    gy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) / 2
    n = np.dstack([-gx * k, gy * k, np.ones_like(h)])   # image rows run down: +Y (up) = -d/drow
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    return n * 0.5 + 0.5


# ------------------------------------------------------------------ main road tile -----
N, W = 2048, 24.0
acr = lambda a, b: cover(N, W, a, b)                 # across (columns)
mirror = lambda a, b: np.maximum(acr(a, b), acr(W - b, W - a))
edge_band = mirror(0.0, 0.5)
white_solid = mirror(1.0, 1.3)
yellow = np.maximum(acr(11.625, 11.875), acr(12.125, 12.375))
lane_cols = np.maximum(acr(5.875, 6.125), acr(17.875, 18.125))
dash_rows = cover(N, W, 0.0, 6.0, period=12.0)      # rows: 6 m dash / 6 m gap, 2 periods per tile, wraps exactly

lane = dash_rows[:, None] * lane_cols[None, :]
white = np.maximum(white_solid[None, :], lane)
yel = np.broadcast_to(yellow[None, :], (N, N))
band = np.broadcast_to(edge_band[None, :], (N, N))
grain = periodic_noise(N, N, 60, 700)                # 3-40 cm grain, faint
mott = periodic_noise(N, N, 2, 12)                   # 2-12 m soft patches
shade = 1 + 0.025 * np.tanh((0.012 * grain + 0.012 * mott) / 0.025)

base = ASPHALT * (1 - band[..., None]) + CONCRETE * band[..., None]
paint = np.clip(white + yel, 0, 1)
pcol = (WHITE * white[..., None] + YELLOW * yel[..., None]) / np.maximum(paint, 1e-6)[..., None]
alb = (base * (1 - paint[..., None]) + pcol * paint[..., None]) * shade[..., None]
save(alb, "road_albedo_2048.png")
save(np.dstack([np.zeros((N, N), np.float32), 0.85 - 0.15 * paint, np.ones((N, N), np.float32)]), "road_mra_2048.png")
save(normal_from(paint * 1.0, 0.35), "road_normal_2048.png")   # tiny paint step only, no grain in the normal

# ------------------------------------------------------------------ chequer + START / FINISH -----
CW, CH = 1024, 128                                   # 24 m x 2 m (42.67 px per m)
cols = np.stack([cover(CW, 24.0, k, k + 1) for k in range(24)])    # (24, CW)
rows = np.stack([cover(CH, 2.0, k, k + 1) for k in range(2)])      # (2, CH)
blackfrac = np.zeros((CH, CW), np.float32)
for i in range(24):
    for j in range(2):
        if (i + j) % 2 == 0:
            blackfrac += rows[j][:, None] * cols[i][None, :]
cq = BLACK * blackfrac[..., None] + WHITE * (1 - blackfrac[..., None])
cq *= (1 + 0.01 * periodic_noise(CH, CW, 8, 200))[..., None]
save(cq, "road_chequer_albedo_1024x128.png")
save(np.dstack([np.zeros((CH, CW)), np.full((CH, CW), 0.7), np.ones((CH, CW))]), "road_chequer_mra_1024x128.png")

# START / FINISH stencil band: white letters on asphalt, built 4x and box-filtered; image top = the far side for a
# driver approaching from the image bottom (letters upright for them)
S = 4
img = Image.new("L", (CW * S, CH * S), 0)
f_size = int(CH * S * 0.62)
f = ImageFont.truetype(FONT, f_size)
text = "START / FINISH"
while f.getlength(text) > CW * S * 0.80:
    f_size -= 8
    f = ImageFont.truetype(FONT, f_size)
l, t, r, b = f.getbbox(text)
ImageDraw.Draw(img).text(((CW * S - (r - l)) // 2 - l, (CH * S - (b - t)) // 2 - t), text, font=f, fill=255)
m = np.asarray(img.resize((CW, CH), Image.BOX), np.float32) / 255
sf = (ASPHALT * (1 - m[..., None]) + WHITE * m[..., None]) * (1 + 0.01 * periodic_noise(CH, CW, 8, 200))[..., None]
save(sf, "road_startfinish_albedo_1024x128.png")
save(np.dstack([np.zeros((CH, CW)), 0.85 - 0.15 * m, np.ones((CH, CW))]), "road_startfinish_mra_1024x128.png")

# ------------------------------------------------------------------ kerb -----
KW, KH = 128, 512                                    # 1 m x 4 m, 128 px per m
red_rows = cover(KH, 4.0, 0.0, 2.0)                 # 2 m red, 2 m white: one period per tile, wraps exactly
kerb = RED * red_rows[:, None, None] + WHITE * (1 - red_rows[:, None, None])
kerb = np.broadcast_to(kerb, (KH, KW, 3)) * (1 + 0.01 * periodic_noise(KH, KW, 4, 100))[..., None]
save(kerb, "road_kerb_albedo_128x512.png")
save(np.dstack([np.zeros((KH, KW)), np.full((KH, KW), 0.7), np.ones((KH, KW))]), "road_kerb_mra_128x512.png")
print("ok")
