"""Texturer: PBR sets for the Modeler's P models (designer/kitbash/pmodels/, lead 2026-11-22: "no more untextured grey
previews"). Our own procedural art; m_sign_metal slots (albedo sRGB, MRA = R metal / G roughness / B AO, normal
tangent Y+). Real-world albedo (Riggs: physically plausible in every lighting mode), 0.02 linear floor, no fine
high-contrast detail under 0.25 m (moire rule: fine detail is low contrast or normal only). All tiles are periodic.

Material slots (make_pmodels.py; world-metre box UVs, 2 m per tile, except the sign face 0..1):
  kit_hesco_fabric_*_1024  2 m tile, 512 px/m. Non-woven tan geotextile (about 0.30 linear) with a faint felt / weave
                           texture, broad dirt, fill-sand stains bleeding down, and the 76 mm welded wire grid laid on
                           it (26 squares per tile, 4 mm galvanised wire: metal and normal relief, a soft contact
                           shadow on the fabric, a slight pillow of fabric between wires)
  kit_hesco_wire_*_256     2 m tile. Weathered galvanised wire / coil-hinge posts (about 0.38 linear)
  kit_galv_*_512           2 m tile, 256 px/m. Galvanised sheet / tube: fine spangle, soft white-rust patches (dielectric,
                           rougher), grime (about 0.40 linear)
  kit_paint_olive_*_512    2 m tile. Olive drab paint (about 0.08 linear), orange peel, sparse chips to grey primer
  kit_sign_face_*_1024x512 0..1 over the sign face. Weathered white paint (0.75 linear, at most 0.80), edge grime,
                           faint streaks from the top edge, light scratches. The stencil text goes on top of it
Memory (BC1 / BC1 / BC5, mips): 2.67 + 0.17 + 0.67 + 0.67 + 1.33 = 5.5 MB.
Usage: OPENBLAS_NUM_THREADS=1 python -I make_pmodel_textures.py [out dir]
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
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, "..", "pm_textures")
os.makedirs(OUT, exist_ok=True)
RNG = np.random.default_rng(20261122)
LUM = np.array([0.2126, 0.7152, 0.0722], np.float32)


def lin(c):
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def srgb(c):
    c = np.clip(c, 0, 1)
    return np.where(c <= 0.0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - 0.055)


def hexl(s):
    return lin(np.array([int(s[i:i + 2], 16) for i in (1, 3, 5)], np.float32) / 255)


def noise(h, w, min_wave_px, max_wave_px=None, aniso=1.0):
    """Periodic noise in -1..1, wavelengths between min_wave_px and max_wave_px (image px); aniso > 1 stretches it
    vertically (streaks)."""
    fy, fx = np.meshgrid(np.fft.fftfreq(h) * h, np.fft.fftfreq(w) * w, indexing="ij")
    wy, wx = fy / h, fx / w                                      # cycles per px
    r = np.hypot(wx, wy * aniso)
    band = (r <= 1 / min_wave_px) & (r >= (1 / max_wave_px if max_wave_px else 0)) & (r > 0)
    n = np.real(np.fft.ifft2(np.fft.fft2(RNG.normal(0, 1, (h, w))) * band))
    return np.tanh(n / n.std()).astype(np.float32)


def normal_from(hgt, k):
    gx = (np.roll(hgt, -1, 1) - np.roll(hgt, 1, 1)) / 2
    gy = (np.roll(hgt, -1, 0) - np.roll(hgt, 1, 0)) / 2
    n = np.dstack([-gx * k, gy * k, np.ones(hgt.shape, np.float32)])      # rows run down: G = +dh/drow (Y+)
    return n / np.linalg.norm(n, axis=2, keepdims=True)


CHANNEL_FLOOR = {"kit_paint_orange", "kit_paint_red_chipped", "kit_paint_yellow", "kit_charred_wood"}


def write(name, size, alb_lin, metal, rough, ao, nrm):
    y = alb_lin @ LUM                                            # 0.02 linear floor, hue kept
    alb_lin = alb_lin * np.maximum(1, 0.02 / np.maximum(y, 1e-6))[..., None]
    if name in CHANNEL_FLOOR:                                    # saturated paints: no channel under 0.03 linear
        alb_lin = np.maximum(alb_lin, 0.03)                      # (Tester, real-albedo rule; a slight lift only)
    save = lambda a, n: Image.fromarray(np.uint8(np.clip(np.rint(a * 255), 0, 255))).save(os.path.join(OUT, n))
    save(srgb(alb_lin), f"{name}_albedo_{size}.png")
    save(np.dstack([metal, np.clip(rough, 0.05, 1), np.clip(ao, 0, 1)]), f"{name}_mra_{size}.png")
    save(nrm * 0.5 + 0.5, f"{name}_normal_{size}.png")
    print(f"{name:18s} {size:9s} lum mean {(alb_lin @ LUM).mean():.3f} min {(alb_lin @ LUM).min():.3f} "
          f"max {(alb_lin @ LUM).max():.3f}  metal {metal.mean():.2f}  rough {rough.mean():.2f}")


def galvanised(N, metres, seed_tint, base_lum, rust_cover):
    """Galvanised steel, tile of `metres`: spangle (2-4 cm crystals, +-4 %), white rust (zinc oxide: lighter, rough,
    dielectric) in broad patches, grime. Returns albedo (linear), metal, rough, ao, height."""
    ppm = N / metres
    # spangle: Voronoi crystals on a periodic grid
    k = max(4, int(metres / 0.03))
    pts = RNG.random((k * k // 2, 2)) * N
    yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
    d = np.full((N, N), 1e9, np.float32)
    lab = np.zeros((N, N), np.int32)
    for i, (py, px) in enumerate(pts):
        for oy in (-N, 0, N):
            for ox in (-N, 0, N):
                dd = (yy - py - oy) ** 2 + (xx - px - ox) ** 2
                m = dd < d
                d[m] = dd[m]
                lab[m] = i
    sp = RNG.uniform(-1, 1, len(pts)).astype(np.float32)[lab]
    rust = 0.6 * np.clip(0.8 * noise(N, N, 0.3 * ppm) + 1.6 * rust_cover - 0.8, 0, 1)    # soft patches >= 0.3 m
    grime = np.clip(0.5 + 0.5 * noise(N, N, 0.25 * ppm), 0, 1)
    zinc = hexl(seed_tint) * (base_lum / float(hexl(seed_tint) @ LUM))
    oxide = hexl("#C9CBC6") * (0.48 / float(hexl("#C9CBC6") @ LUM))
    alb = zinc * (1 + 0.07 * sp)[..., None] * (1 - rust[..., None]) + oxide * rust[..., None]
    alb *= (1 - 0.18 * grime)[..., None]
    metal = 0.9 * (1 - rust) + 0.05 * rust
    rough = 0.42 + 0.05 * sp + 0.33 * rust + 0.10 * grime
    ao = 1 - 0.04 * grime
    hgt = 0.15 * sp + 0.4 * rust
    return alb.astype(np.float32), metal.astype(np.float32), rough.astype(np.float32), ao.astype(np.float32), hgt


# ---------------------------------------------------------------------------------------------- Hesco fabric
N, M = 1024, 2.0
ppm = N / M
yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
fabric = hexl("#B3A27F") * (0.30 / float(hexl("#B3A27F") @ LUM))        # tan geotextile, 0.30 linear
felt = noise(N, N, 2, 6)                                                 # 4-12 mm fibres, low contrast
weave = 0.5 * (np.sin(2 * np.pi * xx / 3) * np.sin(2 * np.pi * yy / 3))   # 6 mm weave, normal mostly
dirt = noise(N, N, 0.3 * ppm)                                            # broad dirt >= 0.3 m
stain = np.clip(1.2 * noise(N, N, 0.02 * ppm, 0.4 * ppm, aniso=10.0) - 0.5, 0, 1)  # fill-sand bleed: thin vertical runs
sand = hexl("#8C7553") * (0.16 / float(hexl("#8C7553") @ LUM))           # wet sand stain, darker / browner
# welded wire grid: 26 x 26 squares per 2 m tile (76.9 mm), 4 mm wire, horizontal wires on top of the vertical ones
P = N / 26
du = np.abs(((xx + 0.5) % P) - P / 2)                                    # px from the nearest vertical wire
dv = np.abs(((yy + 0.5) % P) - P / 2)
R = 0.002 * ppm                                                          # wire radius in px (2 mm)
SS = 0.5                                                                 # soft AA
wv = np.clip((R - du) / SS + 0.5, 0, 1)                                  # vertical wire coverage
wh = np.clip((R - dv) / SS + 0.5, 0, 1)                                  # horizontal (front) wire coverage
wire = np.maximum(wv, wh)
prof_v = np.sqrt(np.clip(1 - (du / R) ** 2, 0, 1))
prof_h = np.sqrt(np.clip(1 - (dv / R) ** 2, 0, 1))
pillow = (np.cos(np.pi * du / (P / 2)) * 0 + np.sin(np.pi * np.minimum(du, P / 2) / (P / 2)) *
          np.sin(np.pi * np.minimum(dv, P / 2) / (P / 2)))              # fabric bulges between wires
contact = np.exp(-0.5 * (np.minimum(du, dv) / (0.006 * ppm)) ** 2) * (1 - wire)    # soft shadow beside the wires
galv_w = hexl("#A3A5A2") * (0.38 / float(hexl("#A3A5A2") @ LUM))
alb = fabric * (1 + 0.035 * felt + 0.012 * weave)[..., None] * (1 + 0.10 * dirt)[..., None]
alb = alb * (1 - stain[..., None] * 0.35) + sand * stain[..., None] * 0.35
alb = alb * (1 - 0.25 * contact)[..., None]
alb = alb * (1 - wire[..., None]) + galv_w * (1 - 0.15 * np.clip(dirt, 0, 1))[..., None] * wire[..., None]
metal = 0.75 * wire
rough = (0.88 + 0.03 * felt - 0.04 * stain) * (1 - wire) + 0.5 * wire
ao = 1 - 0.30 * contact - 0.05 * (1 - pillow) * (1 - wire)
hgt = 0.25 * pillow + 0.04 * felt + 0.03 * weave + np.maximum(1.2 + prof_h, 1.0 * prof_v) * (wire > 0) * \
    np.maximum(prof_h, prof_v)
write("kit_hesco_fabric", "1024", alb, metal, rough, ao, normal_from(hgt, 2.0))
# LOD0 variant (Modeler 2026-11-22: LOD0 has a real weld-mesh shell 12 mm off the fabric, slot kit_hesco_mesh): the same
# fabric, dirt and stains, no painted wires; the pillowing and a softer, wider contact shadow under the shell wires stay
FAB = fabric * (1 + 0.035 * felt + 0.012 * weave)[..., None] * (1 + 0.10 * dirt)[..., None]
FAB = FAB * (1 - stain[..., None] * 0.35) + sand * stain[..., None] * 0.35
shade = np.exp(-0.5 * (np.minimum(du, dv) / (0.010 * ppm)) ** 2)          # 12 mm off the fabric: a broader, fainter shadow
FAB = FAB * (1 - 0.15 * shade)[..., None]
write("kit_hesco_fabric_lod0", "1024", FAB, np.zeros((N, N), np.float32), 0.88 + 0.03 * felt - 0.04 * stain,
      1 - 0.18 * shade - 0.05 * (1 - pillow), normal_from(0.25 * pillow + 0.04 * felt + 0.03 * weave, 2.0))

# ---------------------------------------------------------------------------------------------- galvanised sets
a, m_, r_, o_, h_ = galvanised(256, 2.0, "#A3A5A2", 0.36, 0.45)            # wire / coil-hinge posts: weathered
write("kit_hesco_wire", "256", a, m_, r_, o_, normal_from(h_, 1.0))
a, m_, r_, o_, h_ = galvanised(512, 2.0, "#ABADAA", 0.42, 0.30)            # sign tray / posts / bases / bolts
write("kit_galv", "512", a, m_, r_, o_, normal_from(h_, 1.5))

# ---------------------------------------------------------------------------------------------- olive drab paint
N, M = 512, 2.0
ppm = N / M
olive = hexl("#565C38") * (0.08 / float(hexl("#565C38") @ LUM))
peel = noise(N, N, 2, 6)
chip = np.clip(3.0 * noise(N, N, 0.02 * ppm, 0.08 * ppm) - 2.4, 0, 1)      # sparse 2-8 cm chips
primer = hexl("#6E6E68") * (0.12 / float(hexl("#6E6E68") @ LUM))
dirt = noise(N, N, 0.3 * ppm)
alb = olive * (1 + 0.03 * peel + 0.12 * dirt)[..., None]
alb = alb * (1 - chip[..., None]) + primer * chip[..., None]
write("kit_paint_olive", "512", alb, 0.03 + 0.0 * chip, 0.62 + 0.04 * peel + 0.06 * dirt + 0.1 * chip,
      1 - 0.05 * chip, normal_from(0.05 * peel - 0.4 * chip, 2.0))

# ---------------------------------------------------------------------------------------------- sign face
H, W = 512, 1024
yy, xx = np.mgrid[0:H, 0:W].astype(np.float32)
u, v = (xx + 0.5) / W, (yy + 0.5) / H                                    # v = 0 at the top edge (image row 0)
white = hexl("#EEEBE2") * (0.75 / float(hexl("#EEEBE2") @ LUM))           # weathered white paint, 0.75 linear
edge = np.minimum(np.minimum(u, 1 - u) * 2, np.minimum(v, 1 - v))         # 0 at the face edge (aspect corrected)
edge_grime = np.exp(-edge / 0.025)
streak = 0.5 * np.clip(noise(H, W, 10, 160, aniso=8.0), 0, 1) * np.exp(-v / 0.25)   # faint runs from the top edge
chalk = noise(H, W, 40)                                                  # broad chalking >= 0.04 face widths
scratch = np.clip(3 * noise(H, W, 2, 16, aniso=0.15) - 2.5, 0, 1)         # sparse light horizontal scuffs
grime = hexl("#6F6A5C") * (0.20 / float(hexl("#6F6A5C") @ LUM))
k = np.clip(0.55 * edge_grime + 0.25 * streak + 0.05 * (chalk + 1) / 2, 0, 0.85)
alb = white * (1 + 0.03 * chalk)[..., None] * (1 - k[..., None]) + grime * k[..., None]
alb = alb * (1 - 0.15 * scratch)[..., None]
y = alb @ LUM
alb = alb * np.minimum(1, 0.80 / np.maximum(y, 1e-6))[..., None]          # cap at 0.80 linear
write("kit_sign_face", "1024x512", alb, np.zeros((H, W), np.float32), 0.55 + 0.15 * k + 0.05 * chalk,
      1 - 0.10 * edge_grime, normal_from(0.03 * chalk - 0.2 * scratch, 1.0))

# ---------------------------------------------------------------------------------------------- Hesco weld mesh shell
# kit_hesco_mesh (Modeler 2026-11-22): alpha-clip card set in the m_barbwire_01 layout (basecolormetal / normalxyaorough
# / opacity, threshold 0.5), 512 px per 2 m tile, 26 cells (76.9 mm), wires 2 px wide (the Modeler's spec; 4 mm wire
# reads 8 mm, which keeps it from breaking up in the mips). Galvanised (0.36 linear, metal 0.8), a little rust at the
# welds. Same grid phase as the fabric (wires at P / 2 in each period), so the LOD0 fabric's shadow lines sit under them.
N = 512
P = N / 26
yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
du = np.abs(((xx + 0.5) % P) - P / 2)
dv = np.abs(((yy + 0.5) % P) - P / 2)
R = 1.0                                                                  # half width, px
wv = np.clip(R + 0.5 - du, 0, 1)
wh = np.clip(R + 0.5 - dv, 0, 1)
mask = np.maximum(wv, wh)
weld = np.clip(1.5 - np.hypot(du, dv) / R, 0, 1)                         # crossing points
rust_n = np.clip(0.5 + 0.5 * noise(N, N, 6), 0, 1)
galv = hexl("#A3A5A2") * (0.36 / float(hexl("#A3A5A2") @ LUM))
rust = hexl("#7A4A2A") * (0.08 / float(hexl("#7A4A2A") @ LUM))
k = np.clip(weld * rust_n * 0.8, 0, 1)
alb = galv * (1 + 0.06 * noise(N, N, 20))[..., None] * (1 - k[..., None]) + rust * k[..., None]
y = alb @ LUM
alb *= np.maximum(1, 0.02 / np.maximum(y, 1e-6))[..., None]
metal = 0.8 * (1 - k) + 0.1 * k
rough = 0.5 + 0.35 * k
# cylinder normals across each wire (x for the vertical wires, y for the horizontal ones; the front wire wins)
sx = np.sign(((xx + 0.5) % P) - P / 2)
sy = np.sign(((yy + 0.5) % P) - P / 2)
cx = np.where(wh >= wv, 0.0, sx * 0.7 * (1 - np.clip(du / (R + 0.5), 0, 1)))
cy = np.where(wh >= wv, -sy * 0.7 * (1 - np.clip(dv / (R + 0.5), 0, 1)), 0.0)
nrm = np.dstack([cx, cy, np.ones((N, N), np.float32)])
nrm /= np.linalg.norm(nrm, axis=2, keepdims=True)
# dilate the wire colour into the clipped texels (no dark fringe in the mips / at the clip)
solid = mask >= 0.5
fill = alb[solid].mean(0)
alb = np.where(solid[..., None], alb, fill)
sv = lambda a, n, mode: Image.fromarray(np.uint8(np.clip(np.rint(a * 255), 0, 255)), mode).save(os.path.join(OUT, n))
sv(np.dstack([srgb(alb), metal]), "kit_hesco_mesh_basecolormetal_512.png", "RGBA")
sv(np.dstack([nrm[..., 0] * 0.5 + 0.5, nrm[..., 1] * 0.5 + 0.5, 1 - 0.1 * weld, np.clip(rough, 0, 1)]),
   "kit_hesco_mesh_normalxyaorough_512.png", "RGBA")
sv(np.dstack([mask] * 4), "kit_hesco_mesh_opacity_512.png", "RGBA")
print("kit_hesco_mesh     512       solid %.3f  lum %.3f  metal %.2f" % (solid.mean(), float((alb[solid] @ LUM).mean()),
                                                                          float(metal[solid].mean())))

# ---------------------------------------------------------------------------------------------- sign face previews
# PREVIEW ONLY (Modeler's preview frames): Concept's sign cells (signs/signs_albedo_1024.png, signs_cells.json) upscaled
# onto the face and multiplied by this face's weathering (edge grime, runs). Black paint is lifted to 0.035 linear
# (section F); the 0.02 floor applies. For the game, map the faces to the kit_signs atlas cells instead (0 MB extra).
import json
SG = os.path.join(HERE, "..", "signs")
cells = {c["id"]: c["px"] for c in json.load(open(os.path.join(SG, "signs_cells.json"), encoding="utf-8"))["hub_signs"]["cells"]}
sheet = Image.open(os.path.join(SG, "signs_albedo_1024.png")).convert("RGB")
face = lin(np.asarray(Image.open(os.path.join(OUT, "kit_sign_face_albedo_1024x512.png")).convert("RGB"), np.float32) / 255)
weath = (face @ LUM) / float(np.percentile(face @ LUM, 90))              # 1 on clean paint, lower where grimy
os.makedirs(os.path.join(OUT, "preview_signs"), exist_ok=True)
for cell, (w, h) in [("gate_restricted", (1024, 512)), ("range_live_fire", (1024, 512)), ("lane_1", (256, 256))]:
    c = sheet.crop(tuple(cells[cell])).resize((w, h), Image.LANCZOS)
    a = lin(np.asarray(c, np.float32) / 255)
    wf = np.asarray(Image.fromarray(np.uint8(np.clip(weath, 0, 1) * 255)).resize((w, h), Image.BOX), np.float32) / 255
    a *= np.clip(wf, 0.5, 1)[..., None]
    y = a @ LUM
    a *= np.maximum(1, 0.035 / np.maximum(y, 1e-6))[..., None]
    a *= np.minimum(1, 0.80 / np.maximum(a @ LUM, 1e-6))[..., None]
    Image.fromarray(np.uint8(np.clip(np.rint(srgb(a) * 255), 0, 255))).save(
        os.path.join(OUT, "preview_signs", f"kit_sign_face_{cell}_{w}x{h}.png"))
    print("preview sign", cell, w, h, "lum %.3f" % float((a @ LUM).mean()))

# ---------------------------------------------------------------------------------------------- more P-model slots
# (Modeler 2026-11-22: fuel bladder, washing line, windsock, fire pit). World box UVs at 2 m per tile. Same rules: real
# albedo, 0.02 floor, nothing fine and high-contrast under 0.25 m.


def tile(n, m=2.0):
    return n, n / m


# kit_rubber 1024: olive PVC / rubber-coated nylon (fuel bladder body, seam flange, hose). Slight sheen, dust settling
# in soft creases (broad, low contrast), faint heat-welded seams every 1 m along u (a 25 mm band, sheen only).
N, ppm = tile(1024)
yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
od = hexl("#4E5233") * (0.07 / float(hexl("#4E5233") @ LUM))
dust = hexl("#9C8D6E") * (0.22 / float(hexl("#9C8D6E") @ LUM))
crease = np.clip(1.2 * noise(N, N, 0.2 * ppm, 1.0 * ppm, aniso=0.25) - 0.3, 0, 1)     # long soft folds along u
fine = noise(N, N, 2, 8)
seam = np.exp(-0.5 * ((((xx + 0.5) % (N / 2)) - N / 4) / (0.0125 * ppm)) ** 2)
k = 0.30 * crease * np.clip(0.5 + 0.5 * noise(N, N, 0.3 * ppm), 0, 1)
alb = od * (1 + 0.03 * fine)[..., None] * (1 - k[..., None]) + dust * k[..., None]
write("kit_rubber", "1024", alb, np.zeros((N, N), np.float32), 0.55 + 0.25 * k - 0.08 * seam + 0.02 * fine,
      1 - 0.12 * crease, normal_from(0.6 * crease + 0.02 * fine + 0.15 * seam, 1.5))

# kit_cloth_olive 512: faded olive cotton (towels / shirts): fine weave (normal mostly), broad sun fading, matte
N, ppm = tile(512)
yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
cloth = hexl("#5F6440") * (0.10 / float(hexl("#5F6440") @ LUM))
weave = 0.5 * np.sin(2 * np.pi * xx / 2) * np.sin(2 * np.pi * yy / 2)
fade = noise(N, N, 0.3 * ppm)
alb = cloth * (1 + 0.06 * fade + 0.02 * weave)[..., None]
write("kit_cloth_olive", "512", alb, np.zeros((N, N), np.float32), 0.86 + 0.03 * fade, np.ones((N, N), np.float32),
      normal_from(0.05 * weave + 0.05 * noise(N, N, 3, 12), 2.0))

# kit_paint_orange 256 (windsock nylon, faded orange, slight sheen) and kit_fabric_white 256 (matching white fabric)
for name, colour, lum, rough in [("kit_paint_orange", "#E2702A", 0.24, 0.45), ("kit_fabric_white", "#EDEBE4", 0.70, 0.75)]:
    N, ppm = tile(256)
    yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
    base = hexl(colour) * (lum / float(hexl(colour) @ LUM))
    fade = noise(N, N, 0.3 * ppm)
    weave = 0.5 * np.sin(2 * np.pi * xx / 2) * np.sin(2 * np.pi * yy / 2)
    alb = base * (1 + 0.05 * fade)[..., None]
    alb *= np.minimum(1, 0.80 / np.maximum(alb @ LUM, 1e-6))[..., None]
    write(name, "256", alb, np.zeros((N, N), np.float32), rough + 0.05 * fade, np.ones((N, N), np.float32),
          normal_from(0.04 * weave, 2.0))

# kit_rock 512: grey field stone (0.18), mottled, lichen-free; soot in broad patches (world UVs can't tell the inner
# faces: patches cover about 30 %, the Modeler can turn the stones so the sooty side faces in)
N, ppm = tile(512)
stone = hexl("#8E8B84") * (0.18 / float(hexl("#8E8B84") @ LUM))
mott = noise(N, N, 0.04 * ppm)
broad = noise(N, N, 0.3 * ppm)
soot = np.clip(1.2 * noise(N, N, 0.4 * ppm) - 0.5, 0, 1) * 0.7
black = hexl("#2A2826") * (0.03 / float(hexl("#2A2826") @ LUM))
alb = stone * (1 + 0.10 * mott + 0.08 * broad)[..., None]
alb = alb * (1 - soot[..., None]) + black * soot[..., None]
write("kit_rock", "512", alb, np.zeros((N, N), np.float32), 0.82 + 0.05 * mott - 0.05 * soot, 1 - 0.1 * soot,
      normal_from(0.6 * mott + 0.8 * broad, 1.5))

# kit_ash 512: grey-white ash bed (0.35) with sparse soft charcoal bits (>= 6 cm, blurred, 0.03)
N, ppm = tile(512)
ash = hexl("#B5B2AC") * (0.35 / float(hexl("#B5B2AC") @ LUM))
char = 0.8 * np.clip(2.0 * noise(N, N, 0.06 * ppm, 0.25 * ppm) - 1.5, 0, 1)
alb = ash * (1 + 0.06 * noise(N, N, 0.05 * ppm))[..., None]
alb = alb * (1 - char[..., None]) + black * char[..., None]
write("kit_ash", "512", alb, np.zeros((N, N), np.float32), 0.95 - 0.05 * char, 1 - 0.15 * char,
      normal_from(0.3 * char + 0.2 * noise(N, N, 0.05 * ppm), 1.0))

# kit_charred_wood 512: near-black alligator char (0.03) with dull ember-red in the deeper cracks (0.06 red, NOT a
# glow: our m_sign_metal copies have no emissive slot; a glow needs an emissive copy or an fx unit)
N, ppm = tile(512)
cells = 0.035 * ppm                                                      # 35 mm char blocks
yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
jit = noise(N, N, 0.1 * ppm) * cells * 0.3
cu = np.abs(((xx + jit + 0.5) % cells) - cells / 2) / (cells / 2)
cv = np.abs(((yy * 0.6 + jit + 0.5) % cells) - cells / 2) / (cells / 2)
crack = np.clip((np.maximum(cu, cv) - 0.82) / 0.18, 0, 1)
charc = hexl("#2B2724") * (0.03 / float(hexl("#2B2724") @ LUM))
ember = hexl("#8A2A12") * (0.06 / float(hexl("#8A2A12") @ LUM))
deep = crack * np.clip(0.5 + 0.5 * noise(N, N, 0.15 * ppm), 0, 1)
alb = charc * (1 + 0.15 * noise(N, N, 0.02 * ppm))[..., None] * (1 - deep[..., None]) + ember * deep[..., None]
write("kit_charred_wood", "512", alb, np.zeros((N, N), np.float32), 0.9 - 0.2 * (1 - crack), 1 - 0.3 * crack,
      normal_from(-0.8 * crack + 0.1 * noise(N, N, 0.02 * ppm), 2.0))

# ---------------------------------------------------------------------------------------------- freeze-6 P slots
# (Modeler 2026-11-22: 9 m mast, pump island, fuel / water tank towers, canopy)
RUST = hexl("#7B4A2C") * (0.09 / float(hexl("#7B4A2C") @ LUM))           # iron oxide, about 0.09 linear
PRIMER = hexl("#6E6E68") * (0.12 / float(hexl("#6E6E68") @ LUM))


def chipped(name, size, colour, lum, rough, n_px, chip_amt=1.0):
    """Paint with sparse soft chips to grey primer (4-15 cm) and broad grime; 2 m tile."""
    ppm_ = n_px / 2.0
    base = hexl(colour) * (lum / float(hexl(colour) @ LUM))
    chip = chip_amt * np.clip(3.0 * noise(n_px, n_px, max(4, 0.04 * ppm_), 0.15 * ppm_) - 2.5, 0, 1)
    grime = noise(n_px, n_px, 0.3 * ppm_)
    peel = noise(n_px, n_px, 2, 6)
    alb = base * (1 + 0.03 * peel + 0.08 * grime)[..., None]
    alb = alb * (1 - chip[..., None]) + PRIMER * chip[..., None]
    alb *= np.minimum(1, 0.80 / np.maximum(alb @ LUM, 1e-6))[..., None]
    write(name, size, alb, np.zeros((n_px, n_px), np.float32), rough + 0.04 * peel + 0.06 * grime + 0.1 * chip,
          1 - 0.05 * chip, normal_from(0.05 * peel - 0.4 * chip, 2.0))


# kit_tank_paint 1024: weathered olive tank paint over steel (large shells, 3.2-3.6 m). One circumferential weld seam
# (v = 0, horizontal) and one vertical seam (u = 0) per 2 m tile, both slightly raised; rust bleeds from the horizontal
# seam toward the image bottom in soft vertical runs, which is DOWN on the shell as long as v points up (the box UVs)
N, ppm = tile(1024)
yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
olive = hexl("#565C38") * (0.08 / float(hexl("#565C38") @ LUM))
seam_h = np.exp(-0.5 * (np.minimum(yy, N - yy) / (0.006 * ppm)) ** 2)           # at v = 0 (image top / bottom edge)
seam_v = np.exp(-0.5 * (np.minimum(xx, N - xx) / (0.006 * ppm)) ** 2)
below = (yy / N)                                                                  # 0 at the seam (top), 1 a tile below
runs = np.clip(noise(N, N, 0.02 * ppm, 0.3 * ppm, aniso=12.0), 0, 1)
bleed = np.clip(runs * np.exp(-below / 0.35) * 1.4, 0, 1) * 0.5 + 0.4 * seam_h + 0.25 * seam_v * np.clip(runs, 0, 1)
bleed = np.clip(bleed, 0, 0.9)
grime = noise(N, N, 0.4 * ppm)
fade = noise(N, N, 0.6 * ppm)
chip = np.clip(3.0 * noise(N, N, 0.02 * ppm, 0.08 * ppm) - 2.5, 0, 1)
alb = olive * (1 + 0.08 * fade + 0.06 * grime)[..., None]
alb = alb * (1 - chip[..., None]) + PRIMER * chip[..., None]
alb = alb * (1 - bleed[..., None]) + RUST * bleed[..., None]
write("kit_tank_paint", "1024", alb, np.zeros((N, N), np.float32), 0.62 + 0.05 * grime + 0.15 * bleed,
      1 - 0.08 * seam_h - 0.05 * seam_v, normal_from(0.6 * seam_h + 0.6 * seam_v + 0.03 * noise(N, N, 2, 6) - 0.3 * chip, 2.0))

chipped("kit_paint_yellow", "256", "#E8B923", 0.45, 0.55, 256, 1.3)             # hazard yellow crash posts
chipped("kit_paint_red_chipped", "256", "#B0201A", 0.11, 0.55, 256)             # E-stop box / valve red

# kit_paint_black 128: rubberised black grips (0.035, matte, fine stipple in the normal)
N, ppm = tile(128)
write("kit_paint_black", "128", hexl("#2A2A2A") * (0.035 / float(hexl("#2A2A2A") @ LUM)) *
      (1 + 0.05 * noise(N, N, 0.2 * ppm))[..., None], np.zeros((N, N), np.float32), 0.78 + 0.03 * noise(N, N, 2, 4),
      np.ones((N, N), np.float32), normal_from(0.1 * noise(N, N, 2, 4), 2.0))

# kit_glass_dark 128: dark display glass (0.04) with soft dust (0.12, rough 0.6) over clean glass (rough 0.12)
N, ppm = tile(128)
dust_g = np.clip(0.5 + 0.5 * noise(N, N, 0.6 * ppm), 0, 1) * 0.35   # broad, soft
glass = hexl("#1F2427") * (0.04 / float(hexl("#1F2427") @ LUM))
dustc = hexl("#A59E8E") * (0.12 / float(hexl("#A59E8E") @ LUM))
write("kit_glass_dark", "128", glass * (1 - dust_g[..., None]) + dustc * dust_g[..., None], np.zeros((N, N), np.float32),
      0.12 + 0.5 * dust_g, np.ones((N, N), np.float32), normal_from(np.zeros((N, N), np.float32), 1.0))

# ---------------------------------------------------------------------------------------------- lead's fix slots
# (Modeler 2026-11-22) kit_puddle 256: alpha-clip (m_barbwire_01 layout) wet puddle, 0..1 per flat ellipse disc. The
# clip mask is an irregular blob inside the disc (no hard ellipse edge); dark wet albedo (0.05), rough 0.05 (still
# water), a slightly rougher damp rim, flat normal. Cut-out texels carry the rim colour (no dark fringe in the mips).
from PIL import ImageDraw, ImageFont
N = 256
yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
r = np.hypot((xx + 0.5) / N - 0.5, (yy + 0.5) / N - 0.5) * 2               # 0 centre, 1 at the disc edge
edge = 0.84 + 0.08 * noise(N, N, 40, 256)
op = np.clip((edge - r) / 0.02 + 0.5, 0, 1)
rim = np.clip(1 - (edge - r) / 0.12, 0, 1) * (op > 0)
wet = hexl("#3A3A38") * (0.05 / float(hexl("#3A3A38") @ LUM))
damp = hexl("#5E5D58") * (0.09 / float(hexl("#5E5D58") @ LUM))
alb = wet * (1 - rim[..., None]) + damp * rim[..., None]
alb = np.where((op >= 0.5)[..., None], alb, damp)
sv = lambda a, n, mode: Image.fromarray(np.uint8(np.clip(np.rint(a * 255), 0, 255)), mode).save(os.path.join(OUT, n))
sv(np.dstack([srgb(alb), np.zeros((N, N), np.float32)]), "kit_puddle_basecolormetal_256.png", "RGBA")
sv(np.dstack([np.full((N, N), 0.5), np.full((N, N), 0.5), np.ones((N, N)), 0.05 + 0.35 * rim]),
   "kit_puddle_normalxyaorough_256.png", "RGBA")
sv(np.dstack([op] * 4), "kit_puddle_opacity_256.png", "RGBA")
print("kit_puddle         256       solid %.2f  lum %.3f" % ((op >= 0.5).mean(), float((alb[op >= 0.5] @ LUM).mean())))

# kit_decal_flammable 512x256: a weathered fuel placard for a 0.9 x 0.6 m panel, 0..1 per panel. Drawn on a 3:2 canvas
# (true panel aspect), then resampled to 512 x 256 so it reads undistorted on the panel. White face (0.75, at most 0.80)
# with a red class-3 diamond (white flame + "3"), black stencil "FLAMMABLE" / "FUEL - NO SMOKING", a red border,
# corner bolts; weathering from kit_sign_face (edge grime, runs), black paint at 0.035, red at 0.11.
SSx = 4
CW, CH = 384 * SSx, 256 * SSx                                            # 3:2 drawing canvas
img = Image.new("RGB", (CW, CH), (236, 233, 226))
d = ImageDraw.Draw(img)
RED, BLK = (176, 32, 26), (55, 52, 49)
b = int(0.03 * CH)
d.rectangle([0, 0, CW - 1, CH - 1], outline=RED, width=b)
cx, cy, s = int(0.28 * CW), CH // 2, int(0.36 * CH)                      # diamond centre / half diagonal
d.polygon([(cx, cy - s), (cx + s, cy), (cx, cy + s), (cx - s, cy)], fill=RED)
w8 = int(0.012 * CH)
d.polygon([(cx, cy - s + 3 * w8), (cx + s - 3 * w8, cy), (cx, cy + s - 3 * w8), (cx - s + 3 * w8, cy)],
          outline=(236, 233, 226), width=w8)
fl = [(0.00, -0.60), (0.13, -0.30), (0.24, -0.38), (0.26, -0.05), (0.18, 0.12), (-0.18, 0.12), (-0.27, -0.10),
      (-0.16, -0.28), (-0.10, -0.12)]                                    # flame, in diamond half-diagonals
d.polygon([(cx + x * s, cy + y * s) for x, y in fl], fill=(236, 233, 226))
F = _font("STENCIL.TTF")


def text_c(t, x0, x1, ymid, cap, fill):
    size = 400
    f = ImageFont.truetype(F, size)
    hb = f.getbbox("H")
    size = int(size * cap / (hb[3] - hb[1]))
    f = ImageFont.truetype(F, size)
    while f.getlength(t) > (x1 - x0):
        size -= 4
        f = ImageFont.truetype(F, size)
    bb = f.getbbox(t)
    d.text(((x0 + x1 - (bb[2] - bb[0])) / 2 - bb[0], ymid - (bb[3] - bb[1]) / 2 - bb[1]), t, font=f, fill=fill)


text_c("3", cx - s * 0.3, cx + s * 0.3, cy + s * 0.55, s * 0.28, (236, 233, 226))
text_c("FLAMMABLE", 0.52 * CW, 0.96 * CW, 0.36 * CH, 0.17 * CH, BLK)
text_c("FUEL - NO SMOKING", 0.52 * CW, 0.96 * CW, 0.62 * CH, 0.08 * CH, BLK)
for bx, by in [(0.035, 0.06), (0.965, 0.06), (0.035, 0.94), (0.965, 0.94)]:
    rr = 0.02 * CH
    d.ellipse([bx * CW - rr, by * CH - rr, bx * CW + rr, by * CH + rr], fill=(120, 118, 112))
W2, H2 = 512, 256
pl = lin(np.asarray(img.resize((W2, H2), Image.LANCZOS), np.float32) / 255)
face = lin(np.asarray(Image.open(os.path.join(OUT, "kit_sign_face_albedo_1024x512.png")).convert("RGB").resize(
    (W2, H2), Image.BOX), np.float32) / 255)
weath = np.clip((face @ LUM) / float(np.percentile(face @ LUM, 90)), 0.5, 1)
pl *= weath[..., None]
y = pl @ LUM
pl *= np.maximum(1, 0.035 / np.maximum(y, 1e-6))[..., None]
pl *= np.minimum(1, 0.80 / np.maximum(pl @ LUM, 1e-6))[..., None]
write("kit_decal_flammable", "512x256", pl, np.zeros((H2, W2), np.float32), 0.5 + 0.2 * (1 - weath),
      1 - 0.1 * (1 - weath), normal_from(np.zeros((H2, W2), np.float32), 1.0))

# ---------------------------------------------------------------------------------------------- ground pads (density
# pass 7, Modeler 2026-11-22, appended at the END so every earlier set keeps its RNG draws, i.e. stays byte-identical)
# kit_asphalt_512: 2 m tile, 256 px/m. Weathered asphalt, about 0.08 linear: aggregate speckle (low contrast, fine
# detail mostly in the normal: moire rule), broad tonal patches, patched repairs, hairline cracks, rough 0.85.
N, M = 512, 2.0
ppm = N / M
base = hexl("#3A3A38") * (0.08 / float(hexl("#3A3A38") @ LUM))
agg = noise(N, N, 2, 4)                                                  # 8-16 mm aggregate, low contrast
broad = noise(N, N, 0.4 * ppm)                                           # >= 0.4 m tone patches
patch = np.clip(2.0 * noise(N, N, 0.5 * ppm) - 1.2, 0, 1)                # darker repair patches (fresh binder)
crack = np.clip(1 - np.abs(noise(N, N, 0.05 * ppm, 0.3 * ppm)) * 12, 0, 1) * 0.6   # hairline cracks
alb = base * (1 + 0.05 * agg + 0.10 * broad)[..., None]
alb = alb * (1 - 0.25 * patch[..., None]) * (1 - 0.30 * crack[..., None])
hgt = 0.6 * agg + 0.4 * noise(N, N, 3, 8) - 0.8 * crack
write("kit_asphalt", "512", alb, np.zeros((N, N), np.float32), 0.85 - 0.08 * patch + 0.05 * agg,
      1 - 0.15 * crack, normal_from(hgt, 1.2))

# kit_gravel_512: 2 m tile. Compacted gravel / earth yard, about 0.24 linear: pebble field (8-30 mm stones in the
# normal, +-6 % albedo), finer earth between, broad damp / tyre-packed zones, rough 0.92.
gpeb = noise(N, N, 2, 8)
gfine = noise(N, N, 1.5, 3)
gbroad = noise(N, N, 0.5 * ppm)
earth = hexl("#8E8370") * (0.24 / float(hexl("#8E8370") @ LUM))
alb = earth * (1 + 0.06 * gpeb + 0.03 * gfine + 0.10 * gbroad)[..., None]
damp = np.clip(1.5 * noise(N, N, 0.6 * ppm) - 0.7, 0, 1)
alb = alb * (1 - 0.18 * damp[..., None])
hgt = 1.0 * np.clip(gpeb, 0, 1) + 0.3 * gfine
write("kit_gravel", "512", alb, np.zeros((N, N), np.float32), 0.92 - 0.10 * damp, 1 - 0.25 * np.clip(-gpeb, 0, 1),
      normal_from(hgt, 1.6))

# kit_decal_ground 512: clip layout (m_barbwire): u 0..0.5 = an oil stain (irregular dark blot, 0.05 linear, glossier
# core, soft rim), u 0.5..1 = a tyre scuff pair (two 0.25 m wide worn bands with tread blur, dark rubber 0.04). Laid
# 1-2 mm over the slab as a closed thin card (two skins), 0..1 per half via the P model UVs.
N = 512
yy, xx = np.mgrid[0:N, 0:N].astype(np.float32)
u, v = xx / N, yy / N
blot_r = 0.20 + 0.05 * noise(N, N, 24, 96)
d_oil = np.hypot((u - 0.25) * 2.0, (v - 0.5) * 1.0)
oil = np.clip((blot_r - d_oil) / 0.04, 0, 1) * (u < 0.5)
tread = 0.5 + 0.5 * noise(N, N, 3, 10, aniso=0.2)
band = lambda c: np.clip(1 - np.abs(u - c) / 0.06, 0, 1) ** 0.6
scuff = np.clip(1.7 * (band(0.62) + band(0.88)) * (0.55 + 0.45 * tread) * (0.7 + 0.3 * noise(N, N, 32, 128)), 0, 1) * (u >= 0.5)
op = np.clip(np.maximum(oil, scuff), 0, 1)
alb = np.where((u < 0.5)[..., None], np.ones((N, N, 1)) * hexl("#1F1D1A") * (0.05 / float(hexl("#1F1D1A") @ LUM)),
               np.ones((N, N, 1)) * hexl("#222120") * (0.04 / float(hexl("#222120") @ LUM)))
alb = alb.astype(np.float32)
y = alb @ LUM
alb *= np.maximum(1, 0.02 / np.maximum(y, 1e-6))[..., None]
rough = np.where(u < 0.5, 0.25 + 0.4 * (1 - oil), 0.7)
sv = lambda a, n, mode: Image.fromarray(np.uint8(np.clip(np.rint(a * 255), 0, 255)), mode).save(os.path.join(OUT, n))
sv(np.dstack([srgb(alb), np.zeros((N, N), np.float32)]), "kit_decal_ground_basecolormetal_512.png", "RGBA")
sv(np.dstack([np.full((N, N), 0.5), np.full((N, N), 0.5), np.ones((N, N)), rough]),
   "kit_decal_ground_normalxyaorough_512.png", "RGBA")
sv(np.dstack([op] * 4), "kit_decal_ground_opacity_512.png", "RGBA")
print("kit_decal_ground   512       oil %.2f scuff %.2f (solid share of each half)" %
      (float((op[:, :N // 2] >= 0.5).mean()), float((op[:, N // 2:] >= 0.5).mean())))
