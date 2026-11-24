"""Shared helpers for authoring CourierA1 animations from Python (no main; imported by configure_courier_* scripts).

Rig (from Blender): A1_Rig has scale 100 and local translations are in metres. The character faces +X, its left is +Y.
Component-space rotation axes used by the pose ops:
  Y axis: a bone pointing down (arm, leg) swings forward with a NEGATIVE angle; a bone pointing up (spine) leans forward
          with a POSITIVE angle. Knee/elbow flex: calf +Y (foot back), forearm -Y (hand forward/up).
  X axis: a down-pointing LEFT arm goes outward with +X, the right arm with -X. An up bone tilts to its right with +X.
  Z axis: yaw, + turns left.
"""
import math
import os
import unreal

PARENT = {
    "A1_Rig": None, "root": "A1_Rig", "pelvis": "root", "spine": "pelvis", "chest": "spine", "head": "chest",
    "clavicle_L": "chest", "upperarm_L": "clavicle_L", "forearm_L": "upperarm_L", "hand_L": "forearm_L", "thumb_L": "hand_L",
    "clavicle_R": "chest", "upperarm_R": "clavicle_R", "forearm_R": "upperarm_R", "hand_R": "forearm_R", "thumb_R": "hand_R",
    "thigh_L": "pelvis", "calf_L": "thigh_L", "foot_L": "calf_L",
    "thigh_R": "pelvis", "calf_R": "thigh_R", "foot_R": "calf_R",
}
ORDER = list(PARENT.keys())
RIG_SCALE = 100.0
FPS = 30.0
AXES = {"X": (1.0, 0.0, 0.0), "Y": (0.0, 1.0, 0.0), "Z": (0.0, 0.0, 1.0)}


# ---- quaternions (x, y, z, w); UE convention world = parent * local ----
def qmul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return (aw * bx + ax * bw + ay * bz - az * by,
            aw * by - ax * bz + ay * bw + az * bx,
            aw * bz + ax * by - ay * bx + az * bw,
            aw * bw - ax * bx - ay * by - az * bz)


def qinv(q):
    return (-q[0], -q[1], -q[2], q[3])


def qnorm(q):
    n = math.sqrt(sum(c * c for c in q)) or 1.0
    return tuple(c / n for c in q)


def qalign(q, ref):
    return q if sum(a * b for a, b in zip(q, ref)) >= 0 else tuple(-c for c in q)


def qpow(q, k):
    q = qnorm(q if q[3] >= 0 else tuple(-c for c in q))
    angle = 2.0 * math.acos(max(-1.0, min(1.0, q[3])))
    s = math.sqrt(max(1.0 - q[3] * q[3], 0.0))
    if s < 1e-6:
        return (0.0, 0.0, 0.0, 1.0)
    axis = (q[0] / s, q[1] / s, q[2] / s)
    half = angle * k * 0.5
    return (axis[0] * math.sin(half), axis[1] * math.sin(half), axis[2] * math.sin(half), math.cos(half))


def qaxis(axis, degrees):
    half = math.radians(degrees) * 0.5
    return (axis[0] * math.sin(half), axis[1] * math.sin(half), axis[2] * math.sin(half), math.cos(half))


def qrot(q, v):
    p = qmul(qmul(q, (v[0], v[1], v[2], 0.0)), qinv(q))
    return (p[0], p[1], p[2])


def qmean(quats):
    base = quats[0]
    acc = [0.0, 0.0, 0.0, 0.0]
    for q in quats:
        q = qalign(q, base)
        for i in range(4):
            acc[i] += q[i]
    return qnorm(tuple(acc))


# ---- poses: dict bone -> ((tx, ty, tz) metres, (qx, qy, qz, qw)) in local space ----
def read_local(anim):
    options = unreal.AnimPoseEvaluationOptions()
    frames = unreal.AnimationLibrary.get_num_frames(anim)
    out, worlds = [], []
    for frame in range(frames):
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_frame(anim, frame, options)
        local, world = {}, {}
        for bone in ORDER:
            t = unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.LOCAL)
            r = t.rotation
            local[bone] = ((t.translation.x, t.translation.y, t.translation.z), (r.x, r.y, r.z, r.w))
            w = unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD).translation
            world[bone] = (w.x, w.y, w.z)
        out.append(local)
        worlds.append(world)
    return out, worlds


def copy_pose(pose):
    return {bone: (tuple(value[0]), tuple(value[1])) for bone, value in pose.items()}


def forward_kinematics(local):
    comp = {}
    for bone in ORDER:
        t, q = local[bone]
        parent = PARENT[bone]
        if parent is None:
            comp[bone] = (t, q)
            continue
        pt, pq = comp[parent]
        offset = qrot(pq, (t[0] * RIG_SCALE, t[1] * RIG_SCALE, t[2] * RIG_SCALE))
        comp[bone] = ((pt[0] + offset[0], pt[1] + offset[1], pt[2] + offset[2]), qnorm(qmul(pq, q)))
    return comp


def check_fk(frames, worlds):
    worst = 0.0
    for local, world in zip(frames, worlds):
        comp = forward_kinematics(local)
        for bone in ORDER:
            worst = max(worst, math.sqrt(sum((a - b) ** 2 for a, b in zip(comp[bone][0], world[bone]))))
    return worst


def rotate_component(pose, bone, axis, degrees):
    """Rotates a bone about a component-space axis through its own pivot; children follow."""
    if abs(degrees) < 1e-4:
        return
    comp = forward_kinematics(pose)
    parent = PARENT[bone]
    parent_q = comp[parent][1] if parent else (0.0, 0.0, 0.0, 1.0)
    new_world = qmul(qaxis(AXES[axis], degrees), comp[bone][1])
    t, _ = pose[bone]
    pose[bone] = (t, qnorm(qmul(qinv(parent_q), new_world)))


def shift_root(pose, dx=0.0, dy=0.0, dz=0.0):
    t, q = pose["root"]
    pose["root"] = ((t[0] + dx / RIG_SCALE, t[1] + dy / RIG_SCALE, t[2] + dz / RIG_SCALE), q)


def shift_spine_up(pose, dz):
    # spine's local -Y is world up while standing (pelvis->spine offset is (0,-0.23,0) for +23 cm).
    t, q = pose["spine"]
    pose["spine"] = ((t[0], t[1] - dz / RIG_SCALE, t[2]), q)


def amplify(frames, bones, gain):
    for bone in bones:
        mean = qmean([f[bone][1] for f in frames])
        for f in frames:
            t, q = f[bone]
            delta = qmul(qinv(mean), qalign(q, mean))
            f[bone] = (t, qnorm(qmul(mean, qpow(delta, gain))))


def plant_feet(frames, ground):
    """Moves the root up/down every frame so the lower foot sits at the ground height (ankle z)."""
    for f in frames:
        comp = forward_kinematics(f)
        low = min(comp["foot_L"][0][2], comp["foot_R"][0][2])
        shift_root(f, dz=ground - low)


# ---- keyed authoring ----
def ease(x):
    return 0.5 - 0.5 * math.cos(math.pi * max(0.0, min(1.0, x)))


def sample_keys(keys, time, loop_length=None):
    """keys: list of (time, {param: value}); missing params count as 0. Cosine-eased between keys."""
    params = set()
    for _, values in keys:
        params.update(values.keys())
    if loop_length:
        time = time % loop_length
        keys = keys + [(loop_length, keys[0][1])]
    if time <= keys[0][0]:
        return {p: keys[0][1].get(p, 0.0) for p in params}
    for (t0, v0), (t1, v1) in zip(keys, keys[1:]):
        if t0 <= time <= t1:
            a = ease((time - t0) / max(t1 - t0, 1e-6))
            return {p: v0.get(p, 0.0) + (v1.get(p, 0.0) - v0.get(p, 0.0)) * a for p in params}
    return {p: keys[-1][1].get(p, 0.0) for p in params}


def apply_params(pose, params):
    """params keys: 'bone:AXIS' -> degrees, 'root:dx|dy|dz' and 'spine:up' -> cm.
    Bones go parent first; per bone the order is Y (swing), X (out/tilt), Z (yaw/inward), each about the world axis."""
    shift_root(pose, params.get("root:dx", 0.0), params.get("root:dy", 0.0), params.get("root:dz", 0.0))
    shift_spine_up(pose, params.get("spine:up", 0.0))
    for bone in ORDER:
        for axis in ("Y", "X", "Z"):
            value = params.get("{}:{}".format(bone, axis))
            if value:
                rotate_component(pose, bone, axis, value)


def author(base_frames, keys, length, loop):
    """Builds length*FPS+1 keyed poses; each frame starts from base_frames (cycled) and applies the sampled params."""
    count = int(round(length * FPS)) + 1
    frames = []
    for index in range(count):
        time = index / FPS
        pose = copy_pose(base_frames[index % len(base_frames)])
        apply_params(pose, sample_keys(keys, time, length if loop else None))
        frames.append(pose)
    if loop:
        frames[-1] = copy_pose(frames[0])
    return frames


# ---- writing ----
def write(src_path, dst_path, frames):
    """Duplicates src (same skeleton), resizes it to len(frames) keys and writes every bone track."""
    # Rewrite an existing clip in place (deleting one that code references fails), otherwise copy src.
    if unreal.EditorAssetLibrary.does_asset_exist(dst_path):
        anim = unreal.EditorAssetLibrary.load_asset(dst_path)
    else:
        anim = unreal.EditorAssetLibrary.duplicate_asset(src_path, dst_path)
    if anim is None:
        raise RuntimeError("could not create or load {}".format(dst_path))
    controller = anim.get_editor_property("controller")
    controller.open_bracket(unreal.Text("Courier anim"), True)
    controller.set_number_of_frames(unreal.FrameNumber(len(frames) - 1), True)
    for bone in ORDER:
        positions = [unreal.Vector(*f[bone][0]) for f in frames]
        rotations = [unreal.Quat(*f[bone][1]) for f in frames]
        scales = [unreal.Vector(RIG_SCALE, RIG_SCALE, RIG_SCALE) if bone == "A1_Rig" else unreal.Vector(1, 1, 1) for _ in frames]
        if not controller.set_bone_track_keys(bone, positions, rotations, scales, True):
            raise RuntimeError("set_bone_track_keys failed for {} on {}".format(bone, dst_path))
    controller.close_bracket(True)
    unreal.EditorAssetLibrary.save_asset(dst_path, only_if_is_dirty=False)
    return anim


def stance_speed(anim):
    """Ground speed (cm/s) the clip implies at play rate 1: how fast the planted foot slides backwards."""
    _, worlds = read_local(anim)
    count = len(worlds)
    lows = [min(w["foot_L"][2], w["foot_R"][2]) for w in worlds]
    ground = min(lows)
    dt = unreal.AnimationLibrary.get_sequence_length(anim) / max(count - 1, 1)
    speeds = []
    for foot in ("foot_L", "foot_R"):
        for i in range(count - 1):
            a, b = worlds[i][foot], worlds[i + 1][foot]
            if a[2] <= ground + 1.0 and b[2] <= ground + 1.0 and b[0] < a[0]:
                speeds.append((a[0] - b[0]) / dt)
    return sum(speeds) / len(speeds) if speeds else 0.0


# ---- keeping the arms outside the round body ----
# Outline from blender_courier_body_profile.py (z from the lowest body vertex, which sits PROFILE_Z0 cm above the mesh
# origin). Arm thickness (cm) along the upper arm (with the sleeve), forearm and hand.
PROFILE_Z0 = 2.5
ARM_RADIUS = {"upper": 3.0, "fore": 4.0, "hand": 4.0}


BODY_PROFILE_PATH = os.path.join(os.path.dirname(os.path.abspath(__file__)), "data", "body_profile.json")


def load_body_profile(path=BODY_PROFILE_PATH):
    """The torso outline (blender_courier_body_profile.py output). Kept in the project (Content/Python/data) since
    2026-11-24; it used to be read from the temporary E:/unreal/.wp-claude/scratch folder, so clearing that broke the
    walk and arm scripts."""
    import json
    with open(path) as f:
        return json.load(f)["profile"]


def body_clearance(profile, p):
    """How far point p (component space, cm) is outside the body outline (negative = inside)."""
    z = p[2] - PROFILE_Z0
    best = min(profile, key=lambda s: abs(s["z"] - z))
    if abs(best["z"] - z) > 3.0:
        return 1e9  # above / below the body
    dx, dy = p[0] - best["cx"], p[1] - best["cy"]
    angle = (math.atan2(dy, dx) + 2.0 * math.pi) % (2.0 * math.pi)
    f = angle / (2.0 * math.pi) * 36.0
    i = int(f) % 36
    t = f - int(f)
    r = best["r"][i] * (1.0 - t) + best["r"][(i + 1) % 36] * t
    return math.hypot(dx, dy) - r


def _arm_points(comp, side):
    s, e, h, th = (comp["upperarm_" + side][0], comp["forearm_" + side][0], comp["hand_" + side][0], comp["thumb_" + side][0])
    pts = []
    # From the middle of the upper arm down: just under the shoulder the arm is joined to the body anyway. The first
    # forearm point sits at the elbow, so it belongs to the upper arm's correction.
    for k in (0.55, 0.8, 1.0):
        pts.append(("upper", tuple(s[i] + (e[i] - s[i]) * k for i in range(3))))
    pts.append(("upper", tuple(e[i] + (h[i] - e[i]) * 0.2 for i in range(3))))
    for k in (0.5, 0.75, 1.0):
        pts.append(("fore", tuple(e[i] + (h[i] - e[i]) * k for i in range(3))))
    pts.append(("hand", tuple(h[i] + (th[i] - h[i]) * 0.5 for i in range(3))))
    return pts


def arm_penetration(pose, profile, side):
    """Deepest penetration (cm, > 0 = inside) of the upper arm (and elbow) and of the forearm / hand of one side."""
    comp = forward_kinematics(pose)
    upper, fore = 0.0, 0.0
    for part, p in _arm_points(comp, side):
        d = ARM_RADIUS[part] - body_clearance(profile, p)
        if part == "upper":
            upper = max(upper, d)
        else:
            fore = max(fore, d)
    return upper, fore


UPPER_LIMIT = 22.0
FORE_LIMIT = 40.0


def keep_arms_outside(pose, profile, step=1.0):
    """Swings each upper arm out (up to UPPER_LIMIT degrees) until it and the elbow rest on the body instead of inside it,
    then turns the forearm out (up to FORE_LIMIT) until the forearm and hand are clear. Returns the remaining worst
    penetration (cm)."""
    worst = 0.0
    for side, sign in (("L", 1.0), ("R", -1.0)):
        turned = 0.0
        while turned < UPPER_LIMIT and arm_penetration(pose, profile, side)[0] > 0.0:
            rotate_component(pose, "upperarm_" + side, "X", sign * step)
            turned += step
        turned = 0.0
        while turned < FORE_LIMIT and arm_penetration(pose, profile, side)[1] > 0.0:
            # Forearm turned out about the vertical (left: +Z swings a forward hand to +Y).
            rotate_component(pose, "forearm_" + side, "Z", sign * step)
            turned += step
        upper, fore = arm_penetration(pose, profile, side)
        worst = max(worst, upper, fore)
    return worst
