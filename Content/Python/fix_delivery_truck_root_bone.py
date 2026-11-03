"""
Root cause of the truck tipping / wheels carrying 0 N:

The Blender build script points the root bone 'DeliveryTruck' straight up
(head (0,0,0) -> tail (0,0,0.5)). With FBX primary bone axis Y that becomes a
90 degree roll on the root bone in Unreal (confirmed in SK_DeliveryTruck.fbx:
DeliveryTruck Lcl Rotation = (90, 0, 0)). The FBX unit conversion also leaves
a scale on that bone.

Chaos vehicles read forward/up/suspension directions from the root physics
body, which uses the root bone's frame. A rolled root bone means the vehicle's
'down' points sideways, so suspension rays miss the ground and the truck rests
on its collision and rolls over. The centre-of-mass override is also read in
that rotated frame, which is why (0,0,Z) pushed the COM sideways.

This script:
  1. Resets the root bone to identity (no rotation, scale 1) while keeping the
     wheel bones and the mesh exactly where they are.
  2. Rebuilds the chassis box in the corrected bone frame.
  3. Re-applies the centre-of-mass override (now in vehicle space).

Run inside the open editor: Tools > Execute Python Script... > this file
Back up first (push.bat) - this rewrites SK_DeliveryTruck and its physics asset.
"""
import unreal


TRUCK_BP_PATH = "/Game/testBP/BP_DeliveryTruck"
MESH_PATH = "/Game/Vehicles/DeliveryTruck/SK_DeliveryTruck"
PHYSICS_PATH = "/Game/Vehicles/DeliveryTruck/SK_DeliveryTruck_PhysicsAsset"
ROOT_BONE = "DeliveryTruck"
FRONT = ("PhysWheel_FL", "PhysWheel_FR")
REAR = ("PhysWheel_BL", "PhysWheel_BR")
WHEEL_BONES = FRONT + REAR

LENGTH_SCALE = 0.98
WIDTH_SCALE = 0.94
FLOOR_CLEARANCE_ABOVE_AXLE = 5.0
COM_HEIGHT_ABOVE_AXLE = 20.0


def log(message):
    print("[TruckRoot] {}".format(message))


def fmt(v):
    return "({:.2f}, {:.2f}, {:.2f})".format(v.x, v.y, v.z)


def require(obj, method):
    if not hasattr(obj, method):
        names = sorted(n for n in dir(obj) if not n.startswith("_"))
        raise RuntimeError("{} has no '{}'. Available: {}".format(type(obj).__name__, method, names))


def is_identity(transform):
    r = transform.rotation.rotator()
    s = transform.scale3d
    return (abs(r.roll) < 0.01 and abs(r.pitch) < 0.01 and abs(r.yaw) < 0.01
            and abs(s.x - 1) < 1e-4 and abs(s.y - 1) < 1e-4 and abs(s.z - 1) < 1e-4)


def open_modifier(mesh):
    modifier = unreal.SkeletonModifier()
    if not modifier.set_skeletal_mesh(mesh):
        raise RuntimeError("Could not open {} in SkeletonModifier".format(MESH_PATH))
    return modifier


def global_transforms(modifier):
    return {str(n): modifier.get_bone_transform(n, True) for n in modifier.get_all_bone_names()}


# ---------------------------------------------------------------- 1. root bone
mesh = unreal.EditorAssetLibrary.load_asset(MESH_PATH)
if mesh is None:
    raise RuntimeError("Missing {}".format(MESH_PATH))

modifier = open_modifier(mesh)
before = global_transforms(modifier)
root = before[ROOT_BONE]
log("root before: rotation={} scale={} location={}".format(
    root.rotation.rotator(), fmt(root.scale3d), fmt(root.translation)))
for name in WHEEL_BONES:
    log("{} before: {}".format(name, fmt(before[name].translation)))

if is_identity(root):
    log("root bone already identity - skipping skeleton edit")
else:
    require(modifier, "set_bone_transform")
    require(modifier, "commit_skeleton_to_skeletal_mesh")
    identity = unreal.Transform(location=root.translation, rotation=unreal.Rotator(0.0, 0.0, 0.0),
                                scale=unreal.Vector(1.0, 1.0, 1.0))
    # move_children=False keeps the wheel bones at their current world positions.
    if not modifier.set_bone_transform(ROOT_BONE, identity, False):
        raise RuntimeError("set_bone_transform failed for {}".format(ROOT_BONE))
    if not modifier.commit_skeleton_to_skeletal_mesh():
        raise RuntimeError("commit_skeleton_to_skeletal_mesh failed")

    # Re-read from the committed mesh and make sure nothing else moved.
    modifier = open_modifier(mesh)
    after = global_transforms(modifier)
    if not is_identity(after[ROOT_BONE]):
        raise RuntimeError("Root bone is still not identity: {} {}".format(
            after[ROOT_BONE].rotation.rotator(), fmt(after[ROOT_BONE].scale3d)))
    for name in WHEEL_BONES:
        moved = (after[name].translation - before[name].translation).length()
        log("{} after: {} (moved {:.3f} cm)".format(name, fmt(after[name].translation), moved))
        if moved > 0.5:
            raise RuntimeError("{} moved by {:.2f} cm - not saving".format(name, moved))
    unreal.EditorAssetLibrary.save_asset(MESH_PATH, only_if_is_dirty=False)
    log("root bone reset to identity and mesh saved")

bones = global_transforms(open_modifier(mesh))

# ---------------------------------------------------------------- 2. chassis box
physics_asset = unreal.EditorAssetLibrary.load_asset(PHYSICS_PATH)
if physics_asset is None:
    raise RuntimeError("Missing {}".format(PHYSICS_PATH))

bounds = mesh.get_bounds()
o, e = bounds.origin, bounds.box_extent
min_x, max_x = o.x - e.x, o.x + e.x
min_y, max_y = o.y - e.y, o.y + e.y
max_z = o.z + e.z
axle_z = sum(bones[w].translation.z for w in WHEEL_BONES) / 4.0
bottom_z = axle_z + FLOOR_CLEARANCE_ABOVE_AXLE
center = unreal.Vector((min_x + max_x) * 0.5, (min_y + max_y) * 0.5, (bottom_z + max_z) * 0.5)
size = unreal.Vector((max_x - min_x) * LENGTH_SCALE, (max_y - min_y) * WIDTH_SCALE, max_z - bottom_z)

root_tf = bones[ROOT_BONE]
scale = root_tf.scale3d
local_center = root_tf.inverse_transform_location(center)
local_rotation = root_tf.inverse_transform_rotation(unreal.Rotator(0.0, 0.0, 0.0))
local_size = unreal.Vector(size.x / abs(scale.x), size.y / abs(scale.y), size.z / abs(scale.z))

setups = [s for s in unreal.ObjectIterator(unreal.BodySetup) if s.get_outer() == physics_asset]
chassis = [s for s in setups if str(s.get_editor_property("bone_name")) == ROOT_BONE]
if len(chassis) != 1:
    raise RuntimeError("Expected one body on {}, found {} (bodies: {})".format(
        ROOT_BONE, len(chassis), [str(s.get_editor_property("bone_name")) for s in setups]))
extra = [str(s.get_editor_property("bone_name")) for s in setups if s not in chassis]
if extra:
    unreal.log_warning("[TruckRoot] Extra physics bodies {} - delete them in the Physics Asset editor".format(extra))

box = unreal.KBoxElem()
box.set_editor_property("center", local_center)
box.set_editor_property("rotation", local_rotation)
box.set_editor_property("x", local_size.x)
box.set_editor_property("y", local_size.y)
box.set_editor_property("z", local_size.z)
geom = chassis[0].get_editor_property("agg_geom")
geom.set_editor_property("sphyl_elems", [])
geom.set_editor_property("sphere_elems", [])
geom.set_editor_property("convex_elems", [])
geom.set_editor_property("box_elems", [box])
chassis[0].set_editor_property("agg_geom", geom)
physics_asset.modify()
unreal.EditorAssetLibrary.save_asset(PHYSICS_PATH, only_if_is_dirty=False)
log("chassis box vehicle-space center={} size={} (bone-local center={} rot={} size={})".format(
    fmt(center), fmt(size), fmt(local_center), local_rotation, fmt(local_size)))

# ---------------------------------------------------------------- 3. centre of mass
front_x = sum(bones[n].translation.x for n in FRONT) / 2.0
rear_x = sum(bones[n].translation.x for n in REAR) / 2.0
center_y = sum(bones[n].translation.y for n in WHEEL_BONES) / 4.0
com_vehicle = unreal.Vector((front_x + rear_x) * 0.5, center_y, axle_z + COM_HEIGHT_ABOVE_AXLE)
# The override is read in the root body's frame (root bone without scale).
com_body = root_tf.rotation.unrotate_vector(com_vehicle - root_tf.translation)

blueprint = unreal.EditorAssetLibrary.load_asset(TRUCK_BP_PATH)
truck_class = unreal.EditorAssetLibrary.load_blueprint_class(TRUCK_BP_PATH)
truck = unreal.get_default_object(truck_class)
movement = None
for component in truck.get_components_by_class(unreal.ActorComponent):
    if component.get_name() == "VehicleMovementComp":
        movement = component
if movement is None:
    raise RuntimeError("Missing VehicleMovementComp")
movement.set_editor_property("enable_center_of_mass_override", True)
movement.set_editor_property("center_of_mass_override", com_body)
unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
unreal.EditorAssetLibrary.save_asset(TRUCK_BP_PATH, only_if_is_dirty=False)
log("center_of_mass_override vehicle={} body-frame={}".format(fmt(com_vehicle), fmt(com_body)))

log("SUCCESS")
