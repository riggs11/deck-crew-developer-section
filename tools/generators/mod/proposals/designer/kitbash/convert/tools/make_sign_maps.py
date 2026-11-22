"""Texturer: MRA and normal for Concept's sign sheet (signs/signs_albedo_1024.png, cells in signs/signs_cells.json).
Writes textures/kit_signs_{albedo,mra,normal}_1024.png (the albedo is copied unchanged).
- Painted steel plates: metal 0.15, roughness 0.6 (bright paint) .. 0.8 (dark / rust), AO 1.
- Chalkboard (race_course_times): metal 0, roughness 0.92. Boom stripe: paint, metal 0.1, roughness 0.55.
- Normal: very faint, from the albedo luminance (paint-edge steps, rivets); strength kept low so the letters never
  read as embossed. The boom strip row wraps left-right (its stripes tile), the rest does not.
Usage: python -I make_sign_maps.py
"""
import json
import os

import numpy as np
from PIL import Image, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
SIG = os.path.join(HERE, "..", "signs")
OUT = os.path.join(HERE, "..", "textures")

src = Image.open(os.path.join(SIG, "signs_albedo_1024.png")).convert("RGB")
alb = np.asarray(src, np.float32) / 255
N = alb.shape[0]
luma = alb @ np.array([0.2126, 0.7152, 0.0722], np.float32)
metal = np.full((N, N), 0.15, np.float32)
rough = 0.8 - 0.2 * np.clip(luma / 0.8, 0, 1)
for c in json.load(open(os.path.join(SIG, "signs_cells.json"), encoding="utf-8"))["hub_signs"]["cells"]:
    x0, y0, x1, y1 = c["px"]
    if c["id"] == "race_course_times":
        metal[y0:y1, x0:x1], rough[y0:y1, x0:x1] = 0.0, 0.92
    elif c["id"] == "boom_stripe":
        metal[y0:y1, x0:x1], rough[y0:y1, x0:x1] = 0.1, 0.55
h = np.asarray(Image.fromarray(np.uint8(luma * 255)).filter(ImageFilter.GaussianBlur(1.2)), np.float32) / 255
gy, gx = np.gradient(h)
row = slice(960, 1024)                               # boom strip: wrap its left / right edge
gx[row] = (np.roll(h[row], -1, 1) - np.roll(h[row], 1, 1)) / 2
n = np.dstack([-gx * 1.5, gy * 1.5, np.ones((N, N), np.float32)])
n /= np.linalg.norm(n, axis=2, keepdims=True)
save = lambda a, name: Image.fromarray(np.clip(np.rint(a * 255), 0, 255).astype(np.uint8)).save(os.path.join(OUT, name))
src.save(os.path.join(OUT, "kit_signs_albedo_1024.png"))
save(np.dstack([metal, rough, np.ones((N, N), np.float32)]), "kit_signs_mra_1024.png")
save(n * 0.5 + 0.5, "kit_signs_normal_1024.png")
print("ok")
