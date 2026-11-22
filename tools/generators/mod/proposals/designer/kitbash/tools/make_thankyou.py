"""Thank-you corner (Modeler, 2026-11-23; layout + textures by the Designer lead in designer/hub/thankyou/).
  blender -b --factory-startup --python make_thankyou.py -- <out_dir> [--preview]
Writes (git-ignored; ours, no game pixels in the glbs, which carry no images):
  thankyou_mural_<id>.glb   closed slab w x 0.3 x h, its face texture on the FRONT (local +y), the plain plate on the back
                            and the 4 edges; origin = the bottom centre at FLOOR level, the slab from z = bottom to
                            bottom + h (murals.json); materials 'thankyou_mural_<id>' (albedo = the face texture) and
                            'thankyou_mural_back' (the plate); flat MRA metal 0.05, rough 0.7 (as the community panels)
  thankyou_plinth.glb       closed 15 x 1.5 x 1.2 m slab under Arrowhead, material 'thankyou_plinth_hub_steel'
  thankyou_flag_turkey.glb  a 3 x 2 m flag as a closed 2 cm slab (two-sided); origin = the HOIST TOP corner, the fly
                            along +x, z 0 .. -2; the back shows the mirror image (a real flag); static
  nodes per glb: body, body_lod1 (= body), body_shadow (= body), body_lod2 (cull: a 0.1 m triangle inside)
Placement (for Backend; murals.json convention: yaw = the heading of the face normal, 0 = +x east, 270 = south):
  rotate each glb about z by (yaw - 90) deg so its local +y front faces the heading; the pillars (game unit
  colony_wall_pillar_01) use the mural's yaw too, which puts their 2.4 m side along the wall.
--preview: EEVEE 5 samples, the game camera (vFOV 74 deg, eye 1.8 m), a day sky; the game pillar / flagpole are
  preview meshes from the game data (kitbash/thankyou/game_preview, convert/library/game_preview), render only.
"""
import hashlib
import json
import math
import os
import sys

import bpy
from mathutils import Vector

a = sys.argv[sys.argv.index("--") + 1:]
OUT = a[0]
PREVIEW = "--preview" in a
HERE = os.path.dirname(os.path.abspath(__file__))
TY = os.path.join(HERE, "..", "..", "hub", "thankyou")
GP = os.path.join(HERE, "..", "thankyou", "game_preview")
LIB = os.path.join(HERE, "..", "convert", "library", "game_preview")
M = json.load(open(os.path.join(TY, "murals.json")))
os.makedirs(OUT, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.use_auto_save_temporary_files = False
sc = bpy.context.scene


def material(name, tex=None, color=(0.3, 0.3, 0.3), metal=0.05, rough=0.7):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_backface_culling = True
    m.use_nodes = True
    p = m.node_tree.nodes["Principled BSDF"]
    p.inputs["Metallic"].default_value = metal
    p.inputs["Roughness"].default_value = rough
    if tex:
        t = m.node_tree.nodes.new("ShaderNodeTexImage")
        t.image = bpy.data.images.load(os.path.join(TY, tex), check_existing=True)
        t.interpolation = "Cubic"
        m.node_tree.links.new(t.outputs["Color"], p.inputs["Base Color"])
    else:
        p.inputs["Base Color"].default_value = (*color, 1)
    return m


def box(name, x0, x1, y0, y1, z0, z1, mats, face_mat, face_uv=None, back_scale=4.0):
    """Closed box; faces outward, CCW from outside, corners BL, BR, TR, TL seen from outside. face_mat(face) -> slot;
    the +y face gets face_uv (u0, v0, u1, v1) over its corners, every other face the plate tiled per back_scale m."""
    F = {"+y": [(x1, y1, z0), (x0, y1, z0), (x0, y1, z1), (x1, y1, z1)],
         "-y": [(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)],
         "+x": [(x1, y0, z0), (x1, y1, z0), (x1, y1, z1), (x1, y0, z1)],
         "-x": [(x0, y1, z0), (x0, y0, z0), (x0, y0, z1), (x0, y1, z1)],
         "+z": [(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)],
         "-z": [(x0, y1, z0), (x1, y1, z0), (x1, y0, z0), (x0, y0, z0)]}
    V, P, UV, MI = [], [], [], []
    for f, cs in F.items():
        b = len(V)
        V += cs
        P.append((b, b + 1, b + 2, b + 3))
        if f == "+y" and face_uv:
            u0, v0, u1, v1 = face_uv
            UV.append([(u0, v0), (u1, v0), (u1, v1), (u0, v1)])
        else:
            w = math.dist(cs[0], cs[1]) / back_scale
            hh = math.dist(cs[1], cs[2]) / back_scale
            UV.append([(0, 0), (w, 0), (w, hh), (0, hh)])
        MI.append(face_mat(f))
    me = bpy.data.meshes.new(name)
    me.from_pydata(V, [], P)
    uvl = me.uv_layers.new(name="UVMap")
    for poly, uvs, mi in zip(me.polygons, UV, MI):
        poly.material_index = mi
        for li, uv in zip(poly.loop_indices, uvs):
            uvl.data[li].uv = uv
    for m in mats:
        me.materials.append(m)
    o = bpy.data.objects.new(name, me)
    sc.collection.objects.link(o)
    return o


def unit_nodes(make):
    """body / body_lod1 / body_shadow from make(name); body_lod2 = the cull triangle (inside the solid's centre)."""
    objs = [make(n) for n in ("body", "body_lod1", "body_shadow")]
    c = sum((Vector(v.co) for v in objs[0].data.vertices), Vector()) / len(objs[0].data.vertices)
    cm = bpy.data.meshes.new("body_lod2")
    cm.from_pydata([(c.x - 0.05, c.y, c.z), (c.x + 0.05, c.y, c.z), (c.x, c.y + 0.005, c.z + 0.05)], [], [(0, 1, 2)])
    cm.uv_layers.new(name="UVMap")
    cm.materials.append(objs[0].data.materials[0])
    co = bpy.data.objects.new("body_lod2", cm)
    sc.collection.objects.link(co)
    return objs + [co]


def export(objs, fn):
    for x in sc.objects:
        x.select_set(x in objs)
    bpy.context.view_layer.objects.active = objs[0]
    p = os.path.join(OUT, fn)
    bpy.ops.export_scene.gltf(filepath=p, use_selection=True, export_yup=True, export_apply=True,
                              export_image_format="NONE", export_materials="EXPORT")
    for o in objs:
        o.name = o.name + "_" + fn[:-4]
    return p, hashlib.md5(open(p, "rb").read()).hexdigest()


rep = {"source": "designer/hub/thankyou/murals.json", "placement": "rotate each glb about z by (yaw - 90) deg; origin "
       "at the floor point given (murals: 'centre', plinth: its 'at', flag: the pole top)", "glbs": {}}
back = material("thankyou_mural_back", "mural_back_albedo.png")
placed = []
for mu in M["murals"]:
    face = material("thankyou_mural_" + mu["id"], mu["texture"])
    w, h, t, z0 = mu["w"], mu["h"], mu["thickness"], mu["bottom"]

    def mk(n, mu=mu, face=face, w=w, h=h, t=t, z0=z0):
        return box(n, -w / 2, w / 2, -t / 2, t / 2, z0, z0 + h, [face, back], lambda f: 0 if f == "+y" else 1,
                   face_uv=(0.0, 0.0, 1.0, 1.0))
    objs = unit_nodes(mk)
    p, md5 = export(objs, f"thankyou_mural_{mu['id']}.glb")
    rep["glbs"][os.path.basename(p)] = {"md5": md5, "size_m": [w, t, h], "bottom_m": z0, "tris": 12,
                                        "materials": [face.name, back.name], "at": mu["centre"], "yaw": mu["yaw"]}
    placed.append((objs[0], mu["centre"], mu["yaw"]))
steel = material("thankyou_plinth_hub_steel", None, color=(0.16, 0.17, 0.17), metal=0.6, rough=0.45)
pl = next(m for m in M["murals"] if m["id"] == "arrowhead")["mounts"][0]
objs = unit_nodes(lambda n: box(n, -7.5, 7.5, -0.75, 0.75, 0.0, 1.2, [steel], lambda f: 0, back_scale=2.0))
p, md5 = export(objs, "thankyou_plinth.glb")
rep["glbs"]["thankyou_plinth.glb"] = {"md5": md5, "size_m": [15.0, 1.5, 1.2], "tris": 12,
                                      "materials": [steel.name], "at": pl["at"], "yaw": pl["yaw"]}
placed.append((objs[0], pl["at"][:2], pl["yaw"]))
fl = M["flag"]                                                  # the flag: P_flag_turkey_chain.glb (make_flag_chain.py)
CHAIN = os.path.join(HERE, "..", "pmodels", "thankyou", "P_flag_turkey_chain.glb")
ANIM = os.path.join(HERE, "..", "..", "..", "..", "..", "animation", "cloth", "flag_turkey.json")
json.dump(rep, open(os.path.join(OUT, "thankyou.json"), "w"), indent=1)
print("GLBS", {k: v["md5"][:8] for k, v in rep["glbs"].items()}, flush=True)

if PREVIEW:
    keep = [o for o, _, _ in placed]
    for o in list(sc.objects):
        if o not in keep:
            bpy.data.objects.remove(o, do_unlink=True)
    for o, at, yaw in placed:
        o.location = (at[0], at[1], 0.0)
        o.rotation_euler = (0, 0, math.radians(yaw - 90))

    def imp(path):
        before = set(sc.objects)
        bpy.ops.import_scene.gltf(filepath=path)
        new = [o for o in sc.objects if o not in before]
        root = bpy.data.objects.new("root_" + os.path.basename(path), None)
        sc.collection.objects.link(root)
        for o in new:
            if o.parent is None:
                o.parent = root
        return root, new

    pillar = os.path.join(GP, "0xee5cc7b576605c7f.glb")
    if not os.path.exists(pillar):
        pillar = next((os.path.join(GP, f) for f in os.listdir(GP) if f.endswith(".glb")), None)
    n_p = 0
    for mu in M["murals"]:
        for mt in mu["mounts"]:
            if "colony_wall_pillar" in mt["unit"] and pillar:
                r, _ = imp(pillar)
                r.location = (mt["at"][0], mt["at"][1], -0.023)
                r.rotation_euler = (0, 0, math.radians(mt["yaw"] - 90))
                n_p += 1
    flag_r, flag_objs = imp(CHAIN)                               # our pole + the strip chain, at rest
    flag_r.location = (fl["pole_at"][0], fl["pole_at"][1], 0.0)
    flag_r.rotation_euler = (0, 0, math.radians(90))            # the fly toward north: the face looks at the pad
    for o in flag_objs:
        if o.name.startswith("body_lod"):
            o.hide_render = True
    strips = {o.name.split(".")[0]: o for o in flag_objs if o.name.startswith("flag_")}
    fimg = bpy.data.images.load(os.path.join(TY, fl["texture"]), check_existing=True)
    for o in flag_objs:                                          # the glb carries no images: re-attach the flag art
        for ms in (o.material_slots if o.type == "MESH" else []):
            m = ms.material
            if m and m.name.startswith("thankyou_flag_turkey") and m.use_nodes:
                pb = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
                if not any(n.type == "TEX_IMAGE" for n in m.node_tree.nodes):
                    t_ = m.node_tree.nodes.new("ShaderNodeTexImage")
                    t_.image = fimg
                    m.node_tree.links.new(t_.outputs["Color"], pb.inputs["Base Color"])
    anim = json.load(open(ANIM))["clips"]["sway"]

    def pose(t):
        for n, o in strips.items():
            ks = anim["keys"].get(n, {}).get("rotation")
            if not ks:
                continue
            k = min(ks, key=lambda q: abs(q[0] - t))
            o.rotation_mode = "QUATERNION"
            o.rotation_quaternion = (k[4], k[1], k[2], k[3])
    flo = bpy.data.meshes.new("floor")                          # stand-in hub floor (0.18 grey), context only
    flo.from_pydata([(0, 140, 0), (180, 140, 0), (180, 300, 0), (0, 300, 0)], [], [(0, 1, 2, 3)])
    fm = material("floor_standin", None, color=(0.18, 0.18, 0.18), metal=0.0, rough=0.85)
    flo.materials.append(fm)
    sc.collection.objects.link(bpy.data.objects.new("floor", flo))
    sc.world = bpy.data.worlds.new("w")
    sc.world.use_nodes = True
    wn = sc.world.node_tree
    sky = wn.nodes.new("ShaderNodeTexSky")
    sky.sky_type = "NISHITA"
    sky.sun_disc = False
    sky.sun_elevation = math.radians(42)
    sky.sun_rotation = math.radians(290)
    wn.links.new(sky.outputs["Color"], wn.nodes["Background"].inputs["Color"])
    wn.nodes["Background"].inputs["Strength"].default_value = 0.3
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy = 4.0
    sun.data.angle = math.radians(0.6)
    sun.rotation_euler = (math.radians(48), 0, math.radians(200))
    sc.collection.objects.link(sun)
    sc.render.engine = "BLENDER_EEVEE_NEXT"
    sc.eevee.taa_render_samples = 5
    sc.view_settings.view_transform = "AgX"
    sc.render.resolution_x, sc.render.resolution_y = 1600, 900
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    sc.collection.objects.link(cam)
    sc.camera = cam
    cam.data.sensor_fit, cam.data.angle_y = "VERTICAL", math.radians(74.0)
    cam.data.clip_start, cam.data.clip_end = 0.05, 3000

    def shot(tag, loc, tgt):
        cam.location = Vector(loc)
        cam.rotation_euler = (Vector(tgt) - cam.location).to_track_quat("-Z", "Y").to_euler()
        sc.render.filepath = os.path.join(OUT, f"thankyou_{tag}.png")
        bpy.ops.render.render(write_still=True)
        print("PREVIEW", sc.render.filepath, flush=True)

    shot("from_pad", (92.0, 193.0, 1.8), (92.0, 241.0, 4.0))
    for mid in ("arrowhead", "hellforge", "deckcrew"):                       # 10 m in front of the face, aimed at its centre
        mu = next(m for m in M["murals"] if m["id"] == mid)
        hx, hy = math.cos(math.radians(mu["yaw"])), math.sin(math.radians(mu["yaw"]))
        cx, cy = mu["centre"]
        shot(f"{mid}_10m", (cx + 10 * hx, cy + 10 * hy, 1.8), (cx, cy, mu["bottom"] + mu["h"] / 2))
    ccx = sum(m["centre"][0] for m in M["murals"]) / len(M["murals"])   # oblique: ~25 m out, 35 deg off the pad axis
    ccy = sum(m["centre"][1] for m in M["murals"]) / len(M["murals"])
    a35 = math.radians(35)
    shot("oblique_25m", (ccx + 25 * math.sin(a35), ccy - 25 * math.cos(a35), 1.8), (ccx - 2.0, ccy + 4.0, 3.0))
    for t in (0.05, 4.0, 8.0):
        pose(t)
        shot("flag_t%02d" % int(t), (fl["pole_at"][0] + 11.0, fl["pole_at"][1] - 2.0, 1.8),
             (fl["pole_at"][0], fl["pole_at"][1] + 1.6, 8.0))
    rep["preview"] = {"pillars": n_p, "pillar_mesh": os.path.basename(pillar) if pillar else None,
                      "note": "pillar / flagpole = game preview meshes (render only); the pillar's game material has "
                              "no base-colour map (LUT shader), so it renders flat grey here; the flag = "
                              "P_flag_turkey_chain.glb posed from animation/cloth/flag_turkey.json at t 0 / 4 / 8 s"}
    json.dump(rep, open(os.path.join(OUT, "thankyou.json"), "w"), indent=1)
