import unreal


TRUCK_BP_PATH = "/Game/testBP/BP_DeliveryTruck"
LEGACY_COMPONENT_NAMES = {
    "Chassis_GEN_VARIABLE",
    "Tire BL_GEN_VARIABLE",
    "Tire BR_GEN_VARIABLE",
    "Tire FL_GEN_VARIABLE",
    "Tire FR_GEN_VARIABLE",
}
LEGACY_GENERATED_ASSETS = (
    "/Game/Vehicles/DeliveryTruck/ABP_DeliveryTruck",
    "/Game/Vehicles/DeliveryTruck/BP_DeliveryTruck_WheelFront",
    "/Game/Vehicles/DeliveryTruck/BP_DeliveryTruck_WheelRear",
)


def find_component(actor, name):
    for component in actor.get_components_by_class(unreal.ActorComponent):
        if component.get_name() == name:
            return component
    raise RuntimeError("Missing component {}".format(name))


def main():
    blueprint = unreal.EditorAssetLibrary.load_asset(TRUCK_BP_PATH)
    if blueprint is None:
        raise RuntimeError("Missing {}".format(TRUCK_BP_PATH))

    subsystem = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    library = unreal.SubobjectDataBlueprintFunctionLibrary
    handles = subsystem.k2_gather_subobject_data_for_blueprint(blueprint)
    if not handles:
        raise RuntimeError("No subobject data found for {}".format(TRUCK_BP_PATH))

    legacy_handles = []
    found_names = set()
    for handle in handles:
        data = library.get_data(handle)
        obj = library.get_object(data)
        if obj and obj.get_name() in LEGACY_COMPONENT_NAMES:
            legacy_handles.append(handle)
            found_names.add(obj.get_name())

    missing = LEGACY_COMPONENT_NAMES - found_names
    if missing:
        raise RuntimeError("Expected legacy components were not found: {}".format(sorted(missing)))

    deleted_count = subsystem.delete_subobjects(handles[0], legacy_handles, blueprint)
    if deleted_count != len(LEGACY_COMPONENT_NAMES):
        raise RuntimeError("Deleted {} of {} legacy components".format(
            deleted_count, len(LEGACY_COMPONENT_NAMES)
        ))

    truck_class = unreal.EditorAssetLibrary.load_blueprint_class(TRUCK_BP_PATH)
    truck = unreal.get_default_object(truck_class)
    vehicle_mesh = find_component(truck, "VehicleMesh")
    vehicle_mesh.set_editor_property("anim_class", None)

    movement = find_component(truck, "VehicleMovementComp")
    wheel_setups = list(movement.get_editor_property("wheel_setups"))
    for setup in wheel_setups:
        setup.set_editor_property("wheel_class", None)
    movement.set_editor_property("wheel_setups", wheel_setups)

    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    unreal.EditorAssetLibrary.save_asset(TRUCK_BP_PATH, only_if_is_dirty=False)

    deleted_assets = []
    for asset_path in LEGACY_GENERATED_ASSETS:
        if unreal.EditorAssetLibrary.does_asset_exist(asset_path):
            if not unreal.EditorAssetLibrary.delete_asset(asset_path):
                raise RuntimeError("Could not delete legacy generated asset {}".format(asset_path))
            deleted_assets.append(asset_path)

    remaining_names = set()
    for handle in subsystem.k2_gather_subobject_data_for_blueprint(blueprint):
        data = library.get_data(handle)
        obj = library.get_object(data)
        if obj:
            remaining_names.add(obj.get_name())
    still_present = LEGACY_COMPONENT_NAMES & remaining_names
    if still_present:
        raise RuntimeError("Legacy components still present: {}".format(sorted(still_present)))

    print("[TruckLegacyCleanup] deleted={}".format(sorted(found_names)))
    print("[TruckLegacyCleanup] deleted_assets={}".format(deleted_assets))
    print("[TruckLegacyCleanup] SUCCESS")


if __name__ == "__main__":
    main()
