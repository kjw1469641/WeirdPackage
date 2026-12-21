"""Carry numbers of courier looks B, C, D (UCourierLookDefinition: CarryReach, CarryReachPivotForward, MaxArmStretch,
FirstPersonArmStretch, CarryGripPullBack, CarryHoldDrop; 0 = A1's). Their arms are much shorter than A1's 62 cm (shoulder
to wrist: B 45, C 28, D 35), so with the box where A1 holds it the hands stopped 25-45 cm short of the grips (2026-12-15
showcase). 2026-12-21: each look also gets its own body front (BodyFrontProfile) from
data/courier_body_front.json (scratch/carry/body_front.py + make_profiles.py in Blender), not A1's belly.
Env LOOK_CARRY="B:reach,pivot,stretch,fp_stretch,grip_back,hold_drop;C:..." overrides the values below (trials).
Commandlet; verifies by reading back; ends with [CourierLookCarry] SUCCESS."""
import json
import os
import unreal

VALUES = {
    # key: (CarryReach, CarryReachPivotForward, MaxArmStretch, FirstPersonArmStretch, CarryGripPullBack, CarryHoldDrop)
    "B": (0.0, 0.0, 1.5, 2.4, 0.0, 0.0),
    # C (28 cm arm): box low and close, grips 16 cm toward the body (2026-12-21 trial "시안 2", walk hand gap 31 -> 16 cm)
    # Third-person MaxArmStretch C 1.6, D 1.4 (2026-12-21, 진우: others must not see stretched arms; measured C 1.30x, D 1.25x)
    "C": (34.0, 30.0, 1.6, 3.0, 16.0, 32.0),
    "D": (0.0, 0.0, 1.4, 2.8, 0.0, 0.0),
}
FIELDS = ("carry_reach", "carry_reach_pivot_forward", "max_arm_stretch", "first_person_arm_stretch",
          "carry_grip_pull_back", "carry_hold_drop")
PROFILE_PATH = os.path.join(os.path.dirname(os.path.abspath(__file__)), "data", "courier_body_front.json")


def log(message):
    print("[CourierLookCarry] {}".format(message))


def main():
    values = dict(VALUES)
    for part in [p for p in os.environ.get("LOOK_CARRY", "").split(";") if p]:
        key, nums = part.split(":")
        values[key] = tuple(float(v) for v in nums.split(","))
    profiles = json.load(open(PROFILE_PATH))
    for key, nums in values.items():
        path = "/Game/Character/CourierLooks/DA_CourierLook_{}".format(key)
        da = unreal.EditorAssetLibrary.load_asset(path)
        if da is None:
            log("FAILED: missing " + path)
            return
        for field, value in zip(FIELDS, nums):
            da.set_editor_property(field, value)
        profile = [unreal.Vector2D(z, front) for z, front in profiles[key]]
        da.set_editor_property("body_front_profile", profile)
        got = tuple(round(da.get_editor_property(f), 3) for f in FIELDS)
        got_profile = [(round(p.x, 1), round(p.y, 1)) for p in da.get_editor_property("body_front_profile")]
        if got != tuple(round(v, 3) for v in nums) or got_profile != [(round(z, 1), round(f, 1)) for z, f in profiles[key]]:
            log("FAILED: {} read back {} profile {}".format(key, got, got_profile[:4]))
            return
        unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)
        log("{} {} profile {} points, belly {:.1f}".format(key, dict(zip(FIELDS, got)), len(got_profile),
                                                         max(f for z, f in got_profile if 60 <= z <= 100)))
    log("SUCCESS")


main()
