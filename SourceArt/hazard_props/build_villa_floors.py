"""
Villa corridor floors (2026-12-27, 진우: "방해 요소들 실제같게 만들기", third look group): cracked, collapsed and wet floor.
Concept pictures in a corridor with the game's sizes. Helpers and textures come from build_yard_props.py.

    D:\\Blender\\blender.exe -b --factory-startup -P build_villa_floors.py -- --out <folder> --shots crack_A_front,... [--quick]
    D:\\Blender\\blender.exe -b --factory-startup -P build_villa_floors.py -- --export SourceArt/hazard_props/output

진우 chose: cracked B (made sharper and more natural), collapsed A, wet A.

Shots: crack|hole|wet _ A|B _ front|close; crack _ B2|B3 for levels 2 and 3.
  crack  A carpet torn away from cracked concrete / B whole carpet over a broken, leaning slab
  hole   A broken concrete, bent bars, darkness below / B snapped wooden floor, the corridor below shows
  wet    A leak from the ceiling, soaked carpet with puddles / B a sheet of standing water
Origin: start of the stretch in the middle of the corridor on the floor, +X along the corridor (as FVillaHazardEntry::StartX).
"""
import argparse
import math
import os
import random
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Matrix, Vector, noise

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_yard_props as P
from build_yard_props import Group, light, look, material, ue
import build_yard_gates as G   # adds its slots to P.M; rod()
from build_yard_gates import rod

W, H, SLAB = 600.0, 300.0, 20.0                                   # corridor width, height, floor thickness (cm)
LENGTH = {"crack": 340.0, "hole": 900.0, "wet": 300.0}            # level 1 stretch lengths
CARPET, WALL = (0.36, 0.065, 0.03), (0.60, 0.42, 0.15)            # the game's plain colours

_M = P.M
MINE = {
    "Carpet": lambda: carpet("Carpet"),
    "CarpetBack": lambda: material("CarpetBack", None, (0.30, 0.22, 0.13), rough=1.0, metal=0.0),
    "Wall": lambda: material("Wall", None, WALL, rough=0.8, metal=0.0),
    "Ceiling": lambda: material("Ceiling", None, (0.55, 0.42, 0.22), rough=0.9, metal=0.0),
    "Cracked": lambda: material("Cracked", "cracked_concrete", (1.0, 0.98, 0.95), bright=1.25, metal=0.0),
    "Concrete": lambda: material("Concrete", "cracked_concrete", (1.0, 1.0, 1.0), bright=1.0, metal=0.0, rough=0.95),
    "Fiber": lambda: material("Fiber", None, CARPET, rough=1.0, metal=0.0),
    "Dark": lambda: material("Dark", None, (0.0, 0.0, 0.0), rough=1.0, metal=0.0),
    "Rebar": lambda: material("Rebar", "rusty_metal_02", (0.42, 0.26, 0.17), metal=0.4, rough=0.7),
    "Joist": lambda: material("Joist", "weathered_planks", (1.0, 0.78, 0.55), bright=1.2, metal=0.0),
    "Board": lambda: material("Board", "weathered_planks", (1.0, 0.82, 0.58), bright=2.0, metal=0.0),
    "Splinter": lambda: material("Splinter", None, (0.30, 0.20, 0.11), rough=0.9, metal=0.0),
    "Lamp": lambda: material("Lamp", None, (0.9, 0.85, 0.7), rough=0.4, metal=0.0, emit=(1.0, 0.78, 0.45)),
    "Water": lambda: material("Water", None, (0.8, 0.9, 1.0), rough=0.02, metal=0.0),
    "PitWall": lambda: pit_wall(),
    "Between": lambda: material("Between", "cracked_concrete", (0.55, 0.47, 0.38), bright=.55, metal=0.0, rough=1.0),
}
P.M = lambda slot: MINE[slot]() if slot in MINE else _M(slot)


def _nodes(name, rough):
    mat = bpy.data.materials.get(name)
    if mat:
        return mat, None, None
    mat = bpy.data.materials.new(name); mat.use_nodes = True; nt = mat.node_tree; b = nt.nodes["Principled BSDF"]; b.inputs["Roughness"].default_value = rough
    return mat, nt, b


def _noise(nt, scale, detail=3.0):
    co = nt.nodes.new("ShaderNodeNewGeometry"); n = nt.nodes.new("ShaderNodeTexNoise"); n.inputs["Scale"].default_value = scale; n.inputs["Detail"].default_value = detail
    nt.links.new(co.outputs["Position"], n.inputs["Vector"]); return n.outputs[0]


def _math(nt, op, a, b, clamp=False):
    m = nt.nodes.new("ShaderNodeMath"); m.operation = op; m.use_clamp = clamp
    for i, v in enumerate((a, b)):
        if isinstance(v, (int, float)): m.inputs[i].default_value = v
        else: nt.links.new(v, m.inputs[i])
    return m.outputs[0]


def _pile(nt, b, base, strength):
    """Short pile: a fine height and a little uneven colour."""
    fine = _noise(nt, 260, 2); wide = _noise(nt, 3.5, 3)
    ramp = nt.nodes.new("ShaderNodeMix"); ramp.data_type = "RGBA"; ramp.inputs[6].default_value = (*[c * .78 for c in base], 1); ramp.inputs[7].default_value = (*[min(1, c * 1.18) for c in base], 1); nt.links.new(wide, ramp.inputs[0])
    bump = nt.nodes.new("ShaderNodeBump"); bump.inputs["Strength"].default_value = strength; bump.inputs["Distance"].default_value = .004; nt.links.new(fine, bump.inputs["Height"])
    return ramp.outputs[2], bump


def carpet(name):
    mat, nt, b = _nodes(name, 0.95)
    if nt:
        col, bump = _pile(nt, b, CARPET, .5); nt.links.new(col, b.inputs["Base Color"]); nt.links.new(bump.outputs[0], b.inputs["Normal"])
    return mat


def wet_carpet(sheet, length):
    """Soaked carpet. wet = how dark, pool = where water stands (mirror smooth). sheet: water almost everywhere."""
    mat, nt, b = _nodes("Wet", 0.95); col, bump = _pile(nt, b, CARPET, .5)
    geo = nt.nodes.new("ShaderNodeNewGeometry"); sep = nt.nodes.new("ShaderNodeSeparateXYZ"); nt.links.new(geo.outputs["Position"], sep.inputs[0])
    mid = length / 200.0
    edge = _math(nt, "SUBTRACT", mid, _math(nt, "ABSOLUTE", _math(nt, "SUBTRACT", sep.outputs[0], mid), 0))      # m to the nearer end of the stretch
    side = _math(nt, "SUBTRACT", W / 200, _math(nt, "ABSOLUTE", sep.outputs[1], 0))                              # m to the nearer wall
    rag = _math(nt, "SUBTRACT", _noise(nt, 1.7, 5), .5)
    near = _math(nt, "MINIMUM", edge, _math(nt, "ADD", side, .25))
    wet = _math(nt, "MULTIPLY", _math(nt, "ADD", near, _math(nt, "MULTIPLY", rag, 1.3)), 7.0, True)
    if sheet: pool = _math(nt, "MULTIPLY", _math(nt, "ADD", _math(nt, "SUBTRACT", near, .22), _math(nt, "MULTIPLY", rag, 1.5)), 14.0, True)
    else: pool = _math(nt, "MULTIPLY", _math(nt, "MULTIPLY", _math(nt, "SUBTRACT", _noise(nt, .95, 2), .49), 90.0, True), _math(nt, "MULTIPLY", _math(nt, "SUBTRACT", near, .3), 6.0, True))
    def mix(fac, a, c):
        m = nt.nodes.new("ShaderNodeMix"); m.data_type = "RGBA"; nt.links.new(fac, m.inputs[0])
        if isinstance(a, tuple): m.inputs[6].default_value = a
        else: nt.links.new(a, m.inputs[6])
        m.inputs[7].default_value = c; return m.outputs[2]
    nt.links.new(mix(pool, mix(wet, col, (0.115, 0.016, 0.008, 1) if sheet else (0.085, 0.013, 0.007, 1)), (0.045, 0.012, 0.008, 1) if sheet else (0.075, 0.013, 0.008, 1)), b.inputs["Base Color"])
    nt.links.new(_math(nt, "SUBTRACT", _math(nt, "SUBTRACT", .95, _math(nt, "MULTIPLY", wet, .42 if sheet else .16)), _math(nt, "MULTIPLY", pool, .50 if sheet else .76), True), b.inputs["Roughness"])
    nt.links.new(_math(nt, "ADD", .04, _math(nt, "MULTIPLY", pool, .75)), b.inputs["Specular IOR Level"])      # only standing water shines
    nt.links.new(_math(nt, "MULTIPLY", _math(nt, "SUBTRACT", 1.0, pool), .5), bump.inputs["Strength"]); nt.links.new(bump.outputs[0], b.inputs["Normal"])
    return mat


def pit_wall():
    """Concrete that sinks into black about two metres down."""
    mat, nt, b = _nodes("PitWall", 1.0)
    if nt:
        geo = nt.nodes.new("ShaderNodeNewGeometry"); sep = nt.nodes.new("ShaderNodeSeparateXYZ"); nt.links.new(geo.outputs["Position"], sep.inputs[0])
        f = _math(nt, "ADD", _math(nt, "MULTIPLY", sep.outputs[2], .62), 1.0, True); f = _math(nt, "MULTIPLY", f, f); f = _math(nt, "MULTIPLY", f, _math(nt, "ADD", _noise(nt, 3, 5), .3))
        m = nt.nodes.new("ShaderNodeMix"); m.data_type = "RGBA"; m.inputs[6].default_value = (0, 0, 0, 1); m.inputs[7].default_value = (0.17, 0.145, 0.115, 1); nt.links.new(f, m.inputs[0]); nt.links.new(m.outputs[2], b.inputs["Base Color"]); b.inputs["Specular IOR Level"].default_value = 0
    return mat


def surface(name, points, faces, slot, smooth=True, solid=0.0, uvs=None):
    """A mesh from UE cm points; solid = thickness given by a modifier."""
    me = bpy.data.meshes.new(name); me.from_pydata([ue(*p) for p in points], [], faces); me.update(); uv = me.uv_layers.new(name="UVMap")
    for l in me.loops:
        p = points[l.vertex_index]; uv.data[l.index].uv = uvs[l.vertex_index] if uvs else (p[0] / 230.0, p[1] / 230.0)
    bm = bmesh.new(); bm.from_mesh(me); bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    if sum(f.normal.z * f.calc_area() for f in bm.faces) < 0: bmesh.ops.reverse_faces(bm, faces=bm.faces)
    bm.to_mesh(me); bm.free()
    for f in me.polygons: f.use_smooth = smooth
    me.materials.append(slot if not isinstance(slot, str) else P.M(slot)); ob = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(ob)
    if solid: m = ob.modifiers.new("S", "SOLIDIFY"); m.thickness = solid / 100; m.offset = -1
    return ob


def n1(x, y=0.0, z=0.0):
    return noise.noise(Vector((x, y, z)))


# ---- corridor -------------------------------------------------------------------------------------------------------
def corridor(length, z=0.0, back=520.0, ahead=1100.0, floor=True, dim=1.0, gap=0.0, bare=None):
    g = Group("Corridor"); x0, x1 = -back, length + ahead; mid, full = (x0 + x1) / 2, x1 - x0
    for s in (-1, 1): g.box((mid, s * (W / 2 + 5), z + H / 2 - 10), (full, 10, H + 20), "Wall", 0)
    g.box((x1 + 5, 0, z + H / 2), (10, W, H), "Wall", 0)
    if z == 0: g.box((mid, 0, H + 5), (full, W, 10), "Ceiling", 0)
    if floor:
        for a, b in ((x0, -gap), (length + gap, x1)): g.box(((a + b) / 2, 0, z - SLAB / 2), (b - a, W, SLAB), "Carpet", 0)
    for i in range(6):
        x = -260 + i * 420
        if x < x1 - 60:
            if bare is None or not bare[0] < x < bare[1]: g.cyl((x, 0, z + H - 4), 24, 8, "Lamp", "Z", 1.5)
            light("AREA", (x, 0, z + H - 12), 46 * dim, (1, .80, .50), .5, (x, 0, z))
    g.finish()


# ---- cracked floor --------------------------------------------------------------------------------------------------
def crack_lines(seed, count, length, wide, z, reach=.40):
    """Branching hairline cracks: jagged black slivers, widest in the middle."""
    rng = random.Random(seed)
    def run(p, a, steps, w0):
        pts = [Vector(p)]
        for _ in range(steps):
            t = a + rng.uniform(-.8, .8); pts.append(pts[-1] + Vector((math.cos(t), math.sin(t))) * rng.uniform(5, 26))
            if rng.random() < .22 and w0 > 1.2 and steps > 5: run(pts[-1], a + rng.choice((-1, 1)) * rng.uniform(.6, 1.2), steps // 2, w0 * .55)
        pts = [q for q in pts if 6 < q.x < length - 6 and abs(q.y) < W / 2 - 8]; n = len(pts)
        if n < 4: return
        v, f = [], []
        for i, q in enumerate(pts):
            d = (pts[min(i + 1, n - 1)] - pts[max(i - 1, 0)]).normalized(); s = Vector((-d.y, d.x)); k = w0 * math.sin(math.pi * i / (n - 1)) * rng.uniform(.6, 1.3) + .12
            v += [(q.x + s.x * k, q.y + s.y * k, z(q.x, q.y)), (q.x - s.x * k, q.y - s.y * k, z(q.x, q.y))]
            if i: f.append((2 * i - 2, 2 * i - 1, 2 * i + 1, 2 * i))
        surface("Crack", v, f, "Dark", False)
    for _ in range(count): run((length / 2 + rng.uniform(-.2, .2) * length, rng.uniform(-reach, reach) * W), rng.uniform(0, 6.28), 14, wide)


def crack_a():
    L = LENGTH["crack"]
    surface("Bare", [(0, -W / 2, -2.2), (L, -W / 2, -2.2), (L, W / 2, -2.2), (0, W / 2, -2.2)], [(0, 1, 2, 3)], "Cracked", False)
    crack_lines(5, 2, L, 1.7, lambda x, y: -2.0, .2)
    n = 220; rows = [[] for _ in range(6)]; cx, cy = L / 2, 10
    for i in range(n):
        a = 2 * math.pi * i / n; c, s = math.cos(a), math.sin(a)
        k = min((L / 2) / max(abs(c), 1e-6), (W / 2 - cy * (1 if s > 0 else -1)) / max(abs(s), 1e-6)); outer = Vector((c, s)) * k
        r = 1 / ((abs(c) / 148) ** 3 + (abs(s) / 235) ** 3) ** (1 / 3); r *= 1 + .16 * n1(c * 2.1, s * 2.1, 4) + .07 * n1(c * 7, s * 7, 9) + .03 * n1(c * 24, s * 24, 2)
        curl = max(0, n1(c * 1.9 + 7, s * 1.9, 1) + .22) * 26      # torn edge folds up and back here and there
        rows[0].append((cx + outer.x, cy + outer.y, 0))
        for j, (dr, dz) in enumerate(((curl * 1.6 + 9, 0), (curl * .55, curl * .10), (0, curl * .42), (curl * .12, curl * .80), (curl * .62, curl * .92)), 1):
            q = Vector((c, s)) * min(r + dr, k - .5); rows[j].append((cx + q.x, cy + q.y, dz))
    pts = [p for r in rows for p in r]; faces = [(j * n + i, j * n + (i + 1) % n, (j + 1) * n + (i + 1) % n, (j + 1) * n + i) for j in range(5) for i in range(n)]
    surface("Torn", pts, faces, "Carpet", True, 1.6)
    rng = random.Random(8); g = Group("Chips")
    for _ in range(46):
        a = rng.uniform(0, 6.28); r = rng.uniform(.1, .9); s = rng.uniform(1.2, 6.5)
        g.box((cx + math.cos(a) * 140 * r, math.sin(a) * 215 * r, -2 + s * .22), (s, s * rng.uniform(.5, 1), s * .5), "Concrete", s * .12, 90, rot=(rng.uniform(-14, 14), rng.uniform(-14, 14), rng.uniform(0, 180)))
    g.finish()


# The floor broke along one line across the corridor and leans into it; side cracks run off it. (points, tear stretches)
MAIN = [(148, -300), (166, -205), (150, -130), (178, -50), (168, 30), (196, 110), (180, 190), (200, 300)]
SIDES = [[(158, -90), (112, -128), (78, -190), (30, -222)], [(172, 0), (226, -44), (262, -112), (318, -138)], [(188, 80), (238, 132), (262, 205), (316, 236)], [(172, 60), (120, 92), (92, 158), (40, 178)]]
TEARS = [(-118, 34, 7.5), (92, 168, 4.6)]           # from y, to y, widest half opening (cm) at level 1


def _to_line(x, y, pts):
    """Signed distance to a polyline and how far along it (0..1)."""
    best = np.full(x.shape, 1e9); sign = np.zeros(x.shape); along = np.zeros(x.shape); n = len(pts) - 1
    for i in range(n):
        (ax, ay), (bx, by) = pts[i], pts[i + 1]; dx, dy = bx - ax, by - ay; t = np.clip(((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy), 0, 1)
        d = np.hypot(x - ax - t * dx, y - ay - t * dy); m = d < best; best = np.where(m, d, best); sign = np.where(m, np.sign((x - ax) * dy - (y - ay) * dx), sign); along = np.where(m, (i + t) / n, along)
    return best * np.where(sign == 0, 1, sign), along


def _wave(x, y, size, seed):
    """Cheap smooth noise, about -1..1."""
    g = np.random.default_rng(seed); out = 0
    for _ in range(9): a = g.uniform(0, 6.283); k = 6.283 / size * g.uniform(.6, 1.5); out = out + np.sin((x * math.cos(a) + y * math.sin(a)) * k + g.uniform(0, 6.283))
    return out / 4.2


def crack_fields(X, Y):
    """Height, distance to the main crack, half width of the tear, wear and crease for points of the stretch (level 1)."""
    L = LENGTH["crack"]
    wx, wy = X + 7 * _wave(X, Y, 90, 1) + 2.5 * _wave(X, Y, 26, 2) + .7 * _wave(X, Y, 7, 12), Y + 7 * _wave(X, Y, 90, 3) + 2.5 * _wave(X, Y, 26, 4) + .7 * _wave(X, Y, 7, 13)
    d, _ = _to_line(wx, wy, MAIN); ad = np.abs(d)
    ease = lambda t: (lambda c: c * c * (3 - 2 * c))(np.clip(t, 0, 1)); env = ease(np.minimum(X, L - X) / 70)
    lean = -25 * np.exp(-(ad / 88) ** 1.25) * (1 + .22 * _wave(X * .2, Y, 260, 5)); z = lean + 4.6 * np.tanh(d / 3) * np.exp(-ad / 70); wear = np.exp(-(ad / 7) ** 2); crease = np.exp(-(ad / .55) ** 2)
    for i, pts in enumerate(SIDES):
        e, t = _to_line(wx, wy, pts); ae = np.abs(e); fade = ease((1 - t) * 1.8)
        z = z + fade * ((-2.6) * np.exp(-(ae / 4) ** 2) + (3.4 if i % 2 else -3.4) * np.tanh(e / 3) * np.exp(-ae / 48)); wear = np.maximum(wear, .75 * fade * np.exp(-(ae / 4) ** 2)); crease = np.maximum(crease, .8 * fade * np.exp(-(ae / .4) ** 2))
    z = z + .5 * np.exp(-ad / 45) * _wave(X * 1.6, Y * .5, 42, 6)                                          # tension folds, faint
    half = np.zeros(X.shape)
    for a, b, w in TEARS: t = np.clip((Y - a) / (b - a), 0, 1); half = np.maximum(half, w * np.sin(math.pi * t) * (1.1 + .42 * _wave(X * 0, Y, 34, 7) + .12 * _wave(X * 0, Y, 13, 8)))
    return dict(z=z * env, ad=ad, half=half, wear=wear, crease=crease)


def _grid(step, length, wide=W):
    nx, ny = int(round(length / step)) + 1, int(round(wide / step)) + 1; X, Y = np.meshgrid(np.linspace(0, length, nx), np.linspace(-wide / 2, wide / 2, ny), indexing="ij")
    return X, Y, [(i * ny + j, (i + 1) * ny + j, (i + 1) * ny + j + 1, i * ny + j + 1) for i in range(nx - 1) for j in range(ny - 1)]


def crack_b(level=1):
    deep, open_ = {1: (1.0, 1.0), 2: (.82, .55), 3: (.62, 0.0)}[level]; L = LENGTH["crack"]; X, Y, faces = _grid(1.6, L); F = crack_fields(X, Y); half = F["half"] * open_; tear = half - F["ad"]
    lip = np.where(half > .3, np.exp(-((F["ad"] - half - 2.2) / 3.0) ** 2) * np.minimum(half, 5) * .42, 0)
    def put(name, height, slot, cut):
        ob = surface(name, [tuple(map(float, q)) for q in zip(X.ravel(), Y.ravel(), height.ravel())], faces, slot)
        for key, val in (("cut", cut), ("wear", np.clip(F["wear"], 0, 1) * deep)): ob.data.attributes.new(key, "FLOAT", "POINT").data.foreach_set("value", val.ravel().astype("f"))
    put("Sag", F["z"] * deep + lip + .05, broken(True), tear)
    if open_: put("Under", F["z"] * deep - 4.7, broken(False), np.minimum(1.5, half * .32) - F["ad"]); surface("Deep", [(0, -W / 2, -34), (L, -W / 2, -34), (L, W / 2, -34), (0, W / 2, -34)], [(0, 1, 2, 3)], "Dark", False)


def broken(top):
    """Carpet (or the slab under it) that is open where the vertex value "cut" is above zero; "wear" rubs the pile off."""
    mat, nt, b = _nodes("CarpetTorn" if top else "SlabTorn", .95)
    if top: col, bump = _pile(nt, b, CARPET, .5); nt.links.new(bump.outputs[0], b.inputs["Normal"])
    else:
        t = nt.nodes.new("ShaderNodeTexImage"); t.image = bpy.data.images.load(P.TEX + "/cracked_concrete/Diffuse.jpg", check_existing=True); col = t.outputs[0]
    at = lambda k: (lambda n: (setattr(n, "attribute_name", k), n.outputs["Fac"])[1])(nt.nodes.new("ShaderNodeAttribute"))
    if top:
        m = nt.nodes.new("ShaderNodeMix"); m.data_type = "RGBA"; nt.links.new(_math(nt, "MULTIPLY", at("wear"), _math(nt, "ADD", _noise(nt, 45, 3), .25), True), m.inputs[0]); nt.links.new(col, m.inputs[6]); m.inputs[7].default_value = (.115, .055, .032, 1); col = m.outputs[2]
    nt.links.new(col, b.inputs["Base Color"]); cut = _math(nt, "ADD", at("cut"), _math(nt, "MULTIPLY", _math(nt, "SUBTRACT", _noise(nt, 55, 4), .5), 1.6))
    nt.links.new(_math(nt, "LESS_THAN", cut, 0.0), b.inputs["Alpha"]); return mat


# ---- collapsed floor ------------------------------------------------------------------------------------------------
STRIP = 36.0      # the edge piece brings its own floor this far back (hazards keep 40 cm apart)


def edge_out(y, t, seed, depth, over, rough=1.0):
    """How far the broken slab reaches into the hole at depth t (0 top, 1 underside)."""
    return over * (.5 + .5 * n1(y / 85, seed)) + rough * (13 * n1(y / 24, seed, t * 1.6) + 6 * n1(y / 8, seed + 4, t * 3)) - depth * t * (.6 + .5 * n1(y / 40, seed + 2))


def torn_edge(side, at, seed, slot, depth, over, z0=0.0, thick=SLAB, rough=1.0):
    """The broken end of a slab: ragged in plan and in section. side -1 = the near end (solid toward -X)."""
    n = 150; lv = 7; pts, faces = [], []
    for i in range(n + 1):
        y = -W / 2 + W * i / n
        for j in range(lv + 1):
            t = j / lv; x = edge_out(y, t, seed, depth, over, rough)
            pts.append((at - side * x, y, z0 - thick * t))
    faces = [(i * (lv + 1) + j, (i + 1) * (lv + 1) + j, (i + 1) * (lv + 1) + j + 1, i * (lv + 1) + j + 1) for i in range(n) for j in range(lv)]
    top = len(pts); pts += [(at + side * STRIP, -W / 2 + W * i / n, z0) for i in range(n + 1)]; faces += [(top + i, top + i + 1, (i + 1) * (lv + 1), i * (lv + 1)) for i in range(n)]
    surface("Edge", pts, faces, slot, False)


def torn_carpet(side, at, seed, slab=None):
    """Carpet ends short of the break in places, folds over it and hangs into the hole in others."""
    n = 170; pts = []; m = 15
    for i in range(n + 1):
        y = -W / 2 + W * i / n; hang = max(0.0, n1(y / 95, seed) - .03) * 150; brk = -9 + 9 * n1(y / 30, seed + 5)
        lip = max(edge_out(y + d, t / 7, *slab) for d in (-6, -3, 0, 3, 6) for t in range(8)) + 1.8 if slab else brk + 14
        over = max(0.0, lip - brk); run = 3 + 4 * n1(y / 8, seed + 3) + (min(1.0, hang / 14) * over + hang + 5 * n1(y / 9, seed + 1) * min(1.0, hang / 14) if hang > 0 else 0)
        for j in range(m):
            if j == 0: x, z = -STRIP, .1
            elif j == 1: x, z = brk - 10, .1
            elif j == 2: x, z = brk - 6, .3
            else:
                s = max(run, -5) * (j - 3) / (m - 4); down = max(0.0, s - over)
                x = brk + min(s, over) + 1.5 * (1 - math.exp(-down / 2)) + max(0.0, n1(y / 15, down / 30, seed)) * min(4, down / 6); z = .8 - down
            pts.append((at - side * x, y, z))
    surface("Hang", pts, [(i * m + j, (i + 1) * m + j, (i + 1) * m + j + 1, i * m + j + 1) for i in range(n) for j in range(m - 1)], "Carpet", True, 1.4)


def bridge(length, wide=34.0):
    """What still gets you across: three scaffold boards, lapped and nailed."""
    g = Group("Bridge"); run = (length + 40) / 3 + 26
    for i in range(3):
        c = -20 + run / 2 + i * ((length + 40 - run) / 2); z = 1.9 if i != 1 else -2.3
        g.box((c, 0, z), (run, wide, 4.2), "Board", .5, 130, "X", rot=(0, 0, (.35, -.4, .25)[i]))
        for e in (-1, 1):
            for y in (-9, 9): g.ball((c + e * (run / 2 - 9), y, z + 2.2), .8, "Iron", .5)
    g.finish()


def edge_parts(side, at):
    rng = random.Random(4 + side); torn_edge(side, at, 11 + side, "Concrete", 10, 16); torn_carpet(side, at, 21 + side, (11 + side, 10, 16)); g = Group("Bars")
    for y in range(-270, 280, 45):
        y += rng.uniform(-7, 7); p = Vector((at + side * 8, y, -9 + rng.uniform(-2, 2))); d = Vector((-side, 0, 0)); bend = rng.uniform(-.02, .26)
        for _ in range(rng.randrange(2, 7)):
            q = p + d * 9; rod(g, p, q, 1.0, "Rebar", 8); p = q; d = (d + Vector((0, rng.uniform(-.12, .12), -bend))).normalized()
    for _ in range(11):
        k = rng.uniform(1.5, 6); g.box((at + side * rng.uniform(16, 33), rng.uniform(-265, 265), k * .3), (k, k * .8, k * .6), "Concrete", k * .12, 90, rot=(rng.uniform(-20, 20), rng.uniform(-20, 20), rng.uniform(0, 180)))
    g.finish()


def hole_a():
    L = LENGTH["hole"]; rng = random.Random(4)
    for side, at in ((-1, 0), (1, L)): edge_parts(side, at)
    g = Group("Pit")
    for x in (-8, L + 8): g.box((x, 0, -170), (10, W, 300), "PitWall", 0)
    for s in (-1, 1): g.box((L / 2, s * (W / 2 + 4), -160), (L + 30, 10, 320), "PitWall", 0)
    g.box((L / 2, 0, -320), (L + 60, W, 4), "Dark", 0); g.finish()
    for s in (-1, 1): ledge(s, L, "Concrete")
    bridge(L)


def ledge(s, L, slot):
    """The strip of floor that stayed on the wall."""
    n = 130; pts = []
    for i in range(n + 1):
        x = L * i / n; w = 7 + 9 * n1(x / 60, s * 5) + 4 * n1(x / 11, s * 3)
        for k, z in ((1.0, 0), (.9, -7), (.55, -14), (.2, -20)): pts.append((x, s * (W / 2 - max(1.5, w) * k), z))
        pts.append((x, s * W / 2, 0))
    f = []
    for i in range(n):
        a, b = i * 5, (i + 1) * 5; f += [(a, b, b + 1, a + 1), (a + 1, b + 1, b + 2, a + 2), (a + 2, b + 2, b + 3, a + 3), (a + 4, b + 4, b, a)]
    surface("Ledge", pts, f, slot, False)


def hole_b():
    L = LENGTH["hole"]; rng = random.Random(6); corridor(L, -420, 100, 500, False, .7, bare=(-300, L + 40))
    g = Group("Below"); g.box((L / 2 + 100, 0, -425), (L + 700, W, 10), "Carpet", 0); g.finish()
    g = Group("Between")
    for s in (-1, 1): g.box((L / 2, s * (W / 2 + 4), -75), (L + 200, 10, 112), "Between", 0)
    for side, at in ((-1, 0), (1, L)): g.box((at + side * 95, 0, -75), (10, W, 112), "Between", 0)
    for x in range(30, int(L), 60):
        for s in (-1, 1): g.box((x, s * (W / 2 - 4), -32), (7, 14, 17), "Joist", .5, 130, "Z")
    g.finish()
    for side, at in ((-1, 0), (1, L)):
        g = Group("Joists"); torn_carpet(side, at, 31 + side); d = -side
        for i in range(11):
            y = -275 + i * 55; out = rng.uniform(6, 95); drop = rng.uniform(0, 9) if out > 50 else 0
            g.box((at - d * 30 + d * out / 2, y, -14 - drop * .4), (60 + out, 7, 17), "Joist", .5, 130, "X", rot=(0, d * drop, 0)); splinters(g, at + d * out, y, -14 - drop, d, 7, 15, rng)
        y = -W / 2
        while y < W / 2 - 3:       # floor boards run along the corridor
            w = 13.5; out = max(-6, 16 + 34 * n1(y / 45, 7 + side) + rng.uniform(-14, 16)); tip = rng.uniform(0, 7) if out > 22 else 0
            g.box((at - d * 40 + d * out / 2, y + w / 2, -2.8 - tip * .5), (80 + out, w - .6, 2.6), "Board", .3, 130, "X", rot=(0, d * tip * .6, 0)); splinters(g, at + d * out, y + w / 2, -2.8 - tip, d, w - 2, 2, rng); y += w
        g.box((at - d * 45, 0, -23), (90, W, 3), "Ceiling", 0); g.finish()
    for s in (-1, 1): ledge(s, L, "Joist")
    c = Group("Rubble")
    for _ in range(46):
        ln = rng.uniform(20, 120); c.box((L / 2 + rng.gauss(0, 170), rng.gauss(0, 95), -417 + rng.uniform(0, 14)), (ln, rng.uniform(6, 14), 2.6), rng.choice(("Board", "Joist")), .3, 130, "X", rot=(rng.uniform(-12, 12), rng.uniform(-14, 14), rng.uniform(0, 180)))
    c.finish(); bridge(L)


def splinters(g, x, y, z, d, wide, tall, rng):
    for _ in range(4):
        ln = rng.uniform(2, 9); a = (x - d * 2, y + rng.uniform(-.45, .45) * wide, z + rng.uniform(-.4, .4) * tall); rod(g, a, (a[0] + d * ln, a[1] + rng.uniform(-1, 1), a[2] + rng.uniform(-1, 1)), rng.uniform(.4, 1.0), "Splinter", 4)


# ---- wet floor ------------------------------------------------------------------------------------------------------
def sign(x, y, turn):
    before = set(bpy.data.objects); bpy.ops.import_scene.fbx(filepath=P.TEX + "/WetFloorSign_01/WetFloorSign_01.fbx")
    new = [o for o in bpy.data.objects if o not in before]; mat = bpy.data.materials.new("Sign"); mat.use_nodes = True; nt = mat.node_tree; b = nt.nodes["Principled BSDF"]; b.inputs["Metallic"].default_value = 0
    for f, sock, sp in (("diff", "Base Color", "sRGB"), ("roughness", "Roughness", "Non-Color")):
        t = nt.nodes.new("ShaderNodeTexImage"); t.image = bpy.data.images.load(P.TEX + "/WetFloorSign_01/textures/WetFloorSign_01_%s_2k.jpg" % f); t.image.colorspace_settings.name = sp; nt.links.new(t.outputs[0], b.inputs[sock])
    bpy.context.view_layer.update(); mesh = [o for o in new if o.type == "MESH"]; pts = [o.matrix_world @ v.co for o in mesh for v in o.data.vertices]
    lo = [min(p[i] for p in pts) for i in range(3)]; hi = [max(p[i] for p in pts) for i in range(3)]; print("SIGN size cm", [round((h - l) * 100, 1) for l, h in zip(lo, hi)])
    for o in mesh: o.data.materials.clear(); o.data.materials.append(mat)
    root = bpy.data.objects.new("SignRoot", None); bpy.context.scene.collection.objects.link(root)
    for o in new:
        if o.parent is None: o.parent = root
    root.location = ue(x, y, 0) - Vector((0, 0, lo[2])); root.rotation_euler = (0, 0, math.radians(turn))


def wet(sheet):
    L = LENGTH["wet"]; surface("WetFloor", [(-90, -W / 2, .15), (L + 90, -W / 2, .15), (L + 90, W / 2, .15), (-90, W / 2, .15)], [(0, 1, 2, 3)], wet_carpet(sheet, L), False)
    g = Group("Base"); g.box((L / 2, 0, -10), (L, W, 20), "Carpet", 0); g.finish(); sign(-35, 205, 80)
    if sheet: return
    mat, nt, b = _nodes("Stain", .9)                                    # ceiling stain: brown rings around the leak
    geo = nt.nodes.new("ShaderNodeNewGeometry"); d = nt.nodes.new("ShaderNodeVectorMath"); d.operation = "DISTANCE"; nt.links.new(geo.outputs["Position"], d.inputs[0]); d.inputs[1].default_value = ue(L / 2, -40, H - .3)
    r = _math(nt, "ADD", d.outputs["Value"], _math(nt, "MULTIPLY", _math(nt, "SUBTRACT", _noise(nt, 2.6, 5), .5), .9)); cr = nt.nodes.new("ShaderNodeValToRGB"); nt.links.new(r, cr.inputs[0]); e = cr.color_ramp.elements
    e[0].color = (.20, .12, .05, 1); e[1].color = (.55, .42, .22, 1); e[1].position = .86
    for p, c in ((.45, (.34, .23, .11, 1)), (.74, (.40, .28, .14, 1)), (.80, (.22, .12, .045, 1))): e.new(p).color = c
    nt.links.new(cr.outputs[0], b.inputs["Base Color"]); surface("Stain", [(0, -200, H - .3), (L, -200, H - .3), (L, 120, H - .3), (0, 120, H - .3)], [(0, 1, 2, 3)], mat, False)
    w = Group("Drops"); rng = random.Random(3)
    glass = P.M("Water").node_tree.nodes["Principled BSDF"]; glass.inputs["Transmission Weight"].default_value = 1.0; glass.inputs["IOR"].default_value = 1.33
    for i in range(12): w.ball((L / 2 + rng.uniform(-55, 55), -40 + rng.uniform(-45, 45), rng.uniform(15, H - 2)), rng.uniform(.8, 1.3), "Water", 1.5)
    w.finish()


VIEWS = {("crack", "front"): ((-190, -70, 165), (190, 15, 0), 82), ("crack", "close"): ((40, -95, 120), (185, 40, 0), 66),
         ("hole", "front"): ((-150, 70, 165), (330, -10, -40), 84), ("hole", "close"): ((-55, 150, 150), (110, -40, -90), 78),
         ("wet", "front"): ((-265, -70, 165), (150, 5, 95), 88), ("wet", "close"): ((-60, -70, 110), (190, 20, 0), 70)}


def shot(name, folder, quick):
    bpy.ops.wm.read_factory_settings(use_empty=True); scene = bpy.context.scene; what, kind, view = name.split("_"); corridor(LENGTH[what], gap=STRIP if what == "hole" else 0.0)
    {"crack_A": crack_a, "crack_B": crack_b, "crack_B2": lambda: crack_b(2), "crack_B3": lambda: crack_b(3), "hole_A": hole_a, "hole_B": hole_b, "wet_A": lambda: wet(False), "wet_B": lambda: wet(True)}[what + "_" + kind]()
    eye, at, fov = VIEWS[(what, view)]; look(eye, at, fov); d = (Vector(at) - Vector(eye)).length / 100
    light("SPOT", (eye[0], eye[1] - 18, eye[2] + 10), 13 * d * d, (1, .94, .84), target=at, angle=75)      # the player's own light
    w = scene.world = bpy.data.worlds.new("W"); w.use_nodes = True; w.node_tree.nodes["Background"].inputs[0].default_value = (0, 0, 0, 1)
    c = scene.cycles; scene.render.engine = "CYCLES"; c.samples = 14 if quick else 36; c.use_denoising = True; c.device = "CPU"; c.max_bounces = 5
    scene.render.threads_mode = "FIXED"; scene.render.threads = 4; scene.render.resolution_x, scene.render.resolution_y = (480, 270) if quick else (960, 540)
    scene.view_settings.view_transform = "AgX"; scene.view_settings.look = "AgX - Medium High Contrast"; scene.view_settings.exposure = 0
    scene.render.filepath = os.path.join(folder, name + ".png"); bpy.ops.render.render(write_still=True); print("SHOT", name, flush=True)


# ---- into the game ---------------------------------------------------------------------------------------------------
def _picture(name, folder, rgba):
    """rgba: rows from v = 0 up, values 0..1."""
    h, w = rgba.shape[:2]; im = bpy.data.images.new(name, w, h, alpha=True); im.colorspace_settings.name = "Non-Color"; im.alpha_mode = "CHANNEL_PACKED"
    im.pixels.foreach_set(np.clip(rgba, 0, 1).astype("f").ravel()); im.filepath_raw = "%s/%s.png" % (folder, name); im.file_format = "PNG"; im.save(); print("EXPORT", name, w, h, [round(float(v), 3) for v in rgba.reshape(-1, 4).mean(0)])


def _grain(shape, cell, seed):
    """Smooth value noise 0..1 with this cell size in pixels."""
    g = np.random.default_rng(seed); h, w = shape; a = g.random((int(h / cell) + 3, int(w / cell) + 3))
    def at(n): t = np.arange(n) / cell; i = t.astype(int); f = t - i; return i, f * f * (3 - 2 * f)
    (iy, fy), (ix, fx) = at(h), at(w); fy = fy[:, None]
    top = a[iy][:, ix] * (1 - fx) + a[iy][:, ix + 1] * fx; low = a[iy + 1][:, ix] * (1 - fx) + a[iy + 1][:, ix + 1] * fx; return top * (1 - fy) + low * fy


def _step(a, b, x): t = np.clip((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t)


WET_EDGE, LEAKS = 24.0, ((150.0, -40.0), (176.0, 8.0))


def pictures(folder):
    # cracked floor: R half tear width / 12 cm, G distance to the crack / 12.5 cm, B worn pile (sharp), A crease line
    w, h = 1024, 2048; L = LENGTH["crack"]; X, Y = np.meshgrid((np.arange(w) + .5) / w * L, ((np.arange(h) + .5) / h - .5) * W); F = crack_fields(X, Y); px = L / w
    fibre = .5 * _grain((h, w), 1.0, 1) + .3 * _grain((h, w), 2.5, 2) + .2 * _grain((h, w), 7, 3); blot = _grain((h, w), 60, 4)
    worn = _step(.0, .10, F["wear"] * (.55 + .6 * blot) - fibre * .95); ad = np.maximum(0, F["ad"] + (fibre - .5) * 2.2 * (F["half"] > .3))
    _picture("floor_crack_mask", folder, np.dstack([F["half"] / 12, ad / 12.5, worn, F["crease"]]))
    z = F["z"] - 1.1 * F["crease"]; dy, dx = np.gradient(z, W / h, px); n = np.dstack([-dx, -dy, np.ones_like(z)]); n /= np.linalg.norm(n, axis=2, keepdims=True); _picture("floor_crack_normal", folder, np.dstack([n * .5 + .5, np.ones_like(z)]))
    # wet floor: R wet (0.5 = the edge), G where water stands, B pile
    L = LENGTH["wet"]; w, h = 1024, 1536; X, Y = np.meshgrid((np.arange(w) + .5) / w * (L + 2 * WET_EDGE) - WET_EDGE, ((np.arange(h) + .5) / h - .5) * W)
    near = np.minimum(L / 2 - np.abs(X - L / 2), W / 2 - np.abs(Y) + 25) / 100; px = (L + 2 * WET_EDGE) / w
    rag = .5 * _grain((h, w), 60 / px, 5) + .25 * _grain((h, w), 24 / px, 6) + .15 * _grain((h, w), 8 / px, 7) + .10 * _grain((h, w), 1.5, 8) - .5
    field = .62 * _grain((h, w), 85 / px, 9) + .28 * _grain((h, w), 34 / px, 10) + .10 * _grain((h, w), 11 / px, 11)
    for k, (cx, cy) in enumerate(LEAKS): field += (.42, .20)[k] * np.exp(-(((X - cx) ** 2 + (Y - cy) ** 2) / 48 ** 2))
    _picture("floor_wet_mask", folder, np.dstack([.5 + 2 * (near + rag * 1.0 - .05), .5 + (field - .5) * 1.6 - 5 * np.maximum(0, .22 - near), _grain((h, w), 1.0, 12), np.ones_like(near)]))
    # ceiling stain: RGB multiplies the ceiling colour, A = where it is
    k = 512; X, Y = np.meshgrid(((np.arange(k) + .5) / k - .5) * 3.2, ((np.arange(k) + .5) / k - .5) * 3.2); q = np.hypot(X, Y) + (.6 * _grain((k, k), 90, 13) + .3 * _grain((k, k), 34, 14) + .1 * _grain((k, k), 9, 15) - .5) * 1.1
    stops = [0, .35, .55, .74, .80, .86, 1.03, 1.08]; cols = np.array([(.42, .31, .19), (.60, .48, .32), (.44, .32, .19), (.72, .62, .46), (.50, .37, .22), (.86, .79, .66), (.80, .71, .56), (.55, .42, .27)])
    speck = .94 + .12 * _grain((k, k), 2, 16); _picture("ceiling_stain", folder, np.dstack([np.interp(q, stops, cols[:, c]) * speck for c in range(3)] + [_step(1.12, 1.08, q)]))
    # the sign's roughness as ARM, its normal as DirectX
    for out, f in (("wet_sign_arm", "WetFloorSign_01_roughness_2k.jpg"), ("wet_sign_nor_dx", "WetFloorSign_01_nor_gl_2k.exr")):
        im = bpy.data.images.load(P.TEX + "/WetFloorSign_01/textures/" + f); im.colorspace_settings.name = "Non-Color"; a = np.empty(len(im.pixels), np.float32); im.pixels.foreach_get(a); a = a.reshape(im.size[1], im.size[0], 4).copy()
        if out == "wet_sign_arm": a[..., 0] = 1; a[..., 2] = 0
        else: a[..., 1] = 1 - a[..., 1]
        a[..., 3] = 1; _picture(out, folder, a[::2, ::2])


def _one(name, make, folder, move=(0, 0, 0), ratio=1.0):
    """Everything make() adds to the scene, as one mesh file."""
    before = set(bpy.data.objects); make(); new = [o for o in bpy.data.objects if o not in before]; bpy.context.view_layer.update()
    for o in [o for o in new if o.type == "MESH"]:
        m = o.matrix_world.copy(); o.parent = None; o.data.transform(m); o.matrix_world = Matrix.Identity(4)
        bpy.ops.object.select_all(action="DESELECT"); o.select_set(True); bpy.context.view_layer.objects.active = o
        for mod in list(o.modifiers): bpy.ops.object.modifier_apply(modifier=mod.name)
        if name == "SM_HoleEdge" and o.name.startswith("Hang"): bpy.ops.object.shade_smooth_by_angle(angle=math.radians(40))      # the carpet's cut edge must not tilt the light on its top
        for l in list(o.data.uv_layers)[1:]: o.data.uv_layers.remove(l)
        o.data.uv_layers[0].name = "UVMap"
    for o in new:
        if o.type != "MESH": bpy.data.objects.remove(o)
        else: o.select_set(True)
    if len(bpy.context.selected_objects) > 1: bpy.ops.object.join()
    ob = bpy.context.view_layer.objects.active; ob.name = name; ob.data.transform(Matrix.Translation(ue(*move)))
    if ratio < 1: d = ob.modifiers.new("D", "DECIMATE"); d.ratio = ratio; bpy.ops.object.modifier_apply(modifier="D")
    P.write_fbx(ob, name, folder)


def export(folder):
    os.makedirs(folder, exist_ok=True); bpy.ops.wm.read_factory_settings(use_empty=True); L = LENGTH["crack"]
    def crack():
        X, Y, faces = _grid(2.5, L); z = crack_fields(X, Y)["z"]; surface("C", [tuple(map(float, q)) for q in zip(X.ravel(), Y.ravel(), z.ravel())], faces, material("FloorTorn"), True, uvs=[(float(x / L), float(y / W + .5)) for x, y in zip(X.ravel(), Y.ravel())])
    def flat(slot, x0, x1, wide, down=False):
        q = [(x0, -wide / 2, 0), (x1, -wide / 2, 0), (x1, wide / 2, 0), (x0, wide / 2, 0)]; ob = surface("F", q, [(0, 1, 2, 3)], material(slot), False, uvs=[(0, 0), (1, 0), (1, 1), (0, 1)])
        if down: ob.data.flip_normals()
    def pit():       # 900 x 600, seen from above; v = height / 230, so the material knows the depth
        a, b, c, top, low = -30, 930, 300, -1.5, -95; q, f, t = [], [], []
        for (x0, y0), (x1, y1) in (((a, -c), (b, -c)), ((b, -c), (b, c)), ((b, c), (a, c)), ((a, c), (a, -c))):
            k = len(q); ln = math.hypot(x1 - x0, y1 - y0); q += [(x0, y0, top), (x1, y1, top), (x1, y1, low), (x0, y0, low)]; t += [(0, top / 230), (ln / 230, top / 230), (ln / 230, low / 230), (0, low / 230)]; f.append((k, k + 1, k + 2, k + 3))
        k = len(q); q += [(a, -c, low), (b, -c, low), (b, c, low), (a, c, low)]; t += [(i, low / 230 - .1) for i in range(4)]; f.append((k, k + 1, k + 2, k + 3)); ob = surface("Pit", q, f, material("FloorPit"), False, uvs=t); print("PIT normals z", [round(p.normal.z, 1) for p in ob.data.polygons])
    _one("SM_FloorCrack", crack, folder, ratio=.3); _one("SM_HoleEdge", lambda: edge_parts(-1, 0), folder, ratio=.6); _one("SM_HoleLedge", lambda: ledge(1, 900.0, "Concrete"), folder, move=(0, -W / 2, 0), ratio=.6)
    _one("SM_HoleBridge", lambda: bridge(900.0), folder); _one("SM_HolePit", pit, folder); _one("SM_FloorWet", lambda: flat("FloorWet", -WET_EDGE, LENGTH["wet"] + WET_EDGE, W), folder); _one("SM_CeilingStain", lambda: flat("CeilingStain", -160, 160, 320, True), folder)
    _one("SM_WetFloorSign", lambda: sign(0, 0, 0), folder); pictures(folder)


if __name__ == "__main__":
    ap = argparse.ArgumentParser(); ap.add_argument("--out"); ap.add_argument("--shots", default=""); ap.add_argument("--quick", action="store_true"); ap.add_argument("--export")
    a = ap.parse_args(sys.argv[sys.argv.index("--") + 1:])
    if a.export: export(a.export)
    for n in filter(None, a.shots.split(",")): shot(n, a.out, a.quick)
