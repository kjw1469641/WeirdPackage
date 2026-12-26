"""
Automatic gate, electric fence, hedge maze and motion light (2026-12-26, 진우: "방해 요소들 실제같게 만들기", second look group).
Concept pictures in a yard with the game's sizes. Helpers and textures come from build_yard_props.py.

    D:\\Blender\\blender.exe -b --factory-startup -P build_yard_gates.py -- --out <folder> --shots gate_A_front,... [--quick]
    D:\\Blender\\blender.exe -b --factory-startup -P build_yard_gates.py -- --export <folder>

진우 chose: the white wooden gate (real_white) for every gate, the overgrown hedge (maze_B), and a sensor without a lamp (light_C).

Shots: gate|fence _ A|B _ front|close, real _ white|iron|steel _ front|close, maze _ A|B _ front|in, light _ A|B|C _ front|close.
Origin: the middle of the gateway on the ground, +X toward the road (the light's origin is the middle of the house front wall).
"""
import argparse
import math
import os
import random
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_yard_props as P
from build_yard_props import Group, light, look, material, ue

FONT = os.environ.get("WP_FONT", "E:/unreal/.wp-claude/downloads/notosanskr/NotoSansKR-Bold.ttf")
# NeighborhoodGenerator sizes (cm)
GATE_W, FENCE_H, FENCE_LINE, HOUSE_FRONT = 220.0, 180.0, 1140.0, -840.0
HALF = GATE_W / 2

MORE = {
    "White": lambda: material("White", None, (0.80, 0.79, 0.74), rough=0.55, metal=0.0),
    "GateSteel": lambda: material("GateSteel", "rusty_painted_metal", (0.62, 0.78, 0.74), metal=0.15, rough=0.5, bright=0.9),
    "GateFrame": lambda: material("GateFrame", "rusty_metal_02", (0.16, 0.19, 0.19), metal=0.3, rough=0.5),
    "WhiteWood": lambda: material("WhiteWood", "weathered_planks", (1.0, 0.98, 0.92), bright=3.1, rough=0.65, metal=0.0),
    "Galva": lambda: material("Galva", None, (0.50, 0.53, 0.55), metal=0.45, rough=0.42),
    "RustPipe": lambda: material("RustPipe", "rusty_metal_02", (0.55, 0.40, 0.30), metal=0.6, rough=0.6),
    "Wire": lambda: material("Wire", None, (0.45, 0.46, 0.47), rough=0.35, metal=1.0),
    "InsuYellow": lambda: material("InsuYellow", None, (0.85, 0.55, 0.02), rough=0.35, metal=0.0),
    "Ceramic": lambda: material("Ceramic", None, (0.55, 0.25, 0.12), rough=0.12, metal=0.0),
    "SignYellow": lambda: material("SignYellow", None, (0.72, 0.43, 0.02), metal=0.0, rough=0.5),
    "SignYellowNew": lambda: material("SignYellowNew", None, (0.88, 0.58, 0.02), rough=0.35, metal=0.0),
    "Ink": lambda: material("Ink", None, (0.01, 0.01, 0.01), rough=0.5, metal=0.0),
    "CaseGrey": lambda: material("CaseGrey", "rusty_metal_02", (0.36, 0.38, 0.38), metal=0.2, rough=0.5),
    "CaseGreen": lambda: material("CaseGreen", None, (0.03, 0.14, 0.06), rough=0.4, metal=0.0),
    "Iron2": lambda: material("Iron2", None, (0.012, 0.012, 0.014), rough=0.42, metal=0.35),
    "Brass": lambda: material("Brass", None, (0.42, 0.27, 0.08), rough=0.34, metal=0.9),
    "GateGreen": lambda: material("GateGreen", None, (0.018, 0.105, 0.075), metal=0.0, rough=0.36),
    "Concrete": lambda: material("Concrete", "cracked_concrete", (0.9, 0.88, 0.82), metal=0.0, bright=0.9),
    "LampAmber": lambda: material("LampAmber", None, (0.9, 0.35, 0.02), rough=0.15, metal=0.0, emit=(1.0, 0.33, 0.02)),
    "LampGreen": lambda: material("LampGreen", None, (0.05, 0.6, 0.1), rough=0.15, metal=0.0, emit=(0.03, 0.9, 0.12)),
    "Spark": lambda: material("Spark", None, (0.5, 0.7, 1.0), rough=0.2, metal=0.0, emit=(0.35, 0.6, 1.0)),
    "Bulb": lambda: material("Bulb", None, (1, 1, 1), rough=0.1, metal=0.0, emit=(1.0, 0.86, 0.62)),
    "LampBody": lambda: material("LampBody", None, (0.72, 0.71, 0.67), rough=0.4, metal=0.0),
    "Enamel": lambda: material("Enamel", None, (0.02, 0.10, 0.05), rough=0.22, metal=0.0),
    "Tape": lambda: material("Tape", None, (0.42, 0.43, 0.44), rough=0.3, metal=0.4),
    "WallTan": lambda: material("WallTan", None, (0.62, 0.52, 0.38), rough=0.85, metal=0.0),
    "DoorBrown": lambda: material("DoorBrown", None, (0.25, 0.14, 0.07), rough=0.5, metal=0.0),
    "PathTan": lambda: material("PathTan", "cracked_concrete", (0.95, 0.88, 0.75), metal=0.0),
    "LeafDark": lambda: material("LeafDark", None, (0.012, 0.045, 0.010), rough=0.42, metal=0.0),
    "LeafMid": lambda: material("LeafMid", None, (0.030, 0.105, 0.018), rough=0.36, metal=0.0),
    "LeafLight": lambda: material("LeafLight", None, (0.085, 0.20, 0.030), rough=0.36, metal=0.0),
    "LeafDead": lambda: material("LeafDead", None, (0.20, 0.10, 0.03), rough=0.7, metal=0.0),
    "Twig": lambda: material("Twig", None, (0.10, 0.065, 0.04), rough=0.85, metal=0.0),
    "HedgeCore": lambda: material("HedgeCore", None, (0.004, 0.010, 0.003), rough=1.0, metal=0.0),
}
_base = P.M
P.M = lambda slot: MORE[slot]() if slot in MORE else _base(slot)
M = P.M


def rod(g, a, b, r, slot, seg=8):
    """A straight round bar between two points (cm), no bevel."""
    a, b = Vector(a), Vector(b); d = b - a
    bm = bmesh.new(); bmesh.ops.create_cone(bm, cap_ends=True, segments=seg, radius1=r, radius2=r, depth=d.length)
    bm.transform(Matrix.Translation((a + b) / 2) @ d.to_track_quat("Z", "Y").to_matrix().to_4x4()); g._add(bm, slot, 0, 40, "Z", True)


def text(body, c, size, slot, rx=90, rz=90, roll=0):
    t = bpy.data.curves.new("T", "FONT"); t.body = body; t.size = size / 100; t.align_x = "CENTER"; t.align_y = "CENTER"; t.font = bpy.data.fonts.load(FONT, check_existing=True); t.space_line = 0.85
    o = bpy.data.objects.new("T", t); bpy.context.scene.collection.objects.link(o); o.location = ue(*c); o.rotation_euler = (math.radians(rx), math.radians(roll), math.radians(rz)); t.materials.append(M(slot))


def bolt(g, c, h, slot, x=0.6):
    pts = [(0.10, 0.5), (-0.24, -0.06), (-0.03, -0.06), (-0.12, -0.5), (0.25, 0.10), (0.04, 0.10)]
    g.outline([(a * h, b * h) for a, b in pts], x, slot, c, "YZ", 0)


# ---- the yard around it --------------------------------------------------------------------------------------------
def yard(path_from=HOUSE_FRONT + 200, grass_to=-620, tall=30):
    soil = material("Lawn", "forest_leaves_02", (0.45, 0.75, 0.3), metal=0.0, bright=0.8)
    bpy.ops.mesh.primitive_plane_add(size=60); pl = bpy.context.object; pl.data.materials.append(soil)
    for l in pl.data.uv_layers[0].data: l.uv = l.uv * 30
    g = Group("Yard")
    if path_from < 0: g.box((path_from / 2, 0, 0.5), (-path_from, 150, 5), "PathTan", 0.5, 220)
    g.box((260, 0, 0.5), (520, 150, 5), "PathTan", 0.5, 220)
    g.box((HOUSE_FRONT - 20, 0, 300), (40, 1000, 600), "WallTan", 0); g.box((HOUSE_FRONT + 3, 0, 125), (8, 120, 220), "DoorBrown", 0.5); g.box((HOUSE_FRONT + 100, 0, 7), (200, 300, 15), "PathTan", 0.5)
    for s in (-1, 1):
        y = s * (HALF + 14 + 7); n = 26
        for i in range(n):
            pts = [(-7, 6), (7, 6), (7, FENCE_H - 9), (0, FENCE_H), (-7, FENCE_H - 9)]
            g.outline(pts, 5, "White", (3, y + s * 30 * i, 0), "YZ", 0.5)
        for z in (FENCE_H * .33, FENCE_H * .75): g.box((-2.5, y + s * 15 * (n - 1), z), (5, 30 * n, 9), "White", 0.4)
        for x in (-20, 20): g.box((x, s * (HALF + 7), 120), (14, 14, 240), "White", 0.6)
        for k in range(3): g.box((0, s * (HALF + 7), FENCE_H * (0.35 + k * 0.4)), (40, 4, 8), "White", 0.4)
    pt = lambda k: (117 * math.cos(math.pi * k / 10), 240 + 80 * math.sin(math.pi * k / 10))
    for k in range(10):
        (y0, z0), (y1, z1) = pt(k), pt(k + 1); g.box((0, (y0 + y1) / 2, (z0 + z1) / 2), (54, math.hypot(y1 - y0, z1 - z0) + 4, 12), "White", 0.6, rot=(math.degrees(math.atan2(z1 - z0, y1 - y0)), 0, 0))
    g.box((22, 0, 262), (3, 64, 34), "PlateBlue", 0.5); g.finish(); text("43", (24, 0, 262), 26, "PlateWhite")
    rng = random.Random(4); V, F = [], []
    for _ in range(60000):       # grass blades
        x, y = rng.uniform(grass_to, 420), rng.uniform(-620, 620)
        if abs(y) < 80 and x > path_from or (abs(x) < 16 and abs(y) < 125): continue
        a = rng.uniform(0, math.tau); h = tall * rng.uniform(.4, 1.15); w = .55; k = rng.uniform(.1, .5) * h; dx, dy = math.cos(a), math.sin(a); n = len(V)
        V += [ue(x - dy * w, y + dx * w, 0), ue(x + dy * w, y - dx * w, 0), ue(x + dx * k * .35 + dy * w * .7, y + dy * k * .35 - dx * w * .7, h * .6), ue(x + dx * k * .35 - dy * w * .7, y + dy * k * .35 + dx * w * .7, h * .6), ue(x + dx * k, y + dy * k, h)]
        F += [(n, n + 1, n + 2, n + 3), (n + 3, n + 2, n + 4)]
    me = bpy.data.meshes.new("Grass"); me.from_pydata(V, [], F); me.materials.append(material("GrassBlade", None, (0.06, 0.14, 0.025), rough=.6, metal=0)); bpy.context.scene.collection.objects.link(bpy.data.objects.new("Grass", me))


# ---- sliding automatic gate: 230 wide, 190 high, slides to +Y ---------------------------------------------------------
def motor(g, y, rust=False):
    """Motor box on a concrete pad behind the +Y post, with a toothed rail along the panel's foot."""
    g.box((-34, y, 4), (44, 50, 8), "Concrete", 1.0, 120); g.box((-34, y, 30), (28, 34, 44), "CaseGrey", 2.0, 60); g.box((-34, y, 54), (31, 37, 5), "Black", 1.5)
    for k in range(5): g.box((-19.6, y, 22 + k * 4), (0.8, 20, 1.4), "Black", 0)
    g.cyl((-19, y + 10, 45), 2.0, 3, "ButtonRed", "X", 0.4)
    g.cyl((-34, y, 58), 6, 4, "Black"); g.cyl((-34, y, 65), 5, 11, "LampAmber", bevel=2.0)


def gate_steel():
    g = Group("Gate"); w, h, x = 230, 184, -8
    for y in (-w / 2 + 4, 0, w / 2 - 4): g.box((x, y, h / 2 + 7), (6, 8, h), "GateFrame", 0.6, 60)
    for z in (11, 96, h + 3): g.box((x, 0, z), (6, w, 8), "GateFrame", 0.6, 60, "Y")
    pts = []; n = 19; step = (w - 18) / n        # corrugated sheet
    for i in range(n):
        y = -w / 2 + 9 + i * step; pts += [(y, 0), (y + step * .28, 0), (y + step * .42, 2.6), (y + step * .78, 2.6), (y + step * .92, 0)]
    loop = [(b + 3.6 + x, a) for a, b in pts] + [(b + 2.8 + x, a) for a, b in reversed(pts)]
    g.outline(loop, h - 6, "GateSteel", (0, 0, h / 2 + 7), "XY", 0, 120)
    for k in range(9):                       # warning stripes on the edge that slams shut
        g.box((x + 3.4, -w / 2 + 4, 20 + k * 20), (0.6, 8.2, 10.4), "SignYellow" if k % 2 else "Ink", 0, 60)
    g.box((x, -w / 2 - 1.6, h / 2 + 7), (5, 3.2, h - 10), "Rubber", 1.0)
    for y in (-80, 80): g.cyl((x, y, 5), 5, 4, "Steel", "X", 0.5)
    g.box((x, 90, 1.6), (4, 460, 3.2), "RustSteel", 0.4, 60, "Y")
    g.box((x + 5.5, 92, 168), (5, 13, 20), "Black", 1.2); g.cyl((x + 9, 92, 171), 4.4, 4, "LampRed", "X", 1.4)     # status lamp
    for k in range(3): rod(g, (x + 12, 87.5, 167 + k * 4), (x + 12, 96.5, 167 + k * 4), 0.35, "Steel", 6)
    g.box((x + 8, -20, 118), (0.8, 62, 26), "SignYellow", 0.3, 80); text("자동문 주의", (x + 8.7, -20, 118), 11.5, "Ink")
    motor(g, 150); g.finish()


def gate_wood():
    g = Group("Gate"); w, h, x = 230, 184, -8; n = 14; b = w / n
    for i in range(n):
        j = g.rng.uniform(-1.6, 1.6); y = -w / 2 + b * (i + .5); top = h + 5 + j
        g.outline([(-b / 2 + .4, 0), (b / 2 - .4, 0), (b / 2 - .4, top - 6), (b / 2 - 4, top), (-b / 2 + 4, top), (-b / 2 + .4, top - 6)], 3.2, "WhiteWood", (x + 2 + g.rng.uniform(-.3, .3), y, 8), "YZ", 0.4, 100, (g.rng.uniform(-.4, .4), 0, 0))
    for z in (32, 158): g.box((x + 4.6, 0, z), (1.0, w - 4, 6.5), "Iron", 0.2, 60, "Y")
    for z in (32, 158):
        for i in range(n): g.ball((x + 5.2, -w / 2 + b * (i + .5), z), 1.1, "Iron")
    g.box((x - 2.2, 0, 95), (4, 250, 12), "WoodDark", 0.5, 100, "Y", (30, 0, 0))
    g.box((x + 1, 0, 7), (6, w, 5), "Iron", 0.5, 60, "Y")
    for y in (-85, 85):
        g.cyl((x + 6, y, 11), 9, 3, "Iron", "X", 0.6); g.cyl((x + 8, y, 11), 2.5, 2.5, "RustSteel", "X", 0.4)
    g.box((x, 90, 1.6), (4, 460, 3.2), "RustSteel", 0.4, 60, "Y")
    g.cyl((x + 5, 88, 140), 7.0, 4, "Iron", "X", 0.8); g.cyl((x + 9, 88, 140), 5.0, 6, "LampRed", "X", 2.2)
    for a in range(0, 180, 60): rod(g, (x + 13, 88 - 6 * math.cos(math.radians(a)), 140 - 6 * math.sin(math.radians(a))), (x + 13, 88 + 6 * math.cos(math.radians(a)), 140 + 6 * math.sin(math.radians(a))), .4, "Iron", 6)
    motor(g, 150); g.finish()


# ---- electric front fence with a hand gate: 214 wide, 150 high, hinged on the -Y post --------------------------------
def wires(g, slot_insu, barbed=False):
    for s in (-1, 1):
        for z in (100, 125) + ((150,) if barbed else ()):
            pts = []
            for i in range(0, 26, 3):
                y = s * (HALF + 21 + 30 * i); c = (12.5, y, z)
                rod(g, (5, y, z), (11, y, z), .6, "Iron", 6); g.cyl(c, 2.4, 5, slot_insu, "Z", .8, 40, 14); g.cyl(c, 3.0, 1.2, slot_insu, "Z", .3, 40, 14); pts.append(c)
            for a, b in zip(pts, pts[1:]):
                m = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2, z - 1.2); rod(g, a, m, .28, "Wire", 5); rod(g, m, b, .28, "Wire", 5)
                if barbed:
                    for k in range(1, 8):
                        y = a[1] + (b[1] - a[1]) * k / 8; zz = z - 1.2 * (1 - abs(k / 4 - 1))
                        for r in (45, 135): rod(g, (12.5 - 1.2, y, zz - 1.8 * math.sin(math.radians(r))), (12.5 + 1.2, y + 1.8 * math.cos(math.radians(r)), zz + 1.8 * math.sin(math.radians(r))), .18, "Wire", 4)


def spark(g, c, seed=1):
    rng = random.Random(seed)
    for _ in range(5):
        p = Vector(c)
        for _ in range(4):
            q = p + Vector((rng.uniform(-1, 2.5), rng.uniform(-5, 5), rng.uniform(-5, 5))); rod(g, p, q, .16, "Spark", 4); p = q


def fence_farm(live):
    g = Group("Gate"); w = 214; x = 0
    for z in (14, 38, 62, 90, 118, 148): rod(g, (x, -w / 2, z), (x, w / 2, z), 2.2, "Galva", 14)
    for y in (-w / 2, -w / 6, w / 6, w / 2): rod(g, (x, y, 12), (x, y, 150), 2.4 if abs(y) == w / 2 else 1.8, "Galva", 14)
    rod(g, (x, -w / 2, 14), (x, -w / 6, 148), 1.6, "Galva", 12); rod(g, (x, w / 2, 14), (x, w / 6, 148), 1.6, "Galva", 12)
    for i in range(21): rod(g, (x + 1.5, -w / 2 + i * w / 20, 14), (x + 1.5, -w / 2 + i * w / 20, 90), .22, "Wire", 5)
    for i in range(8): rod(g, (x + 1.5, -w / 2, 14 + i * 10.8), (x + 1.5, w / 2, 14 + i * 10.8), .22, "Wire", 5)
    for z in (30, 132): g.cyl((x, -w / 2 - 1, z), 3.4, 10, "Iron")
    g.box((x + 2, w / 2 - 8, 104), (3, 14, 3), "Iron", .6); g.box((x + 3, w / 2 - 13, 104), (6, 3, 9), "Iron", .8)
    s = 21; g.outline([(-s, 0), (0, -s), (s, 0), (0, s)], .8, "SignYellowNew", (x + 4, 0, 104), "YZ", .2); g.outline([(-s + 2, 0), (0, -s + 2), (s - 2, 0), (0, s - 2)], .5, "Ink", (x + 4.4, 0, 104), "YZ", 0)
    g.outline([(-s + 3.4, 0), (0, -s + 3.4), (s - 3.4, 0), (0, s - 3.4)], .5, "SignYellowNew", (x + 4.7, 0, 104), "YZ", 0); bolt(g, (x + 5.1, 0, 104), 24, "Ink", .5)
    wires(g, "InsuYellow")
    # fence energiser on the hinge post
    g.box((30, -HALF - 7, 150), (7, 17, 24), "CaseGreen", 1.8); g.box((34, -HALF - 7, 153), (1, 12, 8), "Ink", .4); bolt(g, (34.4, -HALF - 7, 143), 7, "SignYellowNew", .5)
    g.cyl((30, -HALF - 7, 166), 4.4, 9, "LampRed" if live else "LampGreen", bevel=1.8); rod(g, (30, -HALF - 14, 138), (12.5, -HALF - 21, 126), .5, "Black", 6); rod(g, (28, -HALF - 5, 138), (28, -HALF - 5, 0), .6, "Black", 6)
    if live: spark(g, (13, HALF + 21, 125), 2); spark(g, (13, -HALF - 21, 100), 5)
    g.finish()


def fence_mesh(live):
    g = Group("Gate"); w, h = 214, 148; x = 0
    for y in (-w / 2, w / 2): rod(g, (x, y, 6), (x, y, h), 2.6, "RustPipe", 14)
    for z in (9, 78, h): rod(g, (x, -w / 2, z), (x, w / 2, z), 2.4, "RustPipe", 14)
    lo, hi, step = 9.0, h, 7.5; a = -w / 2 - (hi - lo)
    while a < w / 2:                          # chain link: both diagonals, clipped to the frame
        y0, y1 = max(a, -w / 2), min(a + hi - lo, w / 2)
        if y1 > y0:
            rod(g, (x + .3, y0, lo + y0 - a), (x + .3, y1, lo + y1 - a), .26, "Galva", 5); rod(g, (x - .3, -y0, lo + y0 - a), (x - .3, -y1, lo + y1 - a), .26, "Galva", 5)
        a += step
    turns = 15; pts = [(x + 8 * math.cos(t * math.tau / 14), -w / 2 + w * t / (14 * turns), h + 9 + 8 * math.sin(t * math.tau / 14)) for t in range(14 * turns + 1)]
    for i, (p, q) in enumerate(zip(pts, pts[1:])):       # a coil of barbed wire on top
        rod(g, p, q, .3, "Wire", 5)
        if i % 5 == 0: rod(g, (p[0] - 1.6, p[1] - 1, p[2] - 1.2), (p[0] + 1.6, p[1] + 1, p[2] + 1.2), .2, "Wire", 4)
    for z in (28, 128): g.cyl((x, -w / 2 - 1, z), 3.6, 11, "Iron")
    g.box((x + 3, w / 2 - 9, 84), (4, 18, 4), "Iron", .8); g.box((x + 5, w / 2 - 14, 84), (5, 5, 12), "RustSteel", 1.0)
    g.box((x + 3.4, 0, 104), (.8, 78, 42), "SignYellow", .3, 90); g.box((x + 3.7, 0, 104), (.5, 74, 38), "Ink", .1); g.box((x + 4.0, 0, 104), (.5, 71, 35), "SignYellow", .1, 90)
    bolt(g, (x + 4.6, -24, 104), 27, "Ink", .5); text("위험\n고압 전기", (x + 4.6, 11, 106), 12.5, "Ink")
    wires(g, "Ceramic", True)
    # old switch box with a caged lamp on the hinge post
    g.box((31, -HALF - 7, 142), (12, 24, 38), "CaseGrey", 1.2, 50); g.box((37.4, -HALF - 7, 142), (1, 20, 34), "CaseGrey", .4, 50); g.box((38.4, -HALF + .5, 142), (2, 2, 7), "Iron", .4); bolt(g, (38.2, -HALF - 9, 146), 13, "SignYellow", .5)
    lamp = (31, -HALF - 7, 169); g.cyl((31, -HALF - 7, 163), 7, 4, "Iron"); g.cyl(lamp, 5, 11, "LampRed" if live else "LampGreen", bevel=2.2)
    for k in range(6):
        c, s = math.cos(k * math.pi / 3) * 6.4, math.sin(k * math.pi / 3) * 6.4; rod(g, (31 + c, lamp[1] + s, 163), (31 + c, lamp[1] + s, 175), .4, "Iron", 6); rod(g, (31 + c, lamp[1] + s, 175), (31, lamp[1], 179), .4, "Iron", 6)
    for dy in (-6, 0, 6):
        rod(g, (29, -HALF - 7 + dy, 123), (12.5, -HALF - 21, 100 + dy * 1.5 + 12), .7, "Black", 6)
    if live: spark(g, (13, HALF + 21, 125), 2); spark(g, (13, HALF + 21, 150), 7); spark(g, (13, -HALF - 21, 125), 5)
    g.finish()


# ---- an ordinary garden gate that hides the current (진우 2026-12-26: a real gate, not one that shouts "electric") -------
def hidden_wire(g, close, latch):
    """The only tells: a thin wire up the back of the hinge post, soot around the latch, now and then a tiny spark."""
    for a, b in (((-9, HALF + 1, 0), (-9, HALF + 1, 132)), ((-9, HALF + 1, 132), (-3, HALF - 3, 134))): rod(g, a, b, .35, "Black", 6)
    rng = random.Random(3)
    if close:
        p0 = Vector(latch)
        for k in range(3):
            p = p0
            for _ in range(3): q = p + Vector((rng.uniform(0, 1.2), rng.uniform(-1.8, 1.8), rng.uniform(-2.2, 1.4))); rod(g, p, q, .07, "Spark", 4); p = q


def real_white(close):
    g = Group("Gate"); H = lambda y: 128 + 26 * (abs(y) / HALF) ** 2       # the white fence's own gate, dipping to the middle
    for s in (-1, 1):
        for i in range(7):
            y = s * (8 + i * 15.6); h = H(y); g.outline([(-5.4, 5), (5.4, 5), (5.4, h - 7), (0, h), (-5.4, h - 7)], 3, "White", (1.5, y, 0), "YZ", .5)
        for z in (32, 104): g.box((-1.6, s * 54, z), (3.6, 106, 9), "White", .5)
        a = math.degrees(math.atan2(72, 100)); g.box((-1.4, s * 54, 68), (3.0, 118, 8), "White", .4, rot=(a * s, 0, 0))
        for z in (32, 104): g.box((3.4, s * 92, z), (.8, 34, 4), "Iron", .3); g.cyl((3, s * 109, z), 1.8, 9, "Iron"); [g.ball((3.9, s * (80 + k * 11), z), .8, "Iron") for k in range(3)]
    g.box((3.6, 3, 92), (1, 22, 4.6), "Iron", .4); g.box((4.6, 6, 92), (1.6, 18, 1.8), "RustSteel", .4); g.cyl((5.6, 12, 92), 1.4, 4, "RustSteel", "X", .4); g.box((3.6, -9, 92), (1, 6, 7), "Iron", .4)
    ring = [(5.4, -9 + 4.5 * math.cos(k * math.tau / 16), 85 + 4.5 * math.sin(k * math.tau / 16)) for k in range(17)]; [rod(g, a, b, .55, "RustSteel", 8) for a, b in zip(ring, ring[1:])]
    hidden_wire(g, close, (5.4, -6, 89)); g.finish()


def real_iron(close):
    g = Group("Gate"); top = lambda y: 152 + 26 * math.cos(y / HALF * math.pi / 2)     # black cast iron, arched to the middle
    for s in (-1, 1):
        for y in (3, 107): g.box((0, s * y, 86 if y > 50 else 90), (4, 4, 160 if y > 50 else 172), "Iron2", .5)
        for z in (12, 62, 128): g.box((0, s * 55, z), (3.4, 104, 3.4), "Iron2", .4)
        ar = [(0, s * (3 + 104 * k / 12), top(3 + 104 * k / 12)) for k in range(13)]; [rod(g, a, b, 1.7, "Iron2", 8) for a, b in zip(ar, ar[1:])]
        for i in range(8):
            y = 13.5 + i * 12.2; t = top(y); rod(g, (0, s * y, 12), (0, s * y, t + 9), .95, "Iron2", 10); g.cyl((0, s * y, t + 14), 2.2, 10, "Iron2", bevel=0, r2=.15, seg=12); g.ball((0, s * y, t + 8.5), 1.8, "Iron2")
            if i < 7: c = [(0, s * (y + 6.1) + 5.0 * math.cos(k * math.tau / 18), 136.8 + 5.0 * math.sin(k * math.tau / 18)) for k in range(19)]; [rod(g, a, b, .6, "Iron2", 6) for a, b in zip(c, c[1:])]
        for sy in (-1, 1):                          # scrolls in the lower panel
            sp = [(0, s * 55 + sy * (24 - 0) + sy * (17 - k * .5) * math.cos(k * .36), 37 + (17 - k * .5) * math.sin(k * .36)) for k in range(30)]; [rod(g, a, b, .8, "Iron2", 6) for a, b in zip(sp, sp[1:])]
        for z in (30, 128): g.cyl((0, s * 110, z), 2.4, 9, "Iron2")
    g.box((1.5, 5, 95), (6, 12, 20), "Iron2", .8); g.cyl((5, 5, 99), 1.6, 3, "Brass", "X", .4); rod(g, (6.5, 5, 99), (6.5, 16, 98), .9, "Brass", 12); g.ball((6.5, 16, 98), 1.2, "Brass"); g.cyl((4.7, 5, 90), 1.1, .6, "Ink", "X", 0)
    hidden_wire(g, close, (6.5, 4, 97)); g.finish()


def real_steel(close):
    g = Group("Gate"); h = 184                   # painted steel double door of an old Korean house
    for s in (-1, 1):
        g.box((0, s * 55.5, 6 + h / 2), (3, 108, h), "GateGreen", .4, 120)
        for y in (4, 107): g.box((2, s * y, 6 + h / 2), (3, 6, h), "GateGreen", .6, 120)
        for z in (9, 66, 128, 187): g.box((2, s * 55.5, z), (3, 100, 6), "GateGreen", .6, 120, "Y")
        g.box((2.2, s * 55.5, 37.5), (2.4, 78, 36), "GateGreen", 1.8, 120); g.box((2.2, s * 55.5, 97), (2.4, 78, 42), "GateGreen", 1.8, 120)
        for i in range(8): y = 14 + i * 11.8; rod(g, (3, s * y, 131), (3, s * y, 184), 1.0, "GateGreen", 10); g.ball((3, s * y, 157), 2.4, "Brass")
        for i in range(9): g.cyl((0, s * (9 + i * 11.6), 196), 1.7, 9, "GateGreen", bevel=0, r2=.2, seg=12)
        g.cyl((4, s * 13, 100), 6.2, 1.6, "Brass", "X", .5); g.ball((5.4, s * 13, 101), 3.3, "Brass")
        ring = [(7.4, s * 13 + 4.8 * math.cos(k * math.tau / 18), 94.5 + 4.8 * math.sin(k * math.tau / 18)) for k in range(19)]; [rod(g, a, b, .65, "Brass", 8) for a, b in zip(ring, ring[1:])]
        for z in (30, 100, 165): g.cyl((1, s * 110, z), 2.0, 11, "GateGreen")
    g.box((3.4, -40, 112), (1, 26, 5), "Ink", .3); g.box((4.2, -40, 114.5), (1.2, 30, 3), "GateGreen", .4); g.box((4, 0, 6 + h / 2), (1, 4, h), "GateGreen", .3, 120)
    hidden_wire(g, close, (7.4, 11, 98)); g.finish()


# ---- hedges: 220 high, 50 thick ----------------------------------------------------------------------------------------
def leaf_patch(name, count, long, wide, deep, wild, seed):
    """A 50 x 50 cm mat of leaves facing +Z (metres, Blender space), used again and again by linked copies."""
    rng = random.Random(seed); V, F, mats = [], [], []; slots = ["LeafDark", "LeafMid", "LeafLight", "LeafDead", "Twig"]
    for _ in range(count):
        d = rng.random(); c = Vector((rng.uniform(-27, 27), rng.uniform(-27, 27), -deep * (1 - d) + rng.uniform(0, 1)))
        out = Vector((rng.gauss(0, .55), rng.gauss(0, .55), 1)).normalized(); a = rng.uniform(0, math.tau); along = Vector((math.cos(a), math.sin(a), 0)); along = (along - out * along.dot(out) + out * rng.uniform(.0, .8 if wild else .5)).normalized()
        side = out.cross(along).normalized(); up = along.cross(side); L = long * rng.uniform(.65, 1.2); W = wide * rng.uniform(.7, 1.15); n = len(V)
        V += [tuple((c + along * (t * L) + side * (s * W) + up * z * W) / 100) for t, s, z in ((0, 0, 0), (.45, .5, .22), (1, 0, 0), (.45, -.5, .22), (.5, 0, 0))]
        F += [(n, n + 4, n + 1), (n + 1, n + 4, n + 2), (n, n + 3, n + 4), (n + 4, n + 3, n + 2)]
        k = 3 if rng.random() < (.03 if wild else .006) else (0 if d < .4 else (2 if rng.random() < .28 else 1)); mats += [k] * 4
    if wild:
        for _ in range(9):               # bare twigs poking out
            c = Vector((rng.uniform(-24, 24), rng.uniform(-24, 24), -4)); e = c + Vector((rng.uniform(-9, 9), rng.uniform(-9, 9), rng.uniform(8, 17))); n = len(V)
            V += [tuple(Vector(q) / 100) for q in (c + Vector((.3, 0, 0)), c + Vector((-.15, .26, 0)), c + Vector((-.15, -.26, 0)), e)]; F += [(n, n + 1, n + 3), (n + 1, n + 2, n + 3), (n + 2, n, n + 3)]; mats += [4] * 3
    me = bpy.data.meshes.new(name); me.from_pydata(V, [], F); [me.materials.append(M(s)) for s in slots]; me.polygons.foreach_set("material_index", mats); return me


def hedge(boxes, wild):
    patches = [leaf_patch("Leaf%d" % i, 1150 if wild else 2300, 6.2 if wild else 3.4, 3.0 if wild else 1.9, 7 if wild else 3.5, wild, 20 + i) for i in range(4)]
    rng = random.Random(9); col = bpy.context.scene.collection; core = Group("Core")
    wob = lambda x, y, z: 6.5 * math.sin(x * .031 + z * .045 + 1.3) * math.cos(y * .027 - z * .02) + 4.5 * math.sin(y * .071 + x * .06 + z * .053)

    def put(c, n):
        """c on the face, n outward (Unreal cm)."""
        c, n = Vector(c), Vector(n)
        if wild: c = c + n * (wob(*c) + rng.uniform(-3, 4)) * (1.0 if n.z == 0 else 1.7); n = (n + Vector((rng.gauss(0, .16), rng.gauss(0, .16), rng.gauss(0, .16)))).normalized()
        else: c = c + n * rng.uniform(-1.2, 1.2) + Vector([0 if n[k] else rng.uniform(-3, 3) for k in range(3)])
        o = bpy.data.objects.new("P", patches[rng.randrange(4)]); nb = Vector((n.x, -n.y, n.z)); q = nb.to_track_quat("Z", "Y").to_matrix().to_4x4()
        s = rng.uniform(1.0, 1.25) if wild else 1.0; o.matrix_world = Matrix.Translation(ue(*c)) @ q @ Matrix.Rotation(rng.choice((0, 1, 2, 3)) * math.pi / 2 + (rng.uniform(-.4, .4) if wild else 0), 4, "Z") @ Matrix.Scale(s, 4); col.objects.link(o)
    H = 220
    for (x0, x1, y0, y1) in boxes:
        i = 7 if wild else 2.5; core.box(((x0 + x1) / 2, (y0 + y1) / 2, (H - i) / 2), (x1 - x0 - 2 * i, y1 - y0 - 2 * i, H - i), "HedgeCore", 0)
        span = lambda a, b: [a + (k + .5) * (b - a) / max(1, round((b - a) / 48)) for k in range(max(1, round((b - a) / 48)))]
        for z in span(0, H):
            for y in span(y0, y1): put((x0, y, z), (-1, 0, 0)); put((x1, y, z), (1, 0, 0))
            for x in span(x0, x1): put((x, y0, z), (0, -1, 0)); put((x, y1, z), (0, 1, 0))
        for x in span(x0, x1):
            for y in span(y0, y1): put((x, y, H), (0, 0, 1))
    if wild:                    # shoots above the top, and trailing strands down the sides
        shoot = Group("Shoots")
        for (x0, x1, y0, y1) in boxes:
            for _ in range(int(((x1 - x0) + (y1 - y0)) / 16)):
                p = Vector((rng.uniform(x0, x1), rng.uniform(y0, y1), H - 4)); lean = Vector((rng.uniform(-9, 9), rng.uniform(-9, 9), rng.uniform(22, 60))); rod(shoot, p, p + lean, .45, "Twig", 5)
                for k in range(3, 9):
                    c = p + lean * (k / 8); a = rng.uniform(0, math.tau); L, W = 7.5, 3.2; d = Vector((math.cos(a), math.sin(a), .45)) * L; s = Vector((-math.sin(a), math.cos(a), 0)) * W / 2
                    bm = bmesh.new(); v = [bm.verts.new(q) for q in (c, c + d * .45 + s, c + d, c + d * .45 - s)]; bm.faces.new(v); shoot._add(bm, "LeafLight" if k > 5 else "LeafMid", 0, 40, "Z", False)
        shoot.finish()
    core.finish()


def maze_boxes():
    """Part of a 3 x 9 maze: the walls that the two pictures see."""
    f, c, t = -32.5, 246.0, 25.0; xs = [-640.0, -437.5, -235.0, f]; h = c / 2; out = []
    across = lambda x, a, b: out.append((x - t, x + t, min(a, b) - t, max(a, b) + t))
    along = lambda y, a, b: out.append((min(a, b) + t, max(a, b) - t, y - t, y + t))
    across(xs[3], h, h + c * 3); across(xs[3], -h, -h - c * 3)
    across(xs[2], -h, h + c); across(xs[2], h + c * 2, h + c * 3); across(xs[2], -h - c, -h - c * 3)
    across(xs[1], h, h + c * 3); across(xs[1], -h - c * 2, -h + 0)
    along(h + c * 3, xs[2], xs[3]); along(h + c, xs[1], xs[2]); along(-h - c * 2, xs[2], xs[3]); along(-h, xs[1], xs[2]); along(h + c * 3, xs[0], xs[1]); across(xs[0], h, h + c * 3); across(xs[0], -h, -h - c * 3)
    return out


# ---- motion light over the front door; origin: the middle of the house front wall -----------------------------------------
def light_twin(on):
    g = Group("Lamp"); z = 290; b = "Bulb" if on else "LampBody"
    g.cyl((2.5, 0, z), 8, 5, "LampBody", "X", 0); aims = []
    for s in (-1, 1):
        a, d = Vector((8, s * 5, z)), Vector((.70, s * .42, -.57)).normalized(); k = a + Vector((7, s * 9, 3)); rod(g, a, k, 1.6, "LampBody", 14); g.ball(k, 2.8, "LampBody")
        bm = bmesh.new(); bmesh.ops.create_cone(bm, cap_ends=True, segments=36, radius1=8.2, radius2=5.2, depth=17); bm.transform(Matrix.Translation(k + d * 7) @ (-d).to_track_quat("Z", "Y").to_matrix().to_4x4()); g._add(bm, "LampBody", 0, 40, "Z", True)
        bm = bmesh.new(); bmesh.ops.create_cone(bm, cap_ends=True, segments=36, radius1=7.0, radius2=7.0, depth=1.2); bm.transform(Matrix.Translation(k + d * 15.6) @ d.to_track_quat("Z", "Y").to_matrix().to_4x4()); g._add(bm, b, 0, 40, "Z", True); aims.append((k + d * 20, d))
    g.box((9, 0, z - 13), (9, 8, 10), "LampBody", 1.6); rod(g, (6, 0, z - 9), (6, 0, z - 4), 1.8, "LampBody", 12); g.ball((13, 0, z - 14), 4.2, "PlateWhite"); g.cyl((14.5, 0, z - 9), .7, 1, "LampRed", "X", .1, seg=10)
    g.finish(); return aims


def light_barn(on):
    g = Group("Lamp"); z = 296
    g.cyl((2, 0, z), 7.5, 4, "Iron", "X", 0); pts = [(4, 0, z), (16, 0, z + 9), (29, 0, z + 13), (40, 0, z + 8), (43, 0, z - 2)]
    for a, b in zip(pts, pts[1:]): rod(g, a, b, 1.5, "Iron", 12); g.ball(b, 1.5, "Iron")
    prof = [(4.0, 0), (4.6, -6), (9, -11), (20, -17), (22.5, -20.5)]; N = 40; bm = bmesh.new()    # enamel shade
    rows = [[bm.verts.new((43 + r * math.cos(i * math.tau / N), r * math.sin(i * math.tau / N), z - 2 + dz)) for i in range(N)] for r, dz in prof] + [[bm.verts.new((43 + (r - .8) * math.cos(i * math.tau / N), (r - .8) * math.sin(i * math.tau / N), z - 2.6 + dz)) for i in range(N)] for r, dz in reversed(prof)]
    for a, b in zip(rows, rows[1:]):
        for i in range(N): bm.faces.new((a[i], a[(i + 1) % N], b[(i + 1) % N], b[i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces); g._add(bm, "Enamel", 0, 50, "Z", True)
    rim = [(43 + 22.4 * math.cos(i * math.tau / 36), 22.4 * math.sin(i * math.tau / 36), z - 22.6) for i in range(37)]
    for a, b in zip(rim, rim[1:]): rod(g, a, b, .8, "RustPipe", 6)
    g.ball((43, 0, z - 19), 6.0, "Bulb" if on else "LampBody", 1.2)
    for k in range(6):
        a = k * math.pi / 3; ring = [(43 + r * math.cos(a), r * math.sin(a), z + dz) for r, dz in ((8, -14), (8.6, -22), (5.5, -28), (0, -30))]
        for p, q in zip(ring, ring[1:]): rod(g, p, q, .35, "Iron", 6)
    g.box((5, 13, z - 24), (8, 9, 12), "LampBody", 1.4); g.ball((9.4, 13, z - 26), 3.6, "PlateWhite"); g.box((5, 13, z - 19), (8.6, 9.6, 2.6), "Tape", .3, rot=(4, 0, 0)); g.cyl((9.4, 13, z - 20.6), .6, 1, "LampRed", "X", .1, seg=10)      # taped-on sensor
    cable = [(2, 6, z), (2, 11, z - 5), (3, 15, z - 11), (3, 13, z - 18)]
    for a, b in zip(cable, cable[1:]): rod(g, a, b, .6, "Black", 8); g.ball(b, .6, "Black")
    g.finish(); return [(Vector((43, 0, z - 27)), Vector((.25, 0, -1)))]


def sensor_only(on):
    """No lamp at all (진우 2026-12-26): a small motion sensor above the door."""
    g = Group("Sensor"); z = 262
    g.box((1.2, 0, z), (2.4, 8, 12), "LampBody", .8); g.cyl((3.5, 0, z + 1), 1.8, 3, "LampBody", "X", .3); g.box((6.6, 0, z), (5.4, 7.4, 10), "LampBody", 1.6); g.ball((8.6, 0, z - 1.4), 3.0, "PlateWhite", .95); g.cyl((9.3, 0, z + 3.6), .5, .6, "LampRed" if on else "Ink", "X", 0, seg=12)
    pts = [(1, 3, z + 6), (1, 3, z + 18), (1, 9, z + 22), (1, 60, z + 22)]
    for a, b in zip(pts, pts[1:]): rod(g, a, b, .45, "LampBody", 8)
    g.finish(); return []


def house(door_hidden):
    soil = material("Lawn", "forest_leaves_02", (0.45, 0.75, 0.3), metal=0.0, bright=0.8); bpy.ops.mesh.primitive_plane_add(size=60); pl = bpy.context.object; pl.data.materials.append(soil)
    for l in pl.data.uv_layers[0].data: l.uv = l.uv * 30
    g = Group("House"); g.box((-20, 0, 300), (40, 1000, 600), "WallTan", 0); g.box((100, 0, 7.5), (200, 300, 15), "PathTan", .5, 220); g.box((500, 0, 1), (600, 150, 4), "PathTan", .5, 220)
    if not door_hidden: g.box((4, 0, 125), (8, 120, 220), "DoorBrown", .5)
    if door_hidden: g.box((4, 350, 125), (8, 120, 220), "DoorBrown", .5); g.box((60, 350, 7.5), (120, 160, 15), "PathTan", .5, 220)
    g.finish()
    P.grass(640, lambda x, y: x < 12 or abs(y) < 80 or (x < 205 and abs(y) < 155) or (door_hidden and x < 125 and abs(y - 350) < 85), 60000, 30)


# ---- export for the game ---------------------------------------------------------------------------------------------
def gate_leaf(s):
    """One leaf of real_white, pivot on its hinge at the ground: s = -1 (hinge at -Y) or 1. The latch bar rides on the +Y leaf."""
    g = Group("SM_GardenGate_%s" % ("Right" if s > 0 else "Left"), (0, s * HALF, 0)); H = lambda y: 128 + 26 * (abs(y) / HALF) ** 2; o = lambda x, y, z: (x, y - s * HALF, z)
    for i in range(7):
        y = s * (8 + i * 15.6); h = H(y); g.outline([(-5.4, 5), (5.4, 5), (5.4, h - 7), (0, h), (-5.4, h - 7)], 3, "GateWhite", o(1.5, y, 0), "YZ", .5)
    for z in (32, 104): g.box(o(-1.6, s * 54, z), (3.6, 106, 9), "GateWhite", .5)
    g.box(o(-1.4, s * 54, 68), (3.0, 118, 8), "GateWhite", .4, rot=(math.degrees(math.atan2(72, 100)) * s, 0, 0))
    for z in (32, 104):
        g.box(o(3.4, s * 92, z), (.8, 34, 4), "Iron", .3); g.cyl(o(3, s * 109, z), 1.8, 9, "Iron")
        for k in range(3): g.ball(o(3.9, s * (80 + k * 11), z), .8, "Iron")
    for x in (3.6, -4.2):               # the same latch on both faces
        out = 1 if x > 0 else -1
        if s > 0: g.box(o(x, 3 + 5, 92), (1, 14, 4.6), "Iron", .4); g.box(o(x + out, 6, 92), (1.6, 18, 1.8), "RustSteel", .4); g.cyl(o(x + 2 * out, 12, 92), 1.4, 4, "RustSteel", "X", .4)
        else:
            g.box(o(x, -9, 92), (1, 6, 7), "Iron", .4); ring = [o(x + 1.8 * out, -9 + 4.5 * math.cos(k * math.tau / 20), 85 + 4.5 * math.sin(k * math.tau / 20)) for k in range(21)]
            for a, b in zip(ring, ring[1:]): rod(g, a, b, .55, "RustSteel", 8)
    return g


def gate_spark():
    """Tiny arcs around the latch (pivot: the latch, on the fence line)."""
    g = Group("SM_GateSpark"); rng = random.Random(3)
    for side in (1, -1):
        for _ in range(4):
            p = Vector((side * 5, rng.uniform(-3, 3), rng.uniform(-2, 2)))
            for _ in range(4): q = p + Vector((side * rng.uniform(0, 1.4), rng.uniform(-2.6, 2.6), rng.uniform(-3, 2))); rod(g, p, q, .1, "Spark", 4); p = q
    return g


def sensor_mesh():
    """Pivot on the wall, X out of it."""
    g = Group("SM_MotionSensor")
    g.box((1.2, 0, 0), (2.4, 8, 12), "SensorBody", .8); g.cyl((3.5, 0, 1), 1.8, 3, "SensorBody", "X", .3); g.box((6.6, 0, 0), (5.4, 7.4, 10), "SensorBody", 1.6); g.ball((8.6, 0, -1.4), 3.0, "PlateWhite", .95); g.cyl((9.4, 0, 3.6), .6, .8, "SensorLed", "X", 0, seg=12)
    pts = [(1, 3, 6), (1, 3, 18), (1, 9, 22), (1, 60, 22)]
    for a, b in zip(pts, pts[1:]): rod(g, a, b, .45, "SensorBody", 8)
    return g


def hedge_segment(name, seed):
    """100 cm of overgrown hedge along Y, 50 thick, 220 high, pivot in the middle on the ground. Real leaves (Nanite), one slot.
    UV0: u picks the colour ((k + .5) / 8: dark, mid, light, dead, twig, core), v = brightness. The wobble is the same at both ends so any two segments meet."""
    rng = random.Random(seed); V, F, UV = [], [], []; L, W2, H = 100.0, 25.0, 220.0; ph = [rng.uniform(0, math.tau) for _ in range(4)]

    def face(pts, k, v=None):
        n = len(V); V.extend(ue(*q) for q in pts); F.append(tuple(range(n, n + len(pts)))); UV.extend([((k + .5) / 8, rng.random() if v is None else v)] * len(pts))

    def wob(y, z, side):
        t = (y / L + .5) * math.tau; own = math.sin(math.pi * (y / L + .5)) ** 2
        return 3.0 * math.sin(t + z * .021 + side) + own * (6.0 * math.sin(z * .043 + ph[0] + side * 2) * math.cos(t * .5 + ph[1]) + 4.0 * math.sin(z * .085 + t + ph[2]))

    def leaf(c, n, k=None, size=1.0):
        n = (n + Vector((rng.gauss(0, .55), rng.gauss(0, .55), rng.gauss(0, .55)))).normalized(); a = Vector((rng.gauss(0, 1), rng.gauss(0, 1), rng.gauss(0, 1) - .25)); a = (a - n * a.dot(n)).normalized(); a = (a + n * rng.uniform(0, .7)).normalized()
        s = n.cross(a).normalized(); up = a.cross(s); ln, wd = 6.2 * size * rng.uniform(.65, 1.2), 3.1 * size * rng.uniform(.7, 1.15); tip, m = c + a * ln, c + a * ln * .45 + up * wd * .2
        k = (3 if rng.random() < .03 else 2 if rng.random() < .27 else 1) if k is None else k; v = rng.random(); face((c, m + s * wd / 2, tip), k, v); face((c, tip, m - s * wd / 2), k, v)

    def cover(point, normal, count):
        for _ in range(count):
            d = rng.random(); c, n = point(rng.random(), rng.random()), Vector(normal); leaf(c - n * 7 * (1 - d), n, 0 if d < .38 else None)
    for side in (-1, 1): cover(lambda a, b: Vector((side * (W2 + wob((a - .5) * L, b * H, side)), (a - .5) * L, 2 + b * (H - 2))), (side, 0, .15), 7600)
    cover(lambda a, b: Vector(((a - .5) * 2 * (W2 + 2), (b - .5) * L, H + 1.4 * wob((b - .5) * L, 0, a * 2))), (0, 0, 1), 1900)
    for e in (-1, 1): cover(lambda a, b: Vector(((a - .5) * 2 * W2, e * (L / 2 - 1), 2 + b * (H - 4))), (0, e, .15), 2600)
    x, y, z = W2 - 9, L / 2 - 6, H - 9; c = [(sx * x, sy * y, zz) for zz in (0, z) for sx, sy in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    for q in ((0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)): face([c[i] for i in q], 5, .5)

    def twig(a, b, r):
        d = (b - a).normalized(); s = d.orthogonal().normalized(); t = d.cross(s); v = rng.random(); q = [a + (s * math.cos(k * math.tau / 3) + t * math.sin(k * math.tau / 3)) * r for k in range(3)]
        for k in range(3): face((q[k], q[(k + 1) % 3], b), 4, v)
    for _ in range(26):
        side = rng.choice((-1, 1)); yy, zz = rng.uniform(-45, 45), rng.uniform(10, 205); a = Vector((side * (W2 - 6), yy, zz)); twig(a, a + Vector((side * rng.uniform(12, 24), rng.uniform(-10, 10), rng.uniform(-3, 14))), .4)
    for _ in range(5):
        a = Vector((rng.uniform(-18, 18), rng.uniform(-44, 44), H - 6)); d = Vector((rng.uniform(-9, 9), rng.uniform(-9, 9), rng.uniform(22, 58))); twig(a, a + d, .55)
        for k in range(3, 9): leaf(a + d * (k / 8), Vector((rng.gauss(0, 1), rng.gauss(0, 1), 1)).normalized(), 2 if k > 5 else 1, 1.1)
    me = bpy.data.meshes.new(name); me.from_pydata(V, [], F); uv = me.uv_layers.new(name="UVMap"); uv.data.foreach_set("uv", [f for t in UV for f in t]); m = bpy.data.materials.get("HedgeLeaf") or bpy.data.materials.new("HedgeLeaf"); me.materials.append(m); me.update()
    ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob); return ob


def export(folder):
    os.makedirs(folder, exist_ok=True)
    MORE.update({"GateWhite": MORE["White"], "SensorBody": MORE["LampBody"], "SensorLed": lambda: _base("LampRed")})
    for new in ("GateWhite", "SensorBody", "SensorLed"): m = MORE[new](); c = m.copy(); c.name = new; MORE[new] = lambda c=c: c      # the slot names the game looks for
    P.COLLISION.update({"SM_GardenGate_Left": [((0, 54, 75), (8, 108, 146))], "SM_GardenGate_Right": [((0, -54, 75), (8, 108, 146))]})
    for g in (gate_leaf(-1), gate_leaf(1), gate_spark(), sensor_mesh()):
        ob = g.finish(); ob.location = (0, 0, 0); P.write_fbx(ob, g.name, folder)
    for i in range(3): P.write_fbx(hedge_segment("SM_Hedge_%d" % i, 30 + i), "SM_Hedge_%d" % i, folder)


# ---- pictures --------------------------------------------------------------------------------------------------------
def shot(name, folder, quick):
    bpy.ops.wm.read_factory_settings(use_empty=True); scene = bpy.context.scene; what, kind, view = name.split("_"); B = kind == "B"; REAL = {"white": real_white, "iron": real_iron, "steel": real_steel}; close = view != "front"
    exposure = -.15
    if what == "real":        # front: quiet; close: the latch at the moment the current shows
        yard(); REAL[kind](close); eye, at, fov = ((78, 40, 142), (0, 0, 96), 52) if close else ((330, 120, 165), (0, 0, 118), 62); aim = Vector(at)
    elif what in ("gate", "fence"):
        yard()
        if what == "gate": (gate_wood if B else gate_steel)(); eye, at, fov = ((-265, -70, 165), (-14, 74, 92), 62) if close else ((330, -190, 165), (0, 20, 122), 66)
        else: (fence_mesh if B else fence_farm)(close); eye, at, fov = ((160, -205, 165), (8, -78, 122), 54) if close else ((330, 150, 165), (0, -10, 112), 66)
        aim = Vector(at)
    elif what == "maze":
        yard(path_from=0, grass_to=-20); hedge(maze_boxes(), B); eye, at, fov = ((-128, 70, 165), (-140, 700, 140), 74) if close else ((345, -170, 165), (-60, 25, 150), 68); aim = Vector(at) if not close else Vector((-140, 420, 110))
    else:
        on = not close; house(on); aims = (sensor_only if kind == "C" else light_barn if B else light_twin)(on or kind == "C"); eye, at, fov = ((74, 40, 222), (6, 2, 262), 40) if close and kind == "C" else ((118, 72, 226), (20, 2, 287), 40) if close else ((640, -120, 165), (0, 120, 205), 68); aim = Vector(at)
        if on:
            for p, d in aims: light("SPOT", tuple(p), 320 if not B else 800, (1, .86, .62), target=tuple(p + d * 100), angle=112 if not B else 150)
    look(eye, at, fov); e = Vector(eye); d = (aim - e).length / 100
    w = scene.world = bpy.data.worlds.new("W"); w.use_nodes = True; nt = w.node_tree; bg = nt.nodes["Background"]
    co = nt.nodes.new("ShaderNodeTexCoord"); sep = nt.nodes.new("ShaderNodeSeparateXYZ"); cr = nt.nodes.new("ShaderNodeValToRGB"); nt.links.new(co.outputs["Generated"], sep.inputs[0]); nt.links.new(sep.outputs[2], cr.inputs[0]); nt.links.new(cr.outputs[0], bg.inputs[0])
    cr.color_ramp.elements[0].color = (0.30, 0.20, 0.26, 1); cr.color_ramp.elements[1].color = (0.05, 0.08, 0.20, 1); cr.color_ramp.elements[1].position = 0.45; bg.inputs[1].default_value = 0.5
    light("SPOT", (e[0], e[1] - 18, e[2] + 14), (9 if what == "light" and not close else 34) * d * d, (1, .94, .84), target=tuple(aim), angle=80)          # the player's own light
    if what != "light":
        light("AREA", (620, 520, 470), 620, (1, .55, .22), .8, (0, 0, 100)); light("AREA", (HOUSE_FRONT + 60, 0, 300), 110, (1, .72, .4), .3, (HOUSE_FRONT + 200, 0, 0))
        if what == "fence": light("POINT", (44, -HALF - 7, 168), 2.2, (1, .05, .02) if close else (.05, 1, .15))
        if what == "gate": light("POINT", (12, 90, 171 if not B else 140), 1.6, (1, .05, .02)); light("POINT", (-20, 150, 72), 2.0, (1, .4, .05))
    else: light("AREA", (900, 600, 470), 420, (1, .55, .22), .8, (0, 0, 200))
    c = scene.cycles; scene.render.engine = "CYCLES"; c.samples = 14 if quick else 28; c.use_denoising = True; c.device = "CPU"; c.max_bounces = 5
    scene.render.threads_mode = "FIXED"; scene.render.threads = 4; scene.render.resolution_x, scene.render.resolution_y = (480, 270) if quick else (960, 540)
    scene.view_settings.view_transform = "AgX"; scene.view_settings.look = "AgX - Medium High Contrast"; scene.view_settings.exposure = exposure
    scene.render.filepath = os.path.join(folder, name + ".png"); bpy.ops.render.render(write_still=True); print("SHOT", name, flush=True)


if __name__ == "__main__":
    ap = argparse.ArgumentParser(); ap.add_argument("--out"); ap.add_argument("--shots", default=""); ap.add_argument("--export"); ap.add_argument("--quick", action="store_true")
    a = ap.parse_args(sys.argv[sys.argv.index("--") + 1:])
    if a.export: bpy.ops.wm.read_factory_settings(use_empty=True); export(a.export)
    for n in filter(None, a.shots.split(",")): shot(n, a.out, a.quick)
