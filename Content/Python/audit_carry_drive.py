"""Read-only: the carry drive numbers BP_DeliveryCharacter actually uses (it may override the C++ defaults).
Ends with [CarryDrive] DONE."""
import unreal

cls = unreal.EditorAssetLibrary.load_blueprint_class("/Game/Character/BP_DeliveryCharacter")
cdo = unreal.get_default_object(cls)
for name in ("held_package_follow_rate", "held_package_max_speed", "held_package_max_acceleration", "held_package_max_force",
             "held_package_rotation_rate", "held_package_max_angular_acceleration", "held_package_break_distance",
             "hold_target_update_rate", "package_hold_distance"):
    try:
        print("[CarryDrive] {} = {}".format(name, cdo.get_editor_property(name)))
    except Exception as error:  # noqa: BLE001
        print("[CarryDrive] {} unreadable: {}".format(name, error))
print("[CarryDrive] DONE")
