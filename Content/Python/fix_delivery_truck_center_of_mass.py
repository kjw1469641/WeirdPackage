"""
Prints the truck's mass/suspension setup and replaces the Offroad template's
centre-of-mass override with one derived from this truck's own wheel bones.

Run inside the open editor: Tools > Execute Python Script... > this file
"""
import unreal


TRUCK_BP_PATH = "/Game/testBP/BP_DeliveryTruck"
MESH_PATH = "/Game/Vehicles/DeliveryTruck/SK_DeliveryTruck"
FRONT = ("PhysWheel_FL", "PhysWheel_FR")
REAR = ("PhysWheel_BL", "PhysWheel_BR")

# Share of the load carried by the front axle. 0.5 = equal load on all four springs.
FRONT_LOAD_SHARE = 0.5
# Height of the centre of mass above the wheel centres (cm). Low = hard to tip over.
COM_HEIGHT_ABOVE_AXLE = 20.0


def log(message):
    print("[TruckCOM] {}".format(message))


def find_component(actor, name):
    for component in actor.get_components_by_class(unreal.ActorComponent):
        if component.get_name() == name:
            return component
    raise RuntimeError("Missing component {}".format(name))


def safe_get(obj, name):
    try:
        return obj.get_editor_property(name)
    except Exception as error:
        return "<unavailable: {}>".format(error)


mesh = unreal.EditorAssetLibrary.load_asset(MESH_PATH)
blueprint = unreal.EditorAssetLibrary.load_asset(TRUCK_BP_PATH)
truck_class = unreal.EditorAssetLibrary.load_blueprint_class(TRUCK_BP_PATH)
if mesh is None or blueprint is None or truck_class is None:
    raise RuntimeError("Missing truck mesh or Blueprint")

modifier = unreal.SkeletonModifier()
if not modifier.set_skeletal_mesh(mesh):
    raise RuntimeError("Could not inspect {}".format(MESH_PATH))
wheels = {}
for name in FRONT + REAR:
    wheels[name] = modifier.get_bone_transform(name, True).translation
    log("{} = ({:.1f}, {:.1f}, {:.1f})".format(name, wheels[name].x, wheels[name].y, wheels[name].z))

front_x = sum(wheels[n].x for n in FRONT) / 2.0
rear_x = sum(wheels[n].x for n in REAR) / 2.0
axle_z = sum(wheels[n].z for n in FRONT + REAR) / 4.0
center_y = sum(wheels[n].y for n in FRONT + REAR) / 4.0
com = unreal.Vector(rear_x + (front_x - rear_x) * FRONT_LOAD_SHARE, center_y, axle_z + COM_HEIGHT_ABOVE_AXLE)

truck = unreal.get_default_object(truck_class)
movement = find_component(truck, "VehicleMovementComp")

log("--- current setup ---")
for prop in ("mass", "chassis_height", "enable_center_of_mass_override", "center_of_mass_override",
             "drag_coefficient", "downforce_coefficient"):
    log("{} = {}".format(prop, safe_get(movement, prop)))
for index, setup in enumerate(movement.get_editor_property("wheel_setups")):
    wheel_class = setup.get_editor_property("wheel_class")
    wheel_cdo = unreal.get_default_object(wheel_class) if wheel_class else None
    if wheel_cdo:
        log("wheel {} {} radius={} spring_rate={} preload={} max_raise={} max_drop={}".format(
            index,
            setup.get_editor_property("bone_name"),
            safe_get(wheel_cdo, "wheel_radius"),
            safe_get(wheel_cdo, "spring_rate"),
            safe_get(wheel_cdo, "spring_preload"),
            safe_get(wheel_cdo, "suspension_max_raise"),
            safe_get(wheel_cdo, "suspension_max_drop"),
        ))

movement.set_editor_property("enable_center_of_mass_override", True)
movement.set_editor_property("center_of_mass_override", com)
unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
unreal.EditorAssetLibrary.save_asset(TRUCK_BP_PATH, only_if_is_dirty=False)

log("--- applied ---")
log("center_of_mass_override = ({:.1f}, {:.1f}, {:.1f})".format(com.x, com.y, com.z))
log("SUCCESS")
