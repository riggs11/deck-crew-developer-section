"""P_flag_turkey_chain.glb: our own flagpole + the Turkish flag as a rigid strip chain (Modeler, 2026-11-23; lead: our
own bare pole instead of se_flagpole_01; Animator: animation/research/flag-turkey-plan.md, animation/cloth/flag_turkey.json).
  blender -b --factory-startup --python make_flag_chain.py -- <out.glb> [--preview <png dir>]
One unit, origin = the pole base centre on the floor, z up, metres:
  body       the pole (rigid): a 10 m tapered steel tube (r 0.085 -> 0.05), a 0.6 m bolted base plate + collar, a gold
             ball finial (r 0.1, centre z 10.12: 0.4 m clear above the flag top), the truck, the halyard (rope down
             the flag side to a cleat at z 1.2) and the hoist rope with grommets z 7.6 .. 9.6; all closed parts
  flag_0     child of body at (r_pole + 0.03, 0, 8.6): the hoist hinge line (vertical), the flag runs along +x
  flag_1..9  each the child of the previous, +0.30 m along x; rest pose identity; every strip is 0.30 x 2.0 m, a closed
             2 cm slab, butt-joined, its hinge exactly on its node origin (x 0 .. 0.3, z -1 .. +1 in its node)
  UV: the front (+y) shows the flag with the crescent at the hoist; the back (-y) uses the same u per x, i.e. the
  mirror view: the crescent sits by the pole on both sides.
  body_lod1  the pole at 8 sides + the flag at rest as one closed slab (static: no chain at distance)
  body_lod2  the cull (one real 0.1 m triangle inside the pole)
Materials: thankyou_pole_steel, thankyou_pole_gold, thankyou_flag_rope, thankyou_flag_turkey (albedo
designer/hub/thankyou/flag_turkey_albedo.png). The glb carries no images.
"""
import hashlib
import math
import os
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

A = sys.argv[sys.argv.index("--") + 1:]
OUT = A[0]
PREV = A[A.index("--preview") + 1] if "--preview" in A else None
HERE = os.path.dirname(os.path.abspath(__file__))
TEX = os.path.join(HERE, "..", "..", "hub", "thankyou", "flag_turkey_albedo.png")
N, SW, FH, FT = 10, 0.30, 2.0, 0.02
POLE_H, R0, R1 = 10.0, 0.085, 0.05
HOIST_TOP, HOIST_C = 9.6, 8.6
os.makedirs(os.path.dirname(OUT), exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.preferences.filepaths.use_auto_save_temporary_files = False
sc = bpy.context.scene


def mat(name, tex=None, col=(0.2, 0.2, 0.2), metal=0.0, rough=0.85):
    m = bpy.data.materials.new(name)
    m.use_backface_culling = True
    m.use_nodes = True
    p = m.node_tree.nodes["Principled BSDF"]
    p.inputs["Metallic"].default_value = metal
    p.inputs["Roughness"].default_value = rough
    if tex:
        t = m.node_tree.nodes.new("ShaderNodeTexImage")
        t.image = bpy.data.images.load(tex)
        m.node_tree.links.new(t.outputs["Color"], p.inputs["Base Color"])
    else:
        p.inputs["Base Color"].default_value = (*col, 1)
    return m


STEEL = mat("thankyou_pole_steel", col=(0.42, 0.43, 0.44), metal=0.85, rough=0.35)
GOLD = mat("thankyou_pole_gold", col=(0.83, 0.62, 0.22), metal=1.0, rough=0.28)
ROPE = mat("thankyou_flag_rope", col=(0.75, 0.74, 0.70), rough=0.9)
FLAG = mat("thankyou_flag_turkey", TEX, rough=0.85)
MATS = [STEEL, GOLD, ROPE, FLAG]


def cyl(bm, r0, r1, z0, z1, seg, at=(0, 0), mi=0):
    """Closed tapered cylinder (caps) into bm, material index mi; box-ish UV (u around, v along metres / 2)."""
    res = bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=seg, radius1=r0, radius2=r1,
                                depth=z1 - z0, matrix=Matrix.Translation((at[0], at[1], (z0 + z1) / 2)))
    for f in {f for v in res["verts"] for f in v.link_faces}:
        f.material_index = mi


def boxb(bm, x0, x1, y0, y1, z0, z1, mi):
    res = bmesh.ops.create_cube(bm, size=1.0, matrix=Matrix.Translation(((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2))
                                @ Matrix.Diagonal((x1 - x0, y1 - y0, z1 - z0, 1)))
    for f in {f for v in res["verts"] for f in v.link_faces}:
        f.material_index = mi


def pole_mesh(name, seg, detail=True):
    bm = bmesh.new()
    cyl(bm, R0, R1, 0.0, POLE_H, seg)                                       # the tapered tube
    boxb(bm, -0.3, 0.3, -0.3, 0.3, 0.0, 0.03, 0)                            # base plate
    cyl(bm, R0 + 0.035, R0 + 0.02, 0.03, 0.33, seg)                          # collar
    if detail:
        for sx in (-0.22, 0.22):                                            # 4 bolts + nuts
            for sy in (-0.22, 0.22):
                cyl(bm, 0.022, 0.022, 0.03, 0.065, 6, at=(sx, sy))
    cyl(bm, R1 + 0.02, R1 + 0.02, POLE_H - 0.04, POLE_H + 0.02, seg)         # the truck
    bmesh.ops.create_uvsphere(bm, u_segments=seg, v_segments=max(6, seg // 2), radius=0.1,
                              matrix=Matrix.Translation((0, 0, POLE_H + 0.12)))
    for f in bm.faces:
        if f.calc_center_median().z > POLE_H + 0.03:
            f.material_index = 1                                            # the gold ball
    rx = R0 + 0.03
    if detail:
        boxb(bm, R0 - 0.01, R0 + 0.05, -0.02, 0.02, 1.1, 1.3, 0)            # cleat (flag side)
        cyl(bm, 0.006, 0.006, 1.2, HOIST_TOP - FH, 5, at=(rx - 0.012, 0.0), mi=2)   # halyard: cleat -> hoist bottom
        cyl(bm, 0.006, 0.006, HOIST_TOP, POLE_H - 0.02, 5, at=(rx - 0.012, 0.0), mi=2)  # hoist top -> truck
        cyl(bm, 0.008, 0.008, HOIST_TOP - FH, HOIST_TOP, 6, at=(rx, 0.0), mi=2)       # hoist rope
        for z in (HOIST_TOP - FH + 0.04, HOIST_TOP - 0.04):                 # grommets
            boxb(bm, rx - 0.02, rx + 0.02, -0.015, 0.015, z - 0.025, z + 0.025, 0)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    for m in MATS:
        me.materials.append(m)
    uvl = me.uv_layers.new(name="UVMap")
    for poly in me.polygons:                                                 # metal parts: simple cylindrical uv
        for li in poly.loop_indices:
            co = me.vertices[me.loops[li].vertex_index].co
            uvl.data[li].uv = (math.atan2(co.y, co.x) / (2 * math.pi) + 0.5, co.z / 2.0)
    o = bpy.data.objects.new(name, me)
    sc.collection.objects.link(o)
    for p in me.polygons:
        p.use_smooth = True
    return o


def slab(name, x0, x1, z0, z1, ua, ub):
    """A closed strip x0..x1, y +-FT/2, z0..z1: front / back u from ua (at x0) to ub (at x1), edges one red texel."""
    y0, y1 = -FT / 2, FT / 2
    F = {"+y": [(x1, y1, z0), (x0, y1, z0), (x0, y1, z1), (x1, y1, z1)],
         "-y": [(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)],
         "+x": [(x1, y0, z0), (x1, y1, z0), (x1, y1, z1), (x1, y0, z1)],
         "-x": [(x0, y1, z0), (x0, y0, z0), (x0, y0, z1), (x0, y1, z1)],
         "+z": [(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)],
         "-z": [(x0, y1, z0), (x1, y1, z0), (x1, y0, z0), (x0, y0, z0)]}
    V, P, UV = [], [], []
    for f, cs in F.items():
        b = len(V)
        V += cs
        P.append((b, b + 1, b + 2, b + 3))
        if f == "+y":
            UV.append([(ub, 0), (ua, 0), (ua, 1), (ub, 1)])
        elif f == "-y":
            UV.append([(ua, 0), (ub, 0), (ub, 1), (ua, 1)])
        else:
            UV.append([(0.97, 0.03)] * 4)
    me = bpy.data.meshes.new(name)
    me.from_pydata(V, [], P)
    uvl = me.uv_layers.new(name="UVMap")
    for poly, uvs in zip(me.polygons, UV):
        for li, uv in zip(poly.loop_indices, uvs):
            uvl.data[li].uv = uv
    me.materials.append(FLAG)
    o = bpy.data.objects.new(name, me)
    sc.collection.objects.link(o)
    return o


body = pole_mesh("body", 16)
parent = body
for i in range(N):
    o = slab(f"flag_{i}", 0.0, SW, -FH / 2, FH / 2, i / N, (i + 1) / N)
    o.parent = parent
    o.location = (R0 + 0.03, 0.0, HOIST_C) if i == 0 else (SW, 0.0, 0.0)
    parent = o
lod1 = pole_mesh("body_lod1", 8, detail=False)                             # + the flag at rest, one closed slab
fl = slab("lod1_flag", R0 + 0.03, R0 + 0.03 + N * SW, HOIST_C - FH / 2, HOIST_C + FH / 2, 0.0, 1.0)
bpy.ops.object.select_all(action="DESELECT")
lod1.select_set(True)
fl.select_set(True)
bpy.context.view_layer.objects.active = lod1
bpy.ops.object.join()
cm = bpy.data.meshes.new("body_lod2")
cm.from_pydata([(-0.02, 0.0, 5.0), (0.02, 0.0, 5.0), (0.0, 0.01, 5.05)], [], [(0, 1, 2)])
cm.uv_layers.new(name="UVMap")
cm.materials.append(STEEL)
sc.collection.objects.link(bpy.data.objects.new("body_lod2", cm))
for x in sc.objects:
    x.select_set(True)
bpy.context.view_layer.objects.active = body
bpy.ops.export_scene.gltf(filepath=OUT, use_selection=True, export_yup=True, export_apply=False,
                          export_image_format="NONE", export_materials="EXPORT")
tris = {o.name: sum(len(p.vertices) - 2 for p in o.data.polygons) for o in sc.objects if o.type == "MESH"}
print("FLAGCHAIN", OUT, hashlib.md5(open(OUT, "rb").read()).hexdigest(), "tris body", tris["body"],
      "lod1", tris["body_lod1"], "strip", tris["flag_0"], flush=True)

if PREV:                                                                     # EEVEE 5, game camera, rest pose
    os.makedirs(PREV, exist_ok=True)
    for o in sc.objects:
        o.hide_render = o.name.startswith("body_lod")
    sc.world = bpy.data.worlds.new("w")
    sc.world.use_nodes = True
    wn = sc.world.node_tree
    sky = wn.nodes.new("ShaderNodeTexSky")
    sky.sky_type = "NISHITA"
    sky.sun_disc = False
    sky.sun_elevation = math.radians(42)
    wn.links.new(sky.outputs["Color"], wn.nodes["Background"].inputs["Color"])
    wn.nodes["Background"].inputs["Strength"].default_value = 0.3
    sun = bpy.data.objects.new("sun", bpy.data.lights.new("sun", "SUN"))
    sun.data.energy = 4.0
    sun.rotation_euler = (math.radians(48), 0, math.radians(200))
    sc.collection.objects.link(sun)
    flo = bpy.data.meshes.new("floor")
    flo.from_pydata([(-30, -30, 0), (30, -30, 0), (30, 30, 0), (-30, 30, 0)], [], [(0, 1, 2, 3)])
    flo.materials.append(mat("floor", col=(0.18, 0.18, 0.18)))
    sc.collection.objects.link(bpy.data.objects.new("floor", flo))
    sc.render.engine = "BLENDER_EEVEE_NEXT"
    sc.eevee.taa_render_samples = 5
    sc.view_settings.view_transform = "AgX"
    sc.render.resolution_x, sc.render.resolution_y = 1600, 900
    cam = bpy.data.objects.new("cam", bpy.data.cameras.new("cam"))
    sc.collection.objects.link(cam)
    sc.camera = cam
    cam.data.sensor_fit, cam.data.angle_y = "VERTICAL", math.radians(74.0)
    for tag, loc, tgt in (("flagpole_front", (2.0, -9.0, 1.8), (1.4, 0.0, 6.0)),
                          ("flagpole_back", (2.0, 9.0, 1.8), (1.4, 0.0, 6.0)),
                          ("flagpole_base", (1.6, -2.2, 1.6), (0.0, 0.0, 0.6))):
        cam.location = Vector(loc)
        cam.rotation_euler = (Vector(tgt) - cam.location).to_track_quat("-Z", "Y").to_euler()
        sc.render.filepath = os.path.join(PREV, f"thankyou_{tag}.png")
        bpy.ops.render.render(write_still=True)
        print("PREVIEW", sc.render.filepath, flush=True)
