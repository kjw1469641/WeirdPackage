"""
Concept previews for the warehouse shop corner (2026-12-09, 진우: shop terminal and order box are placeholders):
three looks for the catalog terminal (AShopCatalogTerminal, 70 deep x 90 wide x 140 high) and the order box
(AShopItemBox, 40 cm), rendered side by side with a 51 cm delivery box for scale.

    D:\\Blender\\blender.exe -b --factory-startup --python build_shop_props.py -- --variant A|B|C

  A  kiosk: warehouse-yellow body, slanted screen, receipt slot / box: item-colour box with a white tape cross
  B  order phone + catalog lectern (matches the clipboard catalog UI) / box: kraft box with an item-colour band and tag
  C  parcel vending machine with a glass front and a pickup flap / box: item-colour plastic tote with a lid

Outputs SourceArt/shop_props/output/concept_<variant>_<n>.png. Sizes are Unreal cm in Unreal axes; Blender gets
(x, -y, z) / 100. +X is the front (where the player stands).
"""
import math
import os
import sys
from pathlib import Path

import bmesh
import bpy
from mathutils import Matrix, Vector

HERE = Path(__file__).resolve().parent
OUTPUT = Path(os.environ.get("WP_SHOP_OUTPUT", str(HERE / "output")))

# Linear colours.
COLORS = {
    "Yellow": (0.85, 0.52, 0.02), "Cream": (0.80, 0.74, 0.58), "Screen": (0.02, 0.03, 0.03),
    "Dark": (0.05, 0.05, 0.06), "Steel": (0.45, 0.47, 0.50), "Red": (0.60, 0.03, 0.02),
    "Wood": (0.32, 0.16, 0.06), "Paper": (0.86, 0.82, 0.70), "Kraft": (0.42, 0.24, 0.10),
    "White": (0.85, 0.85, 0.85), "Navy": (0.03, 0.07, 0.22), "Cardboard": (0.36, 0.18, 0.07),
    "Floor": (0.62, 0.62, 0.60), "Wall": (0.70, 0.76, 0.78),
}
ITEM_COLORS = [(0.80, 0.30, 0.45), (0.15, 0.35, 0.80), (0.20, 0.60, 0.25)]


def ue(x, y, z):
    return Vector((x / 100.0, -y / 100.0, z / 100.0))


def material(name, color=None, rough=0.5, metal=0.0, emit=None, glass=False):
    mat = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    if color is not None:
        bsdf.inputs["Base Color"].default_value = (*color, 1.0)
    bsdf.inputs["Roughness"].default_value = rough
    bsdf.inputs["Metallic"].default_value = metal
    if emit is not None:
        bsdf.inputs["Emission Color"].default_value = (*emit, 1.0)
        bsdf.inputs["Emission Strength"].default_value = 2.5
    if glass:
        bsdf.inputs["Transmission Weight"].default_value = 0.9
        bsdf.inputs["Roughness"].default_value = 0.05
    return mat


class Part:
    """One mesh object built from boxes and cylinders, each piece with its own material."""

    def __init__(self, name):
        self.name = name
        self.bm = bmesh.new()
        self.mats = []

    def _mat_index(self, mat):
        if mat not in self.mats:
            self.mats.append(mat)
        return self.mats.index(mat)

    def box(self, center, size, mat, bevel=0.0, rot_y=0.0):
        geom = bmesh.ops.create_cube(self.bm, size=1.0)
        verts = geom["verts"]
        scale = Matrix.Diagonal((size[0] / 100.0, size[1] / 100.0, size[2] / 100.0, 1.0))
        rot = Matrix.Rotation(math.radians(rot_y), 4, "Y")
        bmesh.ops.transform(self.bm, matrix=Matrix.Translation(ue(*center)) @ rot @ scale, verts=verts)
        index = self._mat_index(mat)
        for face in {f for v in verts for f in v.link_faces}:
            face.material_index = index
        if bevel > 0.0:
            edges = list({e for v in verts for e in v.link_edges})
            bmesh.ops.bevel(self.bm, geom=edges, offset=bevel / 100.0, segments=3, affect="EDGES", profile=0.5)
        return self

    def cyl(self, center, radius, depth, mat, axis="Z", segments=24):
        geom = bmesh.ops.create_cone(self.bm, cap_ends=True, cap_tris=False, segments=segments,
                                     radius1=radius / 100.0, radius2=radius / 100.0, depth=depth / 100.0)
        rot = {"X": Matrix.Rotation(math.radians(90), 4, "Y"), "Y": Matrix.Rotation(math.radians(90), 4, "X"),
               "Z": Matrix.Identity(4)}[axis]
        bmesh.ops.transform(self.bm, matrix=Matrix.Translation(ue(*center)) @ rot, verts=geom["verts"])
        index = self._mat_index(mat)
        for face in {f for v in geom["verts"] for f in v.link_faces}:
            face.material_index = index
        return self

    def done(self, location=(0, 0, 0), yaw=0.0):
        mesh = bpy.data.meshes.new(self.name)
        self.bm.to_mesh(mesh)
        self.bm.free()
        for mat in self.mats:
            mesh.materials.append(mat)
        for poly in mesh.polygons:
            poly.use_smooth = False
        obj = bpy.data.objects.new(self.name, mesh)
        bpy.context.collection.objects.link(obj)
        obj.location = ue(*location)
        obj.rotation_euler = (0, 0, math.radians(-yaw))
        return obj


def M(name):
    return bpy.data.materials[name]


def label(text, location, size, mat, facing_pitch=0.0):
    """Korean text (Malgun Gothic Bold) on a face looking along +X, tilted back by facing_pitch degrees."""
    font = bpy.data.fonts.load("C:/Windows/Fonts/malgunbd.ttf", check_existing=True)
    curve = bpy.data.curves.new("Label", "FONT")
    curve.body = text
    curve.font = font
    curve.size = size / 100.0
    curve.extrude = 0.002
    curve.align_x = "CENTER"
    curve.align_y = "CENTER"
    obj = bpy.data.objects.new("Label", curve)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(mat)
    obj.location = ue(*location)
    # Text lies in Blender XY facing +Z: stand it up facing +X (Unreal front), then lean it back.
    obj.rotation_euler = (math.radians(90), 0, math.radians(90))
    obj.rotation_euler.rotate_axis("X", math.radians(-facing_pitch))
    return obj


# ---------------------------------------------------------------- terminals (origin: floor under the centre)

def terminal_a():
    p = Part("TerminalA")
    p.box((0, 0, 55), (62, 86, 110), M("Yellow"), bevel=6)                     # body
    p.box((10, 0, 120), (50, 82, 26), M("Yellow"), bevel=5, rot_y=-28)        # slanted head
    p.box((33.6, 0, 132.5), (2, 64, 18), M("ScreenGlow"), rot_y=-28)         # screen on the head's front face
    p.box((32, 0, 78), (2, 56, 30), M("Cream"), bevel=1)                      # front panel
    p.box((33.5, 0, 88), (1, 26, 2.2), M("Dark"))                             # receipt slot
    p.box((33.5, -18, 72), (1, 10, 10), M("Red"), bevel=1)                    # button
    p.box((33.5, 18, 72), (1, 10, 10), M("Navy"), bevel=1)
    p.box((0, 0, 4), (66, 90, 8), M("Dark"), bevel=2)                          # foot
    p.box((-6, 0, 146), (8, 70, 14), M("Navy"), bevel=2)                       # sign plate
    label("매점", (-1.5, 0, 146), 11, M("White"))
    return p.done()


def terminal_b():
    p = Part("TerminalB")
    p.box((0, 0, 3), (50, 70, 6), M("Wood"), bevel=1.5)                        # base
    p.cyl((0, 0, 50), 4, 90, M("Steel"))                                       # post
    p.box((4, 0, 102), (44, 70, 4), M("Wood"), bevel=1, rot_y=30)             # lectern top, tilted to the player
    p.box((5.3, 0, 104.3), (36, 54, 1.2), M("Paper"), rot_y=30)              # clipboard paper
    p.box((-9, 0, 113.5), (6, 16, 3), M("Steel"), bevel=0.8, rot_y=30)        # clip
    # Phone cabinet beside it.
    p.box((-4, 58, 45), (44, 36, 90), M("Cream"), bevel=3)
    p.box((-4, 58, 94), (36, 28, 8), M("Red"), bevel=3)                       # phone body
    p.box((-4, 58, 102), (10, 32, 5), M("Red"), bevel=2)                      # handset
    p.cyl((6, 58, 96), 6, 2, M("Dark"), axis="X")                             # dial
    p.box((18, 58, 60), (1, 28, 20), M("Paper"))                              # price list on the cabinet
    label("주문 카탈로그", (7.5, 0, 108.5), 6, M("Red"), facing_pitch=60)
    label("매점", (18.8, 58, 64), 6, M("Dark"))
    return p.done()


def terminal_c(name="TerminalC", glass=True):
    p = Part(name)
    # Cabinet as panels around an open window (y -39..23, z 55..155) so the boxes inside show through the glass.
    p.box((-30, 0, 85), (6, 90, 170), M("Navy"), bevel=2)                      # back
    for y in (-42, 42):
        p.box((0, y, 85), (66, 6, 170), M("Navy"), bevel=2)                    # sides
    p.box((0, 0, 27.5), (66, 90, 55), M("Navy"), bevel=2)                      # lower body (flap)
    p.box((0, 0, 162.5), (66, 90, 15), M("Navy"), bevel=2)                     # above the window
    p.box((0, 32, 105), (66, 20, 100), M("Navy"), bevel=2)                     # button column body
    p.box((-12, -8, 105), (30, 62, 100), M("Dark"))                            # inside back
    if glass:
        p.box((31, -8, 105), (2, 62, 100), M("Glass"))                         # window (left open in the game mesh)
    for row, z in enumerate((70, 102, 134)):                                    # little boxes behind the glass
        p.box((10, -8, z - 14), (40, 66, 2), M("Steel"))
        for i, y in enumerate((-30, -8, 14)):
            p.box((10, y, z - 4), (18, 16, 16), M(f"Item{(row + i) % 3}"), bevel=1)
    p.box((33, 34, 110), (2, 14, 40), M("Dark"), bevel=1)                      # button column
    for z in (122, 110, 98):
        p.box((34.5, 34, z), (1, 8, 6), M("ScreenGlow"))
    p.box((33, 0, 28), (3, 60, 26), M("Dark"), bevel=2)                        # pickup flap
    p.box((34.5, 0, 34), (1, 30, 3), M("Steel"))
    p.box((-2, 0, 176), (60, 86, 12), M("Yellow"), bevel=2)                    # top sign
    text = label("매점", (28.6, 0, 176), 10, M("Navy"))
    obj = p.done()
    obj["labels"] = [text.name]
    return obj


# ---------------------------------------------------------------- order boxes (40 cm; origin: floor under the centre)

def box_a(color_index):
    p = Part("BoxA")
    p.box((0, 0, 20), (40, 40, 40), M(f"Item{color_index}"), bevel=1.5)
    p.box((0, 0, 20), (40.6, 7, 40.6), M("White"))                             # tape cross
    p.box((0, 0, 20), (7, 40.6, 40.6), M("White"))
    p.box((20.4, 9, 24), (0.4, 12, 9), M("Paper"))                             # sticker
    return p


def box_b(color_index):
    p = Part("BoxB")
    p.box((0, 0, 20), (40, 40, 40), M("Kraft"), bevel=1.0)
    p.box((0, 0, 20), (41, 41, 10), M(f"Item{color_index}"))                   # wide colour band
    p.box((20.6, 0, 33), (0.6, 14, 8), M("Paper"))                             # tag
    p.cyl((20.8, 0, 38), 1.0, 1.2, M("Dark"), axis="X")
    return p


def box_c(color_index, name="BoxC", body=None):
    p = Part(name)
    body = body or M(f"Item{color_index}")
    p.box((0, 0, 17), (40, 40, 34), body, bevel=3)                             # tote
    p.box((0, 0, 36), (42, 42, 5), body, bevel=1.5)                            # lid
    p.box((0, 21, 26), (14, 1.5, 4), M("Dark"))                                # handles
    p.box((0, -21, 26), (14, 1.5, 4), M("Dark"))
    p.box((20.6, 0, 16), (0.4, 18, 10), M("White"))                            # label
    return p


def delivery_box():
    return Part("DeliveryBox").box((0, 0, 25.6), (51.2, 51.2, 51.2), M("Cardboard"), bevel=0.8)


# ---------------------------------------------------------------- scene

def setup_materials():
    for name, color in COLORS.items():
        material(name, color, rough=0.35 if name == "Steel" else 0.55, metal=0.8 if name == "Steel" else 0.0)
    material("ScreenGlow", (0.02, 0.05, 0.03), emit=(0.15, 0.75, 0.3))
    material("Glass", (0.85, 0.9, 0.95), glass=True)
    for i, c in enumerate(ITEM_COLORS):
        material(f"Item{i}", c, rough=0.45)


def render(variant):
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
    Part("Floor").box((60, 0, -1), (700, 900, 2), M("Floor")).done()
    Part("Wall").box((-45, 0, 150), (4, 900, 300), M("Wall")).done()
    sun = bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", "SUN"))
    sun.data.energy = 3.0
    sun.rotation_euler = (math.radians(50), 0, math.radians(35))
    bpy.context.collection.objects.link(sun)

    {"A": terminal_a, "B": terminal_b, "C": terminal_c}[variant]()
    make_box = {"A": box_a, "B": box_b, "C": box_c}[variant]
    for i, (x, y, yaw) in enumerate(((95, -40, 10), (95, 10, -6), (130, -15, 20))):
        make_box(i).done((x, y, 0), yaw)
    delivery_box().done((110, 95, 0), 12)

    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    bpy.context.collection.objects.link(cam)
    scene.camera = cam
    cam.data.lens = 35

    def shoot(index, location, target):
        cam.location = ue(*location)
        direction = ue(*target) - cam.location
        cam.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
        scene.render.filepath = str(OUTPUT / f"concept_{variant}_{index}.png")
        bpy.ops.render.render(write_still=True)
        print(f"[ShopProps] rendered {scene.render.filepath}")

    shoot(1, (400, -230, 190), (40, 20, 70))       # 3/4 from the room
    shoot(2, (260, 0, 165), (0, 0, 90))            # the player's view walking up
    shoot(3, (170, -120, 95), (110, -20, 20))      # the order boxes close up


def collision_box(mesh_name, index, center, size):
    bm = bmesh.new()
    geom = bmesh.ops.create_cube(bm, size=1.0)
    scale = Matrix.Diagonal((size[0] / 100.0, size[1] / 100.0, size[2] / 100.0, 1.0))
    bmesh.ops.transform(bm, matrix=Matrix.Translation(ue(*center)) @ scale, verts=geom["verts"])
    mesh = bpy.data.meshes.new(f"UBX_{mesh_name}_{index:02d}")
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(mesh.name, mesh)
    bpy.context.collection.objects.link(obj)
    return obj


def export(objects, path):
    bpy.ops.object.select_all(action="DESELECT")
    for obj in objects:
        obj.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.export_scene.fbx(filepath=str(path), use_selection=True, object_types={"MESH"}, global_scale=1.0,
                             apply_unit_scale=True, apply_scale_options="FBX_SCALE_ALL", axis_forward="-Y", axis_up="Z",
                             use_mesh_modifiers=True, mesh_smooth_type="FACE", bake_anim=False)
    print(f"[ShopProps] wrote {path}")


def export_game_meshes():
    """진우 picked C/C (2026-12-09): the vending machine (pivot: floor under the centre, +X = front) and the tote
    (pivot: its centre, like the 40 cm cube it replaces; slot ToteBody first, tinted per item in AShopItemBox)."""
    machine = terminal_c("SM_ShopVendingMachine", glass=False)
    labels = [bpy.data.objects[n] for n in machine["labels"]]
    bpy.ops.object.select_all(action="DESELECT")
    for text in labels:
        text.select_set(True)
        bpy.context.view_layer.objects.active = text
        bpy.ops.object.convert(target="MESH")
    for text in labels:
        text.select_set(True)
    machine.select_set(True)
    bpy.context.view_layer.objects.active = machine
    bpy.ops.object.join()
    machine.name = "SM_ShopVendingMachine"
    export([machine, collision_box(machine.name, 0, (0, 0, 91), (66, 90, 182))], OUTPUT / "SM_ShopVendingMachine.fbx")

    tote_body = material("ToteBody", (0.8, 0.8, 0.8), rough=0.45)
    tote = box_c(0, "SM_ShopTote", tote_body).done((0, 0, -19.25))
    bpy.ops.object.select_all(action="DESELECT")
    tote.select_set(True)
    bpy.context.view_layer.objects.active = tote
    bpy.ops.object.transform_apply(location=True, rotation=False, scale=False)
    export([tote, collision_box(tote.name, 0, (0, 0, 0), (42, 42, 38.5))], OUTPUT / "SM_ShopTote.fbx")


def main():
    argv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    variant = argv[argv.index("--variant") + 1] if "--variant" in argv else "A"
    OUTPUT.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    setup_materials()
    if "--export" in argv:
        export_game_meshes()
        print("[ShopProps] SUCCESS")
        return
    render(variant)
    print("[ShopProps] SUCCESS")


main()
