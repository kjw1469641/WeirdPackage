"""
Builds the hand cart (손수레) for WeirdPackage: a plastic platform trolley with a folding U handle and
four swivel casters, designed from 진우's reference photo (2026-12-01): green deck, ivory handle, red wheels.

    D:\\Blender\\blender.exe -b --factory-startup --python build_hand_cart.py -- [--render] [--variant A|B]

Outputs (SourceArt/hand_cart/output):
  SM_HandCart_Body.fbx    deck + handle + hinges. Pivot: ground under the deck centre. +X = front (away from
                          the handle). UBX_/USP_ shapes become the simple collision (deck, handle, wheel spheres).
  SM_HandCart_Caster.fbx  swivel fork. Pivot: top of the swivel plate (bolted under the deck).
  SM_HandCart_Wheel.fbx   tyre + hub. Pivot: axle centre, axle along Unreal Y.
  preview_<variant>_<n>.png with --render (Cycles, boxes for scale).

All sizes are Unreal centimetres in Unreal axes; Blender gets (x, -y, z) / 100.
"""
import math
import os
import sys
from pathlib import Path

import bmesh
import bpy
from mathutils import Matrix, Vector

HERE = Path(__file__).resolve().parent
OUTPUT = Path(os.environ.get("WP_CART_OUTPUT", str(HERE / "output")))

# Sizes (cm). Small package boxes are 51.2 cm cubes, large ones 97 cm.
DECK_L = 120.0
DECK_W = 80.0
DECK_T = 4.0
DECK_TOP = 21.0
LIP = 1.2
WHEEL_R = 7.0
WHEEL_W = 3.4
WHEEL_X = 48.0
WHEEL_Y = 30.0
CASTER_H = DECK_TOP - DECK_T - WHEEL_R  # swivel plate top to axle
TUBE_R = 1.7
HANDLE_X = -DECK_L / 2 + 5.0
HANDLE_Y = 34.0
HANDLE_TOP = 102.0
HANDLE_TILT = math.radians(7.0)
BARS = (52.0, 76.0)

# Linear colours (the same values go into the Unreal material instances).
VARIANTS = {
    # A: as in the reference photo (green deck, ivory handle, red tyres).
    "A": {"Deck": (0.16, 0.42, 0.06), "DeckDark": (0.08, 0.24, 0.03), "Handle": (0.78, 0.74, 0.56),
          "Tyre": (0.58, 0.025, 0.02), "Hub": (0.30, 0.32, 0.35), "Metal": (0.45, 0.47, 0.50)},
    # B: company colours (warehouse yellow deck, navy handle, black tyres).
    "B": {"Deck": (0.85, 0.52, 0.02), "DeckDark": (0.55, 0.30, 0.01), "Handle": (0.03, 0.07, 0.22),
          "Tyre": (0.03, 0.03, 0.035), "Hub": (0.55, 0.56, 0.58), "Metal": (0.45, 0.47, 0.50)},
}


def ue(x, y, z):
    return Vector((x / 100.0, -y / 100.0, z / 100.0))


def material(name):
    mat = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    mat.use_nodes = True
    return mat


def paint(variant):
    for name, color in VARIANTS[variant].items():
        mat = material(name)
        bsdf = mat.node_tree.nodes.get("Principled BSDF")
        bsdf.inputs["Base Color"].default_value = (*color, 1.0)
        bsdf.inputs["Roughness"].default_value = 0.35 if name in ("Metal", "Hub") else 0.55
        bsdf.inputs["Metallic"].default_value = 0.8 if name == "Metal" else 0.0
        mat.diffuse_color = (*color, 1.0)


def new_object(name, mesh):
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    return obj


def box(bm, center, size, mat_index=0, bevel=0.0):
    """Box in Unreal cm into a bmesh (optionally bevelled)."""
    geom = bmesh.ops.create_cube(bm, size=1.0)
    verts = geom["verts"]
    scale = Matrix.Diagonal((size[0] / 100.0, size[1] / 100.0, size[2] / 100.0, 1.0))
    bmesh.ops.transform(bm, matrix=Matrix.Translation(ue(*center)) @ scale, verts=verts)
    faces = list({f for v in verts for f in v.link_faces})
    for face in faces:
        face.material_index = mat_index
    if bevel > 0.0:
        edges = list({e for v in verts for e in v.link_edges})
        bmesh.ops.bevel(bm, geom=edges, offset=bevel / 100.0, segments=2, affect="EDGES", profile=0.5)
    return verts


def cylinder(bm, center, radius, depth, axis="Y", mat_index=0, segments=20):
    geom = bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=segments,
                                 radius1=radius / 100.0, radius2=radius / 100.0, depth=depth / 100.0)
    verts = geom["verts"]
    rot = {"X": Matrix.Rotation(math.radians(90), 4, "Y"), "Y": Matrix.Rotation(math.radians(90), 4, "X"),
           "Z": Matrix.Identity(4)}[axis]
    bmesh.ops.transform(bm, matrix=Matrix.Translation(ue(*center)) @ rot, verts=verts)
    for face in {f for v in verts for f in v.link_faces}:
        face.material_index = mat_index
    return verts


def tube(bm, points, radius, mat_index=0, segments=10):
    """Round tube along a polyline of Unreal-cm points (straight pieces with small corner joints)."""
    for a, b in zip(points, points[1:]):
        pa, pb = ue(*a), ue(*b)
        d = pb - pa
        geom = bmesh.ops.create_cone(bm, cap_ends=True, cap_tris=False, segments=segments,
                                     radius1=radius / 100.0, radius2=radius / 100.0, depth=d.length)
        rot = d.to_track_quat("Z", "Y").to_matrix().to_4x4()
        bmesh.ops.transform(bm, matrix=Matrix.Translation((pa + pb) / 2) @ rot, verts=geom["verts"])
        for face in {f for v in geom["verts"] for f in v.link_faces}:
            face.material_index = mat_index
    for p in points[1:-1]:
        geom = bmesh.ops.create_uvsphere(bm, u_segments=segments, v_segments=6, radius=radius / 100.0)
        bmesh.ops.transform(bm, matrix=Matrix.Translation(ue(*p)), verts=geom["verts"])
        for face in {f for v in geom["verts"] for f in v.link_faces}:
            face.material_index = mat_index


def handle_point(height, y):
    """Point on the handle upright at a height above the deck top, leaning back by HANDLE_TILT."""
    return (HANDLE_X - math.tan(HANDLE_TILT) * height, y, DECK_TOP + height)


def build_body():
    mats = ["Deck", "DeckDark", "Handle", "Metal"]
    bm = bmesh.new()
    # Deck slab and a low lip around the edge.
    box(bm, (0, 0, DECK_TOP - DECK_T / 2), (DECK_L, DECK_W, DECK_T), 0, bevel=1.2)
    for sx in (-1, 1):
        box(bm, (sx * (DECK_L / 2 - 1.5), 0, DECK_TOP + LIP / 2), (3.0, DECK_W - 2.0, LIP), 0, bevel=0.4)
    for sy in (-1, 1):
        box(bm, (0, sy * (DECK_W / 2 - 1.5), DECK_TOP + LIP / 2), (DECK_L - 2.0, 3.0, LIP), 0, bevel=0.4)
    # Diagonal ribs (the X pattern of the reference) as thin raised strips, plus a centre ring.
    half_l, half_w = DECK_L / 2 - 8.0, DECK_W / 2 - 8.0
    for sign in (-1, 1):
        length = math.hypot(2 * half_l, 2 * half_w)
        verts = box(bm, (0, 0, DECK_TOP + 0.25), (length, 1.6, 0.5), 0)
        angle = math.atan2(2 * half_w, 2 * half_l) * sign
        bmesh.ops.rotate(bm, verts=verts, cent=ue(0, 0, DECK_TOP), matrix=Matrix.Rotation(-angle, 3, "Z"))
    for sx in (-1, 1):
        # Two grip slots near the ends (dark insets) and two "label" plates.
        box(bm, (sx * (DECK_L / 2 - 13.0), 0, DECK_TOP + 0.1), (6.0, 22.0, 0.4), 1, bevel=1.0)
        box(bm, (sx * 22.0, sx * 18.0, DECK_TOP + 0.1), (16.0, 5.0, 0.4), 1, bevel=0.8)
        for sy in (-1, 1):
            # Bolt holes in the corners.
            cylinder(bm, (sx * (DECK_L / 2 - 6.0), sy * (DECK_W / 2 - 6.0), DECK_TOP + 0.1), 1.4, 0.4, "Z", 1, 12)
    # Thick underside skirt so the deck reads chunky from the side.
    box(bm, (0, 0, DECK_TOP - DECK_T - 1.0), (DECK_L - 6.0, DECK_W - 6.0, 2.0), 1)

    # Folding U handle: two uprights, a rounded top, two crossbars.
    top = HANDLE_TOP - DECK_TOP
    bend = 7.0
    left = [handle_point(2.0, -HANDLE_Y), handle_point(top - bend, -HANDLE_Y)]
    right = [handle_point(top - bend, HANDLE_Y), handle_point(2.0, HANDLE_Y)]
    arc = []
    for i in range(1, 8):
        t = i / 8.0
        a = math.pi * t
        y = -math.cos(a) * HANDLE_Y
        h = top - bend + math.sin(a) * bend
        arc.append(handle_point(h, y))
    tube(bm, left + arc + right, TUBE_R, 2)
    for bar in BARS:
        tube(bm, [handle_point(bar - DECK_TOP, -HANDLE_Y), handle_point(bar - DECK_TOP, HANDLE_Y)], TUBE_R * 0.9, 2)
    # Hinge brackets.
    for sy in (-1, 1):
        box(bm, (HANDLE_X, sy * HANDLE_Y, DECK_TOP + 3.0), (7.0, 6.0, 6.0), 3, bevel=0.6)
        cylinder(bm, (HANDLE_X, sy * (HANDLE_Y + 3.3), DECK_TOP + 3.0), 1.6, 1.2, "Y", 3, 12)

    mesh = bpy.data.meshes.new("SM_HandCart_Body")
    bm.to_mesh(mesh)
    bm.free()
    for name in mats:
        mesh.materials.append(material(name))
    body = new_object("SM_HandCart_Body", mesh)

    # Simple collision: deck, handle (two posts + top bar as boxes), and one sphere per wheel.
    def ubx(index, center, size, rotation_y=0.0):
        cbm = bmesh.new()
        box(cbm, center, size)
        if rotation_y:
            bmesh.ops.rotate(cbm, verts=cbm.verts, cent=ue(*center), matrix=Matrix.Rotation(rotation_y, 3, "Y"))
        cmesh = bpy.data.meshes.new(f"UBX_SM_HandCart_Body_{index:02d}")
        cbm.to_mesh(cmesh)
        cbm.free()
        new_object(cmesh.name, cmesh)

    ubx(0, (0, 0, DECK_TOP - DECK_T / 2), (DECK_L, DECK_W, DECK_T))
    mid = handle_point((HANDLE_TOP - DECK_TOP) / 2, 0)
    for i, sy in enumerate((-1, 1)):
        ubx(1 + i, (mid[0], sy * HANDLE_Y, mid[2]), (2 * TUBE_R + 1, 2 * TUBE_R + 1, HANDLE_TOP - DECK_TOP), -HANDLE_TILT)
    top_point = handle_point(HANDLE_TOP - DECK_TOP - 2.0, 0)
    ubx(3, top_point, (2 * TUBE_R + 1, 2 * HANDLE_Y, 2 * TUBE_R + 2))
    for i, (sx, sy) in enumerate(((-1, -1), (-1, 1), (1, -1), (1, 1))):
        sbm = bmesh.new()
        bmesh.ops.create_uvsphere(sbm, u_segments=12, v_segments=8, radius=WHEEL_R / 100.0)
        bmesh.ops.translate(sbm, verts=sbm.verts, vec=ue(sx * WHEEL_X, sy * WHEEL_Y, WHEEL_R))
        smesh = bpy.data.meshes.new(f"USP_SM_HandCart_Body_{i:02d}")
        sbm.to_mesh(smesh)
        sbm.free()
        new_object(smesh.name, smesh)
    return body


def build_caster():
    bm = bmesh.new()
    box(bm, (0, 0, -0.4), (8.0, 8.0, 0.8), 0, bevel=0.3)            # swivel plate
    cylinder(bm, (0, 0, -1.5), 2.6, 1.4, "Z", 0, 16)                 # swivel race
    for sy in (-1, 1):                                               # fork legs, offset back (trailing)
        verts = box(bm, (-2.0, sy * (WHEEL_W / 2 + 0.9), -CASTER_H / 2 - 1.5), (5.0, 0.8, CASTER_H + 3.0), 0, bevel=0.2)
    box(bm, (-1.0, 0, -2.6), (6.0, WHEEL_W + 2.6, 1.0), 0, bevel=0.2)  # fork bridge
    cylinder(bm, (-3.0, 0, -CASTER_H), 0.8, WHEEL_W + 3.6, "Y", 0, 10)  # axle bolt
    mesh = bpy.data.meshes.new("SM_HandCart_Caster")
    bm.to_mesh(mesh)
    bm.free()
    mesh.materials.append(material("Metal"))
    return new_object("SM_HandCart_Caster", mesh)


def build_wheel():
    bm = bmesh.new()
    cylinder(bm, (0, 0, 0), WHEEL_R, WHEEL_W, "Y", 0, 28)
    for sy in (-1, 1):
        cylinder(bm, (0, sy * (WHEEL_W / 2), 0), WHEEL_R * 0.55, 0.6, "Y", 1, 20)
    bmesh.ops.bevel(bm, geom=[e for e in bm.edges if len(e.link_faces) == 2 and abs(e.calc_face_angle(0)) > 1.0],
                    offset=0.006, segments=2, affect="EDGES")
    mesh = bpy.data.meshes.new("SM_HandCart_Wheel")
    bm.to_mesh(mesh)
    bm.free()
    mesh.materials.append(material("Tyre"))
    mesh.materials.append(material("Hub"))
    return new_object("SM_HandCart_Wheel", mesh)


def export(objects, path):
    bpy.ops.object.select_all(action="DESELECT")
    for obj in objects:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.export_scene.fbx(filepath=str(path), use_selection=True, object_types={"MESH"}, global_scale=1.0,
                             apply_unit_scale=True, apply_scale_options="FBX_SCALE_ALL", axis_forward="-Y", axis_up="Z",
                             use_mesh_modifiers=True, mesh_smooth_type="FACE", bake_anim=False)
    print(f"[HandCart] wrote {path}")


def assemble_preview(caster, wheel):
    """Linked copies of the casters and wheels in place (render only; swivel turned a little for life)."""
    parts = []
    for sx, sy, swivel in ((-1, -1, 15), (-1, 1, -10), (1, -1, 0), (1, 1, 25)):
        c = bpy.data.objects.new("PreviewCaster", caster.data)
        bpy.context.collection.objects.link(c)
        c.location = ue(sx * WHEEL_X + 3.0, sy * WHEEL_Y, DECK_TOP - DECK_T - 1.0)
        c.rotation_euler = (0, 0, math.radians(swivel))
        w = bpy.data.objects.new("PreviewWheel", wheel.data)
        bpy.context.collection.objects.link(w)
        w.parent = c
        w.location = ue(-3.0, 0, -CASTER_H)
        parts += [c, w]
    return parts


def render_previews(variant):
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = 64
    scene.cycles.use_denoising = True
    scene.render.resolution_x, scene.render.resolution_y = 1100, 820
    scene.view_settings.view_transform = "Standard"
    world = bpy.data.worlds.new("World")
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.82, 0.84, 0.88, 1.0)
    world.node_tree.nodes["Background"].inputs[1].default_value = 0.8
    scene.world = world
    for obj in list(bpy.data.objects):
        if obj.name.startswith(("UBX_", "USP_")):
            obj.hide_render = True

    floor_mat = material("Floor")
    floor_mat.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.62, 0.62, 0.6, 1.0)
    bpy.ops.mesh.primitive_plane_add(size=12.0)
    bpy.context.active_object.data.materials.append(floor_mat)
    sun = bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", "SUN"))
    sun.data.energy = 3.0
    sun.rotation_euler = (math.radians(50), 0, math.radians(35))
    bpy.context.collection.objects.link(sun)

    cardboard = material("Cardboard")
    cardboard.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.36, 0.18, 0.07, 1.0)

    def add_box(size, x, y, z_bottom, yaw=0.0):
        bpy.ops.mesh.primitive_cube_add(size=size / 100.0, location=ue(x, y, z_bottom + size / 2))
        obj = bpy.context.active_object
        obj.rotation_euler = (0, 0, math.radians(yaw))
        obj.data.materials.append(cardboard)
        return obj

    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    bpy.context.collection.objects.link(cam)
    scene.camera = cam
    cam.data.lens = 40

    def shoot(index, location, target, boxes=()):
        made = [add_box(*b) for b in boxes]
        cam.location = ue(*location)
        direction = ue(*target) - cam.location
        cam.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
        scene.render.filepath = str(OUTPUT / f"preview_{variant}_{index}.png")
        bpy.ops.render.render(write_still=True)
        print(f"[HandCart] rendered {scene.render.filepath}")
        for obj in made:
            bpy.data.objects.remove(obj, do_unlink=True)

    shoot(1, (230, -200, 150), (0, 0, 40))                                  # front 3/4
    shoot(2, (-210, 170, 170), (0, 0, 45))                                  # handle side
    shoot(3, (240, -230, 210), (0, 0, 55), [(51.2, 25, -18, DECK_TOP), (51.2, -28, 12, DECK_TOP, 8),
                                            (51.2, 25, -16, DECK_TOP + 51.2, -6)])
    shoot(4, (40, -330, 110), (0, 0, 55), [(97.0, 4, 0, DECK_TOP, 3)])     # side, large box


def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    variant = argv[argv.index("--variant") + 1] if "--variant" in argv else "A"
    OUTPUT.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    paint(variant)
    body = build_body()
    collision = [o for o in bpy.data.objects if o.name.startswith(("UBX_", "USP_"))]
    caster = build_caster()
    wheel = build_wheel()
    if "--render" in argv:
        caster.location = ue(0, 400, 0)
        wheel.location = ue(0, 450, 0)
        assemble_preview(caster, wheel)
        caster.hide_render = wheel.hide_render = True
        render_previews(variant)
        return
    export([body] + collision, OUTPUT / "SM_HandCart_Body.fbx")
    export([caster], OUTPUT / "SM_HandCart_Caster.fbx")
    export([wheel], OUTPUT / "SM_HandCart_Wheel.fbx")
    print("[HandCart] SUCCESS")


main()
