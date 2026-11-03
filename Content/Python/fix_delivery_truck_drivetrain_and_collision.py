"""
Fixes two BP_DeliveryTruck setup issues. Run inside the open editor:
  Tools > Execute Python Script... > this file

1) Drivetrain: the Blueprint saved an AllWheelDrive differential while only the
   rear wheel class is engine-driven. Sets the differential to RearWheelDrive.
2) Collision: replaces the auto-generated capsule (or the previous oversized
   bounds box) with three boxes fitted to the lower chassis, cab, and cargo box.
   Mirrors, bumpers, wheels, and the passenger interaction space stay outside.
"""
import unreal


TRUCK_BP_PATH = "/Game/testBP/BP_DeliveryTruck"
MESH_PATH = "/Game/Vehicles/DeliveryTruck/SK_DeliveryTruck"
PHYSICS_PATH = "/Game/Vehicles/DeliveryTruck/SK_DeliveryTruck_PhysicsAsset"
WHEEL_BONES = ("PhysWheel_FL", "PhysWheel_FR", "PhysWheel_BL", "PhysWheel_BR")

# Component-space collision proxies measured against the imported truck mesh.
# These are all shapes on ONE rigid body, not separate simulated bodies.
CHASSIS_BOXES = (
    # name, center (cm), size (cm)
    ("LowerChassis", (-20.0, 0.0, 72.5), (500.0, 185.0, 55.0)),
    ("Cab",          (160.0, 0.0, 145.0), (175.0, 190.0, 120.0)),
    ("CargoBox",    (-120.0, 0.0, 160.0), (300.0, 205.0, 170.0)),
)


def log(message):
    print("[TruckFix] {}".format(message))


def find_component(actor, name):
    for component in actor.get_components_by_class(unreal.ActorComponent):
        if component.get_name() == name:
            return component
    raise RuntimeError("Missing component {}".format(name))


def fix_drivetrain():
    blueprint = unreal.EditorAssetLibrary.load_asset(TRUCK_BP_PATH)
    truck_class = unreal.EditorAssetLibrary.load_blueprint_class(TRUCK_BP_PATH)
    if blueprint is None or truck_class is None:
        raise RuntimeError("Missing {}".format(TRUCK_BP_PATH))

    truck = unreal.get_default_object(truck_class)
    movement = find_component(truck, "VehicleMovementComp")
    differential = movement.get_editor_property("differential_setup")
    before = differential.get_editor_property("differential_type")
    differential.set_editor_property("differential_type", unreal.VehicleDifferential.REAR_WHEEL_DRIVE)
    movement.set_editor_property("differential_setup", differential)

    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    unreal.EditorAssetLibrary.save_asset(TRUCK_BP_PATH, only_if_is_dirty=False)

    after = movement.get_editor_property("differential_setup").get_editor_property("differential_type")
    log("differential {} -> {}".format(before, after))
    if after != unreal.VehicleDifferential.REAR_WHEEL_DRIVE:
        raise RuntimeError("Differential was not updated")


def get_bone_component_transforms(mesh):
    modifier = unreal.SkeletonModifier()
    if not modifier.set_skeletal_mesh(mesh):
        raise RuntimeError("Could not inspect {}".format(MESH_PATH))
    return {str(name): modifier.get_bone_transform(name, True) for name in modifier.get_all_bone_names()}


def find_body_setups(physics_asset):
    # USkeletalBodySetup is not exported as a Python type in UE 5.7, but its
    # UBodySetup parent is. Iterating the parent still returns the instanced
    # skeletal body setup owned by this physics asset.
    return [
        setup
        for setup in unreal.ObjectIterator(unreal.BodySetup)
        if setup.get_outer() == physics_asset
    ]


def fix_chassis_collision():
    mesh = unreal.EditorAssetLibrary.load_asset(MESH_PATH)
    physics_asset = unreal.EditorAssetLibrary.load_asset(PHYSICS_PATH)
    if mesh is None or physics_asset is None:
        raise RuntimeError("Missing truck mesh or physics asset")

    bones = get_bone_component_transforms(mesh)
    for wheel in WHEEL_BONES:
        if wheel not in bones:
            raise RuntimeError("Missing wheel bone {}".format(wheel))

    bounds = mesh.get_bounds()
    origin = bounds.origin
    extent = bounds.box_extent
    min_x, max_x = origin.x - extent.x, origin.x + extent.x
    min_y, max_y = origin.y - extent.y, origin.y + extent.y
    max_z = origin.z + extent.z
    axle_z = sum(bones[w].translation.z for w in WHEEL_BONES) / len(WHEEL_BONES)
    log("mesh bounds x[{:.1f},{:.1f}] y[{:.1f},{:.1f}] top {:.1f}, axle z {:.1f}".format(
        min_x, max_x, min_y, max_y, max_z, axle_z))

    setups = find_body_setups(physics_asset)
    if not setups:
        raise RuntimeError("No bodies found in {}".format(PHYSICS_PATH))
    for setup in setups:
        log("existing body bone={}".format(setup.get_editor_property("bone_name")))
    wheel_bodies = [s for s in setups if str(s.get_editor_property("bone_name")) in WHEEL_BONES]
    if wheel_bodies:
        unreal.log_warning("[TruckFix] Wheel bones have physics bodies. Delete them in the Physics Asset editor; "
                           "Chaos vehicles need wheel bones without bodies.")

    chassis = [s for s in setups if str(s.get_editor_property("bone_name")) not in WHEEL_BONES]
    if len(chassis) != 1:
        raise RuntimeError("Expected exactly one chassis body, found {}".format(len(chassis)))
    chassis = chassis[0]
    bone_name = str(chassis.get_editor_property("bone_name"))
    bone_transform = bones.get(bone_name, unreal.Transform())
    rotation_local = bone_transform.inverse_transform_rotation(unreal.Rotator(0.0, 0.0, 0.0))

    boxes = []
    for box_name, center_values, size_values in CHASSIS_BOXES:
        center_component = unreal.Vector(*center_values)
        center_local = bone_transform.inverse_transform_location(center_component)
        size_x, size_y, size_z = size_values
        box = unreal.KBoxElem()
        box.set_editor_property("center", center_local)
        box.set_editor_property("rotation", rotation_local)
        box.set_editor_property("x", size_x)
        box.set_editor_property("y", size_y)
        box.set_editor_property("z", size_z)
        boxes.append(box)
        log("{} center={} size={}".format(box_name, center_values, size_values))

    geom = chassis.get_editor_property("agg_geom")
    geom.set_editor_property("sphyl_elems", [])
    geom.set_editor_property("sphere_elems", [])
    geom.set_editor_property("convex_elems", [])
    geom.set_editor_property("box_elems", boxes)
    chassis.set_editor_property("agg_geom", geom)

    physics_asset.modify()
    unreal.EditorAssetLibrary.save_asset(PHYSICS_PATH, only_if_is_dirty=False)

    saved = chassis.get_editor_property("agg_geom")
    log("chassis bone={} boxes={} capsules={}".format(
        bone_name,
        len(saved.get_editor_property("box_elems")),
        len(saved.get_editor_property("sphyl_elems")),
    ))
    if len(saved.get_editor_property("box_elems")) != len(CHASSIS_BOXES) or len(saved.get_editor_property("sphyl_elems")) != 0:
        raise RuntimeError("Chassis collision was not replaced")


fix_drivetrain()
fix_chassis_collision()
log("SUCCESS")
