"""Texturer: hub wall / roof / light / grating / ramp textures (hub walls 0.2.151, Designer lead, 2026-11-21).
Our own procedural art (the hub is outside the biomes), hub style, same family as make_hub_textures.py.

Family: copies of m_sign_metal 0xCCCD68522D7E714E (Albedo 0xAC652E43, Mra 0x756F6FA6, Normal 0xCAED6CD6).
MRA: R = metal, G = roughness, B = AO. Normal: tangent space, Y+ (R = +X image right, G = +Y image up, B = +Z).
Walls are drawn as a picture of the wall: the floor is the image BOTTOM row (v_gltf = 1 - z / height).

  hub_wall_*_768               3 m x 3 m cell, 256 px/m, tileable left / right. Hazard foot 0 .. 0.5 m (1 m period,
                               3 periods per cell), dark steel #5E6267 panels 0.5 .. 2.8 m with a soft seam at the
                               cell edge, light top rail #9A9893 2.8 .. 3.0 m. Matte
  hub_wall5_*_768x1280         the same for the 5 m rooms: panels 0.5 .. 4.8 m, rail 4.8 .. 5.0 m
  hub_wall_backstop_*_768x1536 6 m: same bands (rail 5.8 .. 6.0 m) + a dark plate 3.6 .. 4.6 m with "BACKSTOP"
  hub_roof_*_1024              5 m x 5 m steel panel (204.8 px/m), seams at the cell edges, tileable both ways
  Painted sets (walls, roof, ramp; fix delta 0.2.153w1): metal 0.03 paint, soft bare-metal wear only along seams /
  on tread tops, real roughness variation and AO (painted_mra); albedos and normals unchanged
  hub_light_*_512              warm near-white bright paint, roughness 0.2, tileable both ways (no emissive slot,
                               VERIFIED); hub_light_emissive_mask.png (white = lit) for a later emissive material
  hub_wall_interior_*_768x1280 room inner faces: pale #B9B7B1, 3 x 5 m cell, seams, 0.3 m light band at 4.2 m
  hub_floor_interior_*_768     room floor: pale #A8A6A0, 3 x 3 m cell, faint grid, tileable both ways
  hub_grating_*_1024           2 m x 2 m (512 px/m): bearing bars 12 cm along v, cross bars 10 cm along u, both at
                               0.5 m pitch, low contrast (gaps mid grey); tileable both ways (Review 9)
  hub_ramp_*_1024              2.5 m x 2.5 m (409.6 px/m): low-contrast tread plate, 0.25 m pitch lozenges, tileable
Usage: OPENBLAS_NUM_THREADS=1 python -I make_hub_wall_textures.py [out dir] [--next]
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

ARGS = [x for x in sys.argv[1:] if not x.startswith("--")]
OUT = ARGS[0] if ARGS else os.path.dirname(os.path.abspath(__file__))
NEXT = "--next" in sys.argv                          # next set after FINAL-SET-2: steel back to its real paint value
RNG = np.random.default_rng(1151)
FONT = _font("STENCIL.TTF")
hexc = lambda s: np.array([int(s[i:i + 2], 16) for i in (1, 3, 5)], np.float32) / 255
YEL, BLK, WHITE = hexc("#E8B923"), hexc("#1E1C1A"), hexc("#E6E4DE")
STEEL, RAIL, PLATE = hexc("#5E6267"), hexc("#9A9893"), hexc("#2A2B2D")   # steel: #45484C lifted to 0.12 linear,
#                                                                           same hue (FINAL-SET-2: dark-sky value rule)
LIGHT, LIGHT_EMIT = hexc("#FBF3E4"), hexc("#FFF1DA")
LIGHT_BAND = LIGHT
if NEXT:                                             # next set after FINAL-SET-2 (real albedo, lead 2026-11-21, audit A + F)
    STEEL = hexc("#45484C")                          # real dark grey paint, 0.064 linear
    BLK, PLATE = hexc("#373431"), hexc("#333537")    # black paint / plate up to about 0.035 linear, hue kept
    LIGHT_BAND = hexc("#EEE6D8")                     # interior light band: white paint cap 0.80 (hub_light itself ships
                                                     # as a colour-only emissive, its maps are unused: left as is)
SS = 4


def save(a, name):
    Image.fromarray(np.clip(np.rint(a * 255), 0, 255).astype(np.uint8), "RGB").save(os.path.join(OUT, name))


def grain(h, w, amp, lo=3):
    """Faint periodic variation (safe on tileable textures), within +-amp, no hard clip."""
    fy, fx = np.meshgrid(np.fft.fftfreq(h) * h, np.fft.fftfreq(w) * w, indexing="ij")
    r = np.hypot(fx, fy)
    n = np.real(np.fft.ifft2(np.fft.fft2(RNG.normal(0, 1, (h, w))) * ((r >= lo) & (r <= max(h, w) / 3))))
    return (1 + amp * np.tanh(n / n.std())).astype(np.float32)


# Painted-steel MRA (0.2.153w1 fix delta, lead 2026-11-21: metal 0.6 read plasticky / dark under the starfield).
# Paint is non-metal (0.03); bare metal only in soft edge wear along seams. Roughness and AO vary for real. Every new
# random draw comes from RNG2, so the RNG sequence of the albedo grain (and every albedo / normal) stays byte-identical.
RNG2 = np.random.default_rng(2153)
PAINT_METAL, BARE_METAL = 0.03, 0.6


def blotch(h, w, lo, min_wave_px):
    """Periodic noise in -1..1 with wavelengths from the image size / lo down to min_wave_px (no detail finer than
    that: the 0.25 m moire rule)."""
    fy, fx = np.meshgrid(np.fft.fftfreq(h) * h, np.fft.fftfreq(w) * w, indexing="ij")
    r = np.hypot(fx, fy)
    n = np.real(np.fft.ifft2(np.fft.fft2(RNG2.normal(0, 1, (h, w))) * ((r >= lo) & (r <= max(h, w) / min_wave_px))))
    return np.tanh(n / n.std()).astype(np.float32)


def painted_mra(h, w, px_m, seam_d, step_d=None, floor_z=None):
    """seam_d: metres to the nearest panel seam; step_d: metres to the nearest band step; floor_z: metres above the
    floor (walls). Returns metal, rough, ao."""
    low, mid = blotch(h, w, 1, 0.6 * px_m), blotch(h, w, 1, 0.3 * px_m)
    seam_w = groove(seam_d, 0.12)                                      # 12 cm wide zone along each seam
    wear = np.clip(1.8 * blotch(h, w, 1, 0.3 * px_m) - 0.9, 0, 1) * seam_w     # sparse, soft, broken by noise
    metal = PAINT_METAL + (BARE_METAL - PAINT_METAL) * wear
    rough = np.clip(0.74 + 0.06 * low + 0.03 * mid + 0.06 * groove(seam_d, 0.05) - 0.3 * wear, 0.35, 0.95)
    ao = 1 - 0.16 * groove(seam_d, 0.10) - 0.03 * (1 + low) / 2
    if step_d is not None:
        ao -= 0.06 * groove(step_d, 0.06)
    if floor_z is not None:
        ao -= 0.15 * np.exp(-floor_z / 0.3)                            # contact shadow at the foot of the wall
    return metal.astype(np.float32), rough.astype(np.float32), np.clip(ao, 0.6, 1).astype(np.float32)


def normal_from(h, k, wrap_v):
    gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) / 2
    gy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) / 2 if wrap_v else np.gradient(h, axis=0)
    n = np.dstack([-gx * k, gy * k, np.ones(h.shape, np.float32)])   # rows run down: +Y (up) = -d/drow
    return n / np.linalg.norm(n, axis=2, keepdims=True)


def write_set(name, size, albedo, metal, rough, ao, height, k, wrap_v):
    save(albedo, f"{name}_albedo_{size}.png")
    save(np.dstack([metal, rough, ao]).astype(np.float32), f"{name}_mra_{size}.png")
    save(normal_from(height, k, wrap_v) * 0.5 + 0.5, f"{name}_normal_{size}.png")


def groove(dist_m, fwhm_m):
    return np.exp(-0.5 * (dist_m / (fwhm_m / 2.355)) ** 2)


# ---------------------------------------------------------------- walls: 3 m cell, 256 px/m
PX = 256
CELL = 3.0
W = int(CELL * PX)                                    # 768


def stencil_mask(w, h, text, max_w, cap_h):
    """Mask of one centred stencil line: cap height cap_h px, width at most max_w px (4 x 4 supersampled)."""
    img = Image.new("L", (w * SS, h * SS), 0)
    d = ImageDraw.Draw(img)
    size = 400
    f = ImageFont.truetype(FONT, size)
    b = f.getbbox("H")
    size = int(size * cap_h * SS / (b[3] - b[1]))
    f = ImageFont.truetype(FONT, size)
    while f.getlength(text) > max_w * SS:
        size -= 4
        f = ImageFont.truetype(FONT, size)
    b = f.getbbox(text)
    d.text(((w * SS - (b[2] - b[0])) // 2 - b[0], (h * SS - (b[3] - b[1])) // 2 - b[1]), text, font=f, fill=255)
    return np.asarray(img.resize((w, h), Image.BOX), np.float32) / 255


def wall(name, height_m, plate=None):
    H = int(round(height_m * PX))
    x = (np.arange(W, dtype=np.float32) + 0.5) / PX
    z = (H - (np.arange(H, dtype=np.float32) + 0.5)) / PX           # row 0 = top
    X, Z = np.meshgrid(x, z)
    above = lambda z0: np.clip((Z - z0) * PX + 0.5, 0, 1)            # 1 px soft band edge
    band = lambda z0, z1: above(z0) - above(z1)

    acc = np.zeros((H, W), np.float32)                               # 45 deg hazard, 1 m period (3 per cell)
    for oy in (0.125, 0.375, 0.625, 0.875):
        for ox in (0.125, 0.375, 0.625, 0.875):
            acc += (((X + (ox - 0.5) / PX) + (Z - (oy - 0.5) / PX)) % 1.0) < 0.5
    yc = (acc / 16)[..., None]
    haz_col = yc * YEL + (1 - yc) * BLK

    rail_z = height_m - 0.2
    m_haz, m_pan, m_rail = band(-1, 0.5), band(0.5, rail_z), band(rail_z, height_m + 1)
    seam = groove(np.minimum(X, CELL - X), 0.05) * m_pan             # cell edge (u wrap: half each side)
    albedo = (m_haz[..., None] * haz_col + m_pan[..., None] * STEEL * (1 - 0.06 * seam)[..., None]
              + m_rail[..., None] * RAIL)
    metal, rough, ao = painted_mra(H, W, PX, np.minimum(X, CELL - X), np.minimum(np.abs(Z - 0.5), np.abs(Z - rail_z)), Z)
    hgt = -1.0 * seam + 0.5 * m_haz + 0.6 * m_rail                   # faint grooves / 2 mm band steps
    if plate:
        z0, z1, text = plate
        m_pl = band(z0, z1)
        letters = stencil_mask(W, H, text, max_w=CELL * PX * 0.88, cap_h=0.55 * PX)
        # the mask is centred on the image; shift it to the plate's centre
        shift = int(round((H / 2) - (H - (z0 + z1) / 2 * PX)))
        letters = np.roll(letters, -shift, 0) * m_pl
        plate_col = PLATE * (1 - letters[..., None]) + WHITE * letters[..., None]
        albedo = albedo * (1 - m_pl[..., None]) + plate_col * m_pl[..., None]
        metal = metal * (1 - m_pl) + 0.05 * m_pl
        rough = rough * (1 - m_pl) + (0.75 - 0.05 * letters) * m_pl
        hgt = hgt * (1 - m_pl) + (0.5 + 0.3 * letters) * m_pl
    albedo *= grain(H, W, 0.015)[..., None]
    write_set(name, f"{W}x{H}" if H != W else f"{W}", albedo, metal, rough, ao, hgt, 0.5, False)


wall("hub_wall", 3.0)
wall("hub_wall5", 5.0)
wall("hub_wall_backstop", 6.0, plate=(3.6, 4.6, "BACKSTOP"))

# ---------------------------------------------------------------- roof: 5 m cell, seams at the edges, wraps both ways
N = 1024
RP = N / 5.0
c = (np.arange(N, dtype=np.float32) + 0.5) / RP
X, Y = np.meshgrid(c, c)
seam = np.maximum(groove(np.minimum(X, 5 - X), 0.06), groove(np.minimum(Y, 5 - Y), 0.06))
roof_alb = STEEL * ((1 - 0.06 * seam) * grain(N, N, 0.015))[..., None]
write_set("hub_roof", "1024", roof_alb, *painted_mra(N, N, RP, np.minimum(np.minimum(X, 5 - X), np.minimum(Y, 5 - Y))),
          -seam, 0.5, True)

# ---------------------------------------------------------------- light strip: bright paint (no emissive slot, VERIFIED
# by the Compiler 2026-11-21), plus an emissive mask (white = lit) for a later material that has an emissive slot
L = 512
g = grain(L, L, 0.004)[..., None]
write_set("hub_light", "512", LIGHT * g, np.zeros((L, L), np.float32), np.full((L, L), 0.2, np.float32),
          np.ones((L, L), np.float32), np.zeros((L, L), np.float32), 0.0, True)
save(np.ones((L, L, 3), np.float32), "hub_light_emissive_mask.png")

# ---------------------------------------------------------------- room interiors (skylight roofs, pale insides)
PALE_WALL, PALE_FLOOR = hexc("#B9B7B1"), hexc("#A8A6A0")
H = int(5.0 * PX)                                     # inner wall: 3 x 5 m cell, 768 x 1280, tileable left / right
x = (np.arange(W, dtype=np.float32) + 0.5) / PX
z = (H - (np.arange(H, dtype=np.float32) + 0.5)) / PX
X, Z = np.meshgrid(x, z)
m_light = np.clip((Z - 4.05) * PX + 0.5, 0, 1) - np.clip((Z - 4.35) * PX + 0.5, 0, 1)   # 0.3 m band centred 4.2 m
seam = groove(np.minimum(X, CELL - X), 0.05) * (1 - m_light)
alb = (PALE_WALL * ((1 - 0.05 * seam) * grain(H, W, 0.012))[..., None] * (1 - m_light[..., None])
       + LIGHT_BAND * m_light[..., None])
write_set("hub_wall_interior", f"{W}x{H}", alb, 0.05 * (1 - m_light), 0.8 - 0.6 * m_light, 1 - 0.06 * seam,
          -seam + 0.5 * m_light, 0.5, False)

N = W                                                 # floor: 3 x 3 m cell, 768, faint grid on the cell edges
c = (np.arange(N, dtype=np.float32) + 0.5) / PX
X, Y = np.meshgrid(c, c)
grid = np.maximum(groove(np.minimum(X, CELL - X), 0.04), groove(np.minimum(Y, CELL - Y), 0.04))
write_set("hub_floor_interior", f"{N}", PALE_FLOOR * ((1 - 0.05 * grid) * grain(N, N, 0.012))[..., None],
          np.full((N, N), 0.05, np.float32), np.full((N, N), 0.8, np.float32), 1 - 0.05 * grid, -grid, 0.4, True)

# ---------------------------------------------------------------- grating: 2 m tile, 512 px/m. Review 9: bold and low
# contrast (0.5 m pitch, bars 12 / 10 cm, mid-grey gaps), so it holds from 30 m below and at grazing angles
N = 1024
GP = N / 2.0
acc_b = np.zeros((N, N), np.float32)
acc_c = np.zeros((N, N), np.float32)
for o in (0.125, 0.375, 0.625, 0.875):
    p = (np.arange(N, dtype=np.float32) + o) / GP
    acc_b += (np.abs((p % 0.5) - 0.25) < 0.06)[None, :]
    acc_c += (np.abs((p % 0.5) - 0.25) < 0.05)[:, None]
bear = acc_b / 4                                      # bearing bars along v (12 cm wide, 0.5 m pitch)
cross = acc_c / 4                                     # cross bars along u (10 cm wide, 0.5 m pitch)
bar = np.maximum(bear, cross)
GAP, BAR = hexc("#4C4E50"), hexc("#686A6C")
alb = (GAP * (1 - bar[..., None]) + BAR * bar[..., None]) * grain(N, N, 0.02)[..., None]
write_set("hub_grating", "1024", alb, 0.3 + 0.3 * bar, 0.8 - 0.2 * bar, 0.85 + 0.15 * bar,
          np.maximum(bear, 0.6 * cross), 0.6, True)

# ---------------------------------------------------------------- ramp: tread plate, 2.5 m tile, 0.25 m pitch
N = 1024
TP = N / 2.5
c = (np.arange(N, dtype=np.float32) + 0.5) / TP
X, Y = np.meshgrid(c, c)
P = 0.25
i, j = np.floor(X / P), np.floor(Y / P)
u, v = (X % P) - P / 2, (Y % P) - P / 2
sgn = np.where((i + j) % 2 == 0, 1.0, -1.0)           # lozenges alternate +-45 deg (classic tread plate)
a = (u + sgn * v) / np.sqrt(2)                        # along the lozenge
b = (-sgn * u + v) / np.sqrt(2)                       # across
half_len, r = 0.08 - 0.0175, 0.0175
d = np.hypot(np.maximum(np.abs(a) - half_len, 0), b)
h = np.sqrt(np.clip(1 - d / r, 0, 1))                 # rounded dome
RAMP = hexc("#5E6062")
alb = RAMP * ((1 + 0.03 * h) * grain(N, N, 0.02))[..., None]
# painted tread plate (fix delta): the lozenge tops are worn toward bare metal by boots, softly and unevenly (low
# contrast: the lozenges are under 0.25 m); paint roughness varies broadly; AO darkens the ring at each lozenge foot
scuff = np.clip(0.5 + 0.5 * blotch(N, N, 1, 0.6 * TP), 0, 1)
metal = PAINT_METAL + 0.25 * h * scuff
rough = np.clip(0.72 + 0.06 * blotch(N, N, 1, 0.6 * TP) - 0.15 * h * scuff, 0.35, 0.95)
ring = (d >= r * 0.7) & (d < r * 1.8)
write_set("hub_ramp", "1024", alb, metal, rough, 1 - 0.12 * ring - 0.03 * (1 - scuff), h, 0.6, True)
print("ok")
