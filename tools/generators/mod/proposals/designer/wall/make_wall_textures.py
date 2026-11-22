"""Texturer: octagon perimeter wall textures (SPEC.md, Designer lead, 2026-11-16). Our own procedural art.

One cell = 30.682 m wide x 30 m tall on 2048 x 2048 px (about 1.5 cm per px), seamless left / right (u wrap);
top and bottom do not wrap. The image is drawn as a picture of the wall: the floor (z 0) is the image's BOTTOM row,
the top rail (z 30) its TOP row. In glTF UV terms (origin at the image's top-left) that is v_gltf = 1 - z / 30.
Bands from the floor up:
  0 .. 1.5 m   dark base         #2E2F31, roughness 0.85
  1.5 .. 3.0   hazard band       #E8B923 / #1E1C1A, 45 deg, broad: 31 periods per cell = 0.99 m along the wall
  3.0 .. 3.2   dark trim         #2E2F31
  3.2 .. 29.0  panels            #74726D, soft seams at the cell edges and at z 10 / 20 (4.5 % darker, 5.5 cm),
                                 faint tiling mottling within +-3 % luma
  29.0 .. 30   top rail          #9A9893
MRA: R = metal 0.1, G = roughness 0.8 (base 0.85), B = AO 1 (0.97 in the seams).
Normal: tangent space, R = +X (image right), G = +Y (image up), B = +Z; nearly flat, faint seam grooves and faint
steps at the band edges. No fine high-contrast detail anywhere (moire lesson).
Usage: python -I make_wall_textures.py [out dir]
"""
import os
import sys

import numpy as np
from PIL import Image

OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.dirname(os.path.abspath(__file__))
N = 2048
CELL_W, CELL_H = 30.682, 30.0
PXU, PXV = N / CELL_W, N / CELL_H                    # 66.75 px per m along the wall, 68.27 px per m up
RNG = np.random.default_rng(1116)
hexc = lambda s: np.array([int(s[i:i + 2], 16) for i in (1, 3, 5)], np.float32) / 255

DARK, YEL, BLK = hexc("#2E2F31"), hexc("#E8B923"), hexc("#1E1C1A")
PANEL, RAIL = hexc("#74726D"), hexc("#9A9893")

col = np.arange(N, dtype=np.float32) + 0.5
x_m = col / PXU                                      # metres along the wall (image columns)
z_m = (N - (np.arange(N, dtype=np.float32) + 0.5)) / PXV   # metres up (image rows, row 0 = top = z 30)
X, Z = np.meshgrid(x_m, z_m)


def above(z0):
    """1 above height z0, 0 below, with a 1 px soft edge (no aliasing on band borders)."""
    return np.clip((Z - z0) * PXV + 0.5, 0, 1)


def band(z0, z1):
    return above(z0) - above(z1)


# -- hazard stripes, 4x4 supersampled so the 45 deg edges are smooth; period fits the cell exactly (u wrap)
PERIOD = CELL_W / 31
acc = np.zeros((N, N), np.float32)
for oy in (0.125, 0.375, 0.625, 0.875):
    for ox in (0.125, 0.375, 0.625, 0.875):
        s = ((X + (ox - 0.5) / PXU) + (Z - (oy - 0.5) / PXV)) / PERIOD
        acc += (s % 1.0) < 0.5
yel_cov = acc / 16


def periodic_noise(lo, hi):
    """Band-limited noise, periodic in both axes (only the u wrap is needed)."""
    f = np.fft.fftfreq(N) * N
    fx, fy = np.meshgrid(f, f)
    r = np.hypot(fx, fy)
    spec = np.fft.fft2(RNG.normal(0, 1, (N, N))) * ((r >= lo) & (r <= hi))
    n = np.real(np.fft.ifft2(spec)).astype(np.float32)
    return n / n.std()


mottle = periodic_noise(2, 10)                       # soft 3-15 m patches
grain = periodic_noise(200, 900)                     # very fine, very faint
shade = 1 + 0.03 * np.tanh((0.012 * mottle + 0.004 * grain) / 0.03)   # within +-3 %, no hard clip


def groove(dist_m, fwhm_m):
    s = fwhm_m / 2.355
    return np.exp(-0.5 * (dist_m / s) ** 2)


dx = np.minimum(X, CELL_W - X)                       # distance to the cell edge (u wrap: half each side)
seam_v = groove(dx, 0.055)
seam_h = np.maximum(groove(np.abs(Z - 10.0), 0.055), groove(np.abs(Z - 20.0), 0.055))
panel_m = band(3.2, 29.0)
seams = np.maximum(seam_v, seam_h) * panel_m         # seams only on the panels

m_base, m_haz, m_trim, m_rail = band(-1, 1.5), band(1.5, 3.0), band(3.0, 3.2), band(29.0, 31)
haz_col = yel_cov[..., None] * YEL + (1 - yel_cov[..., None]) * BLK
albedo = (m_base[..., None] * DARK + m_haz[..., None] * haz_col + m_trim[..., None] * DARK
          + panel_m[..., None] * PANEL * (1 - 0.045 * seams)[..., None] + m_rail[..., None] * RAIL)
# mottling: full on the panels, half elsewhere (the bands stay clean and readable)
albedo *= (1 + (shade - 1) * (0.5 + 0.5 * panel_m))[..., None]


def save(a, name):
    Image.fromarray(np.clip(np.rint(a * 255), 0, 255).astype(np.uint8), "RGB").save(os.path.join(OUT, name))


save(albedo, "wall_albedo_2048.png")

rough = 0.8 + 0.05 * m_base + 0.01 * np.tanh(mottle)
save(np.dstack([np.full((N, N), 0.1, np.float32), rough, 1 - 0.03 * seams]), "wall_mra_2048.png")

# height: seam grooves, base band and trim 2 mm proud of the panels (faint steps), rail 2 mm proud
h = -1.0 * seams + 0.6 * (m_base + m_trim + m_haz) + 0.6 * m_rail
gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) / 2      # wraps left / right
gy = np.gradient(h, axis=0)                          # top / bottom do not wrap
k = 0.5
n = np.dstack([-gx * k, gy * k, np.ones((N, N), np.float32)])   # image rows run down: +Y (up) = -d/drow
n /= np.linalg.norm(n, axis=2, keepdims=True)
save(n * 0.5 + 0.5, "wall_normal_2048.png")
print("ok")
