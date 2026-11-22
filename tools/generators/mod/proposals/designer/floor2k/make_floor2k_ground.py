"""Texturer: neutral ground for the 2000 m floor (Designer lead, 2026-11-16). Our own procedural art.

One 1024 x 1024 tile = 10 m (about 1 cm per px), seamless on all 4 edges (everything is periodic). R&D repeats it
25 times across a 250 m quad.
  ground_albedo_1024.png  plain deck/concrete grey, average #6A6864, total variation within about +-4 % luma:
                          fine even noise + very soft tiling mottling; a faint 10 m panel edge on the tile border
                          (about 5 % darker, about 3.5 cm, soft) and a fainter 2.5 m division (2.5 % darker, about 2 cm, soft)
  ground_mra_1024.png     R = metal 0.05, G = roughness 0.85 (+-0.02), B = AO 1 (0.97 in the seam grooves)
  ground_normal_1024.png  tangent space, R = +X, G = +Y (up, "Y+"), B = +Z; nearly flat, faint seam groove only
No stains, cracks or blobs: nothing that would show the repeat over 2 km. No thin high-contrast lines.
Usage: python -I make_floor2k_ground.py [out dir]
"""
import os
import sys

import numpy as np
from PIL import Image

OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.abspath(__file__))
N = 1024
TILE_M = 10.0
PXM = N / TILE_M                                     # 102.4 px per metre
RNG = np.random.default_rng(1116)                    # fixed seed: same output every run
TARGET = np.array([0x6A, 0x68, 0x64], float) / 255   # average albedo


def periodic_noise(lo_cycles, hi_cycles):
    """Band-limited noise that tiles exactly: white noise filtered in the frequency domain (cycles per tile)."""
    f = np.fft.fftfreq(N) * N
    fx, fy = np.meshgrid(f, f)
    r = np.hypot(fx, fy)
    band = ((r >= lo_cycles) & (r <= hi_cycles)).astype(float)
    spec = np.fft.fft2(RNG.normal(0, 1, (N, N))) * band
    n = np.real(np.fft.ifft2(spec))
    return n / n.std()


def seam(spacing_px, fwhm_m):
    """Soft groove profile (0..1) on lines every spacing_px in x and y, centred on the tile border, periodic."""
    s = fwhm_m * PXM / 2.355                         # gaussian sigma from the full width at half depth
    c = np.arange(N) + 0.5
    d = np.abs(((c + spacing_px / 2) % spacing_px) - spacing_px / 2)   # distance to the nearest line
    p = np.exp(-0.5 * (d / s) ** 2)
    return np.maximum(p[None, :], p[:, None])


fine = periodic_noise(120, 512)                      # grain about 1-8 cm: fine, even
mottle = periodic_noise(2, 8)                        # very soft patches 1.25-5 m, tiling
major = seam(N, 0.035)                               # 10 m panel edge on the tile border
minor = seam(N / 4, 0.02)                            # 2.5 m division
minor = np.where(major > minor, 0, minor)            # the panel edge wins where both meet

# soft limit (tanh), never a hard clip: a clip makes flat plateaus whose edges read as blobs
shade = 1 + 0.03 * np.tanh((0.007 * fine + 0.011 * mottle) / 0.03)   # within +-3 %, about +-2 % typical
shade *= 1 - 0.055 * major - 0.03 * minor            # seams: 5.5 % and 3 % darker at their centre (about 4.5 / 2.5 % on px)
warm = np.array([1.0, 0.995, 0.985])                 # faint warmth, already in the target colour; keep the hue even
albedo = shade[..., None] * TARGET[None, None] * warm[None, None]
albedo *= TARGET / albedo.reshape(-1, 3).mean(0)     # hit the target average exactly


def save(a, name):
    Image.fromarray(np.clip(np.rint(a * 255), 0, 255).astype(np.uint8), "RGB").save(os.path.join(OUT, name))


save(albedo, "ground_albedo_1024.png")

rough = np.clip(0.85 + 0.02 * mottle / max(np.abs(mottle).max(), 1e-6), 0, 1)
save(np.dstack([np.full((N, N), 0.05), rough, 1 - 0.03 * np.maximum(major, minor)]), "ground_mra_1024.png")

h = -(1.0 * major + 0.5 * minor)                     # grooves; strength kept low: nearly flat
gy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) / 2      # periodic gradient so the edges stay seamless
gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) / 2
k = 0.6
n = np.dstack([-gx * k, gy * k, np.ones((N, N))])    # image rows run down: +Y (up) = -d/drow
n /= np.linalg.norm(n, axis=2, keepdims=True)
save(n * 0.5 + 0.5, "ground_normal_1024.png")
print("ok")
