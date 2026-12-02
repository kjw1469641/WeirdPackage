"""
Imports the cushion pad mesh and makes its two flat-colour materials (완충재 감은 상자 표시, 2026-12-03, mockup B).
Run in the editor (FBX import crashes in the -nullrhi commandlet): run_cushion_assets_editor.py.

Source FBX: SourceArt/cushion/build_cushion_pad.py (Blender). ADeliveryPackage scales the pad into foam corner guards
(MI_Cushion_Foam) and a strap round the middle (MI_Cushion_Strap). Ends with [CushionAssets] SUCCESS.
"""
import os

import unreal

SOURCE_DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))),
                          "SourceArt", "cushion", "output")
DESTINATION = "/Game/Shop/Cushion"
MESH = "SM_CushionPad"
TILE = "/Game/Warehouse/Materials/M_WarehouseTile"

# Linear colours, as in the Blender mockup: name -> (colour, roughness, specular)
MATERIALS = {
    "Foam": ((0.35, 0.62, 0.95), 0.95, 0.3),
    "Strap": ((0.85, 0.85, 0.82), 0.5, 0.5),
}


def log(message):
    print("[CushionAssets] {}".format(message))


def require(path):
    asset = unreal.EditorAssetLibrary.load_asset(path)
    if asset is None:
        raise RuntimeError("Missing {}".format(path))
    return asset


def make_material(name, color, roughness, specular):
    asset_name = "MI_Cushion_{}".format(name)
    path = "{}/{}".format(DESTINATION, asset_name)
    mel = unreal.MaterialEditingLibrary
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        mi = require(path)
    else:
        mi = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            asset_name, DESTINATION, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, require(TILE))
    mel.set_material_instance_vector_parameter_value(mi, "TileColor", unreal.LinearColor(color[0], color[1], color[2], 1.0))
    mel.set_material_instance_scalar_parameter_value(mi, "GroutWidth", 0.0)
    mel.set_material_instance_scalar_parameter_value(mi, "TileSize", 1000.0)
    mel.set_material_instance_scalar_parameter_value(mi, "TileRoughness", roughness)
    mel.set_material_instance_scalar_parameter_value(mi, "Specular", specular)
    return path, mi


def import_mesh(name, material):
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

    task = unreal.AssetImportTask()
    task.set_editor_property("filename", os.path.join(SOURCE_DIR, name + ".fbx"))
    task.set_editor_property("destination_path", DESTINATION)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("save", False)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("options", options)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    mesh = require(DESTINATION + "/" + name)
    mesh.set_material(0, material)
    # Decoration only: the pads never collide.
    body_setup = mesh.get_editor_property("body_setup")
    if body_setup:
        body_setup.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
    return mesh


def main():
    saved = []
    instances = {}
    for name, (color, roughness, specular) in MATERIALS.items():
        path, mi = make_material(name, color, roughness, specular)
        instances[name] = mi
        saved.append(path)

    mesh = import_mesh(MESH, instances["Foam"])
    bounds = mesh.get_bounds()
    extent = bounds.box_extent
    log("{} origin={} extent={}".format(MESH, bounds.origin, extent))
    if abs(extent.x - 50.0) > 0.5 or abs(extent.y - 50.0) > 0.5 or abs(extent.z - 50.0) > 0.5 or bounds.origin.length() > 0.5:
        raise RuntimeError("{} should be a 100 cm cube centred on its pivot".format(MESH))
    saved.append(DESTINATION + "/" + MESH)

    for path in saved:
        if not unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False):
            raise RuntimeError("Could not save {}".format(path))
    log("SUCCESS")


if __name__ == "__main__":
    main()
