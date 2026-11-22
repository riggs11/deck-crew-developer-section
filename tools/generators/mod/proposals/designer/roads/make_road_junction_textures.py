"""Texturer: road junction pieces (Designer lead, 2026-11-17). Our own procedural art, same family and values as
make_road_textures.py (MRA: R = metal, G = roughness, B = AO; normal Y+).

  road_plain_albedo/mra/normal_2048.png  the main tile's asphalt with NO markings: 24 m x 24 m, tileable both ways.
                                         Same seed and same first two noise draws as make_road_textures.py, so it
                                         is pixel-for-pixel the main tile's asphalt (#3C3D3F, roughness 0.85, flat).
  road_edge_strip_albedo/mra_2048x128.png  24 m along (u, image x) x 1.5 m across (v, image y), tileable along u.
                                         Image TOP row = the road's outer edge: 0 .. 0.5 m concrete band #5A5A58,
                                         asphalt, 1.0 .. 1.3 m white #E6E4DE edge line, asphalt to 1.5 m (as the main tile).
  road_stopband_albedo/mra_2048x64.png   24 m along x 0.6 m across, solid white paint, tileable along u.
Usage: OPENBLAS_NUM_THREADS=1 python -I make_road_junction_textures.py [out dir]
"""
import os
import sys

import numpy as np
from PIL import Image

OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.abspath(__file__))
RNG = np.random.default_rng(1116)                    # same seed as make_road_textures.py
hexc = lambda s: np.array([int(s[i:i + 2], 16) for i in (1, 3, 5)], np.float32) / 255
ASPHALT, CONCRETE, WHITE = hexc("#3C3D3F"), hexc("#5A5A58"), hexc("#E6E4DE")


def save(a, name):
    Image.fromarray(np.clip(np.rint(a * 255), 0, 255).astype(np.uint8), "RGB").save(os.path.join(OUT, name))


def cover(n, size_m, a, b):
    """Exact fraction of each of n pixels (spanning size_m metres) inside [a, b] metres."""
    e = np.arange(n + 1, dtype=np.float64) * size_m / n
    return (np.clip(np.minimum(e[1:], b) - np.maximum(e[:-1], a), 0, None) / (e[1:] - e[:-1])).astype(np.float32)


def periodic_noise(h, w, lo, hi):
    fy, fx = np.meshgrid(np.fft.fftfreq(h) * h, np.fft.fftfreq(w) * w, indexing="ij")
    r = np.hypot(fx, fy)
    spec = np.fft.fft2(RNG.normal(0, 1, (h, w))) * ((r >= lo) & (r <= hi))
    n = np.real(np.fft.ifft2(spec)).astype(np.float32)
    return n / n.std()


def mra(rough):
    h, w = rough.shape
    return np.dstack([np.zeros((h, w), np.float32), rough, np.ones((h, w), np.float32)])


# ---- plain asphalt: identical draws to the main tile (grain, then mottling), so the asphalt matches exactly
N = 2048
grain = periodic_noise(N, N, 60, 700)
mott = periodic_noise(N, N, 2, 12)
shade = 1 + 0.025 * np.tanh((0.012 * grain + 0.012 * mott) / 0.025)
save(ASPHALT * shade[..., None], "road_plain_albedo_2048.png")
save(mra(np.full((N, N), 0.85, np.float32)), "road_plain_mra_2048.png")
save(np.broadcast_to(np.array([0.5, 0.5, 1.0], np.float32), (N, N, 3)), "road_plain_normal_2048.png")

# ---- edge strip: 24 m along (2048 px) x 1.5 m across (128 px), the same 85.3 px per m as the main tile
SH = 128
band = cover(SH, 1.5, 0.0, 0.5)[:, None]             # rows: across, row 0 = outer edge
line = cover(SH, 1.5, 1.0, 1.3)[:, None]
g = periodic_noise(SH, N, 4, 700)                    # periodic along u; grain at the same scale
m2 = periodic_noise(SH, N, 1, 6)
sh = 1 + 0.025 * np.tanh((0.012 * g + 0.012 * m2) / 0.025)
base = ASPHALT * (1 - band[..., None]) + CONCRETE * band[..., None]
strip = (base * (1 - line[..., None]) + WHITE * line[..., None]) * sh[..., None]
save(np.broadcast_to(strip, (SH, N, 3)), "road_edge_strip_albedo_2048x128.png")
save(mra(np.broadcast_to(0.85 - 0.15 * line, (SH, N)).astype(np.float32)), "road_edge_strip_mra_2048x128.png")

# ---- stop band: 24 m along x 0.6 m across, solid white paint
BH = 64
p = periodic_noise(BH, N, 4, 700)
save(WHITE * (1 + 0.01 * np.tanh(p))[..., None], "road_stopband_albedo_2048x64.png")
save(mra(np.full((BH, N), 0.7, np.float32)), "road_stopband_mra_2048x64.png")
print("ok")
