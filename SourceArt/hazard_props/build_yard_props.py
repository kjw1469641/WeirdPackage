"""
Yard hazard props (2026-12-26, 진우: "방해 요소들 실제같게 만들기"): parcel box, leg-hold trap, robot mower, garden gnome.

    D:\\Blender\\blender.exe -b --factory-startup -P build_yard_props.py -- --shot box_wood|box_metal|trap|mower_new|mower_old|gnome --out <png>
    D:\\Blender\\blender.exe -b --factory-startup -P build_yard_props.py -- --export <folder> --box wood --mower old

Textures: Poly Haven (CC0), downloaded to WP_POLYHAVEN (default E:/unreal/.wp-claude/downloads/polyhaven).
Sizes are Unreal cm in Unreal axes (+X = front, toward the road); Blender gets (x, -y, z) / 100.
Each group is one Unreal mesh with its own pivot: the lid on its hinge, a jaw on its hinge, the blade on its axle.
"""
import argparse
import math
import os
import random
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

TEX = os.environ.get("WP_POLYHAVEN", "E:/unreal/.wp-claude/downloads/polyhaven")


def ue(x, y, z):
    return Vector((x / 100.0, -y / 100.0, z / 100.0))


def material(name, tex=None, tint=(1, 1, 1), rough=None, metal=None, normal=1.0, emit=None, bright=1.0):
    """tex: a Poly Haven texture folder (Diffuse, nor_dx, arm). tint multiplies the colour. rough/metal override."""
    mat = bpy.data.materials.get(name)
    if mat:
        return mat
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nt = mat.node_tree
    b = nt.nodes["Principled BSDF"]
    if tex:
        def img(f, srgb):
            n = nt.nodes.new("ShaderNodeTexImage")
            n.image = bpy.data.images.load("%s/%s/%s.jpg" % (TEX, tex, f), check_existing=True)
            n.image.colorspace_settings.name = "sRGB" if srgb else "Non-Color"
            return n
        mix = nt.nodes.new("ShaderNodeMix"); mix.data_type = "RGBA"; mix.blend_type = "MULTIPLY"; mix.inputs[0].default_value = 1.0
        nt.links.new(img("Diffuse", True).outputs[0], mix.inputs[6]); mix.inputs[7].default_value = (*[c * bright for c in tint], 1)
        nt.links.new(mix.outputs[2], b.inputs["Base Color"])
        arm = img("arm", False); sep = nt.nodes.new("ShaderNodeSeparateColor"); nt.links.new(arm.outputs[0], sep.inputs[0])
        if rough is None:
            nt.links.new(sep.outputs[1], b.inputs["Roughness"])
        if metal is None:
            nt.links.new(sep.outputs[2], b.inputs["Metallic"])
        nor = img("nor_dx", False); s2 = nt.nodes.new("ShaderNodeSeparateColor"); c2 = nt.nodes.new("ShaderNodeCombineColor"); inv = nt.nodes.new("ShaderNodeMath")
        inv.operation = "SUBTRACT"; inv.inputs[0].default_value = 1.0
        nt.links.new(nor.outputs[0], s2.inputs[0]); nt.links.new(s2.outputs[0], c2.inputs[0]); nt.links.new(s2.outputs[1], inv.inputs[1]); nt.links.new(inv.outputs[0], c2.inputs[1]); nt.links.new(s2.outputs[2], c2.inputs[2])
        nm = nt.nodes.new("ShaderNodeNormalMap"); nm.inputs[0].default_value = normal
        nt.links.new(c2.outputs[0], nm.inputs[1]); nt.links.new(nm.outputs[0], b.inputs["Normal"])
    else:
        b.inputs["Base Color"].default_value = (*tint, 1)
    if rough is not None:
        b.inputs["Roughness"].default_value = rough
    if metal is not None:
        b.inputs["Metallic"].default_value = metal
    if emit:
        b.inputs["Emission Color"].default_value = (*emit, 1); b.inputs["Emission Strength"].default_value = 4.0
    return mat


# Materials by slot name; the same names become the Unreal material slots.
def M(slot):
    return {
        "Wood": lambda: material("Wood", "weathered_planks", (1.0, 0.86, 0.66), bright=1.9),
        "WoodDark": lambda: material("WoodDark", "weathered_planks", (1.0, 0.85, 0.7), bright=1.05),
        "Iron": lambda: material("Iron", "rusty_metal_02", (0.23, 0.21, 0.20), metal=0.7, rough=0.55),
        "RustSteel": lambda: material("RustSteel", "rusty_metal_02", (0.40, 0.33, 0.28), metal=0.75, rough=0.5),
        "PaintedMetal": lambda: material("PaintedMetal", "rusty_metal_02", (0.20, 0.33, 0.36), metal=0.0, rough=0.42),
        "Hollow": lambda: material("Hollow", None, (0.004, 0.004, 0.004), rough=1.0, metal=0.0),
        "PlateBlue": lambda: material("PlateBlue", None, (0.01, 0.06, 0.26), rough=0.3, metal=0.0),
        "PlateWhite": lambda: material("PlateWhite", None, (0.75, 0.74, 0.70), rough=0.35, metal=0.0),
        "ShellOrange": lambda: material("ShellOrange", None, (0.72, 0.22, 0.02), rough=0.28, metal=0.0),
        "ShellOld": lambda: material("ShellOld", "rusty_metal_02", (0.80, 0.27, 0.05), metal=0.0, rough=0.45),
        "Black": lambda: material("Black", None, (0.018, 0.018, 0.02), rough=0.55, metal=0.0),
        "Rubber": lambda: material("Rubber", None, (0.012, 0.012, 0.012), rough=0.85, metal=0.0),
        "Steel": lambda: material("Steel", None, (0.55, 0.56, 0.58), rough=0.28, metal=1.0),
        "LampWhite": lambda: material("LampWhite", None, (0.9, 0.9, 0.85), rough=0.1, metal=0.0, emit=(1.0, 0.92, 0.75)),
        "Lcd": lambda: material("Lcd", None, (0.03, 0.06, 0.03), rough=0.15, metal=0.0, emit=(0.02, 0.09, 0.03)),
        "ButtonRed": lambda: material("ButtonRed", None, (0.55, 0.01, 0.01), rough=0.3, metal=0.0),
        "LampRed": lambda: material("LampRed", None, (0.8, 0.02, 0.01), rough=0.2, metal=0.0, emit=(1.0, 0.03, 0.01)),
    }[slot]()


class Group:
    """One Unreal mesh. Coordinates are UE cm relative to the group's pivot."""

    def __init__(self, name, pivot=(0, 0, 0)):
        self.name, self.pivot, self.parts, self.rng = name, pivot, [], random.Random(name)

    def _add(self, bm, slot, bevel, tile, grain, smooth, segments=2):
        if bevel:
            edges = [e for e in bm.edges if len(e.link_faces) == 2 and e.calc_face_angle(0) > math.radians(35)]
            bmesh.ops.bevel(bm, geom=edges, offset=bevel, segments=segments, profile=0.6, affect="EDGES", clamp_overlap=True)
        bm.normal_update()
        uv = bm.loops.layers.uv.new("UVMap")
        off = Vector((self.rng.random(), self.rng.random()))
        axis = "XYZ".index(grain)
        for f in bm.faces:
            n = [abs(v) for v in f.normal]
            drop = n.index(max(n))
            keep = [a for a in range(3) if a != drop]
            v_axis = axis if axis in keep else keep[1]
            u_axis = keep[0] if keep[1] == v_axis else keep[1]
            for l in f.loops:
                l[uv].uv = (l.vert.co[u_axis] / tile + off.x, l.vert.co[v_axis] / tile + off.y)
            f.smooth = smooth
        me = bpy.data.meshes.new(self.name)
        for v in bm.verts:
            v.co = ue(*v.co)
        bmesh.ops.reverse_faces(bm, faces=bm.faces)
        bm.to_mesh(me); bm.free()
        me.materials.append(M(slot))
        ob = bpy.data.objects.new(self.name, me); bpy.context.scene.collection.objects.link(ob)
        self.parts.append(ob)

    def box(self, c, s, slot, bevel=0.4, tile=100.0, grain="Z", rot=(0, 0, 0), taper=1.0):
        bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1.0)
        for v in bm.verts:
            k = taper if v.co.z > 0 else 1.0
            v.co = Vector((v.co.x * s[0] * k, v.co.y * s[1] * k, v.co.z * s[2]))
        self._place(bm, c, rot); self._add(bm, slot, bevel, tile, grain, False)

    def cyl(self, c, r, h, slot, axis="Z", bevel=0.3, tile=60.0, seg=28, r2=None, smooth=True):
        bm = bmesh.new(); bmesh.ops.create_cone(bm, cap_ends=True, segments=seg, radius1=r, radius2=r if r2 is None else r2, depth=h)
        rot = {"Z": (0, 0, 0), "X": (0, 90, 0), "Y": (90, 0, 0)}[axis]
        self._place(bm, c, rot); self._add(bm, slot, bevel, tile, axis, smooth)

    def ball(self, c, r, slot, squash=1.0, tile=40.0):
        bm = bmesh.new(); bmesh.ops.create_uvsphere(bm, u_segments=20, v_segments=12, radius=r)
        for v in bm.verts:
            v.co.z *= squash
        self._place(bm, c, (0, 0, 0)); self._add(bm, slot, 0, tile, "Z", True)

    def outline(self, points, thick, slot, c=(0, 0, 0), plane="XZ", bevel=0.3, tile=60.0, rot=(0, 0, 0), smooth=False):
        """A flat plate cut to an outline, thick along the remaining axis."""
        bm = bmesh.new()
        put = {"XZ": lambda a, b, t: (a, t, b), "YZ": lambda a, b, t: (t, a, b), "XY": lambda a, b, t: (a, b, t)}[plane]
        lo = [bm.verts.new(put(a, b, -thick / 2)) for a, b in points]; hi = [bm.verts.new(put(a, b, thick / 2)) for a, b in points]
        bm.faces.new(lo); bm.faces.new(hi)
        for i in range(len(points)):
            j = (i + 1) % len(points); bm.faces.new((lo[i], lo[j], hi[j], hi[i]))
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        self._place(bm, c, rot); self._add(bm, slot, bevel, tile, "Z", smooth)

    def shell(self, sections, slot, tile=100.0, bevel=0.0):
        """Loft through closed loops of equal length (list of point lists), capped at both ends, smooth."""
        bm = bmesh.new(); rows = [[bm.verts.new(p) for p in s] for s in sections]; n = len(rows[0])
        for a, b in zip(rows, rows[1:]):
            for i in range(n):
                bm.faces.new((a[i], a[(i + 1) % n], b[(i + 1) % n], b[i]))
        bm.faces.new(rows[0]); bm.faces.new(rows[-1]); bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        self._add(bm, slot, bevel, tile, "X", True)

    @staticmethod
    def _place(bm, c, rot):
        m = Matrix.Translation(c) @ Matrix.Rotation(math.radians(rot[2]), 4, "Z") @ Matrix.Rotation(math.radians(rot[1]), 4, "Y") @ Matrix.Rotation(math.radians(rot[0]), 4, "X")
        bm.transform(m)

    def finish(self):
        for o in bpy.context.selected_objects:
            o.select_set(False)
        for o in self.parts:
            o.select_set(True)
        bpy.context.view_layer.objects.active = self.parts[0]
        if len(self.parts) > 1:
            bpy.ops.object.join()
        ob = bpy.context.view_layer.objects.active; ob.name = self.name
        ob.data.shade_auto_smooth(angle=math.radians(40)) if hasattr(ob.data, "shade_auto_smooth") else None
        ob.location = ue(*self.pivot); ob.select_set(False)
        return ob


# ---- parcel box: 70 deep (X) x 90 wide (Y) x 80 high, lid hinged at the back top edge -------------------------------
def box_wood():
    b = Group("SM_ParcelBox_Body")
    w = 80.0 / 7
    for i in range(7):   # upright boards, a little uneven
        for side in (-1, 1):
            j = b.rng.uniform(-0.35, 0.35)
            b.box((side * 33.6 + j, -40 + w * (i + 0.5) if True else 0, 41 + j), (2.4, w - 0.5, 74), "Wood", 0.35, 100)
    d = 62.4 / 5
    for i in range(5):
        for side in (-1, 1):
            j = b.rng.uniform(-0.35, 0.35)
            b.box((-31.2 + d * (i + 0.5), side * 43.6 + j, 41 + j), (d - 0.5, 2.4, 74), "Wood", 0.35, 100)
    for x in (-32.6, 32.6):
        for y in (-42.6, 42.6):
            b.box((x, y, 40), (4.8, 4.8, 80), "WoodDark", 0.5, 100)
    for z in (9, 73):
        for x in (-35.0, 35.0):
            b.box((x, 0, z), (1.6, 80.2, 7), "WoodDark", 0.4, 100, "Y")
        for y in (-45.0, 45.0):
            b.box((0, y, z), (60.2, 1.6, 7), "WoodDark", 0.4, 100, "X")
    b.box((0, 0, 5), (64, 84, 2), "Hollow", 0)
    b.box((0, 0, 60), (62.0, 84.0, 1.0), "Hollow", 0)   # what you see through the gap: nothing
    for y in (-24, 24):
        b.box((36.1, y, 73), (0.6, 4.4, 9), "Iron", 0.15, 50)
        for z in (70.5, 75.5):
            b.ball((36.5, y, z), 0.7, "Iron", 1)
    b.box((35.9, 0, 50), (1.2, 38, 21), "PlateWhite", 0.3); b.box((36.4, 0, 50), (1.0, 34.5, 17.5), "PlateBlue", 0.3)
    l = Group("SM_ParcelBox_Lid", (-35, 0, 80))
    n = 6; w = 76.0 / n
    for i in range(n):
        j = l.rng.uniform(-0.25, 0.25)
        l.box((-1.5 + w * (i + 0.5), j * 2, 1.6 + j), (w - 0.4, 96, 2.8), "Wood", 0.4, 100, "Y")
    for y in (-34, 34):
        l.box((36.5, y, -1.0), (62, 5, 2.2), "WoodDark", 0.3, 100, "X")
        l.box((36.5, y, 3.4), (74, 4.4, 0.6), "Iron", 0.15, 50, "X")
        for x in (4, 25, 47, 69):
            l.ball((x, y, 3.8), 0.8, "Iron", 0.7)
    l.outline([(-6, 0), (-5, -5), (5, -5), (6, 0)], 1.4, "Iron", (75.2, 0, 0.5), "YZ", 0.3)
    return [b, l]


def box_metal():
    b = Group("SM_ParcelBox_Body")
    for x in (-34.2, 34.2):
        b.box((x, 0, 43), (1.6, 90, 74), "PaintedMetal", 0.5, 110)
    for y in (-44.2, 44.2):
        b.box((0, y, 43), (70, 1.6, 74), "PaintedMetal", 0.5, 110)
    for z in (10, 78):
        for x in (-35.4, 35.4):
            b.box((x, 0, z), (1.4, 92, 3.4), "PaintedMetal", 0.5, 110, "Y")
        for y in (-45.4, 45.4):
            b.box((0, y, z), (72, 1.4, 3.4), "PaintedMetal", 0.5, 110, "X")
    for x in (-34.0, 34.0):
        for y in (-44.0, 44.0):
            b.box((x, y, 43), (3.6, 3.6, 73), "PaintedMetal", 0.7, 110)
    b.box((0, 0, 7), (66, 86, 2), "Hollow", 0); b.box((0, 0, 62), (66.4, 86.4, 1), "Hollow", 0)
    for x in (-29, 29):
        for y in (-38, 38):
            b.box((x, y, 3), (7, 7, 6), "Iron", 0.4, 50)
    for y in (-41, -20, 20, 41):
        for z in (14.5, 73.5):
            b.ball((35.2, y, z), 0.9, "PaintedMetal", 1)
    b.box((35.3, 0, 50), (1.0, 38, 21), "PlateWhite", 0.3); b.box((35.8, 0, 50), (1.0, 34.5, 17.5), "PlateBlue", 0.3)
    l = Group("SM_ParcelBox_Lid", (-35, 0, 80))
    prof = [(-2, 0)] + [(-2 + 78 * t, 3.0 + 9.0 * math.sin(math.pi * (0.12 + 0.80 * t))) for t in [i / 12 for i in range(13)]] + [(76, 0)]
    l.outline(prof, 95, "PaintedMetal", (0, 0, 0), "XZ", 0.6, 110, smooth=False)
    l.box((76.6, 0, 1.6), (1.6, 95, 5), "PaintedMetal", 0.5, 110, "Y")
    for y in (-9, 9):
        l.cyl((78.8, y, 4), 0.9, 3.5, "Iron", "X", 0.2, 30, 12)
    l.cyl((80.3, 0, 4), 1.0, 20, "Iron", "Y", 0.3, 30, 14)
    for y in (-30, 30):
        l.cyl((-1.5, y, 0.4), 1.6, 12, "Iron", "Y", 0.3, 30, 14)
    return [b, l]


# ---- leg-hold trap: plate radius 26, jaws hinged along X on the centre line, 44 long ---------------------------------
def trap():
    b = Group("SM_LegTrap_Base")
    b.box((0, 0, 0.9), (58, 3.6, 0.9), "RustSteel", 0.25, 40, "X"); b.box((0, 0, 0.9), (3.6, 36, 0.9), "RustSteel", 0.25, 40, "Y")
    b.cyl((0, 0, 2.6), 8.5, 0.7, "RustSteel", "Z", 0.25, 40, 32); b.cyl((0, 0, 1.6), 2.0, 2.0, "Iron", "Z", 0.2, 30, 16)
    b.cyl((0, 0, 3.05), 6.4, 0.3, "Iron", "Z", 0.1, 30, 32)
    for s in (-1, 1):
        b.box((s * 22.6, 0, 3.0), (1.2, 6.5, 5.4), "RustSteel", 0.3, 40); b.cyl((s * 22.6, 0, 3.6), 0.9, 4.0, "Iron", "X", 0.15, 30, 14)
        # Leaf spring: bowed double strip out to each end.
        top = [(s * (22 + 9.0 * i / 8), 2.2 + 3.4 * math.sin(math.pi * i / 8)) for i in range(9)]
        b.outline(top + [(x, z - 0.8) for x, z in reversed(top)], 4.2, "RustSteel", (0, 0, 0), "XZ", 0.12, 40)
        b.box((s * 28.5, 0, 1.2), (8, 4.2, 0.8), "RustSteel", 0.2, 40, "X")
    b.box((13.5, 0, 2.0), (10, 1.4, 0.5), "Iron", 0.1, 30, "X")
    for i in range(7):   # chain to a stake, half in the grass
        a = i * 0.32; b.shell([[(33.5 + i * 3.6 + 2.3 * math.cos(t) + 0.45 * math.cos(p) * math.cos(t), math.sin(a) * 2 + (1.5 * math.sin(t) + 0.45 * math.cos(p) * math.sin(t)) * (1 if i % 2 else 0.35), 0.9 + 0.45 * math.sin(p) + (0 if i % 2 else 1.1 * math.sin(t))) for p in [k * math.pi / 3 for k in range(6)]] for t in [k * math.pi / 8 for k in range(17)]], "Iron", 20)
    out = [b]
    for name, s in (("SM_LegTrap_Jaw", 1),):
        # Lying open: the jaw arcs out to +Y from the hinge line; teeth point up. Shut = rotated 90 about X.
        j = Group(name, (0, 0, 3.6))
        N = 18; pts = [(22.0 * math.cos(math.pi * i / N), 19.5 * math.sin(math.pi * i / N) ** 0.8) for i in range(N + 1)]
        rows = []
        for i, (x, y) in enumerate(pts):
            k = 1 - 1.9 / max(1.0, math.hypot(x, y)); xi, yi = x * k, y * k
            rows.append([(x, y, -0.45), (xi, yi, -0.45), (xi, yi, 0.45), (x, y, 0.45)])
        j.shell(rows, "RustSteel", 40)
        for i in range(2, N - 1):
            x, y = pts[i]; r = math.hypot(x, y); k = 1 - 0.95 / r
            h = 3.4 if i % 2 else 2.7
            ang = math.degrees(math.atan2(y, x))
            j.outline([(-1.35, 0), (1.35, 0), (0.12, h), (-0.12, h)], 0.8, "Steel", (x * k, y * k, 0.3), "YZ", 0.08, 30, (0, 0, ang))
        out.append(j)
    return out


# ---- robot mower: 90 long (X) x 65 wide x 28 high, floor at z 0 -----------------------------------------------------
def mower(old):
    b = Group("SM_RobotMower_Body")
    shell = "ShellOld" if old else "ShellOrange"
    def ring(z, lx, ly, cx=0.0, p=3.2, n=48):
        out = []
        for i in range(n):
            t = 2 * math.pi * i / n; c, s = math.cos(t), math.sin(t)
            out.append((cx + math.copysign(abs(c) ** (2 / p), c) * lx, math.copysign(abs(s) ** (2 / p), s) * ly, z))
        return out
    b.shell([ring(6, 43, 30), ring(9, 44.5, 32), ring(12, 44.5, 32.2), ring(13.2, 44, 31.6)], "Black", 80)
    b.shell([ring(13.4, 43.2, 30.8), ring(16, 43.4, 31), ring(20, 41.5, 29.4, -0.5), ring(24, 36.5, 25.5, -2), ring(26.6, 28, 19.5, -4), ring(27.8, 15, 10.5, -6)], shell, 80)
    b.shell([ring(24.4, 15.5, 11.5, 13, 2.6), ring(26.9, 13.5, 10, 11.5, 2.6), ring(27.4, 8, 6, 11, 2.6)], "Black", 80)
    for y in (-31, 31):
        b.cyl((-23, y, 13), 13, 8, "Rubber", "Y", 1.2, 60, 36); b.cyl((-23, y * 1.13, 13), 7.6, 1.6, "Black" if not old else "RustSteel", "Y", 0.4, 40, 28); b.cyl((-23, y * 1.155, 13), 2.0, 1.2, "Steel", "Y", 0.3, 40, 16)
        for i in range(18):   # tread
            a = 2 * math.pi * i / 18; b.box((-23 + 13.1 * math.cos(a), y, 13 + 13.1 * math.sin(a)), (1.5, 7.6, 2.2), "Rubber", 0.25, 60, "Y", (0, -math.degrees(a), 0))
    for y in (-15, 15):
        b.cyl((35, y, 4.5), 4.5, 3.6, "Rubber", "Y", 0.6, 40, 24); b.box((35, y, 9), (2.4, 5.4, 5), "Black", 0.4)
    def front(lx, ly, a0=62, n=24):   # the same rounded outline, front part only
        out = []
        for i in range(n + 1):
            a = math.radians(-a0 + 2 * a0 * i / n); c, s = math.cos(a), math.sin(a); out.append((abs(c) ** (2 / 3.2) * lx, math.copysign(abs(s) ** (2 / 3.2), s) * ly))
        return out
    b.outline(front(47.4, 34.6) + front(44.6, 32.2)[::-1], 4.6, "Rubber", (0, 0, 10.4), "XY", 0.9, 60, smooth=True)
    b.shell([ring(19.5, 42.1, 29.9, -0.45), ring(20.1, 41.9, 29.75, -0.55)], "Black", 80)   # seam of the lift-off cover
    for y in (-15.5, 15.5):   # head lights
        b.cyl((42.3, y, 16.7), 2.6, 1.8, "Black", "X", 0.4, 40, 20); b.cyl((43.3, y, 16.7), 1.9, 0.8, "LampWhite", "X", 0.3, 40, 20)
    for s in (-1, 1):   # cooling slots
        for i in range(6):
            b.box((-2 + i * 3.6, s * 30.3, 17.0), (1.5, 1.4, 4.4), "Black", 0.3, 40, "Z", (-12 * s, 0, 0))
    b.box((11, 0, 27.4), (15, 19, 1.2), "Black", 0.5, 60)
    b.box((14, 0, 28.1), (6, 12, 0.5), "Lcd", 0.15)
    for y in (-6, -2, 2, 6):
        b.cyl((7.0, y, 28.2), 1.2, 0.8, "PlateWhite", "Z", 0.2, 30, 16)
    b.cyl((-6.5, 0, 28.0), 5.2, 1.0, "PlateWhite", "Z", 0.3, 40, 28); b.cyl((-6.5, 0, 29.0), 3.7, 2.2, "ButtonRed", "Z", 0.7, 40, 28)   # emergency stop
    b.box((-41.5, 0, 17), (4, 22, 4), "Black", 0.8, 60, "Y")   # carrying handle at the back
    b.cyl((-22.5, 0, 28.3), 6.6, 2.0, "Black", "Z", 0.5, 40, 28)
    if old:   # somebody has opened it up: cable, tape-like straps, a saw guard at the front
        for y in (-12, 12):
            b.box((3, y, 27.0), (24, 2.6, 0.7), "Iron", 0.2, 40, "X", (0, 4, 0))
        for x, y in ((-9, -12), (14, -12), (-9, 12), (14, 12)):
            b.ball((x, y, 27.6 - x * 0.07), 1.0, "Steel", 0.8)
        for i in range(9):
            a = math.radians(-58 + 116 * i / 8); b.box((40 + 11.5 * math.cos(a) * 0.75, 33 * math.sin(a), 6.4), (7.5, 1.5, 1.3), "RustSteel", 0.25, 40, "X", (0, 0, math.degrees(a) * 0.8))
    k = Group("SM_RobotMower_Blade", (22.5, 0, 3))
    N = 12; pts = []
    for i in range(N):
        a = 2 * math.pi * i / N; pts += [(23 * math.cos(a), 23 * math.sin(a)), (27.5 * math.cos(a + 0.12), 27.5 * math.sin(a + 0.12)), (23 * math.cos(a + 0.2), 23 * math.sin(a + 0.2))]
    k.outline(pts, 0.5, "Steel", (0, 0, 0), "XY", 0.05, 60); k.cyl((0, 0, 0.6), 5, 1.4, "Iron", "Z", 0.3, 40, 24)
    w = Group("SM_RobotMower_Lamp", (-22.5, 0, 29.2)); w.cyl((0, 0, 3.0), 4.4, 6.0, "LampRed", "Z", 1.6, 40, 28)
    return [b, k, w]


# ---- preview --------------------------------------------------------------------------------------------------------
def gnome():
    d = TEX + "/garden_gnome"; before = set(bpy.data.objects)
    bpy.ops.import_scene.fbx(filepath=d + "/garden_gnome.fbx")
    ob = next(o for o in bpy.data.objects if o not in before and o.type == "MESH")
    mat = ob.data.materials[0]; mat.use_nodes = True; nt = mat.node_tree; nt.nodes.clear()
    out = nt.nodes.new("ShaderNodeOutputMaterial"); b = nt.nodes.new("ShaderNodeBsdfPrincipled"); nt.links.new(b.outputs[0], out.inputs[0])
    def img(f, srgb):
        n = nt.nodes.new("ShaderNodeTexImage"); n.image = bpy.data.images.load(d + "/textures/" + f); n.image.colorspace_settings.name = "sRGB" if srgb else "Non-Color"; return n
    nt.links.new(img("garden_gnome_diff_2k.jpg", True).outputs[0], b.inputs["Base Color"]); nt.links.new(img("garden_gnome_rough_2k.exr", False).outputs[0], b.inputs["Roughness"])
    nm = nt.nodes.new("ShaderNodeNormalMap"); nt.links.new(img("garden_gnome_nor_gl_2k.exr", False).outputs[0], nm.inputs[1]); nt.links.new(nm.outputs[0], b.inputs["Normal"])
    ob.scale = [s * 1.5 for s in ob.scale]
    return ob


def look(eye, at, fov):
    cam = bpy.data.cameras.new("Cam"); ob = bpy.data.objects.new("Cam", cam); bpy.context.scene.collection.objects.link(ob)
    ob.location = ue(*eye); ob.rotation_euler = (ue(*at) - ue(*eye)).to_track_quat("-Z", "Y").to_euler(); cam.angle = math.radians(fov); bpy.context.scene.camera = ob


def light(kind, at, power, color, size=0.3, target=(0, 0, 30), angle=70):
    d = bpy.data.lights.new("L", kind); d.energy = power; d.color = color
    if kind == "AREA": d.size = size
    if kind == "SPOT": d.spot_size = math.radians(angle); d.spot_blend = 0.6; d.shadow_soft_size = 0.05
    ob = bpy.data.objects.new("L", d); bpy.context.scene.collection.objects.link(ob); ob.location = ue(*at)
    ob.rotation_euler = (ue(*target) - ue(*at)).to_track_quat("-Z", "Y").to_euler()


def grass(area, hole, count, tall=16, seed=3):
    rng = random.Random(seed); bm = bmesh.new()
    for _ in range(count):
        x, y = rng.uniform(-area, area), rng.uniform(-area, area)
        if hole(x, y): continue
        a = rng.uniform(0, math.tau); h = tall * rng.uniform(0.5, 1.15); w = 0.45; lean = rng.uniform(0.1, 0.5) * h; dx, dy = math.cos(a), math.sin(a)
        v = [bm.verts.new(ue(x - dy * w, y + dx * w, 0)), bm.verts.new(ue(x + dy * w, y - dx * w, 0)), bm.verts.new(ue(x + dx * lean * 0.35 + dy * w * .7, y + dy * lean * 0.35 - dx * w * .7, h * 0.6)), bm.verts.new(ue(x + dx * lean * 0.35 - dy * w * .7, y + dy * lean * 0.35 + dx * w * .7, h * 0.6)), bm.verts.new(ue(x + dx * lean, y + dy * lean, h))]
        bm.faces.new((v[0], v[1], v[2], v[3])); bm.faces.new((v[3], v[2], v[4]))
    me = bpy.data.meshes.new("Grass"); bm.to_mesh(me); bm.free(); me.materials.append(material("GrassBlade", None, (0.10, 0.20, 0.035), rough=0.6, metal=0.0))
    bpy.context.scene.collection.objects.link(bpy.data.objects.new("Grass", me))


def shot(kind, path):
    scene = bpy.context.scene; ground = Group("Ground"); ground.box((0, 0, -1), (900, 900, 2), "Soil", 0, 200) if False else None
    soil = material("Soil", "forest_leaves_02", (0.75, 0.9, 0.55), metal=0.0)
    bpy.ops.mesh.primitive_plane_add(size=9); pl = bpy.context.object; pl.data.materials.append(soil)
    for l in pl.data.uv_layers[0].data: l.uv = l.uv * 5
    if kind.startswith("box"):
        parts = [g.finish() for g in (box_wood() if kind == "box_wood" else box_metal())]
        parts[1].rotation_euler = (0, -math.radians(-0), 0); parts[1].rotation_euler.y = -math.radians(5)
        wall = Group("Wall"); wall.box((-60, 0, 150), (10, 700, 300), "PlateWhite", 0); wall.finish()
        t = bpy.data.curves.new("N", "FONT"); t.body = "43"; t.size = 0.15; t.align_x = "CENTER"; t.align_y = "CENTER"; o = bpy.data.objects.new("N", t); scene.collection.objects.link(o); o.location = ue(37.2, 0, 50); o.rotation_euler = (math.radians(90), 0, math.radians(90)); t.materials.append(M("PlateWhite"))
        grass(260, lambda x, y: x < 45 and abs(y) < 52 or x < -30, 9000, 11); look((170, 115, 135), (0, 0, 42), 42); tgt = (0, 0, 45)
    elif kind.startswith("trap"):
        gs = trap(); base = gs[0].finish(); jaw = gs[1].finish(); j2 = jaw.copy(); scene.collection.objects.link(j2); j2.rotation_euler.z = math.pi
        grass(200, lambda x, y: math.hypot(x, y) < 25, 26000, 9); look((62, 58, 78), (2, 0, 0), 46); tgt = (0, 0, 0)
        if kind == "trap_shut":   # +Y (Unreal) is -Y here: swing each jaw up about the hinge line
            jaw.matrix_world = Matrix.Translation(jaw.location) @ Matrix.Rotation(-math.radians(80), 4, "X")
            j2.matrix_world = Matrix.Translation(j2.location) @ Matrix.Rotation(math.radians(80), 4, "X") @ Matrix.Rotation(math.pi, 4, "Z")
            look((75, 72, 48), (0, 0, 8), 46)
    elif kind.startswith("mower"):
        for g in mower(kind.endswith("old")): g.finish()
        grass(330, lambda x, y: abs(x) < 50 and abs(y) < 38 or (x < 0 and abs(y) < 34), 26000, 13); look((185, 120, 110), (0, 0, 12), 38); tgt = (0, 0, 10)
    else:
        ob = gnome(); ob.rotation_mode = "XYZ"; ob.rotation_euler.z += math.radians(78); grass(260, lambda x, y: math.hypot(x, y) < 17, 16000, 16); look((165, 60, 75), (0, 0, 46), 42); tgt = (0, 0, 45)
    scene.world = bpy.data.worlds.new("W"); scene.world.use_nodes = True; scene.world.node_tree.nodes["Background"].inputs[0].default_value = (0.05, 0.07, 0.14, 1); scene.world.node_tree.nodes["Background"].inputs[1].default_value = 0.7
    eye = scene.camera.location; e = (eye.x * 100, -eye.y * 100, eye.z * 100)
    d = (ue(*tgt) - eye).length
    light("SPOT", (e[0] + 25, e[1] - 30, e[2] + 10), 75 * d * d, (1, .93, .82), target=tgt, angle=55); light("AREA", (120, -260, 330), 90, (1, .55, .2), 0.6, tgt)
    scene.render.engine = "CYCLES"; scene.cycles.samples = 40; scene.cycles.use_denoising = True; scene.cycles.device = "CPU"; scene.render.threads_mode = "FIXED"; scene.render.threads = 6
    scene.render.resolution_x, scene.render.resolution_y = 960, 640; scene.view_settings.view_transform = "AgX"; scene.view_settings.look = "AgX - Medium High Contrast"
    scene.render.filepath = path; bpy.ops.render.render(write_still=True); print("SHOT", path)


# Simple collision boxes (Unreal cm, relative to the mesh pivot): centre, size.
COLLISION = {
    "SM_ParcelBox_Body": [((0, 0, 40), (70, 90, 80))],
    "SM_RobotMower_Body": [((0, 0, 17), (90, 68, 26))],
    "SM_GardenGnome": [((0, 0, 9), (32, 38, 58)), ((0, 0, 53), (24, 26, 30))],
}


def write_fbx(ob, name, folder):
    boxes = []
    for i, (c, s) in enumerate(COLLISION.get(name, [])):
        bpy.ops.mesh.primitive_cube_add(size=1); u = bpy.context.object; u.name = "UBX_%s_%02d" % (name, i); u.location = ue(*c); u.scale = [v / 100 for v in s]
        bpy.context.view_layer.update(); u.data.transform(u.matrix_world); u.matrix_world = Matrix.Identity(4); boxes.append(u)
    bpy.ops.object.select_all(action="DESELECT")
    for o in [ob] + boxes:
        o.select_set(True)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.export_scene.fbx(filepath="%s/%s.fbx" % (folder, name), use_selection=True, object_types={"MESH"}, global_scale=1.0, apply_unit_scale=True,
                             apply_scale_options="FBX_SCALE_ALL", axis_forward="-Y", axis_up="Z", use_mesh_modifiers=True, mesh_smooth_type="FACE", bake_anim=False)
    ob.data.calc_loop_triangles()
    print("EXPORT", name, len(ob.data.loop_triangles), "tris", [round(v * 100, 1) for v in ob.dimensions], [m.name for m in ob.data.materials])
    for o in [ob] + boxes:
        bpy.data.objects.remove(o)


def export(folder, box, mow):
    os.makedirs(folder, exist_ok=True)
    for g in (box_wood() if box == "wood" else box_metal()) + trap() + mower(mow == "old"):
        ob = g.finish(); ob.location = (0, 0, 0); write_fbx(ob, g.name, folder)
    # The gnome: 90 cm tall, facing +X, pivot 20 cm above its feet (AGardenOrnamentHazard::GnomeOriginHeight).
    ob = gnome(); ob.rotation_mode = "XYZ"; ob.rotation_euler.z += math.radians(90); bpy.context.view_layer.update()
    m = ob.matrix_world.copy(); ob.parent = None; ob.data.transform(Matrix.Translation((0, 0, -0.20)) @ m); ob.matrix_world = Matrix.Identity(4); ob.name = "SM_GardenGnome"; ob.data.materials[0].name = "Gnome"
    d = ob.modifiers.new("D", "DECIMATE"); d.ratio = 0.5; bpy.context.view_layer.objects.active = ob; ob.select_set(True); bpy.ops.object.modifier_apply(modifier="D")
    write_fbx(ob, "SM_GardenGnome", folder)
    # Its EXR maps as 8-bit pictures: normal (DirectX, green flipped) and ARM (roughness in green).
    import numpy as np
    def px(f):
        im = bpy.data.images.load("%s/garden_gnome/textures/%s" % (TEX, f)); im.colorspace_settings.name = "Non-Color"; a = np.empty(len(im.pixels), np.float32); im.pixels.foreach_get(a); return im.size[0], im.size[1], a.reshape(-1, 4)
    for out, src in (("gnome_nor_dx", "garden_gnome_nor_gl_2k.exr"), ("gnome_arm", "garden_gnome_rough_2k.exr")):
        w, h, a = px(src); a = a.copy()
        if out == "gnome_nor_dx": a[:, 1] = 1 - a[:, 1]
        else: a[:, 0] = 1; a[:, 2] = 0
        a[:, 3] = 1; im = bpy.data.images.new(out, w, h); im.colorspace_settings.name = "Non-Color"; im.pixels.foreach_set(np.clip(a, 0, 1).ravel()); im.filepath_raw = "%s/%s.png" % (folder, out); im.file_format = "PNG"; im.save(); print("EXPORT", out, w, h, a.mean(0)[:3])


if __name__ == "__main__":
    p = argparse.ArgumentParser(); p.add_argument("--shot"); p.add_argument("--out"); p.add_argument("--export"); p.add_argument("--box", default="wood"); p.add_argument("--mower", default="old")
    a = p.parse_args(sys.argv[sys.argv.index("--") + 1:])
    bpy.ops.wm.read_factory_settings(use_empty=True)
    if a.shot: shot(a.shot, a.out)
    if a.export: export(a.export, a.box, a.mower)
