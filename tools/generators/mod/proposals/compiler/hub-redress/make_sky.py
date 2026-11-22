"""Our generated day sky for the hub (Developer Section, public tree). Writes, in the current folder:
models/sky/sky_dome_1800.glb  an inward UV sphere r 1800 m (64 x 32, normals in, lat-long UVs: u = longitude, v = 0 at the
                              zenith), material slot "sky_dome";
textures/sky/sky_proc_day.png / sky_proc_day_dim.png  the sky (2048 x 1024): a vertical gradient from hand-picked colours,
                              a grey ground band below the horizon, a soft sun at el 50.7 deg / az 71 deg (x 1.0 / x 0.6);
textures/sky/sky_black_bcm.png, sky_flat_nar.png  64 x 64 constants (black albedo / metal 0; flat normal, ao 1, rough 1).
Usage: python make_sky.py   (numpy + Pillow)
"""
import json
import math
import os
import struct

SEG_U, SEG_V = 64, 32
ZENITH = (0.20, 0.38, 0.66)    # sRGB 0..1, hand-picked
HORIZON = (0.80, 0.86, 0.92)
GROUND = (0.38, 0.39, 0.40)
SUN = (1.00, 0.97, 0.90)
SUN_EL, SUN_AZ = 50.7, 71.0


def dome_glb(path, radius, matname):
    pos, nrm, uv, idx = [], [], [], []
    for j in range(SEG_V + 1):
        th = math.pi * j / SEG_V  # 0 = zenith
        for i in range(SEG_U + 1):
            ph = 2 * math.pi * i / SEG_U
            d = (math.sin(th) * math.cos(ph), math.cos(th), math.sin(th) * math.sin(ph))  # glTF Y-up
            pos += [radius * c for c in d]
            nrm += [-c for c in d]  # normals point IN
            uv += [i / SEG_U, j / SEG_V]
    for j in range(SEG_V):
        for i in range(SEG_U):
            a, b = j * (SEG_U + 1) + i, (j + 1) * (SEG_U + 1) + i
            # CCW seen from the centre (checked: every face normal points at the origin)
            if j > 0:
                idx += [a, b, a + 1]
            if j < SEG_V - 1:
                idx += [a + 1, b, b + 1]
    bp = struct.pack("<%df" % len(pos), *pos)
    bn = struct.pack("<%df" % len(nrm), *nrm)
    bu = struct.pack("<%df" % len(uv), *uv)
    bi = struct.pack("<%dI" % len(idx), *idx)
    blob = bp + bn + bu + bi
    nv = len(pos) // 3
    offs = [0, len(bp), len(bp) + len(bn), len(bp) + len(bn) + len(bu)]
    j = {"asset": {"version": "2.0", "generator": "riggs.dev-section make_skydome.py"},
         "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"name": "body", "mesh": 0}],
         "meshes": [{"name": "body", "primitives": [{"attributes": {"POSITION": 0, "NORMAL": 1, "TEXCOORD_0": 2}, "indices": 3, "material": 0}]}],
         "materials": [{"name": matname, "pbrMetallicRoughness": {"baseColorFactor": [0, 0, 0, 1], "metallicFactor": 0, "roughnessFactor": 1}}],
         "buffers": [{"byteLength": len(blob)}],
         "bufferViews": [{"buffer": 0, "byteOffset": offs[0], "byteLength": len(bp), "target": 34962},
                         {"buffer": 0, "byteOffset": offs[1], "byteLength": len(bn), "target": 34962},
                         {"buffer": 0, "byteOffset": offs[2], "byteLength": len(bu), "target": 34962},
                         {"buffer": 0, "byteOffset": offs[3], "byteLength": len(bi), "target": 34963}],
         "accessors": [{"bufferView": 0, "componentType": 5126, "count": nv, "type": "VEC3",
                        "min": [-radius, -radius, -radius], "max": [radius, radius, radius]},
                       {"bufferView": 1, "componentType": 5126, "count": nv, "type": "VEC3"},
                       {"bufferView": 2, "componentType": 5126, "count": nv, "type": "VEC2"},
                       {"bufferView": 3, "componentType": 5125, "count": len(idx), "type": "SCALAR"}]}
    js = json.dumps(j, separators=(",", ":")).encode()
    js += b" " * (-len(js) % 4)
    blob += b"\0" * (-len(blob) % 4)
    body = struct.pack("<II", len(js), 0x4E4F534A) + js + struct.pack("<II", len(blob), 0x004E4942) + blob
    open(path, "wb").write(struct.pack("<III", 0x46546C67, 2, 12 + len(body)) + body)
    return len(idx) // 3



def gradient_png(path, gain):
    import numpy as np
    from PIL import Image
    W, H = 2048, 1024
    v = (np.arange(H) + 0.5) / H                      # 0 = zenith
    u = (np.arange(W) + 0.5) / W
    th, ph = np.pi * v[:, None], 2 * np.pi * u[None, :]
    gz = np.cos(th)                                   # the dome's up (make_skydome: glTF Y-up -> game z)
    gx, gy = np.sin(th) * np.cos(ph), -np.sin(th) * np.sin(ph)
    el = np.clip(gz, 0, 1)
    t = np.power(el, 0.45)                            # haze hugs the horizon
    sky = np.array(HORIZON)[None, None, :] * (1 - t[..., None]) + np.array(ZENITH)[None, None, :] * t[..., None]
    below = np.clip(-gz * 12, 0, 1)[..., None]        # a soft edge into the ground band
    img = sky * (1 - below) + np.array(GROUND)[None, None, :] * below
    se = math.radians(SUN_EL)
    sa = math.radians(SUN_AZ)
    s = (math.cos(se) * math.cos(sa), math.cos(se) * math.sin(sa), math.sin(se))
    cosang = np.clip(gx * s[0] + gy * s[1] + gz * s[2], -1, 1)
    ang = np.degrees(np.arccos(cosang))
    glow = 0.55 * np.exp(-(ang / 9.0) ** 2) + 0.25 * np.exp(-(ang / 30.0) ** 2)
    disc = np.clip(1.0 - ang / 1.2, 0, 1)
    img = img + (glow + disc)[..., None] * (np.array(SUN)[None, None, :] - img) * (gz[..., None] > -0.02)
    img = np.clip(img * gain, 0, 1)
    Image.fromarray((img * 255 + 0.5).astype(np.uint8), "RGB").save(path)



def main():
    from PIL import Image
    os.makedirs("models/sky", exist_ok=True)
    os.makedirs("textures/sky", exist_ok=True)
    dome_glb("models/sky/sky_dome_1800.glb", 1800.0, "sky_dome")
    gradient_png("textures/sky/sky_proc_day.png", 1.0)
    gradient_png("textures/sky/sky_proc_day_dim.png", 0.6)
    Image.new("RGBA", (64, 64), (0, 0, 0, 0)).save("textures/sky/sky_black_bcm.png")
    Image.new("RGBA", (64, 64), (128, 128, 255, 255)).save("textures/sky/sky_flat_nar.png")
    print("sky: 1 glb + 4 png written")


if __name__ == "__main__":
    main()
