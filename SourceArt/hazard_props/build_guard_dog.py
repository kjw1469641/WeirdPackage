"""
Guard dog (2026-12-27, 진우: "방해 요소들 실제같게 만들기"): the Fab "Realistic Labrador" with our own coat, collar and kennel.

    D:\\Blender\\blender.exe -b --factory-startup --disable-autoexec -P build_guard_dog.py -- --out <folder> --shots <a,b> [--quick]

Shots: A|B|C _ front|close (coat: A yellow with a red collar, B black with a broken chain, C dirty stray with a rope),
A|B|C _ sleep|run|bite|sit (what it does).
    ... -- --export <folder> [--parts mesh,bake,anims,kennel]: the dog (reduced, skin baked from the full mesh), its three collars, the
clips and the kennel. The dog keeps the file's own size (the game scales it by SIZE) and looks along Unreal +Y.
The dog's own files are not ours to pass on: they stay in WP_LABRADOR (default E:/unreal/.wp-claude/downloads/labrador).
Sizes are Unreal cm in Unreal axes (+X = away from the house front, toward the road); Blender gets (x, -y, z) / 100.
"""
import argparse
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector
from mathutils.kdtree import KDTree

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_yard_props as P
import build_yard_gates as G
from build_yard_props import Group, light, look, material, ue

DOG = os.environ.get("WP_LABRADOR", "E:/unreal/.wp-claude/downloads/labrador/labrador_blender/Labrador")
SIZE = 0.75          # the file's dog stands 95 cm at the shoulder: 71 cm here, a big guard dog

G.MORE.update({
    "LeatherRed": lambda: material("LeatherRed", None, (0.30, 0.018, 0.014), rough=.45, metal=0),
    "LeatherOld": lambda: material("LeatherOld", None, (0.045, 0.024, 0.014), rough=.6, metal=0),
    "Rope": lambda: material("Rope", None, (0.36, 0.27, 0.15), rough=.9, metal=0),
    "RoofRed": lambda: material("RoofRed", "rusty_painted_metal", (1.0, 0.42, 0.34), metal=.1, rough=.55),
    "Straw": lambda: material("Straw", None, (0.42, 0.30, 0.11), rough=.9, metal=0),
})
M = P.M


# ---- the dog --------------------------------------------------------------------------------------------------------
def load_dog():
    with bpy.data.libraries.load(DOG + "/Blender/Labrador_Rig.blend") as (src, dst): dst.objects = ["Dog", "Dog_Rig"]
    for o in dst.objects: bpy.context.scene.collection.objects.link(o)
    dog, rig = dst.objects
    for im in bpy.data.images:
        if im.filepath.startswith("//"): im.filepath = DOG + "/Textures/" + im.filepath.replace("\\", "/").split("/")[-1]
    return dog, rig


def coat(dog, kind):
    """A keeps the file's yellow. B is near black. C is dull and greyish, with mud up its legs and belly."""
    mat = next(m for m in dog.data.materials if m.name.startswith("Labrador_Mat")); nt = mat.node_tree; b = nt.nodes["Principled BSDF"]; img = nt.nodes["Image Texture"]
    b.inputs["Roughness"].default_value = {"A": .66, "B": .60, "C": .88}[kind]; b.inputs["Specular IOR Level"].default_value = {"A": .35, "B": .30, "C": .2}[kind]
    co = nt.nodes.new("ShaderNodeTexCoord"); fur = nt.nodes.new("ShaderNodeTexNoise"); mp = nt.nodes.new("ShaderNodeMapping"); mp.inputs["Scale"].default_value = (260, 130, 90); nt.links.new(co.outputs["Generated"], mp.inputs[0]); nt.links.new(mp.outputs[0], fur.inputs["Vector"]); fur.inputs["Detail"].default_value = 3
    bump = nt.nodes.new("ShaderNodeBump"); bump.inputs["Strength"].default_value = .35; bump.inputs["Distance"].default_value = .004; nt.links.new(fur.outputs[0], bump.inputs["Height"]); nt.links.new(bump.outputs[0], b.inputs["Normal"])
    if kind == "A": return
    hsv = nt.nodes.new("ShaderNodeHueSaturation"); nt.links.new(img.outputs[0], hsv.inputs["Color"])
    mul = nt.nodes.new("ShaderNodeMix"); mul.data_type = "RGBA"; mul.blend_type = "MULTIPLY"; mul.inputs[0].default_value = 1; nt.links.new(hsv.outputs[0], mul.inputs[6])
    if kind == "B":
        hsv.inputs["Saturation"].default_value = .25; mul.inputs[7].default_value = (.052, .044, .040, 1); nt.links.new(mul.outputs[2], b.inputs["Base Color"]); return
    hsv.inputs["Saturation"].default_value = .62; mul.inputs[7].default_value = (.46, .38, .29, 1)
    sep = nt.nodes.new("ShaderNodeSeparateXYZ"); nt.links.new(co.outputs["Generated"], sep.inputs[0])
    noise = nt.nodes.new("ShaderNodeTexNoise"); noise.inputs["Scale"].default_value = 9; noise.inputs["Detail"].default_value = 8; nt.links.new(co.outputs["Generated"], noise.inputs["Vector"])
    add = nt.nodes.new("ShaderNodeMath"); add.operation = "MULTIPLY_ADD"; nt.links.new(noise.outputs[0], add.inputs[0]); add.inputs[1].default_value = -.75; nt.links.new(sep.outputs[2], add.inputs[2])
    ramp = nt.nodes.new("ShaderNodeValToRGB"); nt.links.new(add.outputs[0], ramp.inputs[0]); e = ramp.color_ramp.elements; e[0].position = -0.0; e[0].color = (1, 1, 1, 1); e[1].position = .2; e[1].color = (0, 0, 0, 1)
    mud = nt.nodes.new("ShaderNodeMix"); mud.data_type = "RGBA"; nt.links.new(ramp.outputs[0], mud.inputs[0]); nt.links.new(mul.outputs[2], mud.inputs[6]); mud.inputs[7].default_value = (.040, .024, .014, 1); nt.links.new(mud.outputs[2], b.inputs["Base Color"])


def neck_ring(dog, rig, t, n=56):
    """The neck's outline at t (m along the neck from its middle joint), as a closed loop of points."""
    a, b = rig.data.bones["neck02"].head_local, rig.data.bones["neck02"].tail_local; d = (b - a).normalized(); c = a + d * t
    side = Vector((1, 0, 0)); side = (side - d * side.dot(d)).normalized(); up = side.cross(d); far = [0.0] * n
    ok = {dog.vertex_groups[g].index for g in ("neck01", "neck02", "spine03", "head", "sternum")}
    for v in dog.data.vertices:
        p = v.co - c
        if abs(p.dot(d)) > .012 or sum(g.weight for g in v.groups if g.group in ok) < .7: continue
        x, y = p.dot(side), p.dot(up); r = math.hypot(x, y); k = int((math.atan2(y, x) / math.tau % 1) * n)
        if r < .3: far[k] = max(far[k], r)
    for _ in range(3):
        for k in range(n):
            if far[k] == 0: far[k] = max(far[k - 1], far[(k + 1) % n])
    far = [max(far[(k + j) % n] for j in (-1, 0, 1)) for k in range(n)]
    for _ in range(3): far = [(far[k - 1] + 2 * far[k] + far[(k + 1) % n]) / 4 for k in range(n)]
    return [c + (side * math.cos(math.tau * (k + .5) / n) + up * math.sin(math.tau * (k + .5) / n)) * (far[k] + .009) for k in range(n)], c, d, up


def wear(ob, dog, rig, whole=None):
    """Moves with the skin next to it. whole = a point: the piece moves as one with the skin there."""
    tree = KDTree(len(dog.data.vertices)); [tree.insert(v.co, v.index) for v in dog.data.vertices]; tree.balance()
    for g in dog.vertex_groups: ob.vertex_groups.new(name=g.name)
    for v in ob.data.vertices:
        near = tree.find(whole if whole is not None else v.co)[1]
        for g in dog.data.vertices[near].groups:
            if dog.vertex_groups[g.group].name != "deform_lineal": ob.vertex_groups[g.group].add([v.index], g.weight, "REPLACE")
    ob.modifiers.new("Armature", "ARMATURE").object = rig; ob.parent = rig
    return ob


def collar(dog, rig, kind):
    wide = .021 if kind != "C" else .011; rows = [neck_ring(dog, rig, -.045 + k * wide)[0] for k in (-1, -.35, .35, 1)]; n = len(rows[0]); out = []
    me = bpy.data.meshes.new("Collar"); me.from_pydata([p for r in rows for p in r], [], [(j * n + i, j * n + (i + 1) % n, (j + 1) * n + (i + 1) % n, (j + 1) * n + i) for j in range(3) for i in range(n)]); me.update()
    for f in me.polygons: f.use_smooth = True
    me.materials.append(M({"A": "LeatherRed", "B": "LeatherOld", "C": "Rope"}[kind])); ob = bpy.data.objects.new("Collar", me); bpy.context.scene.collection.objects.link(ob); wear(ob, dog, rig); out.append(ob)
    s = ob.modifiers.new("S", "SOLIDIFY"); s.thickness = .007 if kind != "C" else .018; s.offset = 1
    low = min(rows[1], key=lambda p: p.z + p.y * .25); hook = low + Vector((0, -.012, -.012))
    def ring(at, big, thin, slot, rot=(0, 0, 0), long=1.0):
        bpy.ops.mesh.primitive_torus_add(major_radius=big, minor_radius=thin, major_segments=20, minor_segments=8, location=(0, 0, 0)); o = bpy.context.object; o.data.materials.append(M(slot)); o.data.transform(Matrix.Diagonal((1, long, 1, 1)))
        o.data.transform(Matrix.Translation(at) @ Matrix.Rotation(rot[2], 4, "Z") @ Matrix.Rotation(rot[1], 4, "Y") @ Matrix.Rotation(rot[0], 4, "X")); [setattr(f, "use_smooth", True) for f in o.data.polygons]; out.append(wear(o, dog, rig, low))
    q = math.pi / 2
    if kind == "A":
        ring(hook, .013, .0025, "Steel", (q, 0, q)); bpy.ops.mesh.primitive_cylinder_add(radius=.024, depth=.004, vertices=32); o = bpy.context.object; o.data.materials.append(M("Brass")); o.data.transform(Matrix.Translation(hook + Vector((0, -.004, -.034))) @ Matrix.Rotation(q + .15, 4, "X")); out.append(wear(o, dog, rig, low))
    if kind == "B":
        ring(hook, .019, .004, "RustSteel", (q, 0, q))
        for i in range(7): ring(hook + Vector((0, -.002 * i, -.034 - .033 * i)), .013, .0045, "RustSteel", (q, 0, q * (i % 2)), 1.55)
    if kind == "C":
        for i, (x, z) in enumerate(((-.012, -.05), (.014, -.075))):
            bpy.ops.mesh.primitive_cylinder_add(radius=.007, depth=abs(z) * 1.7, vertices=10); o = bpy.context.object; o.data.materials.append(M("Rope")); o.data.transform(Matrix.Translation(hook + Vector((x * 1.4, 0, z * .8))) @ Matrix.Rotation(.25 * (1 if i else -1), 4, "Y")); out.append(wear(o, dog, rig, low))
    return out


def pose(rig, clip, frame):
    """frame: a number, or "open" for the widest mouth."""
    with bpy.data.libraries.load(DOG + "/Blender/Labrador_%s.blend" % clip) as (src, dst): dst.actions = [clip]
    ad = rig.animation_data or rig.animation_data_create(); ad.action = dst.actions[0]; sc = bpy.context.scene
    if hasattr(ad, "action_suitable_slots") and ad.action_suitable_slots: ad.action_slot = ad.action_suitable_slots[0]
    if frame == "open":
        best = (-1, 1)
        for f in range(int(ad.action.frame_range[0]), int(ad.action.frame_range[1]) + 1, 2):
            sc.frame_set(f); best = max(best, (rig.pose.bones["jaw"].matrix_basis.to_quaternion().angle, f))
        frame = best[1]; print("OPEN", clip, frame, round(math.degrees(best[0])))
    sc.frame_set(int(frame))


def place(rig, x, y, yaw):
    rig.matrix_world = Matrix.Translation(ue(x, y, 0)) @ Matrix.Rotation(math.radians(90 - yaw), 4, "Z") @ Matrix.Scale(SIZE, 4)


# ---- the kennel: 95 deep (X) x 85 wide (Y), opening toward +X ---------------------------------------------------------
def kennel(at):
    g = Group("Kennel", (*at, 0)); d, w, h, top = 95.0, 85.0, 62.0, 96.0
    g.box((0, 0, 5), (d, w, 8), "WoodDark", .6, 130, "X")
    for s in (-1, 1):
        for k in range(5): g.box((0, s * (w / 2 - 1.5), 15 + k * 11.2), (d, 2.4, 10.7), "Wood", .5, 130, "X", rot=(0, (.4, -.5, .3, -.2, .5)[k], 0))
    slope = lambda y: h + (top - h) * (1 - abs(y) / (w / 2))
    for k in range(8):
        y = -w / 2 + (k + .5) * w / 8; z1 = slope(y) + 1
        g.box((-d / 2 + 1.5, y, (9 + z1) / 2), (2.4, w / 8 - .5, z1 - 9), "Wood", .5, 130)
        lo = 58 - 8 * (y / 21) ** 2 if abs(y) < 22 else 9
        g.box((d / 2 - 1.5, y, (lo + z1) / 2), (2.4, w / 8 - .5, z1 - lo), "Wood", .5, 130)
    tilt = math.degrees(math.atan2(top - h, w / 2)); run = math.hypot(top - h, w / 2) + 12
    for s in (-1, 1): g.box((3, s * (w / 4 + 3), (h + top) / 2 + 1), (d + 18, run, 2.2), "RoofRed", .4, 120, "X", rot=(-s * tilt, 0, 0))
    g.box((3, 0, top + 4), (d + 19, 7, 3), "RoofRed", .6, 120, "X"); g.box((0, 0, 30), (d - 8, w - 8, 1), "Black", 0) if False else None
    g.cyl((d / 2 + 34, -w / 2 - 4, 4.5), 12, 8, "Steel", r2=9.5, bevel=.6); g.cyl((d / 2 + 34, -w / 2 - 4, 7.6), 9.5, 3, "Hollow", bevel=0); g.finish()
    s = Group("StrawBed", (*at, 0))
    for i in range(150): s.box((s.rng.uniform(-35, 46), s.rng.uniform(-26, 26), 10 + s.rng.uniform(0, 4)), (s.rng.uniform(8, 20), .5, .4), "Straw", 0, 50, "X", rot=(0, s.rng.uniform(-14, 14), s.rng.uniform(0, 180)))
    s.finish()


# ---- pictures ---------------------------------------------------------------------------------------------------------
def shot(name, folder, quick):
    bpy.ops.wm.read_factory_settings(use_empty=True); scene = bpy.context.scene; kind, what = name.split("_"); hut = (90, 330)
    G.house(False); kennel(hut); dog, rig = load_dog(); coat(dog, kind); collar(dog, rig, kind)
    clip, frame, (x, y, yaw), eye, at, fov = {
        "front": ("Bark", "open", (330, 120, -25), (590, -60, 165), (300, 135, 62), 50),
        "close": ("Bark", "open", (330, 120, -25), (468, 40, 118), (358, 108, 72), 42),
        "sit": ("Sit_Idle", 40, (250, 300, -40), (560, 20, 165), (190, 290, 55), 52),
        "sleep": ("Lie_Idle", 120, (235, 300, -50), (540, 40, 165), (165, 300, 35), 50),
        "run": ("Gallop", 9, (330, 60, -12), (610, -90, 165), (320, 60, 48), 50),
        "bite": ("Bite_Up", "open", (392, 20, -20), (575, -52, 160), (430, 2, 78), 60),
    }[what]
    pose(rig, clip, frame); place(rig, x, y, yaw); bpy.context.view_layer.update()
    look(eye, at, fov); e = Vector(eye); aim = Vector(at); d = (aim - e).length / 100
    w = scene.world = bpy.data.worlds.new("W"); w.use_nodes = True; bg = w.node_tree.nodes["Background"]; bg.inputs[0].default_value = (.10, .11, .20, 1); bg.inputs[1].default_value = .55
    light("SPOT", (e[0], e[1] - 18, e[2] + 14), 30 * d * d, (1, .94, .84), target=tuple(aim), angle=80); light("AREA", (900, 600, 470), 520, (1, .55, .24), .8, (150, 200, 60)); light("AREA", (120, -40, 290), 60, (1, .72, .4), .3, (330, 60, 0))
    c = scene.cycles; scene.render.engine = "CYCLES"; c.samples = 14 if quick else 24; c.use_denoising = True; c.device = "CPU"; c.max_bounces = 5
    scene.render.threads_mode = "FIXED"; scene.render.threads = 4; scene.render.resolution_x, scene.render.resolution_y = (640, 360) if quick else (1280, 720)
    scene.view_settings.view_transform = "AgX"; scene.view_settings.look = "AgX - Medium High Contrast"; scene.view_settings.exposure = -.05
    scene.render.filepath = os.path.join(folder, name + ".png"); bpy.ops.render.render(write_still=True); print("SHOT", name, flush=True)


# ---- export for the game -----------------------------------------------------------------------------------------------
CLIPS = ("Idle", "Sniff", "Walk", "Trot", "Gallop", "Shake", "Bark", "Bite", "Bite_Up", "Look")
BODY_TRIS = 17000
MOUTH_TRIS = 6000
FBX = dict(use_selection=True, global_scale=1.0, apply_unit_scale=True, apply_scale_options="FBX_SCALE_ALL", axis_forward="-Y", axis_up="Z", add_leaf_bones=False,
           primary_bone_axis="Y", secondary_bone_axis="X", use_armature_deform_only=False)
P.COLLISION["SM_DogKennel"] = [((0, 0, 32), (95, 85, 64)), ((0, 0, 78), (106, 52, 34))]


def pick(*obs):
    bpy.ops.object.select_all(action="DESELECT")
    for o in obs: o.select_set(True)
    bpy.context.view_layer.objects.active = obs[0]


def skin_dog(dog, rig):
    """One armature modifier, no helper group."""
    for m in list(dog.modifiers): dog.modifiers.remove(m)
    g = dog.vertex_groups.get("deform_lineal")
    if g: dog.vertex_groups.remove(g)
    m = dog.modifiers.new("Armature", "ARMATURE"); m.object = rig


def reduce_part(ob, tris):
    """Fewer triangles; the open edge (where skin meets mouth) keeps its vertices so the parts still join."""
    import bmesh
    ob.data.calc_loop_triangles(); have = len(ob.data.loop_triangles); g = ob.vertex_groups.new(name="Keep"); bm = bmesh.new(); bm.from_mesh(ob.data)
    edge = [v.index for v in bm.verts if any(e.is_boundary for e in v.link_edges)]; face = [v.index for v in bm.verts if v.co.y < -.62 and v.co.z > .92]; bm.free()
    g.add(list(range(len(ob.data.vertices))), 1.0, "REPLACE"); g.add(face, .35, "REPLACE"); g.add(edge, 0.0, "REPLACE")
    m = ob.modifiers.new("D", "DECIMATE"); m.ratio = min(1, tris / have); m.vertex_group = "Keep"; m.vertex_group_factor = 1.0; m.use_collapse_triangulate = True
    pick(ob); ob.modifiers.move(len(ob.modifiers) - 1, 0); bpy.ops.object.modifier_apply(modifier="D"); ob.vertex_groups.remove(ob.vertex_groups["Keep"]); ob.data.calc_loop_triangles()
    print("EXPORT reduce", ob.name, have, "->", len(ob.data.loop_triangles), "edge", len(edge), "face", len(face), flush=True)


def game_dog():
    """(rig, full skin kept for baking, reduced dog with slots Dog and DogMouth)"""
    dog, rig = load_dog(); skin_dog(dog, rig); coat(dog, "A"); pick(dog); bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.mesh.separate(type="MATERIAL"); bpy.ops.object.mode_set(mode="OBJECT")
    parts = {o.data.materials[o.data.polygons[0].material_index].name.split(".")[0]: o for o in bpy.context.scene.objects if o.type == "MESH"}
    skin, mouth = parts["Labrador_Mat"], parts["Labrador_Mouth"]
    for o in (skin, mouth):
        mat = o.data.materials[o.data.polygons[0].material_index]; o.data.materials.clear(); o.data.materials.append(mat)
    full = skin.copy(); full.data = skin.data.copy(); full.name = "Full"; bpy.context.scene.collection.objects.link(full); full.modifiers.clear()
    reduce_part(skin, BODY_TRIS); reduce_part(mouth, MOUTH_TRIS)
    pick(skin); bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.uv.smart_project(angle_limit=math.radians(66), island_margin=.004, area_weight=.2); bpy.ops.object.mode_set(mode="OBJECT")
    for o in (skin, mouth):
        for f in o.data.polygons: f.use_smooth = True
    return rig, full, skin, mouth


def bake(full, skin, folder):
    sc = bpy.context.scene; sc.render.engine = "CYCLES"; sc.cycles.device = "CPU"; sc.cycles.samples = 8; sc.render.threads_mode = "FIXED"; sc.render.threads = 8
    old = skin.data.materials[0]; low = bpy.data.materials.new("Low"); low.use_nodes = True; nt = low.node_tree; img = nt.nodes.new("ShaderNodeTexImage"); nt.nodes.active = img; skin.data.materials[0] = low
    mat = full.data.materials[0]; t = mat.node_tree; out = next(n for n in t.nodes if n.bl_idname == "ShaderNodeOutputMaterial"); bsdf = t.nodes["Principled BSDF"]; tex = t.nodes["Image Texture"]; em = t.nodes.new("ShaderNodeEmission")
    # masks: R mud (up the legs and belly), G wet (eyes, nose, dark lips), B how much mud shows as spots
    co = t.nodes.new("ShaderNodeTexCoord"); sep = t.nodes.new("ShaderNodeSeparateXYZ"); t.links.new(co.outputs["Object"], sep.inputs[0])
    def math2(op, a, b, c=None):
        n = t.nodes.new("ShaderNodeMath"); n.operation = op; n.use_clamp = op in ("MULTIPLY_ADD", "MULTIPLY")
        for i, v in enumerate((a, b, c)):
            if v is None: continue
            if isinstance(v, (int, float)): n.inputs[i].default_value = v
            else: t.links.new(v, n.inputs[i])
        return n.outputs[0]
    noise = t.nodes.new("ShaderNodeTexNoise"); noise.inputs["Scale"].default_value = 11; noise.inputs["Detail"].default_value = 8; t.links.new(co.outputs["Object"], noise.inputs["Vector"])
    level = math2("ADD", sep.outputs[2], math2("SUBTRACT", .5, noise.outputs[0]))          # height with a ragged edge
    mud = math2("MULTIPLY_ADD", level, -5.0, 2.6); spots = math2("MULTIPLY_ADD", noise.outputs[0], 9.0, -5.4)
    bw = t.nodes.new("ShaderNodeRGBToBW"); t.links.new(tex.outputs[0], bw.inputs[0]); dark = math2("MULTIPLY_ADD", bw.outputs[0], -22.0, 1.35)
    head = math2("MULTIPLY", math2("MULTIPLY_ADD", sep.outputs[1], -12.0, -7.6), math2("MULTIPLY_ADD", sep.outputs[2], 14.0, -13.6)); wet = math2("MULTIPLY", dark, head)
    comb = t.nodes.new("ShaderNodeCombineColor"); [t.links.new(v, comb.inputs[i]) for i, v in enumerate((mud, wet, spots))]
    for name, size, kind in (("dog_color", 2048, "EMIT"), ("dog_mask", 1024, "EMIT"), ("dog_normal", 2048, "NORMAL")):
        im = bpy.data.images.new(name, size, size, alpha=False, float_buffer=False); im.colorspace_settings.name = "sRGB" if name == "dog_color" else "Non-Color"; img.image = im
        if kind == "EMIT": t.links.new((tex if name == "dog_color" else comb).outputs[0], em.inputs[0]); t.links.new(em.outputs[0], out.inputs[0])
        else: t.links.new(bsdf.outputs[0], out.inputs[0])
        pick(full); skin.select_set(True); bpy.context.view_layer.objects.active = skin
        bpy.ops.object.bake(type=kind, use_selected_to_active=True, cage_extrusion=.004, max_ray_distance=.011, margin=8, normal_space="TANGENT", normal_r="POS_X", normal_g="NEG_Y", normal_b="POS_Z")
        im.filepath_raw = "%s/%s.png" % (folder, name); im.file_format = "PNG"; im.save(); a = np.empty(size * size * 4, np.float32); im.pixels.foreach_get(a); print("EXPORT bake", name, [round(float(x), 3) for x in a.reshape(-1, 4).mean(0)], flush=True)
    skin.data.materials[0] = old


def small(path, name, folder, size=1024, flip=False):
    im = bpy.data.images.load(path); im.colorspace_settings.name = "Non-Color"; im.scale(size, size); im.update()
    if flip: a = np.empty(size * size * 4, np.float32); im.pixels.foreach_get(a); a[1::4] = 1 - a[1::4]; im.pixels.foreach_set(a)
    im.filepath_raw = "%s/%s.png" % (folder, name); im.file_format = "PNG"; im.save(); print("EXPORT", name, tuple(im.size))


def export(folder, parts):
    os.makedirs(folder, exist_ok=True)
    if "kennel" in parts:
        bpy.ops.wm.read_factory_settings(use_empty=True); kennel((0, 0)); obs = [o for o in bpy.context.scene.objects if o.type == "MESH"]
        for o in obs: o.data.transform(o.matrix_world); o.matrix_world = Matrix.Identity(4)
        pick(*obs); bpy.ops.object.join(); ob = bpy.context.object; ob.name = "SM_DogKennel"; P.write_fbx(ob, "SM_DogKennel", folder)
    if "mesh" in parts:
        bpy.ops.wm.read_factory_settings(use_empty=True); rig, full, skin, mouth = game_dog()
        if "bake" in parts:
            bake(full, skin, folder); tx = DOG + "/Textures/Labrador_Mouth_"
            small(tx + "BaseColor_2K.jpg", "dog_mouth_color", folder); small(tx + "Normal_2K.jpg", "dog_mouth_normal", folder, flip=True); small(tx + "Roughness_2K.jpg", "dog_mouth_rough", folder, 512)
        gear = {k: collar(full, rig, k) for k in "ABC"}; bpy.data.objects.remove(full)
        for o in (skin, mouth): o.data.materials.clear()
        skin.data.materials.append(bpy.data.materials.new("Dog")); mouth.data.materials.append(bpy.data.materials.new("DogMouth"))
        for o in (skin, mouth): o.parent = rig
        for name, obs in [("SK_GuardDog", [skin, mouth])] + [("SK_DogCollar_" + k, v) for k, v in gear.items()]:
            for o in obs:
                pick(o)
                for m in [m for m in o.modifiers if m.type != "ARMATURE"]: o.modifiers.move(o.modifiers.find(m.name), 0); bpy.ops.object.modifier_apply(modifier=m.name)
                bpy.ops.object.vertex_group_limit_total(group_select_mode="ALL", limit=8); bpy.ops.object.vertex_group_normalize_all(group_select_mode="ALL", lock_active=False)
            pick(*obs)
            if len(obs) > 1: bpy.ops.object.join()
            ob = bpy.context.object; ob.name = name; ob.data.calc_loop_triangles(); print("EXPORT", name, len(ob.data.loop_triangles), "tris", [round(v * 100, 1) for v in ob.dimensions], [m.name for m in ob.data.materials], flush=True)
            pick(rig, ob); rig.name = "Armature"; bpy.ops.export_scene.fbx(filepath="%s/%s.fbx" % (folder, name), object_types={"ARMATURE", "MESH"}, use_mesh_modifiers=False, mesh_smooth_type="FACE", bake_anim=False, **FBX); bpy.data.objects.remove(ob)
    if "anims" in parts:
        bpy.ops.wm.read_factory_settings(use_empty=True); dog, rig = load_dog(); bpy.data.objects.remove(dog); rig.name = "Armature"; sc = bpy.context.scene; sc.render.fps = 30
        for clip in CLIPS:
            pose(rig, clip, 1); a, b = (int(v) for v in rig.animation_data.action.frame_range); sc.frame_start, sc.frame_end = a, b; pick(rig)
            bpy.ops.export_scene.fbx(filepath="%s/AN_Dog_%s.fbx" % (folder, clip), object_types={"ARMATURE"}, bake_anim=True, bake_anim_use_all_actions=False, bake_anim_use_nla_strips=False, bake_anim_force_startend_keying=True, bake_anim_step=1.0, bake_anim_simplify_factor=0.0, **FBX)
            print("EXPORT clip", clip, a, b, flush=True)


if __name__ == "__main__":
    ap = argparse.ArgumentParser(); ap.add_argument("--out"); ap.add_argument("--shots", default=""); ap.add_argument("--export"); ap.add_argument("--parts", default="mesh,bake,anims,kennel"); ap.add_argument("--quick", action="store_true")
    a = ap.parse_args(sys.argv[sys.argv.index("--") + 1:])
    if a.export: export(a.export, a.parts.split(","))
    for n in filter(None, a.shots.split(",")): shot(n, a.out, a.quick)
