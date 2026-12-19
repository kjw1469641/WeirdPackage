"""Carry numbers of courier looks B, C, D (UCourierLookDefinition: CarryReach, CarryReachPivotForward, MaxArmStretch,
FirstPersonArmStretch; 0 = A1's). Their arms are much shorter than A1's 62 cm (shoulder to wrist: B 45, C 28, D 35),
so with the box where A1 holds it the hands stopped 25-45 cm short of the grips (2026-12-15 showcase).
Env LOOK_CARRY="B:reach,pivot,stretch,fp_stretch;C:..." overrides the values below (trials).
Commandlet; verifies by reading back; ends with [CourierLookCarry] SUCCESS."""
import os
import unreal

VALUES = {
    # key: (CarryReach, CarryReachPivotForward, MaxArmStretch, FirstPersonArmStretch)
    "B": (0.0, 0.0, 1.5, 2.4),
    "C": (0.0, 0.0, 2.3, 3.0),
    "D": (0.0, 0.0, 1.9, 2.8),
}
FIELDS = ("carry_reach", "carry_reach_pivot_forward", "max_arm_stretch", "first_person_arm_stretch")


def log(message):
    print("[CourierLookCarry] {}".format(message))


def main():
    values = dict(VALUES)
    for part in [p for p in os.environ.get("LOOK_CARRY", "").split(";") if p]:
        key, nums = part.split(":")
        values[key] = tuple(float(v) for v in nums.split(","))
    for key, nums in values.items():
        path = "/Game/Character/CourierLooks/DA_CourierLook_{}".format(key)
        da = unreal.EditorAssetLibrary.load_asset(path)
        if da is None:
            log("FAILED: missing " + path)
            return
        for field, value in zip(FIELDS, nums):
            da.set_editor_property(field, value)
        got = tuple(round(da.get_editor_property(f), 3) for f in FIELDS)
        if got != tuple(round(v, 3) for v in nums):
            log("FAILED: {} read back {}".format(key, got))
            return
        unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False)
        log("{} {}".format(key, dict(zip(FIELDS, got))))
    log("SUCCESS")


main()
