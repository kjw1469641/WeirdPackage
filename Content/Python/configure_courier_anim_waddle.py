"""Preview only (not used by the game yet): a short-legged waddle walk and scurry run for the CourierA1, made after
short-legged game characters (진우 approved the direction, 2026-11-19):
  1. always one foot on the ground while walking (no hop); the run alone has a short moment in the air
  2. legs almost straight (no squat), small quick steps
  3. the body rocks side to side with every step, toward the standing foot
  4. arms swing short, close to the body
  5. run: leaning forward, elbows bent, quick arm pumps
Builds AN_A1_Waddle_<D> and AN_A1_Scurry_<D> (D in F FL L BL B BR R FR) in /Game/Character/CourierA1/V03/Preview.
The stride follows the leg length, so each clip has its own natural ground speed (logged); matching the game's
300 / 500 cm/s is a separate decision. Ends with [CourierWaddle] SUCCESS.
"""
import math
import os
import unreal
import courier_anim_lib as lib

# Body motion (side rock and shift, torso twist, up-down bob) as a share of the original waddle. 진우 2026-11-24: "걷고 뛸 때
# 몸 흔드는 것 좀 많이 줄여야" (the quick little steps stay). Previews: WP_WADDLE_MOTION / WP_WADDLE_OUT / WP_WADDLE_ONLY
# (env) write a scaled copy elsewhere, e.g. only the forward clips, without touching the game's clips.
BODY_MOTION = float(os.environ.get("WP_WADDLE_MOTION", "0.5"))  # 진우 chose 50% from the preview videos (2026-11-24)
# The side-to-side tilt alone, on top of BODY_MOTION (진우 PIE 2026-11-24: "흔들거리는 각도도 좀만 줄이자").
ROLL_SHARE = float(os.environ.get("WP_WADDLE_ROLL", "0.5"))  # 진우 chose 50% (2026-11-24): walk tilt 3.5 -> 1.75 deg
ONLY = [d for d in os.environ.get("WP_WADDLE_ONLY", "").split(",") if d]
OUT = os.environ.get("WP_WADDLE_OUT", "/Game/Character/CourierA1/V03/Preview/")
SRC_IDLE_SOFT = "/Game/Character/CourierA1/V03/AN_A1_Idle_Soft"
FPS = 60
DIRECTIONS = [("F", 0.0), ("FL", 45.0), ("L", 90.0), ("BL", 135.0), ("B", 180.0), ("BR", 225.0), ("R", 270.0), ("FR", 315.0)]
REACH = 0.975
PROFILE = lib.load_body_profile()
TOE_LENGTH = 14.0
HEEL_LENGTH = 7.0

GAITS = {
    # cycle (s, two steps), duty (share of the cycle a foot is down: > 0.5 = always one foot down), stride (cm a planted
    # foot travels), top (hip height above the ankles' ground when the leg is straight under it, cm), lift (foot, cm)
    "Waddle": dict(frames=26, duty=0.62, stride=26.0, top=24.6, compress=0.0, lift=5.0, lean=3.0, roll=7.0, sway=3.0,
                   twist=4.0, arm=16.0, arm_out=-6.0, forearm=-40.0, forearm_in=32.0, head_level=0.7),
    "Scurry": dict(frames=22, duty=0.42, stride=32.0, top=23.0, compress=2.0, lift=10.0, lean=12.0, roll=4.0, sway=1.5,
                   twist=6.0, arm=28.0, arm_out=-6.0, forearm=-80.0, forearm_in=35.0, head_level=0.6),
}

def log(message):
    print("[CourierWaddle] {}".format(message))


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



def foot_track(t, cycle, g):
    """One foot from its touch-down: (u along the direction, lift, pitch, stance progress or None)."""
    half = g["stride"] * 0.5
    stance = g["duty"] * cycle
    t = t % cycle
    if t < stance:
        s = t / stance
        return half - g["stride"] * s, 0.0, 10.0 * max(0.0, (s - 0.7) / 0.3) ** 2, s
    p = (t - stance) / (cycle - stance)
    u = -half + g["stride"] * smooth(p)
    return u, g["lift"] * math.sin(math.pi * p), 10.0 * (1.0 - p) ** 2 - 6.0 * p ** 2, None


def make_cycle(rest, rest_comp, ground, gait, angle):
    g = GAITS[gait]
    frames_n = g["frames"]
    cycle = frames_n / float(FPS)
    theta = math.radians(angle)
    move = (math.cos(theta), math.sin(theta), 0.0)
    fwd, side = math.cos(theta), math.sin(theta)
    leg = vlen(vsub(rest_comp["calf_L"][0], rest_comp["thigh_L"][0])) + vlen(vsub(rest_comp["foot_L"][0], rest_comp["calf_L"][0]))
    reach = leg * REACH * 0.99
    hip_y = abs(rest_comp["thigh_L"][0][1])
    foot_y = abs(rest_comp["foot_L"][0][1])
    base_x = rest_comp["foot_L"][0][0]
    half = g["stride"] * 0.5
    motion = BODY_MOTION

    def hip_height(t, left, right):
        # As high as the straight-ish legs allow. While a foot is down the hip rides an arc over it (an inverted
        # pendulum: highest with the foot under the hip, lowest when both feet are down), so the body bobs from the
        # legs themselves. The run adds a small squash on each landing.
        hz = ground + g["top"]
        for track in (left, right):
            u, _, _, stance = track
            if stance is not None:
                limit = ground + math.sqrt(max(1.0, reach * reach - u * u - (foot_y - hip_y) ** 2))
                hz = min(hz, limit - g["compress"] * math.sin(math.pi * stance))
        return hz

    # The bob is cut down toward the cycle's lowest hip (never higher than the legs reach: the knees bend a little more).
    heights = []
    for index in range(frames_n):
        t = index / float(FPS)
        heights.append(hip_height(t, foot_track(t, cycle, g), foot_track(t + cycle * 0.5, cycle, g)))
    low_hip = min(heights)
    frames, worst = [], 0.0
    for index in range(frames_n):
        t = index / float(FPS)
        left = foot_track(t, cycle, g)
        right = foot_track(t + cycle * 0.5, cycle, g)
        hz = low_hip + (heights[index] - low_hip) * motion
        # Weight over the standing foot: +1 = left.
        shift = math.cos(2.0 * math.pi * (t - g["duty"] * cycle * 0.5) / cycle)
        lx, rx = left[0] * fwd, right[0] * fwd
        roll, sway, twist = g["roll"] * motion * ROLL_SHARE, g["sway"] * motion, g["twist"] * motion
        params = {
            "root:dy": sway * shift,
            "pelvis:Z": -twist * (lx - rx) / max(g["stride"], 1.0),
            "spine:Y": g["lean"] * fwd,
            "spine:X": -roll * shift - g["lean"] * 0.5 * side,
            "chest:Z": twist * 1.5 * (lx - rx) / max(g["stride"], 1.0),
            "head:Y": -g["lean"] * 0.6 * fwd,
            "head:X": roll * g["head_level"] * shift + g["lean"] * 0.3 * side,
            "upperarm_L:Y": -g["arm"] * rx / max(half, 1.0),
            "upperarm_R:Y": -g["arm"] * lx / max(half, 1.0),
            "upperarm_L:X": g["arm_out"],
            "upperarm_R:X": -g["arm_out"],
            "forearm_L:Y": g["forearm"],
            "forearm_R:Y": g["forearm"],
            "forearm_L:Z": -g["forearm_in"],
            "forearm_R:Z": g["forearm_in"],
        }
        pose = lib.copy_pose(rest)
        lib.apply_params(pose, params)
        lib.keep_arms_outside(pose, PROFILE)
        comp = lib.forward_kinematics(pose)
        lib.shift_root(pose, dz=hz - (comp["thigh_L"][0][2] + comp["thigh_R"][0][2]) * 0.5)
        for side_name, track, sign in (("L", left, 1.0), ("R", right, -1.0)):
            u, height, pitch, _ = track
            pitch *= fwd
            lift = TOE_LENGTH * math.sin(math.radians(max(pitch, 0.0))) + HEEL_LENGTH * math.sin(math.radians(max(-pitch, 0.0)))
            target = (base_x + u * move[0], sign * foot_y + u * move[1], ground + height + lift)
            foot_q = lib.qmul(lib.qaxis((0.0, 1.0, 0.0), pitch), rest_comp["foot_" + side_name][1])
            worst = max(worst, solve_leg(pose, side_name, target, (1.0, 0.25 * sign, 0.0), foot_q))
        frames.append(pose)
    frames.append(lib.copy_pose(frames[0]))
    natural_speed = g["stride"] / (g["duty"] * cycle)
    return frames, worst, natural_speed, cycle


def main():
    idle = unreal.EditorAssetLibrary.load_asset(SRC_IDLE_SOFT)
    idle_frames, idle_worlds = lib.read_local(idle)
    if lib.check_fk(idle_frames, idle_worlds) > 0.5:
        log("FAILED: forward kinematics mismatch")
        return
    rest = idle_frames[0]
    rest_comp = lib.forward_kinematics(rest)
    ground = min(rest_comp["foot_L"][0][2], rest_comp["foot_R"][0][2])
    unreal.EditorAssetLibrary.make_directory(OUT)
    ok = True
    log("body_motion={:.2f} roll_share={:.2f} out={} only={}".format(BODY_MOTION, ROLL_SHARE, OUT, ONLY or "all"))
    for gait in ("Waddle", "Scurry"):
        for name, angle in DIRECTIONS:
            if ONLY and name not in ONLY:
                continue
            frames, miss, natural, cycle = make_cycle(rest, rest_comp, ground, gait, angle)
            path = "{}AN_A1_{}_{}".format(OUT, gait, name)
            write60(SRC_IDLE_SOFT, path, frames)
            log("{}_{} cycle={:.3f}s steps/s={:.1f} natural_speed={:.0f}cm/s reach_miss={:.2f}".format(
                gait, name, cycle, 2.0 / cycle, natural, miss))
            ok = ok and miss < 2.0
    log("SUCCESS" if ok else "FAILED")


main()
