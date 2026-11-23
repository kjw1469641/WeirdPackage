"""Makes polished copies of the CourierA1 idle and walk (the originals are left untouched).

- Walk (AN_A1_Walk_Bouncy): leg swing about WALK_LEG_GAIN times bigger, the root height re-solved every frame so the lower
  foot stays on the ground (that is also what makes the body bounce), extra side sway, bigger arm swing, arms held a little
  away from the round belly.
- Idle (AN_A1_Idle_Soft): breathing and sway about IDLE_GAIN times bigger, the upper body floats gently, arms away from the belly.

Rig notes: bones come from Blender (A1_Rig has scale 100, local translations are in metres). Parent links are fixed here.
The script checks its own forward kinematics against the engine's pose first and refuses to save if they disagree.
"""
import math
import unreal

SRC_WALK = "/Game/Character/CourierA1/V03/AN_A1_Walk"
SRC_IDLE = "/Game/Character/CourierA1/V03/AN_A1_Idle"
DST_WALK = "/Game/Character/CourierA1/V03/AN_A1_Walk_Bouncy"
DST_IDLE = "/Game/Character/CourierA1/V03/AN_A1_Idle_Soft"

WALK_LEG_GAIN = 2.5
WALK_ARM_GAIN = 1.6
WALK_SPINE_GAIN = 2.0
WALK_EXTRA_BOUNCE = 1.5      # cm, added at mid-stance on top of the solved planting
WALK_SIDE_SWAY = 2.0         # cm, pelvis over the standing foot
IDLE_GAIN = 3.0
IDLE_FLOAT = 0.8             # cm, upper body rise and fall over the clip
ARM_OUT_DEGREES = 7.0        # arms away from the belly

PARENT = {
    "A1_Rig": None, "root": "A1_Rig", "pelvis": "root", "spine": "pelvis", "chest": "spine", "head": "chest",
    "clavicle_L": "chest", "upperarm_L": "clavicle_L", "forearm_L": "upperarm_L", "hand_L": "forearm_L", "thumb_L": "hand_L",
    "clavicle_R": "chest", "upperarm_R": "clavicle_R", "forearm_R": "upperarm_R", "hand_R": "forearm_R", "thumb_R": "hand_R",
    "thigh_L": "pelvis", "calf_L": "thigh_L", "foot_L": "calf_L",
    "thigh_R": "pelvis", "calf_R": "thigh_R", "foot_R": "calf_R",
}
ORDER = list(PARENT.keys())
RIG_SCALE = 100.0


def log(message):
    print("[CourierPolish] {}".format(message))


# ---- quaternion helpers, (x, y, z, w), UE convention: world = parent * local ----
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


# ---- reading poses ----
def read_local(anim):
    options = unreal.AnimPoseEvaluationOptions()
    frames = unreal.AnimationLibrary.get_num_frames(anim)
    out = []
    worlds = []
    for frame in range(frames):
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_frame(anim, frame, options)
        local = {}
        world = {}
        for bone in ORDER:
            t = unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.LOCAL)
            r = t.rotation
            local[bone] = ((t.translation.x, t.translation.y, t.translation.z), (r.x, r.y, r.z, r.w))
            w = unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD).translation
            world[bone] = (w.x, w.y, w.z)
        out.append(local)
        worlds.append(world)
    return out, worlds


def forward_kinematics(local):
    comp = {}
    for bone in ORDER:
        t, q = local[bone]
        parent = PARENT[bone]
        if parent is None:
            comp[bone] = (t, q)
            continue
        pt, pq = comp[parent]
        scaled = (t[0] * RIG_SCALE, t[1] * RIG_SCALE, t[2] * RIG_SCALE)
        offset = qrot(pq, scaled)
        comp[bone] = ((pt[0] + offset[0], pt[1] + offset[1], pt[2] + offset[2]), qnorm(qmul(pq, q)))
    return comp


def check_fk(frames, worlds, label):
    worst = 0.0
    for local, world in zip(frames, worlds):
        comp = forward_kinematics(local)
        for bone in ORDER:
            a = comp[bone][0]
            b = world[bone]
            worst = max(worst, math.sqrt(sum((x - y) ** 2 for x, y in zip(a, b))))
    log("{} FK check worst error {:.3f} cm".format(label, worst))
    return worst < 0.5


# ---- editing ----
def amplify(frames, bones, gain):
    for bone in bones:
        mean = qmean([f[bone][1] for f in frames])
        for f in frames:
            t, q = f[bone]
            delta = qmul(qinv(mean), qalign(q, mean))
            f[bone] = (t, qnorm(qmul(mean, qpow(delta, gain))))


def arms_out(frames, degrees):
    """Rotates each upper arm outward about the forward axis in component space, keeping its animation."""
    for f in frames:
        comp = forward_kinematics(f)
        for side, sign in (("L", 1.0), ("R", -1.0)):
            bone = "upperarm_" + side
            parent_q = comp["clavicle_" + side][1]
            world_q = comp[bone][1]
            new_world = qmul(qaxis((1.0, 0.0, 0.0), sign * degrees), world_q)
            t, _ = f[bone]
            f[bone] = (t, qnorm(qmul(qinv(parent_q), new_world)))


def shift_root(frame, dx, dy, dz):
    t, q = frame["root"]
    frame["root"] = ((t[0] + dx / RIG_SCALE, t[1] + dy / RIG_SCALE, t[2] + dz / RIG_SCALE), q)


def shift_spine_up(frame, dz):
    # spine's local -Y is world up (checked: pelvis->spine offset is (0,-0.23,0) for a +23 cm rise).
    t, q = frame["spine"]
    frame["spine"] = ((t[0], t[1] - dz / RIG_SCALE, t[2]), q)


def polish_walk(frames, worlds):
    ground = min(min(w["foot_L"][2], w["foot_R"][2]) for w in worlds)
    amplify(frames, ["thigh_L", "calf_L", "foot_L", "thigh_R", "calf_R", "foot_R"], WALK_LEG_GAIN)
    amplify(frames, ["upperarm_L", "forearm_L", "upperarm_R", "forearm_R"], WALK_ARM_GAIN)
    amplify(frames, ["spine", "chest"], WALK_SPINE_GAIN)
    arms_out(frames, ARM_OUT_DEGREES)
    count = len(frames)
    for index, f in enumerate(frames):
        comp = forward_kinematics(f)
        low = min(comp["foot_L"][0][2], comp["foot_R"][0][2])
        phase = 2.0 * math.pi * index / count
        # Two steps per cycle: a little extra lift at each mid-stance, sway over the standing foot.
        bounce = WALK_EXTRA_BOUNCE * max(0.0, math.sin(2.0 * phase))
        standing_left = comp["foot_L"][0][2] <= comp["foot_R"][0][2]
        sway = WALK_SIDE_SWAY * (1.0 if standing_left else -1.0) * abs(math.sin(phase))
        shift_root(f, 0.0, sway, (ground - low))
        # The extra bounce goes to the upper body only, so the planted foot stays planted.
        shift_spine_up(f, bounce)
    return ground


def polish_idle(frames):
    amplify(frames, ["spine", "chest", "head", "clavicle_L", "clavicle_R", "upperarm_L", "upperarm_R", "forearm_L", "forearm_R"], IDLE_GAIN)
    arms_out(frames, ARM_OUT_DEGREES)
    count = len(frames)
    for index, f in enumerate(frames):
        shift_spine_up(f, IDLE_FLOAT * math.sin(2.0 * math.pi * index / count))


# ---- writing ----
def write(src_path, dst_path, frames):
    if unreal.EditorAssetLibrary.does_asset_exist(dst_path):
        unreal.EditorAssetLibrary.delete_asset(dst_path)
    anim = unreal.EditorAssetLibrary.duplicate_asset(src_path, dst_path)
    controller = anim.get_editor_property("controller")
    controller.open_bracket(unreal.Text("Courier polish"), True)
    for bone in ORDER:
        positions = [unreal.Vector(*f[bone][0]) for f in frames]
        rotations = [unreal.Quat(*f[bone][1]) for f in frames]
        scales = [unreal.Vector(RIG_SCALE, RIG_SCALE, RIG_SCALE) if bone == "A1_Rig" else unreal.Vector(1, 1, 1) for _ in frames]
        if not controller.set_bone_track_keys(bone, positions, rotations, scales, True):
            raise RuntimeError("set_bone_track_keys failed for {}".format(bone))
    controller.close_bracket(True)
    return anim


def measure(anim, label):
    frames, worlds = read_local(anim)
    count = len(worlds)
    lows = [min(w["foot_L"][2], w["foot_R"][2]) for w in worlds]
    xs_l = [w["foot_L"][0] for w in worlds]
    hand_y = [w["hand_L"][1] for w in worlds]
    head_z = [w["head"][2] for w in worlds]
    pelvis_z = [w["pelvis"][2] for w in worlds]
    log("{} frames={} lowest_foot z[{:.1f},{:.1f}] foot_L x[{:.1f},{:.1f}] hand_L y[{:.1f},{:.1f}] head z[{:.1f},{:.1f}] pelvis z[{:.1f},{:.1f}]".format(
        label, count, min(lows), max(lows), min(xs_l), max(xs_l), min(hand_y), max(hand_y), min(head_z), max(head_z),
        min(pelvis_z), max(pelvis_z)))
    # Ground speed this clip implies at play rate 1: how fast the standing foot moves backwards.
    speeds = []
    length = unreal.AnimationLibrary.get_sequence_length(anim)
    dt = length / max(count, 1)
    for foot in ("foot_L", "foot_R"):
        for i in range(count):
            a = worlds[i][foot]
            b = worlds[(i + 1) % count][foot]
            if a[2] <= min(lows) + 1.0 and b[2] <= min(lows) + 1.0 and b[0] < a[0]:
                speeds.append((a[0] - b[0]) / dt)
    if speeds:
        log("{} stance foot speed avg {:.0f} cm/s (= matching move speed at play rate 1)".format(label, sum(speeds) / len(speeds)))
    return frames


def main():
    walk_src = unreal.EditorAssetLibrary.load_asset(SRC_WALK)
    idle_src = unreal.EditorAssetLibrary.load_asset(SRC_IDLE)
    walk_frames, walk_worlds = read_local(walk_src)
    idle_frames, idle_worlds = read_local(idle_src)
    if not check_fk(walk_frames, walk_worlds, "walk") or not check_fk(idle_frames, idle_worlds, "idle"):
        log("FAILED: forward kinematics does not match the engine; nothing written")
        return
    measure(walk_src, "walk(original)")
    measure(idle_src, "idle(original)")

    polish_walk(walk_frames, walk_worlds)
    polish_idle(idle_frames)
    walk = write(SRC_WALK, DST_WALK, walk_frames)
    idle = write(SRC_IDLE, DST_IDLE, idle_frames)
    measure(walk, "walk(bouncy)")
    measure(idle, "idle(soft)")
    unreal.EditorAssetLibrary.save_asset(DST_WALK, only_if_is_dirty=False)
    unreal.EditorAssetLibrary.save_asset(DST_IDLE, only_if_is_dirty=False)
    log("SUCCESS")


main()
