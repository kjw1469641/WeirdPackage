"""
Imports the truck interior meshes (cargo shelf, seat) and creates the translucent cargo-slot preview material.
Run in the editor (FBX import crashes in the -nullrhi commandlet): run_delivery_truck_shelf_assets_editor.py.

Source FBX: E:\\ETC\\delivery-truck\\working_source\\build_delivery_truck_shelf.py and
build_delivery_truck_mlv_parts.py, build_delivery_truck_dashboard.py (Blender). Their UBX_ boxes become the
simple collision.
The seat comes from a CC BY 4.0 model; see Docs/ThirdPartyCredits.md.
"""
import unreal


SOURCE_DIR = r"E:\ETC\delivery-truck\output"
DESTINATION = "/Game/Vehicles/DeliveryTruck"
TRUCK_MATERIAL_PATH = DESTINATION + "/M_DeliveryTruck_Blue"
PREVIEW_MATERIAL_NAME = "M_CargoSlotPreview"
PREVIEW_MATERIAL_PATH = DESTINATION + "/" + PREVIEW_MATERIAL_NAME

# mesh name -> expected UBX_ collision box count (None: not checked, the mesh is used without collision)
INTERIOR_MESHES = {
    "SM_DeliveryTruck_Shelf": 7,
    "SM_DeliveryTruck_Seat": 2,
    "SM_DeliveryTruck_SteeringWheel": None,
    "SM_DeliveryTruck_Dashboard": None,
}


def log(message):
    print("[TruckShelf] {}".format(message))


def require(path):
    asset = unreal.EditorAssetLibrary.load_asset(path)
    if asset is None:
        raise RuntimeError("Missing {}".format(path))
    return asset


def import_interior_mesh(name, expected_collision):
    options = unreal.FbxImportUI()
    options.set_editor_property("import_mesh", True)
    options.set_editor_property("import_as_skeletal", False)
    options.set_editor_property("import_materials", False)
    options.set_editor_property("import_textures", False)
    options.set_editor_property("import_animations", False)
    options.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    data = options.get_editor_property("static_mesh_import_data")
    data.set_editor_property("combine_meshes", True)
    # Interchange only imports the UBX_ boxes when collision import is on; custom boxes win over auto-generation.
    data.set_editor_property("auto_generate_collision", True)
    data.set_editor_property("convert_scene", True)
    data.set_editor_property("convert_scene_unit", True)

    task = unreal.AssetImportTask()
    task.set_editor_property("filename", "{}\\{}.fbx".format(SOURCE_DIR, name))
    task.set_editor_property("destination_path", DESTINATION)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", False)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("options", options)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

    mesh = require(DESTINATION + "/" + name)
    mesh.set_material(0, require(TRUCK_MATERIAL_PATH))
    bounds = mesh.get_bounds()
    collision = unreal.EditorStaticMeshLibrary.get_simple_collision_count(mesh)
    log("{} bounds origin={} extent={} simple_collision={}".format(name, bounds.origin, bounds.box_extent, collision))
    if expected_collision is not None and collision != expected_collision:
        raise RuntimeError("{} has {} simple collision shapes, expected {}".format(name, collision, expected_collision))
    return mesh


def create_preview_material():
    # Rebuilding an existing material crashes the editor (DeleteAllMaterialExpressions hits a rooted
    # expression), so an existing preview material is kept as is. Delete it by hand to regenerate.
    if unreal.EditorAssetLibrary.does_asset_exist(PREVIEW_MATERIAL_PATH):
        log("preview material already exists, kept")
        return require(PREVIEW_MATERIAL_PATH)
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        PREVIEW_MATERIAL_NAME, DESTINATION, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("two_sided", True)

    color = unreal.MaterialEditingLibrary.create_material_expression(
        material, unreal.MaterialExpressionConstant3Vector, -300, 0)
    color.set_editor_property("constant", unreal.LinearColor(0.35, 0.85, 1.0, 1.0))
    unreal.MaterialEditingLibrary.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    opacity = unreal.MaterialEditingLibrary.create_material_expression(
        material, unreal.MaterialExpressionConstant, -300, 160)
    opacity.set_editor_property("r", 0.35)
    unreal.MaterialEditingLibrary.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)

    unreal.MaterialEditingLibrary.recompile_material(material)
    log("preview material blend={} shading={}".format(
        material.get_editor_property("blend_mode"), material.get_editor_property("shading_model")))
    return material


def main():
    for name, expected_collision in INTERIOR_MESHES.items():
        import_interior_mesh(name, expected_collision)
    create_preview_material()
    for path in [DESTINATION + "/" + name for name in INTERIOR_MESHES] + [PREVIEW_MATERIAL_PATH]:
        if not unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False):
            raise RuntimeError("Could not save {}".format(path))
    log("SUCCESS")


if __name__ == "__main__":
    main()
