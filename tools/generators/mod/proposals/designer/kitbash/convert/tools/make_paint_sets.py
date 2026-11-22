"""Texturer: flat boom paints for the re-dress (our own art): kit_paint_red #A43028 and kit_paint_white #E8E4D6,
64 px, faint periodic grain, metal 0.03 (paint, fix delta 0.2.153w1), roughness 0.6, AO 1, flat normal. Matches the red / white of Concept's
boom stripe (signs sheet). Usage: python -I make_paint_sets.py"""
import os

import numpy as np
from PIL import Image

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "textures")
rng = np.random.default_rng(1121)
for name, hexc in (("kit_paint_red", "#A43028"), ("kit_paint_white", "#E8E4D6")):
    c = np.array([int(hexc[i:i + 2], 16) for i in (1, 3, 5)], np.float32) / 255
    g = np.real(np.fft.ifft2(np.fft.fft2(rng.normal(0, 1, (64, 64))) * (np.hypot(*np.meshgrid(np.fft.fftfreq(64) * 64, np.fft.fftfreq(64) * 64)) <= 8)))
    g = 1 + 0.02 * np.tanh(g / g.std())
    s = lambda a, n: Image.fromarray(np.clip(np.rint(a * 255), 0, 255).astype(np.uint8)).save(os.path.join(OUT, n))
    s(c * g[..., None], f"{name}_albedo_64.png")
    s(np.dstack([np.full((64, 64), 0.03), np.full((64, 64), 0.6), np.ones((64, 64))]), f"{name}_mra_64.png")
    s(np.broadcast_to(np.array([0.5, 0.5, 1.0]), (64, 64, 3)), f"{name}_normal_64.png")
print("ok")
