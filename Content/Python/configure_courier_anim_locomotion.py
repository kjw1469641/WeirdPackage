"""Authors the CourierA1 8-direction walk and run (new assets in /Game/Character/CourierA1/V03, 60 fps).

AN_A1_Walk8_<D> / AN_A1_Run8_<D>, D in F FL L BL B BR R FR (L = the character's own left, +Y in mesh space).
Built from scratch instead of amplifying the old walk: the old clips covered 84 / 99 cm/s and had to play 3.6x / 5x
fast at 300 / 500 cm/s, which made the tiny legs scurry. These are bouncy jogs that cover the real speed at play
rate 1: every step is a short hop (stance, then a moment in the air), the body squashes on each landing and floats up,
sways and rolls over the standing foot, the hips twist with the legs and the arms swing against them.

The legs are solved with two-bone IK onto foot paths that move backwards along the movement direction at exactly
the ground speed while planted (no sliding), so the same code makes every direction. All sixteen clips have the same
length, so the AnimInstance can run them from one shared phase and blend any two of them.

AN_A1_CarryLow: arms for a medium / large box hugged low with the hands on its sides (hand IK finishes the grip).

Reads every clip back: implied ground speed, lowest foot and reach. Ends with [CourierLoco] SUCCESS.
"""
import math
import unreal
import courier_anim_lib as lib

V03 = "/Game/Character/CourierA1/V03/"
SRC_IDLE_SOFT = V03 + "AN_A1_Idle_Soft"
FPS = 60
CYCLE_FRAMES = 26                     # 0.433 s per cycle (two steps): about 4.6 steps a second
DIRECTIONS = [("F", 0.0), ("FL", 45.0), ("L", 90.0), ("BL", 135.0), ("B", 180.0), ("BR", 225.0), ("R", 270.0), ("FR", 315.0)]

GAITS = {
    "Walk8": dict(speed=300.0, duty=0.24, lift=8.0, compress=3.0, float_up=2.5, lean=7.0, arm=26.0, arm_out=2.0,
                  forearm=-32.0, twist=8.0, roll=6.0, sway=1.6, squash=1.6, flap=3.0, head_bob=3.0, width=1.5),
    "Run8": dict(speed=500.0, duty=0.18, lift=12.0, compress=4.0, float_up=4.5, lean=15.0, arm=42.0, arm_out=-7.0,
                 forearm=-78.0, twist=10.0, roll=5.0, sway=1.2, squash=2.6, flap=2.0, head_bob=4.0, width=2.5),
}
REACH = 0.975        # fraction of the full leg length the IK may use
TOE_LENGTH = 14.0    # cm in front of the ankle (a pitched-down foot lifts the ankle so the toe stays above ground)
HEEL_LENGTH = 7.0


def log(message):
    print("[CourierLoco] {}".format(message))


# ---- small vector helpers (cm, component space) ----
def vadd(a, b):
    return (a[0] + b[0], a[1] + b[1], a[2] + b[2])


def vsub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def vscale(a, k):
    return (a[0] * k, a[1] * k, a[2] * k)


def vdot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def vlen(a):
    return math.sqrt(vdot(a, a))


def vnorm(a):
    n = vlen(a) or 1.0
    return vscale(a, 1.0 / n)


def vcross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def qarc(v0, v1):
    """Shortest rotation taking direction v0 to v1."""
    v0, v1 = vnorm(v0), vnorm(v1)
    d = max(-1.0, min(1.0, vdot(v0, v1)))
    if d > 0.999999:
        return (0.0, 0.0, 0.0, 1.0)
    axis = vcross(v0, v1)
    if vlen(axis) < 1e-6:
        axis = (0.0, 0.0, 1.0)
    return lib.qaxis(vnorm(axis), math.degrees(math.acos(d)))


def set_world_rotation(pose, comp, bone, world_q):
    parent = lib.PARENT[bone]
    t, _ = pose[bone]
    pose[bone] = (t, lib.qnorm(lib.qmul(lib.qinv(comp[parent][1]), world_q)))


def solve_leg(pose, side, target, pole, foot_world_q):
    """Two-bone IK: thigh and calf aim so the ankle reaches target, knee toward pole; then the foot's world rotation."""
    thigh, calf, foot = "thigh_" + side, "calf_" + side, "foot_" + side
    comp = lib.forward_kinematics(pose)
    hip, knee0, ankle0 = comp[thigh][0], comp[calf][0], comp[foot][0]
    a, b = vlen(vsub(knee0, hip)), vlen(vsub(ankle0, knee0))
    to_target = vsub(target, hip)
    wanted = vlen(to_target)
    d = max(abs(a - b) + 0.5, min(wanted, (a + b) * REACH))
    direction = vnorm(to_target)
    cos_a = max(-1.0, min(1.0, (a * a + d * d - b * b) / (2.0 * a * d)))
    sin_a = math.sqrt(max(0.0, 1.0 - cos_a * cos_a))
    bend = vsub(pole, vscale(direction, vdot(pole, direction)))
    bend = vnorm(bend)
    knee = vadd(hip, vadd(vscale(direction, a * cos_a), vscale(bend, a * sin_a)))
    ankle = vadd(hip, vscale(direction, d))

    set_world_rotation(pose, comp, thigh, lib.qmul(qarc(vsub(knee0, hip), vsub(knee, hip)), comp[thigh][1]))
    comp = lib.forward_kinematics(pose)
    knee1, ankle1 = comp[calf][0], comp[foot][0]
    set_world_rotation(pose, comp, calf, lib.qmul(qarc(vsub(ankle1, knee1), vsub(ankle, knee1)), comp[calf][1]))
    comp = lib.forward_kinematics(pose)
    set_world_rotation(pose, comp, foot, foot_world_q)
    return wanted - d   # > 0: the target was out of reach by this much


# ---- gait ----
def smooth(x):
    return 0.5 - 0.5 * math.cos(math.pi * max(0.0, min(1.0, x)))


def foot_track(t, cycle, g):
    """One foot over the cycle starting at its touch-down: (u along the direction, height, pitch, stance 0..1 or None)."""
    stride = g["speed"] * g["duty"] * cycle
    half = stride * 0.5
    stance_time = g["duty"] * cycle
    t = t % cycle
    if t < stance_time:
        s = t / stance_time
        u = half - stride * s
        # Heel comes up over the last part of the stance (toes down, pushing off).
        pitch = 14.0 * max(0.0, (s - 0.65) / 0.35) ** 2
        return u, 0.0, pitch, s
    p = (t - stance_time) / (cycle - stance_time)
    u = -half + stride * smooth(p)
    # Lift peaks a little early (knee up, then reach for the next step).
    height = g["lift"] * math.sin(math.pi * min(1.0, p ** 0.8))
    pitch = 14.0 * (1.0 - p) ** 2 - 10.0 * p ** 2
    return u, height, pitch, None


def hip_height(t, cycle, g, hip_touchdown):
    """Two bounces a cycle: squash while a foot is down, float up in the short hop between steps."""
    step = cycle * 0.5
    stance_time = g["duty"] * cycle
    t = t % step
    if t < stance_time:
        return hip_touchdown - g["compress"] * math.sin(math.pi * t / stance_time), -math.sin(math.pi * t / stance_time)
    f = (t - stance_time) / (step - stance_time)
    return hip_touchdown + g["float_up"] * math.sin(math.pi * f), math.sin(math.pi * f)


def make_cycle(rest, rest_comp, ground, gait, angle):
    g = GAITS[gait]
    cycle = CYCLE_FRAMES / float(FPS)
    stride = g["speed"] * g["duty"] * cycle
    half = stride * 0.5
    theta = math.radians(angle)
    move = (math.cos(theta), math.sin(theta), 0.0)
    fwd = math.cos(theta)
    side = math.sin(theta)
    leg = vlen(vsub(rest_comp["calf_L"][0], rest_comp["thigh_L"][0])) + vlen(vsub(rest_comp["foot_L"][0], rest_comp["calf_L"][0]))
    hip_y = rest_comp["thigh_L"][0][1]
    foot_y = abs(rest_comp["foot_L"][0][1]) + g["width"]
    base_x = rest_comp["foot_L"][0][0] + 1.5 * fwd
    # Hip height at touch-down: the leg (reach-limited) just spans half a stride plus the sideways offset.
    lateral = abs(foot_y - abs(hip_y)) + abs(side) * half * 0.0
    hip_touchdown = ground + math.sqrt(max(1.0, (leg * REACH * 0.985) ** 2 - half ** 2 - lateral ** 2))
    hip_rest_z = (rest_comp["thigh_L"][0][2] + rest_comp["thigh_R"][0][2]) * 0.5

    frames, worst_miss = [], 0.0
    for index in range(CYCLE_FRAMES):
        t = index / float(FPS)
        left = foot_track(t, cycle, g)
        right = foot_track(t + cycle * 0.5, cycle, g)
        hz, bounce = hip_height(t, cycle, g, hip_touchdown)
        # x of each foot along the body (for arm swing and hip twist): positive = in front.
        lx, rx = left[0] * fwd, right[0] * fwd
        # Weight shift: +1 over the left foot (mid left stance), -1 over the right.
        shift = math.cos(2.0 * math.pi * (t - g["duty"] * cycle * 0.5) / cycle)
        params = {
            "root:dy": g["sway"] * shift,
            "pelvis:Z": -g["twist"] * (lx - rx) / max(stride, 1.0),
            "spine:Y": g["lean"] * fwd + 2.0 * max(0.0, -bounce),
            "spine:X": -g["roll"] * shift - g["lean"] * 0.6 * side,
            "chest:Z": g["twist"] * 1.7 * (lx - rx) / max(stride, 1.0),
            "head:Y": -g["lean"] * 0.55 * fwd - g["head_bob"] * bounce,
            "head:X": g["roll"] * 0.6 * shift + g["lean"] * 0.3 * side,
            "spine:up": g["squash"] * bounce,
            "upperarm_L:Y": -g["arm"] * rx / max(half, 1.0),
            "upperarm_R:Y": -g["arm"] * lx / max(half, 1.0),
            "upperarm_L:X": g["arm_out"] + g["flap"] * (0.5 + 0.5 * bounce) * (0.4 + 0.6 * abs(side)),
            "upperarm_R:X": -(g["arm_out"] + g["flap"] * (0.5 + 0.5 * bounce) * (0.4 + 0.6 * abs(side))),
            "forearm_L:Y": g["forearm"] - 10.0 * max(0.0, -rx / max(half, 1.0)),
            "forearm_R:Y": g["forearm"] - 10.0 * max(0.0, -lx / max(half, 1.0)),
        }
        pose = lib.copy_pose(rest)
        lib.apply_params(pose, params)
        comp = lib.forward_kinematics(pose)
        current = (comp["thigh_L"][0][2] + comp["thigh_R"][0][2]) * 0.5
        lib.shift_root(pose, dz=hz - current)

        for side_name, track, sign in (("L", left, 1.0), ("R", right, -1.0)):
            u, height, pitch, _ = track
            pitch *= fwd
            lift = TOE_LENGTH * math.sin(math.radians(max(pitch, 0.0))) + HEEL_LENGTH * math.sin(math.radians(max(-pitch, 0.0)))
            target = (base_x + u * move[0], sign * foot_y + u * move[1], ground + height + lift)
            foot_q = lib.qmul(lib.qaxis((0.0, 1.0, 0.0), pitch), rest_comp["foot_" + side_name][1])
            pole = (1.0, 0.25 * sign, 0.0)
            worst_miss = max(worst_miss, solve_leg(pose, side_name, target, pole, foot_q))
        frames.append(pose)
    frames.append(lib.copy_pose(frames[0]))
    return frames, worst_miss, hip_touchdown - hip_rest_z, stride


def make_carry_low(idle_frames):
    def arms(params, y, x, forearm_y):
        params.update({"upperarm_L:Y": y, "upperarm_R:Y": y, "upperarm_L:X": x, "upperarm_R:X": -x,
                       "forearm_L:Y": forearm_y, "forearm_R:Y": forearm_y})
        return params
    hold = arms({"chest:Y": 3.0, "head:Y": -2.0}, y=-34.0, x=16.0, forearm_y=-48.0)
    breathe = arms({"chest:Y": 2.0, "head:Y": -2.0}, y=-33.0, x=16.0, forearm_y=-46.0)
    return lib.author(idle_frames, [(0.0, hold), (1.6, breathe)], 3.2, loop=True)


def write60(src_path, dst_path, frames):
    # Rewrite an existing clip in place (the AnimInstance references it), otherwise start from a copy of the idle.
    if unreal.EditorAssetLibrary.does_asset_exist(dst_path):
        anim = unreal.EditorAssetLibrary.load_asset(dst_path)
    else:
        anim = unreal.EditorAssetLibrary.duplicate_asset(src_path, dst_path)
    if anim is None:
        raise RuntimeError("could not create or load {}".format(dst_path))
    controller = anim.get_editor_property("controller")
    controller.open_bracket(unreal.Text("Courier locomotion"), True)
    controller.set_frame_rate(unreal.FrameRate(FPS, 1), True)
    controller.set_number_of_frames(unreal.FrameNumber(len(frames) - 1), True)
    for bone in lib.ORDER:
        positions = [unreal.Vector(*f[bone][0]) for f in frames]
        rotations = [unreal.Quat(*f[bone][1]) for f in frames]
        scales = [unreal.Vector(lib.RIG_SCALE, lib.RIG_SCALE, lib.RIG_SCALE) if bone == "A1_Rig" else unreal.Vector(1, 1, 1) for _ in frames]
        if not controller.set_bone_track_keys(bone, positions, rotations, scales, True):
            raise RuntimeError("set_bone_track_keys failed for {} on {}".format(bone, dst_path))
    controller.close_bracket(True)
    unreal.EditorAssetLibrary.save_asset(dst_path, only_if_is_dirty=False)
    return anim


def sample_worlds(anim):
    """Component-space bone positions at every 60 fps key (the frame-based readers count at the 30 fps sampling rate)."""
    options = unreal.AnimPoseEvaluationOptions()
    worlds = []
    for index in range(CYCLE_FRAMES + 1):
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(anim, index / float(FPS), options)
        world = {}
        for bone in ("foot_L", "foot_R", "thigh_L"):
            t = unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD).translation
            world[bone] = (t.x, t.y, t.z)
        worlds.append(world)
    return worlds


def ground_speed_along(anim, angle):
    """Speed (cm/s) the planted foot moves backwards along the direction, at play rate 1."""
    worlds = sample_worlds(anim)
    count = len(worlds)
    length = unreal.AnimationLibrary.get_sequence_length(anim)
    dt = 1.0 / FPS
    ground = min(min(w["foot_L"][2], w["foot_R"][2]) for w in worlds)
    theta = math.radians(angle)
    speeds = []
    for foot in ("foot_L", "foot_R"):
        for i in range(count - 1):
            a, b = worlds[i][foot], worlds[i + 1][foot]
            if a[2] <= ground + 0.5 and b[2] <= ground + 0.5:
                along = (a[0] - b[0]) * math.cos(theta) + (a[1] - b[1]) * math.sin(theta)
                speeds.append(along / dt)
    low = [min(w["foot_L"][2], w["foot_R"][2]) for w in worlds]
    gap = min(abs(w["foot_L"][1] - w["foot_R"][1]) for w in worlds)
    return (sum(speeds) / len(speeds) if speeds else 0.0), min(low), max(low), length, gap


def main():
    idle = unreal.EditorAssetLibrary.load_asset(SRC_IDLE_SOFT)
    idle_frames, idle_worlds = lib.read_local(idle)
    error = lib.check_fk(idle_frames, idle_worlds)
    log("FK check worst error {:.3f} cm".format(error))
    if error > 0.5:
        log("FAILED: forward kinematics mismatch, nothing written")
        return
    rest = idle_frames[0]
    rest_comp = lib.forward_kinematics(rest)
    ground = min(rest_comp["foot_L"][0][2], rest_comp["foot_R"][0][2])
    log("rest ankle height {:.1f} cm, hip {:.1f} cm".format(ground, rest_comp["thigh_L"][0][2]))

    ok = True
    for gait in ("Walk8", "Run8"):
        for name, angle in DIRECTIONS:
            frames, miss, hip_drop, stride = make_cycle(rest, rest_comp, ground, gait, angle)
            path = "{}AN_A1_{}_{}".format(V03, gait, name)
            anim = write60(SRC_IDLE_SOFT, path, frames)
            speed, low, high, length, gap = ground_speed_along(anim, angle)
            want = GAITS[gait]["speed"]
            log("{}_{} len={:.3f}s stride={:.1f} hip_drop={:.1f} reach_miss={:.2f} ground_speed={:.0f} (want {:.0f}) lowest_foot[{:.1f},{:.1f}] min_foot_gap_y={:.1f}".format(
                gait, name, length, stride, hip_drop, miss, speed, want, low, high, gap))
            ok = ok and abs(speed - want) < want * 0.08 and miss < 1.5 and low > ground - 1.0 and gap > 6.0

    carry = make_carry_low(idle_frames)
    lib.write(SRC_IDLE_SOFT, V03 + "AN_A1_CarryLow", carry)
    log("AN_A1_CarryLow written ({} keys)".format(len(carry)))
    if not ok:
        log("FAILED: a clip is off (assets written; fix and rerun)")
        return
    log("SUCCESS")


main()
