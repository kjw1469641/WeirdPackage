"""
Imports the shop corner props 진우 picked on 2026-12-09 (concept C/C): the parcel vending machine (catalog terminal)
and the plastic tote (order box), and makes their flat-colour materials.
Run in the editor (FBX import crashes in the -nullrhi commandlet): run_shop_props_assets_editor.py.

Source FBX: SourceArt/shop_props/build_shop_props.py -- --export. The UBX_ box of each becomes its simple collision.
"""
import os

import unreal

SOURCE_DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))),
                          "SourceArt", "shop_props", "output")
DESTINATION = "/Game/Shop/Props"
TILE = "/Game/Warehouse/Materials/M_WarehouseTile"
EMISSIVE = "/Game/Neighborhood/Materials/M_NeighborhoodEmissive"

# Same linear colours as build_shop_props.py: name -> (colour, roughness, specular)
MATERIALS = {
    "Navy": ((0.03, 0.07, 0.22), 0.5, 0.5),
    "Dark": ((0.05, 0.05, 0.06), 0.6, 0.3),
    "Steel": ((0.45, 0.47, 0.50), 0.3, 0.8),
    "Yellow": ((0.85, 0.52, 0.02), 0.5, 0.5),
    "White": ((0.85, 0.85, 0.85), 0.5, 0.5),
    "Item0": ((0.80, 0.30, 0.45), 0.45, 0.5),
    "Item1": ((0.15, 0.35, 0.80), 0.45, 0.5),
    "Item2": ((0.20, 0.60, 0.25), 0.45, 0.5),
    # Tinted per item at run time (AShopItemBox::ApplyLook sets TileColor).
    "ToteBody": ((0.80, 0.80, 0.80), 0.45, 0.5),
}
GLOW = ("ScreenGlow", (0.15, 0.75, 0.3), 3.0)

# mesh -> expected simple collision count
MESHES = {"SM_ShopVendingMachine": 1, "SM_ShopTote": 1}


def log(message):
    print("[ShopProps] {}".format(message))


def require(path):
    asset = unreal.EditorAssetLibrary.load_asset(path)
    if asset is None:
        raise RuntimeError("Missing {}".format(path))
    return asset


def material_instance(name, parent):
    path = "{}/MI_Shop_{}".format(DESTINATION, name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        mi = require(path)
    else:
        mi = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            "MI_Shop_{}".format(name), DESTINATION, unreal.MaterialInstanceConstant,
            unreal.MaterialInstanceConstantFactoryNew())
    unreal.MaterialEditingLibrary.set_material_instance_parent(mi, require(parent))
    return path, mi


def make_materials():
    mel = unreal.MaterialEditingLibrary
    made = {}
    for name, (color, roughness, specular) in MATERIALS.items():
        path, mi = material_instance(name, TILE)
        mel.set_material_instance_vector_parameter_value(mi, "TileColor", unreal.LinearColor(color[0], color[1], color[2], 1.0))
        mel.set_material_instance_scalar_parameter_value(mi, "GroutWidth", 0.0)
        mel.set_material_instance_scalar_parameter_value(mi, "TileSize", 1000.0)
        mel.set_material_instance_scalar_parameter_value(mi, "TileRoughness", roughness)
        mel.set_material_instance_scalar_parameter_value(mi, "Specular", specular)
        made[name] = (path, mi)
    name, color, intensity = GLOW
    path, mi = material_instance(name, EMISSIVE)
    mel.set_material_instance_vector_parameter_value(mi, "Color", unreal.LinearColor(color[0], color[1], color[2], 1.0))
    mel.set_material_instance_scalar_parameter_value(mi, "Intensity", intensity)
    made[name] = (path, mi)
    return made


def import_mesh(name):
    options = unreal.FbxImportUI()
    options.set_editor_property("import_mesh", True)
    options.set_editor_property("import_as_skeletal", False)
    options.set_editor_property("import_materials", False)
    options.set_editor_property("import_textures", False)
    options.set_editor_property("import_animations", False)
    options.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
    data = options.get_editor_property("static_mesh_import_data")
    data.set_editor_property("combine_meshes", True)
    # Interchange only keeps the UBX_ shapes when collision import is on.
    data.set_editor_property("auto_generate_collision", True)
    data.set_editor_property("convert_scene", True)
    data.set_editor_property("convert_scene_unit", True)

    task = unreal.AssetImportTask()
    task.set_editor_property("filename", os.path.join(SOURCE_DIR, name + ".fbx"))
    task.set_editor_property("destination_path", DESTINATION)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", False)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("options", options)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    return require(DESTINATION + "/" + name)


def main():
    made = make_materials()
    saved = [path for path, _ in made.values()]
    for name, expected_collision in MESHES.items():
        mesh = import_mesh(name)
        slot_names = [str(m.get_editor_property("material_slot_name")) for m in mesh.get_editor_property("static_materials")]
        log("{} slots={}".format(name, slot_names))
        for index, slot in enumerate(slot_names):
            # Slot names come from the Blender material names (sometimes with a suffix).
            key = next((k for k in sorted(made, key=len, reverse=True) if slot.startswith(k)), None)
            if key is None:
                raise RuntimeError("{} slot {} has no material".format(name, slot))
            mesh.set_material(index, made[key][1])
        bounds = mesh.get_bounds()
        collision = unreal.EditorStaticMeshLibrary.get_simple_collision_count(mesh)
        log("{} bounds origin={} extent={} simple_collision={}".format(name, bounds.origin, bounds.box_extent, collision))
        if collision != expected_collision:
            raise RuntimeError("{} has {} simple collision shapes, expected {}".format(name, collision, expected_collision))
        saved.append(DESTINATION + "/" + name)
    for path in saved:
        if not unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False):
            raise RuntimeError("Could not save {}".format(path))
    log("SUCCESS")


if __name__ == "__main__":
    main()
