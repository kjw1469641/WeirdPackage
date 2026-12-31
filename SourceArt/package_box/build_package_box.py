"""
The delivery box (진우 2026-12-31: a paper box; broken = burst lid, crumpled, tattered, nothing inside, picture "2 중간").

    D:\\Blender\\blender.exe -b --factory-startup --python build_package_box.py -- [--shot picture.png]

Output (SourceArt/package_box/output):
  SM_PackageBox.fbx        256 cm cube, pivot at its centre: the same size as the engine cube it replaces, because the
                           package blueprints scale it by 0.2 and grips, shelf slots and physics all measure it.
  SM_PackageBoxBroken.fbx  the same box after a blow. Only a look: the package keeps colliding as the cube. Open side +Z.
  SM_PackageBoxPressed.fbx the broken one with its flaps bent back in, so it fits a slot of the truck's shelves (the open
                           flaps came out through the truck's side).
Material slots of all: Card, Inside, Tape, Label, Ink. Imported by Content/Python/run_package_box_editor.py.
"""
import math, random, sys
from pathlib import Path
import bpy
from mathutils import Matrix, Vector, noise

HERE = Path(__file__).resolve().parent
OUTPUT = HERE / "output"
ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
L = 0.512                  # worked out at the size of a small box, exported five times as big
H = L / 2
SLOTS = {"Card": (.50, .30, .145), "Inside": (.36, .21, .10), "Tape": (.74, .60, .38), "Label": (.90, .90, .86), "Ink": (.03, .03, .03)}
NAMES = list(SLOTS)
LINES = ((.185, .12), (.16, .165), (.12, .09))      # height and length of the writing on the label
LABEL_X, LABEL_W = -.15, .2

# ---- shape of the broken one
CRUSH = .85; FLAPS = (156, 118, 140, 130); SAG = .35; RAGGED = .016; SEED = 2; GRID = 6
TORN = {0: (.62, -34), 1: (.34, 26)}                # flap torn in two at this place, the second strip hanging this much differently
OPEN = (FLAPS, TORN, SAG)
PRESSED = ((20, 27, 9, 13), {0: (.62, 12), 1: (.34, -13)}, -.12)     # the same box pushed onto a truck shelf: its flaps bent back in


def reset():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    for name, color in SLOTS.items():
        m = bpy.data.materials.new(name); m.use_nodes = True
        b = next(n for n in m.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
        b.inputs["Base Color"].default_value = (*color, 1); b.inputs["Roughness"].default_value = .35 if name == "Tape" else .85


def add(name, points, faces, outer, inner=None):
    """A mesh with all five slots, so every part joins into the same slot order."""
    me = bpy.data.meshes.new(name); me.from_pydata([tuple(p) for p in points], [], faces); me.update()
    for n in NAMES: me.materials.append(bpy.data.materials[n])
    for p in me.polygons: p.material_index = NAMES.index(outer)
    o = bpy.data.objects.new(name, me); bpy.context.collection.objects.link(o)
    return o


def thick(o, t, inner=None):
    s = o.modifiers.new("thick", "SOLIDIFY"); s.thickness = t; s.offset = -1; s.use_rim = True
    if inner: k = NAMES.index(inner) - o.data.polygons[0].material_index; s.material_offset = k; s.material_offset_rim = k


def h1(a, b, c): return noise.noise(Vector((a * 1.37 + .31, b * 1.71 + .77, c * 1.93 + .13)))
def ragged(u, seed): return RAGGED * (.55 + .8 * h1(u * 6, seed * 3.1, 0) + .5 * h1(u * 11, seed * 5.7, 1))


def dent(p):
    """One top corner and one bottom corner crushed, the walls buckled into flat pieces, the box slumped to one side."""
    p = Vector(p); q = p.copy()
    w = max(0, 1 - (p - Vector((-H, -H, L))).length / .34); w = w * w * (3 - 2 * w); q += w * CRUSH * Vector((.12, .12, -.15))
    w = max(0, 1 - (p - Vector((H, -H, 0))).length / .24); q += w * CRUSH * Vector((-.05, .05, 0))
    h = max(0, min(1, p.z / L)); mid = math.sin(math.pi * h); s = SEED
    q += Vector((h1(p.x * 17, p.y * 17, p.z * 17 + s), h1(p.x * 17 + 9, p.y * 17, p.z * 17 + s), .6 * h1(p.x * 17, p.y * 17 + 9, p.z * 17 + s))) * .012 * CRUSH * (.25 + .75 * mid)
    ox = p.x / H if abs(abs(p.x) - H) < .01 else 0; oy = p.y / H if abs(abs(p.y) - H) < .01 else 0
    q += Vector((ox, oy, 0)) * mid * (.05 * h1(p.x * 4 + s, p.y * 4, p.z * 3) - .022) * CRUSH
    q.z -= .05 * CRUSH * h * (.5 + .8 * h1(p.x * 3 + s, p.y * 3, 0)); q.x += .05 * CRUSH * h * h; q.y -= .015 * CRUSH * h * h
    q.z = max(q.z, 0 if p.z < .01 else .012)
    return q


def gap(z): return .034 * max(0, (z / L - .35) / .65) ** 1.1        # the front right seam, split from the top down


def panel(name, f, nu, nv, outer, inner, jitter=.33, t=.007):
    r = random.Random(SEED * 97 + sum(map(ord, name))); points, faces = [], []
    for a in range(nv + 1):
        for b in range(nu + 1):
            u, v = b / nu, a / nv
            if 0 < b < nu and 0 < a < nv: u += r.uniform(-jitter, jitter) / nu; v += r.uniform(-jitter, jitter) / nv
            points.append(f(u, v))
    for a in range(nv):
        for b in range(nu):
            k = a * (nu + 1) + b; q = (k, k + 1, k + nu + 2, k + nu + 1)
            faces += [(q[0], q[1], q[2]), (q[0], q[2], q[3])] if r.random() < .5 else [(q[0], q[1], q[3]), (q[1], q[2], q[3])]
    o = add(name, points, faces, outer); thick(o, t, inner); return o


def broken(shape=OPEN):
    FLAPS, TORN, SAG = shape
    N = GRID
    front = panel("front", lambda u, v: dent((-H + u * L, -H, v * L)) + Vector((-gap(v * L) * .7, -gap(v * L) * .8, 0)) * max(0, 2 * u - 1), N, N, "Card", "Inside")
    panel("right", lambda u, v: dent((H, -H + u * L, v * L)) + Vector((gap(v * L) * .5, gap(v * L) * .2, 0)) * max(0, 1 - 2 * u), N, N, "Card", "Inside")
    panel("back", lambda u, v: dent((H - u * L, H, v * L)), N, N, "Card", "Inside")
    panel("left", lambda u, v: dent((-H, H - u * L, v * L)), N, N, "Card", "Inside")
    panel("bottom", lambda u, v: dent((-H + u * L, H - v * L, 0)), N, N, "Card", "Inside")

    edge = {0: lambda x: (x, -H, L), 1: lambda x: (-x, H, L), 2: lambda x: (-H, -x, L), 3: lambda x: (H, x, L)}
    def rim(side, x):      # how far the top edge of that wall has moved, along its straight pieces
        t = (x + H) / L * N; i = max(0, min(N - 1, int(t))); a, b = (Vector(edge[side](-H + k * L / N)) for k in (i, i + 1))
        d = (dent(a) - a).lerp(dent(b) - b, t - i) + Vector((0, 0, -.004))
        if side == 0: d += Vector((-gap(L) * .7, -gap(L) * .8, 0)) * max(0, x / H)
        if side == 3: d += Vector((gap(L) * .5, gap(L) * .2, 0)) * max(0, -x / H)
        return d
    def strip(side, angle, u0, u1, part):
        sd = side + 10 * SEED + part * 5; a0 = math.radians(angle)
        def f(u, v):
            tear = .055 * v ** 1.2 * (.6 + .9 * abs(h1(v * 9, sd, 2))) if v > .12 else 0
            lo, hi = u0 + (tear if u0 > 0 else 0), u1 - (tear if u1 < 1 else 0); x = lo + (hi - lo) * u; s = -H + x * L
            t = v * (H - .004) - (ragged(x, sd) if v > .7 else 0); b = a0 + SAG * v * v * (1 + .9 * h1(x * 2.5, sd, 0)); m = (a0 + b) / 2
            z, e = L + math.sin(m) * t, H - math.cos(m) * t; k = .020 * CRUSH * h1(x * 4, v * 2.5, sd) * min(1, v * 3)
            return Vector({0: (s, -e, z), 1: (-s, e, z), 2: (-e, -s, z), 3: (e, s, z)}[side]) + rim(side, s) + Vector((k * .5, k * .5, k))
        panel(f"flap{sd}", f, max(4, int(11 * (u1 - u0))), 3, "Card", "Inside", .2); return f
    flaps = {}
    for side, angle in enumerate(FLAPS):
        if side in TORN: c, more = TORN[side]; flaps[side] = strip(side, angle, 0, c, 0); strip(side, angle + more, c, 1, 1)
        else: flaps[side] = strip(side, angle, 0, 1, 0)
    def tape(side, a, b, over, sd):       # torn through, still stuck along the flap, its end curling free
        f = flaps[side]; r = math.radians(FLAPS[side]); sg = -1 if side == 1 else 1; out = Vector((0, -sg * math.sin(r) * -1, math.cos(r)))
        def g(u, v):
            k = .80 + (.18 + over * (.6 + 1.2 * abs(h1(u * 7, sd, 3)))) * v; q = f(a + (b - a) * u, min(k, .98)) + out * .006
            if k > .98: x = (k - .98) * H; q += Vector((0, sg * math.cos(r) * x, math.sin(r) * x)) + out * x * x * 9
            return q
        panel(f"tape{sd}", g, 10, 5, "Tape", None, .15, .0015).modifiers["thick"].offset = 1
    tape(1, .05, .95, .14, 1); tape(0, .08, .9, .08, 2)
    def stick(x0, x1, z0, z1, off, slot):
        n, m = 12, 8; o = add("stick", [(x0 + (x1 - x0) * a / n, -H - .06, z0 + (z1 - z0) * b / m) for b in range(m + 1) for a in range(n + 1)],
                              [(b * (n + 1) + a, b * (n + 1) + a + 1, (b + 1) * (n + 1) + a + 1, (b + 1) * (n + 1) + a) for b in range(m) for a in range(n)], slot)
        w = o.modifiers.new("w", "SHRINKWRAP"); w.target = front; w.wrap_method = "PROJECT"; w.use_project_y = True; w.use_positive_direction = True; w.use_negative_direction = False; w.offset = off
    stick(LABEL_X, LABEL_X + LABEL_W, .10, .23, .0025, "Label")
    for z, w in LINES: stick(LABEL_X + .015, LABEL_X + .015 + w, z, z + .012, .0060, "Ink")


def whole():
    c = H - .0016      # the tape and the label reach the full size
    o = add("body", [(x * c, y * c, H + z * c) for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)],
            [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)], "Card")
    b = o.modifiers.new("b", "BEVEL"); b.width = .004; b.segments = 1; b.material = NAMES.index("Inside")
    def quad(name, slot, a, u, v): a, u, v = map(Vector, (a, u, v)); add(name, [a, a + u, a + u + v, a + v], [(0, 1, 2, 3)], slot)
    quad("seam", "Inside", (-c + .004, -.0012, L - .0011), (2 * c - .008, 0, 0), (0, .0024, 0))
    quad("top", "Tape", (-H, -.0275, L), (L, 0, 0), (0, .055, 0))
    quad("endL", "Tape", (-H, .0275, L - .11), (0, -.055, 0), (0, 0, .11)); quad("endR", "Tape", (H, -.0275, L - .11), (0, .055, 0), (0, 0, .11))
    quad("under", "Tape", (-H, .0275, 0), (L, 0, 0), (0, -.055, 0))
    quad("back", "Label", (.17, H - .0008, .36), (-.11, 0, 0), (0, 0, .07)); quad("backink", "Ink", (.16, H, .39), (-.09, 0, 0), (0, 0, .012))
    quad("label", "Label", (LABEL_X, -H + .0008, .10), (LABEL_W, 0, 0), (0, 0, .13))
    for z, w in LINES: quad("ink", "Ink", (LABEL_X + .015, -H, z), (w, 0, 0), (0, 0, .012))


def join(name):
    bpy.ops.object.select_all(action="SELECT"); bpy.context.view_layer.objects.active = bpy.context.selected_objects[0]
    deps = bpy.context.evaluated_depsgraph_get(); made = []
    for o in list(bpy.context.scene.objects): e = bpy.data.meshes.new_from_object(o.evaluated_get(deps)); made.append((o, e))
    for o, e in made: o.modifiers.clear(); o.data = e
    bpy.ops.object.join(); o = bpy.context.active_object; o.name = o.data.name = name
    o.data.transform(Matrix.Scale(5, 4) @ Matrix.Translation((0, 0, -H))); o.data.update()
    for p in o.data.polygons: p.use_smooth = False
    bpy.ops.object.mode_set(mode="EDIT"); bpy.ops.mesh.select_all(action="SELECT"); bpy.ops.uv.smart_project(angle_limit=1.15, island_margin=.01); bpy.ops.object.mode_set(mode="OBJECT")
    lo = [min(v.co[i] for v in o.data.vertices) for i in range(3)]; hi = [max(v.co[i] for v in o.data.vertices) for i in range(3)]
    assert [m.name for m in o.data.materials] == NAMES, [m.name for m in o.data.materials]
    assert {p.material_index for p in o.data.polygons} == set(range(5))
    print(f"[PackageBox] {name} verts={len(o.data.vertices)} tris={sum(len(p.vertices) - 2 for p in o.data.polygons)} min={[round(v * 100, 1) for v in lo]} max={[round(v * 100, 1) for v in hi]}")
    return o


def main():
    OUTPUT.mkdir(parents=True, exist_ok=True)
    shot = Path(ARGS[ARGS.index("--shot") + 1]) if "--shot" in ARGS else None
    for name, make in (("SM_PackageBox", whole), ("SM_PackageBoxBroken", broken), ("SM_PackageBoxPressed", lambda: broken(PRESSED))):
        reset(); make(); o = join(name)
        bpy.ops.export_scene.fbx(filepath=str(OUTPUT / (name + ".fbx")), use_selection=True, object_types={"MESH"}, global_scale=1.0,
                                 apply_unit_scale=True, apply_scale_options="FBX_SCALE_ALL", axis_forward="-Y", axis_up="Z",
                                 use_mesh_modifiers=True, mesh_smooth_type="FACE", bake_anim=False)
        if shot: bpy.ops.wm.save_as_mainfile(filepath=str(shot.with_name(name + ".blend")))


main()
