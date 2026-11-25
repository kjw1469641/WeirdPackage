"""
Re-imports the 1.25x delivery truck with an opening cargo area. Run in the editor (FBX import
crashes in the -nullrhi commandlet): run_delivery_truck_cargo_assets_editor.py.

1. Re-imports SK_DeliveryTruck over the existing asset, keeping its skeleton and physics asset
   (a new physics asset would also put bodies on the wheel bones) and refreshing the skeleton
   reference pose. The FBX root bone must come in as identity.
2. Imports the cargo door and loading ramp static meshes (no collision; C++ adds boxes).
3. Makes the truck material two-sided so the cargo interior shell is visible from inside, and gives
   the window panes (second FBX material) a tinted instance of the Advanced Glass Material Pack.
4. Rebuilds the chassis body as a hollow cargo box and re-applies the centre of mass.

Source FBX: E:\\ETC\\delivery-truck\\working_source\\build_delivery_truck.py (Blender).
"""
import unreal


SOURCE_DIR = r"E:\ETC\delivery-truck\output"
DESTINATION = "/Game/Vehicles/DeliveryTruck"
MESH_PATH = DESTINATION + "/SK_DeliveryTruck"
SKELETON_PATH = DESTINATION + "/SK_DeliveryTruck_Skeleton"
PHYSICS_PATH = DESTINATION + "/SK_DeliveryTruck_PhysicsAsset"
MATERIAL_PATH = DESTINATION + "/M_DeliveryTruck_Blue"
GLASS_MASTER_PATH = "/Game/AdvancedGlassPack/Materials/01_Clean/M_Glass_CleanMaster"
GLASS_MATERIAL_NAME = "MI_DeliveryTruck_Glass"
GLASS_MATERIAL_PATH = DESTINATION + "/" + GLASS_MATERIAL_NAME
OLD_GLASS_MATERIAL_PATH = DESTINATION + "/M_DeliveryTruck_Glass"
GLASS_SCALARS = {"Opacity": 0.5, "Metallic": 0.5, "Roughness": 0.05, "Fresnel_Falloff": 2.0, "Refraction": 1.1}
GLASS_COLOR = unreal.LinearColor(0.25, 0.32, 0.38, 1.0)
DOOR_PATH = DESTINATION + "/SM_DeliveryTruck_CargoDoor"
RAMP_PATH = DESTINATION + "/SM_DeliveryTruck_Ramp"
TRUCK_BP_PATH = "/Game/testBP/BP_DeliveryTruck"

ROOT_BONE = "DeliveryTruck"
WHEEL_BONES = ("PhysWheel_FL", "PhysWheel_FR", "PhysWheel_BL", "PhysWheel_BR")
EXPECTED_FL = unreal.Vector(200.12, -124.0, 44.41)

# Vehicle space (cm). Door opening: sill (-362.8, 0, 95.6), top 289.2, half width 83.8.
# Cargo interior: x -363..50, |y| < 125, floor 95.6, ceiling ~312.
FLOOR_TOP = 95.6
CHASSIS_BOXES = (
    # name, (min x, min y, min z), (max x, max y, max z)
    ("Underbody", (-370.0, -125.0, 56.0), (327.0, 125.0, FLOOR_TOP)),
    ("CabEngine", (50.0, -160.0, FLOOR_TOP), (327.0, 160.0, 300.0)),
    ("CargoWallLeft", (-363.0, -165.0, FLOOR_TOP), (50.0, -125.0, 319.0)),
    ("CargoWallRight", (-363.0, 125.0, FLOOR_TOP), (50.0, 165.0, 319.0)),
    ("CargoRoof", (-363.0, -165.0, 305.0), (50.0, 165.0, 319.0)),
    ("RearHeader", (-365.0, -165.0, 289.0), (-340.0, 165.0, 319.0)),
    ("RearPillarLeft", (-370.0, -165.0, FLOOR_TOP), (-340.0, -84.0, 289.0)),
    ("RearPillarRight", (-370.0, 84.0, FLOOR_TOP), (-340.0, 165.0, 289.0)),
)
COM_HEIGHT_ABOVE_AXLE = 25.0

# Movement values that scale with the vehicle (BP overrides). Absolute so re-runs are safe.
CHASSIS_HEIGHT = 200.0


def log(message):
    print("[TruckCargo] {}".format(message))


def require(path):
    asset = unreal.EditorAssetLibrary.load_asset(path)
    if asset is None:
        raise RuntimeError("Missing {}".format(path))
    return asset


def make_task(filename, name, options):
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", filename)
    task.set_editor_property("destination_path", DESTINATION)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", False)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("options", options)
    return task


def reimport_truck_mesh():
    skeleton = require(SKELETON_PATH)
    physics_asset = require(PHYSICS_PATH)
    options = unreal.FbxImportUI()
    options.set_editor_property("import_mesh", True)
    options.set_editor_property("import_as_skeletal", True)
    options.set_editor_property("import_animations", False)
    options.set_editor_property("import_materials", False)
    options.set_editor_property("import_textures", False)
    options.set_editor_property("create_physics_asset", False)
    options.set_editor_property("skeleton", skeleton)
    options.set_editor_property("physics_asset", physics_asset)
    options.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    data = options.get_editor_property("skeletal_mesh_import_data")
    data.set_editor_property("import_meshes_in_bone_hierarchy", True)
    data.set_editor_property("use_t0_as_ref_pose", True)
    data.set_editor_property("preserve_smoothing_groups", True)
    data.set_editor_property("convert_scene", True)
    data.set_editor_property("convert_scene_unit", True)
    data.set_editor_property("update_skeleton_reference_pose", True)
    # Blender exports sharp edges over 30 degrees (build_delivery_truck.py fix_box_shading); keep those normals.
    data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(
        [make_task(SOURCE_DIR + r"\SK_DeliveryTruck.fbx", "SK_DeliveryTruck", options)])

    mesh = require(MESH_PATH)
    if mesh.get_editor_property("physics_asset") != physics_asset:
        mesh.set_editor_property("physics_asset", physics_asset)

    # The LOD build recomputed (smooth) normals and threw away Blender's sharp 30 degree edges: dark triangular
    # wedges on the flat cargo sides (2026-11-26). Keep the imported normals; tangents are still built (MikkTSpace).
    mesh_subsystem = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
    build = mesh_subsystem.get_lod_build_settings(mesh, 0)
    build.set_editor_property("recompute_normals", False)
    build.set_editor_property("recompute_tangents", True)
    mesh_subsystem.set_lod_build_settings(mesh, 0, build)
    if mesh_subsystem.get_lod_build_settings(mesh, 0).get_editor_property("recompute_normals"):
        raise RuntimeError("LOD0 still recomputes normals")
    log("LOD0 build: imported normals kept")

    modifier = unreal.SkeletonModifier()
    modifier.set_skeletal_mesh(mesh)
    root = modifier.get_bone_transform(ROOT_BONE, True)
    r = root.rotation.rotator()
    s = root.scale3d
    if max(abs(r.roll), abs(r.pitch), abs(r.yaw)) > 0.01 or max(abs(s.x - 1), abs(s.y - 1), abs(s.z - 1)) > 1e-3:
        raise RuntimeError("Root bone is not identity after import: {} {}".format(r, s))
    bones = {}
    for name in WHEEL_BONES:
        bones[name] = modifier.get_bone_transform(name, True).translation
        log("{} = ({:.2f}, {:.2f}, {:.2f})".format(name, bones[name].x, bones[name].y, bones[name].z))
    if (bones["PhysWheel_FL"] - EXPECTED_FL).length() > 1.0:
        raise RuntimeError("PhysWheel_FL is not at the expected 1.25x position")
    return mesh, physics_asset, bones


def import_static_mesh(name):
    options = unreal.FbxImportUI()
    options.set_editor_property("import_mesh", True)
    options.set_editor_property("import_as_skeletal", False)
    options.set_editor_property("import_materials", False)
    options.set_editor_property("import_textures", False)
    options.set_editor_property("import_animations", False)
    options.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    data = options.get_editor_property("static_mesh_import_data")
    data.set_editor_property("combine_meshes", True)
    data.set_editor_property("auto_generate_collision", False)
    data.set_editor_property("convert_scene", True)
    data.set_editor_property("convert_scene_unit", True)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(
        [make_task("{}\\{}.fbx".format(SOURCE_DIR, name), name, options)])
    mesh = require(DESTINATION + "/" + name)
    bounds = mesh.get_bounds()
    log("{} bounds origin={} extent={}".format(name, bounds.origin, bounds.box_extent))
    return mesh


def configure_material(mesh, door, ramp):
    material = require(MATERIAL_PATH)
    material.set_editor_property("two_sided", True)
    material.set_editor_property("used_with_skeletal_mesh", True)
    unreal.MaterialEditingLibrary.recompile_material(material)
    unreal.EditorAssetLibrary.save_asset(MATERIAL_PATH, only_if_is_dirty=False)

    glass = create_glass_material()

    # The FBX keeps Blender's slot order: 0 = truck texture, 1 = window panes.
    slots = mesh.get_editor_property("materials")
    if len(slots) != 2:
        raise RuntimeError("Expected 2 material slots (body, glass), found {}".format(len(slots)))
    # Indexing the returned array yields copies, so build new slot structs and assign the whole list.
    # Slot names stay the FBX material names so a later re-import matches the slots again.
    new_slots = []
    for old_slot, slot_material in zip(slots, (material, glass)):
        slot = unreal.SkeletalMaterial()
        slot.set_editor_property("material_interface", slot_material)
        slot.set_editor_property("material_slot_name", old_slot.get_editor_property("imported_material_slot_name"))
        new_slots.append(slot)
    mesh.set_editor_property("materials", new_slots)
    for static_mesh in (door, ramp):
        static_mesh.set_material(0, material)
    log("material two_sided={} skeletal={} glass={}".format(
        material.get_editor_property("two_sided"), material.get_editor_property("used_with_skeletal_mesh"),
        glass.get_path_name()))


def create_glass_material():
    """Instance of the Advanced Glass Material Pack's clean master (Fab, standard licence)."""
    master = require(GLASS_MASTER_PATH)
    if not master.get_editor_property("used_with_skeletal_mesh"):
        master.set_editor_property("used_with_skeletal_mesh", True)
        unreal.MaterialEditingLibrary.recompile_material(master)
        unreal.EditorAssetLibrary.save_asset(GLASS_MASTER_PATH, only_if_is_dirty=False)

    if unreal.EditorAssetLibrary.does_asset_exist(GLASS_MATERIAL_PATH):
        glass = require(GLASS_MATERIAL_PATH)
    else:
        glass = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            GLASS_MATERIAL_NAME, DESTINATION, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    unreal.MaterialEditingLibrary.set_material_instance_parent(glass, master)
    # Darker and more opaque than the pack's acrylic so the cab reads as tinted glass.
    for name, value in GLASS_SCALARS.items():
        unreal.MaterialEditingLibrary.set_material_instance_scalar_parameter_value(glass, name, value)
    unreal.MaterialEditingLibrary.set_material_instance_vector_parameter_value(glass, "Color", GLASS_COLOR)
    unreal.MaterialEditingLibrary.update_material_instance(glass)
    unreal.EditorAssetLibrary.save_asset(GLASS_MATERIAL_PATH, only_if_is_dirty=False)
    return glass


def delete_old_glass_material():
    # The first glass pass used a hand-made material. Delete it before the re-import: deleting a
    # material the loaded mesh still references replaces that mesh object and drops later edits.
    if unreal.EditorAssetLibrary.does_asset_exist(OLD_GLASS_MATERIAL_PATH):
        unreal.EditorAssetLibrary.delete_asset(OLD_GLASS_MATERIAL_PATH)


def configure_physics(physics_asset):
    setups = [s for s in unreal.ObjectIterator(unreal.BodySetup) if s.get_outer() == physics_asset]
    names = [str(s.get_editor_property("bone_name")) for s in setups]
    if names != [ROOT_BONE]:
        raise RuntimeError("Expected only the {} body, found {}".format(ROOT_BONE, names))

    boxes = []
    for box_name, low, high in CHASSIS_BOXES:
        low = unreal.Vector(*low)
        high = unreal.Vector(*high)
        box = unreal.KBoxElem()
        box.set_editor_property("center", (low + high) * 0.5)
        box.set_editor_property("rotation", unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0))
        box.set_editor_property("x", high.x - low.x)
        box.set_editor_property("y", high.y - low.y)
        box.set_editor_property("z", high.z - low.z)
        boxes.append(box)
    geom = setups[0].get_editor_property("agg_geom")
    geom.set_editor_property("sphyl_elems", [])
    geom.set_editor_property("sphere_elems", [])
    geom.set_editor_property("convex_elems", [])
    geom.set_editor_property("box_elems", boxes)
    setups[0].set_editor_property("agg_geom", geom)
    physics_asset.modify()
    saved = len(setups[0].get_editor_property("agg_geom").get_editor_property("box_elems"))
    if saved != len(CHASSIS_BOXES):
        raise RuntimeError("Chassis has {} boxes after update".format(saved))
    log("chassis boxes={}".format(saved))


def find_component(actor, name):
    for component in actor.get_components_by_class(unreal.ActorComponent):
        if component.get_name() == name:
            return component
    raise RuntimeError("Missing component {}".format(name))


def configure_blueprint(mesh, physics_asset, bones):
    blueprint = require(TRUCK_BP_PATH)
    truck = unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class(TRUCK_BP_PATH))
    vehicle_mesh = find_component(truck, "VehicleMesh")
    vehicle_mesh.set_editor_property("skeletal_mesh_asset", mesh)
    vehicle_mesh.set_editor_property("physics_asset_override", physics_asset)

    movement = find_component(truck, "VehicleMovementComp")
    axle_z = sum(bones[w].z for w in WHEEL_BONES) / len(WHEEL_BONES)
    com = unreal.Vector(0.0, 0.0, axle_z + COM_HEIGHT_ABOVE_AXLE)
    log("before: mass={} chassis_height={} chassis_width={} com={}".format(
        movement.get_editor_property("mass"), movement.get_editor_property("chassis_height"),
        movement.get_editor_property("chassis_width"), movement.get_editor_property("center_of_mass_override")))
    movement.set_editor_property("enable_center_of_mass_override", True)
    movement.set_editor_property("center_of_mass_override", com)
    movement.set_editor_property("chassis_height", CHASSIS_HEIGHT)
    movement.set_editor_property("chassis_width", 225.0)
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    log("after: chassis_height={} chassis_width={} com={} anim={}".format(
        movement.get_editor_property("chassis_height"), movement.get_editor_property("chassis_width"),
        movement.get_editor_property("center_of_mass_override"), vehicle_mesh.get_editor_property("anim_class")))


def main():
    delete_old_glass_material()
    mesh, physics_asset, bones = reimport_truck_mesh()
    door = import_static_mesh("SM_DeliveryTruck_CargoDoor")
    ramp = import_static_mesh("SM_DeliveryTruck_Ramp")
    configure_material(mesh, door, ramp)
    configure_physics(physics_asset)
    configure_blueprint(mesh, physics_asset, bones)
    for path in (MESH_PATH, SKELETON_PATH, PHYSICS_PATH, DOOR_PATH, RAMP_PATH, TRUCK_BP_PATH):
        if not unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False):
            raise RuntimeError("Could not save {}".format(path))

    slots = require(MESH_PATH).get_editor_property("materials")
    assigned = [slot.get_editor_property("material_interface") for slot in slots]
    if None in assigned or assigned[1].get_path_name() != require(GLASS_MATERIAL_PATH).get_path_name():
        raise RuntimeError("Truck material slots were not saved: {}".format(assigned))
    log("SUCCESS")


if __name__ == "__main__":
    main()
