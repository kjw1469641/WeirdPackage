"""Read-only: carry tuning values on BP_DeliveryCharacter's defaults (do they override the C++ defaults?).
Commandlet. Ends with [CarryAudit] DONE.
"""
import unreal


def log(message):
    unreal.log("[CarryAudit] {}".format(message))


cls = unreal.EditorAssetLibrary.load_blueprint_class("/Game/Character/BP_DeliveryCharacter")
cdo = unreal.get_default_object(cls)
for name in ("held_package_clearance_per_speed", "held_package_body_clearance", "carry_reach", "carry_reach_pivot_forward",
             "package_hold_distance", "package_carry_down_offset", "animate_carry_after_physics"):
    try:
        log("{} = {}".format(name, cdo.get_editor_property(name)))
    except Exception as error:
        log("{} ? {}".format(name, error))
log("DONE")
