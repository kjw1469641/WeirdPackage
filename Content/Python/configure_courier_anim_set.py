"""Authors the CourierA1 prototype animation set (new assets in /Game/Character/CourierA1/V03, originals untouched).

AN_A1_Run        loop  - run cycle from the original walk: bigger legs, pumping bent arms, forward lean, planted feet
AN_A1_CarryPose  loop  - both arms forward holding a box (used on the arms only, over any locomotion, plus hand IK)
AN_A1_Fall       loop  - in the air: legs tucked, arms up and flailing
AN_A1_Throw      once  - two-handed heave: wind up over the head, push forward, follow through
AN_A1_Interact   once  - right hand reaches forward and presses
AN_A1_Hit        once  - knocked back a step, arms thrown out, recover
AN_A1_Stumble    once  - feet slip forward, sit down hard, get back up
AN_A1_Downed     loop  - lying on the back, arms spread, slow breathing
Reads each result back and logs its length and a few bone checks. Ends with [CourierSet] SUCCESS.
"""
import math
import unreal
import courier_anim_lib as lib

V03 = "/Game/Character/CourierA1/V03/"
SRC_WALK = V03 + "AN_A1_Walk"
SRC_IDLE_SOFT = V03 + "AN_A1_Idle_Soft"


def log(message):
    print("[CourierSet] {}".format(message))


def arms(side_params, y, x=0.0, z=0.0, forearm_y=0.0):
    """Both arms mirrored: y swing (neg = forward/up), x out (+ = away from body), z inward (+ = toward the middle)."""
    side_params.update({"upperarm_L:Y": y, "upperarm_R:Y": y, "upperarm_L:X": x, "upperarm_R:X": -x,
                        "upperarm_L:Z": -z, "upperarm_R:Z": z, "forearm_L:Y": forearm_y, "forearm_R:Y": forearm_y})
    return side_params


def make_run(walk_frames, walk_worlds):
    frames = [lib.copy_pose(f) for f in walk_frames]
    ground = min(min(w["foot_L"][2], w["foot_R"][2]) for w in walk_worlds)
    lib.amplify(frames, ["thigh_L", "calf_L", "foot_L", "thigh_R", "calf_R", "foot_R"], 3.3)
    lib.amplify(frames, ["upperarm_L", "upperarm_R"], 2.6)
    lib.amplify(frames, ["spine", "chest"], 2.5)
    count = len(frames)
    for index, f in enumerate(frames):
        phase = 2.0 * math.pi * index / count
        lib.apply_params(f, {"spine:Y": 12.0, "head:Y": -6.0, "forearm_L:Y": -70.0, "forearm_R:Y": -70.0,
                             "upperarm_L:X": 10.0, "upperarm_R:X": -10.0})
    lib.plant_feet(frames, ground)
    for index, f in enumerate(frames):
        phase = 2.0 * math.pi * index / count
        lib.shift_spine_up(f, 3.0 * max(0.0, math.sin(2.0 * phase)))
        comp = lib.forward_kinematics(f)
        standing_left = comp["foot_L"][0][2] <= comp["foot_R"][0][2]
        lib.shift_root(f, dy=2.5 * (1.0 if standing_left else -1.0) * abs(math.sin(phase)))
    frames.append(lib.copy_pose(frames[0]))
    return frames


def make_carry(idle_frames):
    keys = [(0.0, arms({"chest:Y": -4.0}, y=-60.0, z=14.0, forearm_y=-18.0)),
            (1.6, arms({"chest:Y": -5.0}, y=-58.0, z=14.0, forearm_y=-16.0))]
    return lib.author(idle_frames, keys, 3.2, loop=True)


def make_fall(idle_frames):
    base = {"spine:Y": -6.0, "thigh_L:Y": -35.0, "calf_L:Y": 50.0, "thigh_R:Y": -18.0, "calf_R:Y": 32.0}
    a = dict(base, **{"upperarm_L:X": 75.0, "upperarm_R:X": -65.0, "forearm_L:X": 20.0, "forearm_R:X": -25.0,
                      "upperarm_L:Y": -15.0, "upperarm_R:Y": 5.0, "thigh_L:Y": -38.0, "thigh_R:Y": -14.0})
    b = dict(base, **{"upperarm_L:X": 62.0, "upperarm_R:X": -78.0, "forearm_L:X": 28.0, "forearm_R:X": -18.0,
                      "upperarm_L:Y": 5.0, "upperarm_R:Y": -15.0, "thigh_L:Y": -30.0, "thigh_R:Y": -22.0})
    return lib.author(idle_frames, [(0.0, a), (0.3, b)], 0.6, loop=True)


def make_throw(idle_frames):
    carry = arms({}, y=-60.0, z=14.0, forearm_y=-18.0)
    keys = [(0.0, carry),
            (0.18, arms({"spine:Y": -12.0, "head:Y": -6.0}, y=-160.0, z=10.0, forearm_y=-45.0)),
            (0.30, arms({"spine:Y": 18.0, "head:Y": 4.0}, y=-95.0, z=8.0, forearm_y=-5.0)),
            (0.45, arms({"spine:Y": 10.0}, y=-70.0, z=4.0, forearm_y=0.0)),
            (0.70, {})]
    return lib.author(idle_frames, keys, 0.7, loop=False)


def make_interact(idle_frames):
    reach = {"spine:Y": 6.0, "upperarm_R:Y": -78.0, "upperarm_R:Z": 6.0, "forearm_R:Y": -8.0, "head:Y": 4.0}
    press = dict(reach, **{"upperarm_R:Y": -84.0, "forearm_R:Y": -2.0, "spine:Y": 8.0})
    keys = [(0.0, {}), (0.16, reach), (0.26, press), (0.34, reach), (0.55, {})]
    return lib.author(idle_frames, keys, 0.55, loop=False)


def make_hit(idle_frames):
    hit = {"spine:Y": -16.0, "spine:X": 6.0, "head:Y": -12.0, "upperarm_L:X": 30.0, "upperarm_R:X": -24.0,
           "forearm_L:Y": -20.0, "forearm_R:Y": -25.0, "upperarm_L:Y": 10.0, "upperarm_R:Y": 8.0}
    keys = [(0.0, {}), (0.07, hit), (0.18, dict(hit, **{"spine:Y": -10.0})), (0.45, {})]
    return lib.author(idle_frames, keys, 0.45, loop=False)


def make_stumble(idle_frames):
    flail = {"upperarm_L:X": 80.0, "upperarm_R:X": -80.0, "forearm_L:X": 20.0, "forearm_R:X": -20.0}
    slip = dict(flail, **{"thigh_L:Y": -60.0, "thigh_R:Y": -45.0, "calf_L:Y": 10.0, "calf_R:Y": 20.0,
                          "spine:Y": -25.0, "head:Y": -10.0, "root:dz": 6.0})
    sit = {"thigh_L:Y": -85.0, "thigh_R:Y": -80.0, "calf_L:Y": 25.0, "calf_R:Y": 30.0, "spine:Y": -10.0,
           "root:dz": -17.0, "upperarm_L:X": 35.0, "upperarm_R:X": -35.0, "upperarm_L:Y": 25.0, "upperarm_R:Y": 25.0}
    rise = {"thigh_L:Y": -40.0, "thigh_R:Y": -40.0, "calf_L:Y": 70.0, "calf_R:Y": 70.0, "spine:Y": 20.0,
            "root:dz": -14.0, "upperarm_L:Y": -30.0, "upperarm_R:Y": -30.0}
    keys = [(0.0, {}), (0.18, slip), (0.38, sit), (0.62, sit), (0.85, rise), (1.1, {})]
    return lib.author(idle_frames, keys, 1.1, loop=False)


def make_downed(idle_frames):
    # Lying on the back: pitch the whole body back about the feet, lift it so the back rests on the floor,
    # and slide it forward so it lies over the capsule.
    lie = {"root:Y": -88.0, "root:dz": 34.0, "root:dx": 80.0, "upperarm_L:X": 70.0, "upperarm_R:X": -70.0,
           "thigh_L:Y": -15.0, "thigh_R:Y": -10.0, "calf_L:Y": 20.0, "calf_R:Y": 15.0, "head:Y": 8.0}
    breathe = dict(lie, **{"chest:Y": -3.0, "upperarm_L:X": 72.0, "upperarm_R:X": -72.0})
    return lib.author(idle_frames, [(0.0, lie), (1.2, breathe)], 2.4, loop=True)


def report(path):
    anim = unreal.EditorAssetLibrary.load_asset(path)
    frames, worlds = lib.read_local(anim)
    length = unreal.AnimationLibrary.get_sequence_length(anim)
    low = min(min(w["foot_L"][2], w["foot_R"][2]) for w in worlds)
    head = [w["head"][2] for w in worlds]
    hands = [(w["hand_L"], w["hand_R"]) for w in worlds]
    hand_x = max(max(h[0][0], h[1][0]) for h in hands)
    hand_z = max(max(h[0][2], h[1][2]) for h in hands)
    log("{} length={:.2f}s keys={} lowest_foot={:.1f} head_z[{:.0f},{:.0f}] hands max_x={:.0f} max_z={:.0f}".format(
        path.split("/")[-1], length, len(frames), low, min(head), max(head), hand_x, hand_z))


def main():
    walk = unreal.EditorAssetLibrary.load_asset(SRC_WALK)
    idle = unreal.EditorAssetLibrary.load_asset(SRC_IDLE_SOFT)
    walk_frames, walk_worlds = lib.read_local(walk)
    idle_frames, idle_worlds = lib.read_local(idle)
    error = max(lib.check_fk(walk_frames, walk_worlds), lib.check_fk(idle_frames, idle_worlds))
    log("FK check worst error {:.3f} cm".format(error))
    if error > 0.5:
        log("FAILED: forward kinematics mismatch, nothing written")
        return
    builds = [("AN_A1_Run", make_run(walk_frames, walk_worlds)),
              ("AN_A1_CarryPose", make_carry(idle_frames)),
              ("AN_A1_Fall", make_fall(idle_frames)),
              ("AN_A1_Throw", make_throw(idle_frames)),
              ("AN_A1_Interact", make_interact(idle_frames)),
              ("AN_A1_Hit", make_hit(idle_frames)),
              ("AN_A1_Stumble", make_stumble(idle_frames)),
              ("AN_A1_Downed", make_downed(idle_frames))]
    for name, frames in builds:
        lib.write(SRC_IDLE_SOFT, V03 + name, frames)
        report(V03 + name)
    run = unreal.EditorAssetLibrary.load_asset(V03 + "AN_A1_Run")
    log("AN_A1_Run stance foot speed {:.0f} cm/s at play rate 1".format(lib.stance_speed(run)))
    log("SUCCESS")


main()
