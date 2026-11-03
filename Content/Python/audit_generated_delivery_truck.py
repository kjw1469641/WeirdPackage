import unreal


DESTINATION = "/Game/Vehicles/DeliveryTruck"
TRUCK_BP_PATH = "/Game/testBP/BP_DeliveryTruck"


def safe(obj, name):
    try:
        return obj.get_editor_property(name)
    except Exception as error:
        return "<unavailable: {}>".format(error)


def component(actor, name):
    for value in actor.get_components_by_class(unreal.ActorComponent):
        if value.get_name() == name:
            return value
    return None


mesh = unreal.EditorAssetLibrary.load_asset(DESTINATION + "/SK_DeliveryTruck")
skeleton = unreal.EditorAssetLibrary.load_asset(DESTINATION + "/SK_DeliveryTruck_Skeleton")
physics = unreal.EditorAssetLibrary.load_asset(DESTINATION + "/SK_DeliveryTruck_PhysicsAsset")
material = unreal.EditorAssetLibrary.load_asset(DESTINATION + "/M_DeliveryTruck_Blue")
texture = unreal.EditorAssetLibrary.load_asset(DESTINATION + "/T_DeliveryTruck_Blue")
anim_bp = unreal.EditorAssetLibrary.load_asset(DESTINATION + "/ABP_DeliveryTruck")

for label, asset in (
    ("mesh", mesh),
    ("skeleton", skeleton),
    ("physics", physics),
    ("material", material),
    ("texture", texture),
    ("anim_bp", anim_bp),
):
    if asset is None:
        raise RuntimeError("Missing generated {}".format(label))
    print("[TruckVerify] {}={}".format(label, asset.get_path_name()))

print("[TruckVerify] mesh_skeleton={}".format(safe(mesh, "skeleton")))
print("[TruckVerify] mesh_physics={}".format(safe(mesh, "physics_asset")))
print("[TruckVerify] mesh_materials={}".format(safe(mesh, "materials")))
print("[TruckVerify] anim_target_skeleton={}".format(safe(anim_bp, "target_skeleton")))

modifier = unreal.SkeletonModifier()
if not modifier.set_skeletal_mesh(mesh):
    raise RuntimeError("Could not inspect generated truck skeleton")
expected_parents = {
    "OffroadCar": "None",
    "Root": "OffroadCar",
    "PhysWheel_FL": "OffroadCar",
    "PhysWheel_FR": "OffroadCar",
    "PhysWheel_BL": "OffroadCar",
    "PhysWheel_BR": "OffroadCar",
}
actual_parents = {}
for bone_name in modifier.get_all_bone_names():
    parent_name = modifier.get_parent_name(bone_name)
    actual_parents[str(bone_name)] = str(parent_name)
print("[TruckVerify] bone_parents={}".format(actual_parents))
if actual_parents != expected_parents:
    raise RuntimeError("Unexpected truck bone hierarchy: {}".format(actual_parents))

body_setups = safe(physics, "skeletal_body_setups")
print("[TruckVerify] physics_body_count={}".format(len(body_setups) if not isinstance(body_setups, str) else body_setups))
if not isinstance(body_setups, str):
    for body in body_setups:
        print("[TruckVerify] physics_body={}".format(safe(body, "bone_name")))
print("[TruckVerify] physics_api={}".format(
    sorted(name for name in dir(physics) if "body" in name.lower() or "constraint" in name.lower())
))
try:
    physics_children = unreal.get_objects_with_outer(physics, include_nested_objects=True)
    body_children = [child for child in physics_children if isinstance(child, unreal.BodySetup)]
    print("[TruckVerify] physics_body_children={}".format(len(body_children)))
    for body in body_children:
        print("[TruckVerify] physics_body_child={} bone={}".format(body.get_name(), safe(body, "bone_name")))
except Exception as error:
    print("[TruckVerify] physics_child_audit_unavailable={}".format(error))
for method_name in ("get_num_bodies", "get_num_constraints"):
    method = getattr(physics, method_name, None)
    if callable(method):
        print("[TruckVerify] {}={}".format(method_name, method()))

for wheel_name in ("BP_DeliveryTruck_WheelFront", "BP_DeliveryTruck_WheelRear"):
    wheel_path = DESTINATION + "/" + wheel_name
    wheel_class = unreal.EditorAssetLibrary.load_blueprint_class(wheel_path)
    if wheel_class is None:
        raise RuntimeError("Missing generated wheel class {}".format(wheel_path))
    wheel = unreal.get_default_object(wheel_class)
    print("[TruckVerify] {} radius={} width={}".format(
        wheel_name, safe(wheel, "wheel_radius"), safe(wheel, "wheel_width")
    ))

truck_class = unreal.EditorAssetLibrary.load_blueprint_class(TRUCK_BP_PATH)
if truck_class is None:
    raise RuntimeError("Missing truck blueprint class")
truck = unreal.get_default_object(truck_class)
print("[TruckVerify] maximum_passenger_count={}".format(safe(truck, "maximum_passenger_count")))

vehicle_mesh = component(truck, "VehicleMesh")
print("[TruckVerify] vehicle_mesh={}".format(safe(vehicle_mesh, "skeletal_mesh_asset")))
print("[TruckVerify] vehicle_physics={}".format(safe(vehicle_mesh, "physics_asset_override")))
print("[TruckVerify] vehicle_anim={}".format(safe(vehicle_mesh, "anim_class")))

for name in (
    "DriverSeat",
    "PassengerSeat1",
    "EntryPoint",
    "ExitPoint",
    "CargoRoot",
    "CameraBoom",
):
    value = component(truck, name)
    print("[TruckVerify] {}={}".format(name, safe(value, "relative_location")))

for value in truck.get_components_by_class(unreal.ActorComponent):
    if "VehicleMovement" not in value.get_class().get_name():
        continue
    for index, setup in enumerate(safe(value, "wheel_setups")):
        print("[TruckVerify] wheel[{}] class={} bone={}".format(
            index, safe(setup, "wheel_class"), safe(setup, "bone_name")
        ))

print("[TruckVerify] SUCCESS")
