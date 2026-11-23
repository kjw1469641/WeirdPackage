"""Authors the CourierA1 jump / landing clips and the from-below carry arms (new assets in /Game/Character/CourierA1/V03).

AN_A1_CarryUnder  loop  - arms for a medium / large box held from below: elbows bent at the sides, forearms forward,
                          palms up (hand IK then puts the wrists under the box's near bottom edge)
AN_A1_Jump        once  - take-off (0 - 0.12 s), rising, then the air pose from 0.3 s; the last frame is held in the air
AN_A1_Land        once  - knees squash on touch-down, then back up to standing (feet stay planted)
Reads each result back and logs hands, feet and thumb directions. Ends with [CourierJump] SUCCESS.
"""
import unreal
import courier_anim_lib as lib

V03 = "/Game/Character/CourierA1/V03/"
SRC_IDLE_SOFT = V03 + "AN_A1_Idle_Soft"

# Forearm roll that turns the palms up once the forearm points forward (about the world X axis).
PALM_UP_ROLL = 80.0


def log(message):
    print("[CourierJump] {}".format(message))


def legs(params, thigh_l, calf_l, thigh_r, calf_r, flat_feet=True):
    """Leg bend (thigh negative = knee forward/up, calf positive = foot back); flat_feet keeps the soles level."""
    params.update({"thigh_L:Y": thigh_l, "calf_L:Y": calf_l, "thigh_R:Y": thigh_r, "calf_R:Y": calf_r})
    if flat_feet:
        params.update({"foot_L:Y": -(thigh_l + calf_l), "foot_R:Y": -(thigh_r + calf_r)})
    return params


def arms(params, y, x=0.0, forearm_y=0.0, forearm_roll=0.0):
    """Both arms mirrored: y swing (neg = forward/up), x out, forearm flex (neg = hand forward/up), roll (palm up +)."""
    params.update({"upperarm_L:Y": y, "upperarm_R:Y": y, "upperarm_L:X": x, "upperarm_R:X": -x,
                   "forearm_L:Y": forearm_y, "forearm_R:Y": forearm_y,
                   "forearm_L:X": -forearm_roll, "forearm_R:X": forearm_roll})
    return params


def make_carry_under(idle_frames, roll):
    hold = arms({"chest:Y": -5.0, "head:Y": 3.0}, y=-22.0, x=10.0, forearm_y=-62.0, forearm_roll=roll)
    breathe = arms({"chest:Y": -6.0, "head:Y": 3.0}, y=-21.0, x=10.0, forearm_y=-60.0, forearm_roll=roll)
    return lib.author(idle_frames, [(0.0, hold), (1.6, breathe)], 3.2, loop=True)


def make_jump(idle_frames):
    takeoff = arms(legs({"spine:Y": 10.0, "head:Y": -4.0}, -25.0, 40.0, -15.0, 28.0), y=25.0, x=8.0, forearm_y=-15.0)
    stretch = arms(legs({"spine:Y": -4.0, "head:Y": -8.0, "foot_L:Y": 30.0, "foot_R:Y": 30.0}, 4.0, 4.0, 8.0, 6.0, False),
                   y=-115.0, x=22.0, forearm_y=-20.0)
    air = arms(legs({"spine:Y": 2.0, "head:Y": -4.0}, -48.0, 62.0, -28.0, 48.0), y=-75.0, x=48.0, forearm_y=-35.0)
    hang = arms(legs({"spine:Y": 0.0, "head:Y": -2.0}, -44.0, 58.0, -32.0, 52.0), y=-70.0, x=52.0, forearm_y=-30.0)
    keys = [(0.0, takeoff), (0.12, stretch), (0.3, air), (0.6, hang)]
    return lib.author(idle_frames, keys, 0.6, loop=False)


def make_land(idle_frames, ground):
    touch = arms(legs({"spine:Y": 10.0}, -28.0, 48.0, -24.0, 44.0), y=-30.0, x=25.0, forearm_y=-20.0)
    squash = arms(legs({"spine:Y": 24.0, "head:Y": -12.0}, -62.0, 104.0, -56.0, 98.0), y=-38.0, x=34.0, forearm_y=-35.0)
    rebound = arms(legs({"spine:Y": 6.0, "head:Y": -3.0}, -16.0, 28.0, -14.0, 26.0), y=-8.0, x=10.0, forearm_y=-8.0)
    keys = [(0.0, touch), (0.08, squash), (0.24, rebound), (0.45, {})]
    frames = lib.author(idle_frames, keys, 0.45, loop=False)
    lib.plant_feet(frames, ground)
    return frames


def thumb_dirs(frames):
    """Mean component-space offset thumb - hand per side (cm): palms up with the hands forward -> left thumb +Y."""
    acc = {"L": [0.0, 0.0, 0.0], "R": [0.0, 0.0, 0.0]}
    for f in frames:
        comp = lib.forward_kinematics(f)
        for side in ("L", "R"):
            h, t = comp["hand_" + side][0], comp["thumb_" + side][0]
            for i in range(3):
                acc[side][i] += (t[i] - h[i]) / len(frames)
    return acc


def report(path):
    anim = unreal.EditorAssetLibrary.load_asset(path)
    frames, worlds = lib.read_local(anim)
    length = unreal.AnimationLibrary.get_sequence_length(anim)
    low = [min(w["foot_L"][2], w["foot_R"][2]) for w in worlds]
    hand = worlds[0]["hand_L"]
    shoulder = worlds[0]["upperarm_L"]
    log("{} length={:.2f}s keys={} lowest_foot[{:.1f},{:.1f}] hand_L0=({:.0f},{:.0f},{:.0f}) shoulder_L0=({:.0f},{:.0f},{:.0f})".format(
        path.split("/")[-1], length, len(frames), min(low), max(low), hand[0], hand[1], hand[2], shoulder[0], shoulder[1], shoulder[2]))
    return frames, worlds


def main():
    idle = unreal.EditorAssetLibrary.load_asset(SRC_IDLE_SOFT)
    idle_frames, idle_worlds = lib.read_local(idle)
    error = lib.check_fk(idle_frames, idle_worlds)
    log("FK check worst error {:.3f} cm".format(error))
    if error > 0.5:
        log("FAILED: forward kinematics mismatch, nothing written")
        return
    ground = min(min(w["foot_L"][2], w["foot_R"][2]) for w in idle_worlds)
    rest = thumb_dirs(idle_frames[:1])
    log("rest thumbs L={} R={}".format(["{:.1f}".format(v) for v in rest["L"]], ["{:.1f}".format(v) for v in rest["R"]]))

    # Pick the roll sign that turns the palms up: with the forearms forward the left thumb must point outward (+Y)
    # and the right one -Y.
    choice = None
    for roll in (PALM_UP_ROLL, -PALM_UP_ROLL):
        thumbs = thumb_dirs(make_carry_under(idle_frames, roll)[:1])
        log("roll {:+.0f}: thumb L={} R={}".format(roll, ["{:.1f}".format(v) for v in thumbs["L"]], ["{:.1f}".format(v) for v in thumbs["R"]]))
        if thumbs["L"][1] > 0.0 and thumbs["R"][1] < 0.0 and choice is None:
            choice = roll
    if choice is None:
        log("FAILED: no forearm roll turns both palms up, nothing written")
        return
    log("palm-up roll {:+.0f}".format(choice))

    builds = [("AN_A1_CarryUnder", make_carry_under(idle_frames, choice)),
              ("AN_A1_Jump", make_jump(idle_frames)),
              ("AN_A1_Land", make_land(idle_frames, ground))]
    for name, frames in builds:
        lib.write(SRC_IDLE_SOFT, V03 + name, frames)
    ok = True
    for name, _ in builds:
        frames, worlds = report(V03 + name)
        if name == "AN_A1_Land":
            drift = max(abs(min(w["foot_L"][2], w["foot_R"][2]) - ground) for w in worlds)
            log("AN_A1_Land feet off the ground by at most {:.1f} cm".format(drift))
            ok = ok and drift < 1.5
        if name == "AN_A1_CarryUnder":
            thumbs = thumb_dirs(frames)
            ok = ok and thumbs["L"][1] > 0.0 and thumbs["R"][1] < 0.0
    if not ok:
        log("FAILED: checks did not pass (assets written; rerun after fixing)")
        return
    log("SUCCESS")


main()
