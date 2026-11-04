import unreal


TRUCK_BP_PATH = "/Game/testBP/BP_DeliveryTruck"
EXPECTED_ANIM = "/Script/WeirdPackage.DeliveryTruckAnimInstance"
EXPECTED_FRONT = "/Script/WeirdPackage.DeliveryTruckFrontWheel"
EXPECTED_REAR = "/Script/WeirdPackage.DeliveryTruckRearWheel"
EXPECTED_BONES = ("PhysWheel_FL", "PhysWheel_FR", "PhysWheel_BL", "PhysWheel_BR")
EXPECTED_LOCATIONS = {
    "DriverSeat": (131.0, -60.0, 131.0),
    "PassengerSeat1": (131.0, 60.0, 131.0),
    "PassengerSeat2": (-25.0, -85.0, 140.0),
    "PassengerSeat3": (-25.0, 85.0, 140.0),
    "EntryPoint": (125.0, -194.0, 100.0),
    "ExitPoint": (125.0, -210.0, 110.0),
    "PassengerExitPoint": (125.0, 210.0, 110.0),
    "CargoExitPoint": (-680.0, 0.0, 110.0),
    "CargoRoot": (-119.0, 0.0, 96.0),
    "CameraBoom": (-25.0, 0.0, 288.0),
}


def find_component(actor, name):
    for component in actor.get_components_by_class(unreal.ActorComponent):
        if component.get_name() == name:
            return component
    raise RuntimeError("Missing component {}".format(name))


truck_class = unreal.EditorAssetLibrary.load_blueprint_class(TRUCK_BP_PATH)
if truck_class is None:
    raise RuntimeError("Missing {}".format(TRUCK_BP_PATH))
truck = unreal.get_default_object(truck_class)

vehicle_mesh = find_component(truck, "VehicleMesh")
anim_class = vehicle_mesh.get_editor_property("anim_class")
if anim_class.get_path_name() != EXPECTED_ANIM:
    raise RuntimeError("Unexpected anim class {}".format(anim_class))

movement = find_component(truck, "VehicleMovementComp")
wheel_setups = list(movement.get_editor_property("wheel_setups"))
if len(wheel_setups) != 4:
    raise RuntimeError("Expected four wheel setups")

for index, setup in enumerate(wheel_setups):
    wheel_class = setup.get_editor_property("wheel_class")
    bone_name = str(setup.get_editor_property("bone_name"))
    expected_class = EXPECTED_FRONT if index < 2 else EXPECTED_REAR
    if wheel_class.get_path_name() != expected_class or bone_name != EXPECTED_BONES[index]:
        raise RuntimeError("Unexpected wheel[{}]: class={} bone={}".format(
            index, wheel_class, bone_name
        ))
    print("[TruckNativeVerify] wheel[{}] class={} bone={}".format(
        index, wheel_class.get_path_name(), bone_name
    ))

if truck.get_editor_property("maximum_passenger_count") != 3:
    raise RuntimeError("Truck is not configured for three passengers")

for component_name, expected_location in EXPECTED_LOCATIONS.items():
    component = find_component(truck, component_name)
    actual = component.get_editor_property("relative_location")
    expected = unreal.Vector(*expected_location)
    if max(abs(actual.x - expected.x), abs(actual.y - expected.y), abs(actual.z - expected.z)) > 0.01:
        raise RuntimeError("Unexpected {} location: {}".format(component_name, actual))

camera_boom = find_component(truck, "CameraBoom")
if abs(camera_boom.get_editor_property("target_arm_length") - 800.0) > 0.01:
    raise RuntimeError("Unexpected camera arm length")

mesh = vehicle_mesh.get_editor_property("skeletal_mesh_asset")
modifier = unreal.SkeletonModifier()
if not modifier.set_skeletal_mesh(mesh):
    raise RuntimeError("Could not inspect truck skeleton")
bone_locations = {
    bone_name: modifier.get_bone_transform(bone_name, True).translation
    for bone_name in EXPECTED_BONES
}
if not (
    bone_locations["PhysWheel_FL"].x > 0.0
    and bone_locations["PhysWheel_FR"].x > 0.0
    and bone_locations["PhysWheel_BL"].x < 0.0
    and bone_locations["PhysWheel_BR"].x < 0.0
    and bone_locations["PhysWheel_FL"].y < 0.0
    and bone_locations["PhysWheel_BL"].y < 0.0
    and bone_locations["PhysWheel_FR"].y > 0.0
    and bone_locations["PhysWheel_BR"].y > 0.0
):
    raise RuntimeError("Truck wheel bone axes are invalid: {}".format(bone_locations))

for forbidden_asset in (
    "/Game/Vehicles/DeliveryTruck/ABP_DeliveryTruck",
    "/Game/Vehicles/DeliveryTruck/BP_DeliveryTruck_WheelFront",
    "/Game/Vehicles/DeliveryTruck/BP_DeliveryTruck_WheelRear",
):
    if unreal.EditorAssetLibrary.does_asset_exist(forbidden_asset):
        raise RuntimeError("Legacy duplicated asset still exists: {}".format(forbidden_asset))

print("[TruckNativeVerify] anim={}".format(anim_class.get_path_name()))
print("[TruckNativeVerify] passengers=3")
print("[TruckNativeVerify] bone_locations={}".format(bone_locations))
print("[TruckNativeVerify] camera_arm=800")
print("[TruckNativeVerify] SUCCESS")
