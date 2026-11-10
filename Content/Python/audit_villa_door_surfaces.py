"""
Read-only: for each villa module BP, prints its door slots, DoorZoneDistance and the door-like mesh components
(name contains "door"), so the door plate can be placed on the door surface (2026-11-10).
"""
import unreal

MODULE_DIR = "/Game/Villa/Modules"


def main():
    assets = unreal.EditorAssetLibrary.list_assets(MODULE_DIR, recursive=True, include_folder=False)
    for path in sorted(assets):
        data = unreal.EditorAssetLibrary.find_asset_data(path)
        if str(data.asset_class_path.asset_name) != "Blueprint":
            continue
        bp_class = unreal.EditorAssetLibrary.load_blueprint_class(path)
        if bp_class is None:
            continue
        cdo = unreal.get_default_object(bp_class)
        if not isinstance(cdo, unreal.VillaModule):
            continue
        slots = cdo.get_editor_property("door_slots")
        print("[DoorAudit] {} zone_distance={} marker={} slots={}".format(
            path.split(".")[0], cdo.get_editor_property("door_zone_distance"),
            cdo.get_editor_property("delivery_marker_location"), len(slots)))
        for i, slot in enumerate(slots):
            print("[DoorAudit]   slot {} loc={} rot_yaw={}".format(
                i, slot.get_editor_property("relative_location"), slot.get_editor_property("relative_rotation").yaw))
        subsystem = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
        handles = subsystem.k2_gather_subobject_data_for_blueprint(unreal.EditorAssetLibrary.load_asset(path))
        for handle in handles:
            obj = unreal.SubobjectDataBlueprintFunctionLibrary.get_object(unreal.SubobjectDataBlueprintFunctionLibrary.get_data(handle))
            if isinstance(obj, unreal.StaticMeshComponent) and "door" in obj.get_name().lower():
                mesh = obj.get_editor_property("static_mesh")
                bounds = mesh.get_bounding_box() if mesh else None
                print("[DoorAudit]   comp {} loc={} rot={} scale={} mesh={} box={}".format(
                    obj.get_name(), obj.get_editor_property("relative_location"), obj.get_editor_property("relative_rotation"),
                    obj.get_editor_property("relative_scale3d"), mesh.get_name() if mesh else None, bounds))
    print("[DoorAudit] SUCCESS")


if __name__ == "__main__":
    main()
