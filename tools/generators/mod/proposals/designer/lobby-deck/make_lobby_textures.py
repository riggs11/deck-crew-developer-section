"""Texturer: lobby deck textures (SPEC.md, 2026-11-15). Our own procedural / painted art, no game or AI images.

Writes into this folder:
  lobby_deck_albedo/normal/mra_1024.png   bar grating panel, one panel per 1.9926 m tile, seamless frame
  lobby_edge_albedo/mra/normal_1024.png   grate + 0.5 m painted hazard band along the image TOP edge
  lobby_corner_albedo/mra/normal_1024.png grate + bands along TOP and LEFT, mitred in the top-left corner
v2 (2026-11-15, Visual Design Review 3): solid painted band with its own flat maps, lighter grate, 7 mm bars and a
30 % softer normal, quiet 3 cm frames (no raised step), 3 px dark outline on the pad labels.
  lobby_pad_<name>_albedo_1024.png        armory / stratagems / wartable / hellpod, v2 style at full resolution
  lobby_pad_normal/mra_1024.png           shared by the 4 pads

MRA: R = metalness, G = roughness, B = ambient occlusion (0 = dark, 1 = open).
Normal: tangent space, R = +X (image right), G = +Y (image up), B = +Z, 0.5 = flat (OpenGL / "Y+" convention;
unverified for this game's shader).
Usage: python -I make_lobby_textures.py [out dir]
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
N = 1024
SS = 2                               # supersampling; everything is built at N * SS, then box-downsampled
M = N * SS
TILE_M = 1.9926
PXM = M / TILE_M                     # supersampled px per metre on a deck tile
RNG = np.random.default_rng(1115)    # fixed seed: same output every run

hexc = lambda s: np.array([int(s[i:i + 2], 16) for i in (1, 3, 5)], float) / 255.0
BAR, UNDER, FRAME = hexc("#6B6F74"), hexc("#2A2D31"), hexc("#45484C")   # Review 3 fix 2 + 3
YEL, BLK = hexc("#E8B923"), hexc("#1E1C1A")
FONT = _font("STENCIL.TTF")


def down(a):
    """Box-downsample an (M, M[, c]) float array by SS."""
    s = a.shape
    return a.reshape(N, SS, N, SS, *s[2:]).mean(axis=(1, 3))


def save_rgb(a, name):
    Image.fromarray(np.clip(np.rint(a * 255), 0, 255).astype(np.uint8), "RGB").save(os.path.join(OUT, name))


def blur(a, r):
    """Cheap separable box blur, radius r px, wrapping (the grate panel is periodic at its frame)."""
    for ax in (0, 1):
        acc = np.zeros_like(a)
        for d in range(-r, r + 1):
            acc += np.roll(a, d, axis=ax)
        a = acc / (2 * r + 1)
    return a


def normal_from_height(h, strength):
    gy, gx = np.gradient(h)
    n = np.dstack([-gx * strength, gy * strength, np.ones_like(h)])   # image y runs down: +Y (up) = -d/drow
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    return n * 0.5 + 0.5


# ---------------------------------------------------------------- deck grate (height field) ----------
def grate_height():
    """1 = top of bearing bars, 0.8 = cross bars, 0 = underfloor; the frame is flat (handled apart, no step).
    Bearing bars run along image v."""
    y, x = np.mgrid[0:M, 0:M] + 0.5
    frame = round(0.03 * PXM)                       # 3 cm frame (6 cm where two panels meet)
    inner = M - 2 * frame
    n_bear = round(inner / (0.035 * PXM))           # ~3.5 cm pitch, a whole number per panel
    n_cross = round(inner / (0.10 * PXM))           # ~10 cm pitch
    pb, pc = inner / n_bear, inner / n_cross
    bw, cw = 0.008 * PXM, 0.007 * PXM               # 8 mm bearing / 7 mm cross bars (4.1 / 3.6 px): less shimmer
    ix, iy = x - frame, y - frame
    # bars sit half a pitch in from the frame, so no bar runs along the frame (no light line beside it)
    bear = (np.abs((ix % pb) - pb / 2) < bw / 2) & (ix > 0) & (ix < inner)
    cross = (np.abs((iy % pc) - pc / 2) < cw / 2) & (iy > 0) & (iy < inner)
    h = np.zeros((M, M))
    h[cross] = 0.8
    h[bear] = 1.0
    edge = (x < frame) | (y < frame) | (x > M - frame) | (y > M - frame)
    return blur(h, 2), edge


H, EDGE = grate_height()
bar_mask = np.clip((H - 0.3) / 0.5, 0, 1)            # 1 on bars, 0 on the underfloor
fmask = blur(EDGE.astype(float), 1)                  # frame, softened by 1 px so its edge does not alias
noise = blur(RNG.normal(0, 1, (M, M)), 6) * 0.25 + blur(RNG.normal(0, 1, (M, M)), 1) * 0.08
FLAT = np.array([0.5, 0.5, 1.0])


def lerp(a, b, m):
    return a * (1 - m[..., None]) + b * m[..., None]


# Review 3 asks for bars #6B6F74, underfloor #2A2D31 AND an average of about #45484C. With 8 mm bars at 3.5 cm the
# bars cover too little for both, so the average wins (it is what keeps the deck from going black in game): the
# underfloor is solved here so the panel averages #45484C. It lands near #3B3E41 (see README-textures.md).
_cu = ((1 - bar_mask) * (1 - fmask)).mean()
_rest = (bar_mask * (1 - fmask)).mean() * BAR + fmask.mean() * FRAME
UNDER = (FRAME - _rest) / _cu


def grate_albedo():
    a = lerp(np.broadcast_to(UNDER, (M, M, 3)), np.broadcast_to(BAR, (M, M, 3)), bar_mask)
    a = lerp(a, np.broadcast_to(FRAME, (M, M, 3)), fmask)
    return a * (1 + 0.05 * noise)[..., None]         # slight wear / paint variation


ALB = grate_albedo()
NRM = lerp(normal_from_height(H, 6.0 * 0.7), np.broadcast_to(FLAT, (M, M, 3)), fmask)   # 30 % softer, flat frame
ao = np.clip(0.55 + 0.45 * blur(H, 8) / max(blur(H, 8).max(), 1e-6) + 0.45 * bar_mask, 0, 1)
MRA = np.dstack([0.1 + 0.75 * bar_mask,                                  # metal: bars 0.85, underfloor 0.1
                 np.clip(0.8 - 0.3 * bar_mask + 0.03 * noise, 0, 1),     # roughness: bars 0.5, underfloor 0.8
                 ao])
MRA = lerp(MRA, np.broadcast_to(np.array([0.6, 0.7, 1.0]), (M, M, 3)), fmask)   # frame: metal 0.6, rough 0.7
save_rgb(down(ALB), "lobby_deck_albedo_1024.png")
save_rgb(down(NRM), "lobby_deck_normal_1024.png")
save_rgb(down(MRA), "lobby_deck_mra_1024.png")


# ---------------------------------------------------------------- hazard bands ----------
BAND = 0.5 * PXM
PERIODS = 6                                          # 6 stripe periods per tile = 0.332 m, continues across tiles


def stripe_colour():
    """45 deg stripes over the whole image; continuous across tiles placed side by side along u."""
    y, x = np.mgrid[0:M, 0:M] + 0.5
    s = ((x + y) / M * PERIODS) % 1.0
    return np.where((s < 0.5)[..., None], YEL[None, None], BLK[None, None])


BAND_MRA = np.array([0.1, 0.6, 1.0])                 # painted kick plate: metal 0.1, rough 0.6, AO 1


def band_set(colour, mask, name):
    """Solid matte paint inside the band (no grate through it), grate outside; albedo, MRA and normal."""
    paint = colour * (1 + 0.03 * noise)[..., None]
    save_rgb(down(lerp(ALB, paint, mask)), f"{name}_albedo_1024.png")
    save_rgb(down(lerp(MRA, np.broadcast_to(BAND_MRA, (M, M, 3)), mask)), f"{name}_mra_1024.png")
    save_rgb(down(lerp(NRM, np.broadcast_to(FLAT, (M, M, 3)), mask)), f"{name}_normal_1024.png")


y, x = np.mgrid[0:M, 0:M] + 0.5
top = (y < BAND).astype(float)
S = stripe_colour()
band_set(S, top, "lobby_edge")

# Corner: the left band is the TOP band turned 90 deg counter-clockwise (as the Modeler turns a left-side edge
# quad), so its stripes continue into those edge tiles; the two bands meet on the diagonal (mitre).
left = (x < BAND).astype(float)
S_left = np.rot90(S, 1)                              # CCW: image top -> left
mitre_top = (y <= x)                                 # in the overlap square, above the diagonal = top band
col = np.where((top.astype(bool) & ~(left.astype(bool) & ~mitre_top))[..., None], S, S_left)
band_set(col, np.maximum(top, left), "lobby_corner")


# ---------------------------------------------------------------- pads ----------
# A pad quad is 2 x 2 tiles = 3.985 m on 1024 px. Image top = far side (-y), bottom = viewer side (+y):
# the label reads upright, the label block sits in the front (lower) half, as v2.
PADS = {"armory": ("ARMORY", "#C8502A"), "stratagems": ("STRATAGEMS", "#2F7FD1"),
        "wartable": ("WAR TABLE", "#3E9B5A"), "hellpod": ("HELLPOD", "#8A55C9")}
PAD_PXM = M / (2 * TILE_M)
FR = round(0.25 * PAD_PXM)                           # 0.25 m hazard frame
BEV = round(0.012 * PAD_PXM)                         # 1.2 cm bevel at the plate's outer edge
pnoise = blur(RNG.normal(0, 1, (M, M)), 10) * 0.3 + blur(RNG.normal(0, 1, (M, M)), 1) * 0.06


def pad_albedo(label, colour):
    py, px_ = np.mgrid[0:M, 0:M] + 0.5
    plate = hexc(colour)[None, None] * (1 + 0.05 * pnoise)[..., None]
    s = ((px_ + py) / M * 2 * PERIODS) % 1.0          # same 0.332 m stripe period as the deck bands
    stripes = np.where((s < 0.5)[..., None], YEL[None, None], BLK[None, None]) * (1 + 0.04 * pnoise)[..., None]
    frame = (px_ < FR) | (py < FR) | (px_ > M - FR) | (py > M - FR)
    a = np.where(frame[..., None], stripes, plate)
    img = Image.fromarray(np.clip(np.rint(a * 255), 0, 255).astype(np.uint8), "RGB")
    inner = M - 2 * FR

    def fit(text, size, width):
        f = ImageFont.truetype(FONT, size)
        while f.getlength(text) > width:
            size -= 4
            f = ImageFont.truetype(FONT, size)
        return f

    f1 = fit(label, int(inner * 0.16), inner * 0.86)
    f2 = fit("STAND HERE", int(f1.size * 0.55), inner * 0.86)
    b1, b2 = f1.getbbox(label), f2.getbbox("STAND HERE")
    gap = int(f1.size * 0.35)
    h1, h2 = b1[3] - b1[1], b2[3] - b2[1]
    top_y = FR + inner * 3 // 4 - (h1 + gap + h2) // 2   # block centred in the front half
    d = ImageDraw.Draw(img)
    d.text(((M - (b1[2] - b1[0])) // 2 - b1[0], top_y - b1[1]), label, font=f1, fill=(240, 240, 236),
           stroke_width=3 * SS, stroke_fill=(30, 28, 26))
    d.text(((M - (b2[2] - b2[0])) // 2 - b2[0], top_y + h1 + gap - b2[1]), "STAND HERE", font=f2,
           fill=(240, 240, 236), stroke_width=3 * SS, stroke_fill=(30, 28, 26))
    return img.resize((N, N), Image.BOX)


for key, (label, colour) in PADS.items():
    pad_albedo(label, colour).save(os.path.join(OUT, f"lobby_pad_{key}_albedo_1024.png"))

py, px_ = np.mgrid[0:M, 0:M] + 0.5
dist = np.minimum.reduce([px_, py, M - px_, M - py])
ph = np.clip(dist / BEV, 0, 1) + 0.004 * pnoise     # flat plate, rounded outer edge, faint paint texture
save_rgb(down(normal_from_height(ph * 4.0, 1.0)), "lobby_pad_normal_1024.png")
pad_mra = np.dstack([np.full((M, M), 0.15),                      # painted steel: low metal
                     np.clip(0.6 + 0.04 * pnoise, 0, 1),         # roughness ~0.6
                     np.clip(0.75 + 0.25 * np.clip(dist / (3 * BEV), 0, 1), 0, 1)])  # AO, slightly darker at the rim
save_rgb(down(pad_mra), "lobby_pad_mra_1024.png")
print("ok")
