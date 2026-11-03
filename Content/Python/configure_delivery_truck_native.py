import unreal


TRUCK_BP_PATH = "/Game/testBP/BP_DeliveryTruck"
MESH_PATH = "/Game/Vehicles/DeliveryTruck/SK_DeliveryTruck"
PHYSICS_PATH = "/Game/Vehicles/DeliveryTruck/SK_DeliveryTruck_PhysicsAsset"
ANIM_CLASS_PATH = "/Script/WeirdPackage.DeliveryTruckAnimInstance"
FRONT_WHEEL_CLASS_PATH = "/Script/WeirdPackage.DeliveryTruckFrontWheel"
REAR_WHEEL_CLASS_PATH = "/Script/WeirdPackage.DeliveryTruckRearWheel"


def find_component(actor, name):
    for component in actor.get_components_by_class(unreal.ActorComponent):
        if component.get_name() == name:
            return component
    raise RuntimeError("Missing component {}".format(name))


def require_class(path):
    value = unreal.load_class(None, path)
    if value is None:
        raise RuntimeError("Missing native class {}. Build WeirdPackageEditor first.".format(path))
    return value


blueprint = unreal.EditorAssetLibrary.load_asset(TRUCK_BP_PATH)
truck_class = unreal.EditorAssetLibrary.load_blueprint_class(TRUCK_BP_PATH)
mesh = unreal.EditorAssetLibrary.load_asset(MESH_PATH)
physics = unreal.EditorAssetLibrary.load_asset(PHYSICS_PATH)
if not all((blueprint, truck_class, mesh, physics)):
    raise RuntimeError("Missing BP_DeliveryTruck or generated truck assets")

anim_class = require_class(ANIM_CLASS_PATH)
front_wheel_class = require_class(FRONT_WHEEL_CLASS_PATH)
rear_wheel_class = require_class(REAR_WHEEL_CLASS_PATH)

truck = unreal.get_default_object(truck_class)
vehicle_mesh = find_component(truck, "VehicleMesh")
vehicle_mesh.set_editor_property("skeletal_mesh_asset", mesh)
vehicle_mesh.set_editor_property("physics_asset_override", physics)
vehicle_mesh.set_editor_property("anim_class", anim_class)

movement = find_component(truck, "VehicleMovementComp")
wheel_setups = list(movement.get_editor_property("wheel_setups"))
if len(wheel_setups) != 4:
    raise RuntimeError("Expected four wheel setups, got {}".format(len(wheel_setups)))

bone_names = ("PhysWheel_FL", "PhysWheel_FR", "PhysWheel_BL", "PhysWheel_BR")
for index, setup in enumerate(wheel_setups):
    setup.set_editor_property("wheel_class", front_wheel_class if index < 2 else rear_wheel_class)
    setup.set_editor_property("bone_name", bone_names[index])
movement.set_editor_property("wheel_setups", wheel_setups)

unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
unreal.EditorAssetLibrary.save_asset(TRUCK_BP_PATH, only_if_is_dirty=False)

print("[TruckNativeConfig] anim_class={}".format(vehicle_mesh.get_editor_property("anim_class")))
for index, setup in enumerate(movement.get_editor_property("wheel_setups")):
    print("[TruckNativeConfig] wheel[{}] class={} bone={}".format(
        index,
        setup.get_editor_property("wheel_class"),
        setup.get_editor_property("bone_name"),
    ))
print("[TruckNativeConfig] SUCCESS")
