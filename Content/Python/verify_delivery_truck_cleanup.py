import unreal


TRUCK_BP_PATH = "/Game/testBP/BP_DeliveryTruck"
FORBIDDEN_NAMES = {
    "Chassis_GEN_VARIABLE",
    "Tire BL_GEN_VARIABLE",
    "Tire BR_GEN_VARIABLE",
    "Tire FL_GEN_VARIABLE",
    "Tire FR_GEN_VARIABLE",
}
FORBIDDEN_ASSETS = (
    "/Game/Vehicles/DeliveryTruck/ABP_DeliveryTruck",
    "/Game/Vehicles/DeliveryTruck/BP_DeliveryTruck_WheelFront",
    "/Game/Vehicles/DeliveryTruck/BP_DeliveryTruck_WheelRear",
)


blueprint = unreal.EditorAssetLibrary.load_asset(TRUCK_BP_PATH)
subsystem = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
library = unreal.SubobjectDataBlueprintFunctionLibrary
names = set()
for handle in subsystem.k2_gather_subobject_data_for_blueprint(blueprint):
    data = library.get_data(handle)
    obj = library.get_object(data)
    if obj:
        names.add(obj.get_name())

remaining = names & FORBIDDEN_NAMES
if remaining:
    raise RuntimeError("Legacy components remain: {}".format(sorted(remaining)))

for asset_path in FORBIDDEN_ASSETS:
    if unreal.EditorAssetLibrary.does_asset_exist(asset_path):
        raise RuntimeError("Legacy generated asset remains: {}".format(asset_path))

truck_class = unreal.EditorAssetLibrary.load_blueprint_class(TRUCK_BP_PATH)
truck = unreal.get_default_object(truck_class)
components = {component.get_name(): component for component in truck.get_components_by_class(unreal.ActorComponent)}
mesh_component = components["VehicleMesh"]
mesh = mesh_component.get_editor_property("skeletal_mesh_asset")
physics = mesh_component.get_editor_property("physics_asset_override")
anim_class = mesh_component.get_editor_property("anim_class")

print("[TruckCleanupVerify] components={}".format(sorted(names)))
print("[TruckCleanupVerify] mesh={}".format(mesh))
print("[TruckCleanupVerify] physics={}".format(physics))
print("[TruckCleanupVerify] anim_class={}".format(anim_class))
print("[TruckCleanupVerify] SUCCESS")
