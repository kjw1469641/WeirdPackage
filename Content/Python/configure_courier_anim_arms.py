"""Bent-elbow arms for the CourierA1 idle (진우's sketch, 2026-11-20): the upper arm stays down along the body side,
the elbow sits at belly height there, and the forearm bends forward from it instead of the whole arm hanging straight.

Creates /Game/Character/CourierA1/V03/AN_A1_Idle_Bent from AN_A1_Idle_Soft (breathing kept). The walk / run preview
(configure_courier_anim_waddle.py) uses the same elbow bend. Logs where the hands end up relative to the belly.
Ends with [CourierArms] SUCCESS.
"""
import unreal
import courier_anim_lib as lib

V03 = "/Game/Character/CourierA1/V03/"
SRC = V03 + "AN_A1_Idle_Soft"
DST = V03 + "AN_A1_Idle_Bent"
# Forearm flex (negative = hand forward and up), upper arm swing (negative = forward), upper arm out (+ = away).
ELBOW_BEND = -40.0
UPPER_SWING = 4.0
UPPER_OUT = -6.0
# Forearm turned in toward the belly (about the vertical): the hands hang relaxed against the body instead of being
# held out to the sides (진우: held out means the arms work against gravity all the time).
FOREARM_IN = 32.0


def log(message):
    print("[CourierArms] {}".format(message))


def bend(frames):
    for f in frames:
        lib.apply_params(f, {"upperarm_L:Y": UPPER_SWING, "upperarm_R:Y": UPPER_SWING,
                             "upperarm_L:X": UPPER_OUT, "upperarm_R:X": -UPPER_OUT,
                             "forearm_L:Y": ELBOW_BEND, "forearm_R:Y": ELBOW_BEND,
                             "forearm_L:Z": -FOREARM_IN, "forearm_R:Z": FOREARM_IN})
    return frames


def main():
    anim = unreal.EditorAssetLibrary.load_asset(SRC)
    frames, worlds = lib.read_local(anim)
    if lib.check_fk(frames, worlds) > 0.5:
        log("FAILED: forward kinematics mismatch")
        return
    before = lib.forward_kinematics(frames[0])
    bend(frames)
    # Rest the arms on the round body instead of inside it (blender_courier_body_profile.py outline).
    profile = lib.load_body_profile()
    left = max(lib.keep_arms_outside(f, profile) for f in frames)
    log("arms kept outside the body, worst remaining penetration {:.1f} cm".format(left))
    comp = lib.forward_kinematics(frames[0])
    for part, p in lib._arm_points(comp, "L"):
        log("  {} at ({:.0f},{:.0f},{:.0f}) clearance {:.1f}".format(part, p[0], p[1], p[2], lib.body_clearance(profile, p)))
    after = lib.forward_kinematics(frames[0])
    for side in ("L",):
        log("elbow {} ({:.0f},{:.0f},{:.0f}) -> ({:.0f},{:.0f},{:.0f}); hand ({:.0f},{:.0f},{:.0f}) -> ({:.0f},{:.0f},{:.0f})".format(
            side, *before["forearm_" + side][0], *after["forearm_" + side][0], *before["hand_" + side][0], *after["hand_" + side][0]))
    lib.write(SRC, DST, frames)
    log("SUCCESS")


main()
