"""Blender (D:\\Blender\\blender.exe -b -P this -- body.fbx out.json): the CourierA1 torso's outline per height.
Write out.json to Content/Python/data/body_profile.json: courier_anim_lib.load_body_profile reads it from there.

Takes the vertices that do not belong to the arms (arm-bone weight < 0.2), slices them every 2 cm of height and stores,
for 36 directions around the slice centre, the furthest distance: a star-shaped outline of the body at that height.
Coordinates are converted to the UE mesh space (cm, X forward, +Y = the character's left, Z up) using the left upper
arm as the reference for the side, so configure_courier_anim_arms.py can keep the arms outside the body.
"""
import sys, json, math
import bpy
from mathutils import Vector

ARM_BONES = {"upperarm_L", "forearm_L", "hand_L", "thumb_L", "upperarm_R", "forearm_R", "hand_R", "thumb_R", "clavicle_L", "clavicle_R"}
argv = sys.argv[sys.argv.index("--") + 1:]
src, dst = argv[0], argv[1]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=src)
obj = next(o for o in bpy.data.objects if o.type == "MESH")
groups = {g.index: g.name for g in obj.vertex_groups}
mw = obj.matrix_world
body, left = [], []
for v in obj.data.vertices:
    arm = sum(g.weight for g in v.groups if groups.get(g.group) in ARM_BONES)
    w = mw @ v.co
    if arm < 0.2:
        body.append(w)
    if any(groups.get(g.group) == "upperarm_L" and g.weight > 0.8 for g in v.groups):
        left.append(w)
lo = Vector((min(p.x for p in body), min(p.y for p in body), min(p.z for p in body)))
hi = Vector((max(p.x for p in body), max(p.y for p in body), max(p.z for p in body)))
lc = sum(left, Vector()) / max(len(left), 1)
print("[Profile] body verts", len(body), "bounds", tuple(lo), tuple(hi), "left upperarm centre", tuple(lc))
# Units: the height span of the body (feet to cap) is ~168 cm.
height = hi.z - lo.z
scale = 168.0 / height if height > 0 else 1.0
# Which Blender axis is the character's left (+Y in UE): the left upper arm sits far out on it.
side_axis = 0 if abs(lc.x) > abs(lc.y) else 1
side_sign = 1.0 if (lc.x if side_axis == 0 else lc.y) > 0 else -1.0
fwd_axis = 1 - side_axis
print("[Profile] scale", scale, "side axis", side_axis, "sign", side_sign)


def to_ue(p):
    s = (p.x if side_axis == 0 else p.y) * side_sign * scale
    f = (p.y if side_axis == 0 else p.x) * scale
    return f, s, (p.z - lo.z) * scale


pts = [to_ue(p) for p in body]
# Forward sign: the cap's brim / face is in front; take the side the nose-less potato bulges least ambiguous:
# use the shoes (lowest 10 cm), which reach further forward than back.
feet = [p for p in pts if p[2] < 10.0]
fwd_sign = 1.0 if (max(p[0] for p in feet) > -min(p[0] for p in feet)) else -1.0
pts = [(p[0] * fwd_sign, p[1], p[2]) for p in pts]
slices = {}
for f, s, z in pts:
    slices.setdefault(int(z // 2), []).append((f, s))
profile = []
for k in sorted(slices):
    sl = slices[k]
    cf = sum(p[0] for p in sl) / len(sl)
    cs = sum(p[1] for p in sl) / len(sl)
    radii = [0.0] * 36
    for f, s in sl:
        a = math.atan2(s - cs, f - cf)
        i = int(((a + 2 * math.pi) % (2 * math.pi)) / (2 * math.pi) * 36) % 36
        radii[i] = max(radii[i], math.hypot(f - cf, s - cs))
    # Fill empty directions from neighbours (thin slices).
    for _ in range(3):
        radii = [r if r > 0 else max(radii[(i - 1) % 36], radii[(i + 1) % 36]) for i, r in enumerate(radii)]
    profile.append({"z": k * 2 + 1, "cx": cf, "cy": cs, "r": radii})
json.dump({"ground_offset_note": "z measured from the lowest body vertex", "profile": profile}, open(dst, "w"))
mid = [p for p in profile if 60 <= p["z"] <= 62]
if mid:
    m = mid[0]
    print("[Profile] at z~61: centre ({:.1f},{:.1f}) side radius {:.1f} front radius {:.1f}".format(m["cx"], m["cy"], m["r"][9], m["r"][0]))
print("[Profile] slices", len(profile), "fwd_sign", fwd_sign, "SUCCESS")
