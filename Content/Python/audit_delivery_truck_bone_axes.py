import unreal


MESH_PATH = "/Game/Vehicles/DeliveryTruck/SK_DeliveryTruck"
WHEEL_BONES = ("PhysWheel_FL", "PhysWheel_FR", "PhysWheel_BL", "PhysWheel_BR")


mesh = unreal.EditorAssetLibrary.load_asset(MESH_PATH)
if mesh is None:
    raise RuntimeError("Missing {}".format(MESH_PATH))

modifier = unreal.SkeletonModifier()
if not modifier.set_skeletal_mesh(mesh):
    raise RuntimeError("Could not inspect {}".format(MESH_PATH))

for bone_name in modifier.get_all_bone_names():
    transform = modifier.get_bone_transform(bone_name, True)
    print("[TruckAxes] bone={} location={}".format(
        bone_name, transform.translation
    ))

locations = {
    name: modifier.get_bone_transform(name, True).translation
    for name in WHEEL_BONES
}
front_delta_x = (locations["PhysWheel_FL"].x + locations["PhysWheel_FR"].x) * 0.5
front_delta_y = (locations["PhysWheel_FL"].y + locations["PhysWheel_FR"].y) * 0.5
rear_delta_x = (locations["PhysWheel_BL"].x + locations["PhysWheel_BR"].x) * 0.5
rear_delta_y = (locations["PhysWheel_BL"].y + locations["PhysWheel_BR"].y) * 0.5
print("[TruckAxes] front_center=({}, {}) rear_center=({}, {})".format(
    front_delta_x, front_delta_y, rear_delta_x, rear_delta_y
))
if not (
    locations["PhysWheel_FL"].x > 0.0
    and locations["PhysWheel_FR"].x > 0.0
    and locations["PhysWheel_BL"].x < 0.0
    and locations["PhysWheel_BR"].x < 0.0
    and locations["PhysWheel_FL"].y < 0.0
    and locations["PhysWheel_BL"].y < 0.0
    and locations["PhysWheel_FR"].y > 0.0
    and locations["PhysWheel_BR"].y > 0.0
):
    raise RuntimeError("Truck wheel bones are not in Unreal +X-forward quadrants: {}".format(locations))
print("[TruckAxes] SUCCESS")
