"""Imports the meadow grass clump (E:/ETC/dreamcore-grass/output/SM_GrassClump.fbx, built by build_grass_clump.py)
to /Game/Neighborhood/Grass and gives it M_NeighborhoodGrass: two-sided, dark green at the root to light green at the
tip (by UV V; UE flips V on import, so V is 1 at the root). No collision. Ends with [GrassImport] SUCCESS.
Editor-run (FBX import crashes a -nullrhi commandlet): run_neighborhood_grass_import_editor.py.
"""
import unreal

SOURCE = r"E:\ETC\dreamcore-grass\output\SM_GrassClump.fbx"
DEST = "/Game/Neighborhood/Grass"
MESH = DEST + "/SM_GrassClump"
MAT = DEST + "/M_NeighborhoodGrass"
mel = unreal.MaterialEditingLibrary


def log(message):
    unreal.log("[GrassImport] {}".format(message))


task = unreal.AssetImportTask()
task.set_editor_property("filename", SOURCE)
task.set_editor_property("destination_path", DEST)
task.set_editor_property("destination_name", "SM_GrassClump")
task.set_editor_property("automated", True)
task.set_editor_property("save", True)
task.set_editor_property("replace_existing", True)
options = unreal.FbxImportUI()
options.set_editor_property("import_mesh", True)
options.set_editor_property("import_as_skeletal", False)
options.set_editor_property("import_materials", False)
options.set_editor_property("import_textures", False)
options.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)
static_data = options.get_editor_property("static_mesh_import_data")
static_data.set_editor_property("auto_generate_collision", False)
static_data.set_editor_property("convert_scene", True)
static_data.set_editor_property("convert_scene_unit", True)
task.set_editor_property("options", options)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])

mesh = unreal.EditorAssetLibrary.load_asset(MESH)
if not mesh:
    log("FAILED: mesh not imported")
else:
    # Material.
    if unreal.EditorAssetLibrary.does_asset_exist(MAT):
        material = unreal.EditorAssetLibrary.load_asset(MAT)
        mel.delete_all_material_expressions(material)
    else:
        material = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_NeighborhoodGrass", DEST, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("two_sided", True)
    material.set_editor_property("used_with_instanced_static_meshes", True)
    root = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -800, -100)
    root.set_editor_property("parameter_name", "RootColor")
    root.set_editor_property("default_value", unreal.LinearColor(0.04, 0.14, 0.02, 1.0))
    tip = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -800, 100)
    tip.set_editor_property("parameter_name", "TipColor")
    tip.set_editor_property("default_value", unreal.LinearColor(0.3, 0.62, 0.12, 1.0))
    coords = mel.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -800, 300)
    v_only = mel.create_material_expression(material, unreal.MaterialExpressionComponentMask, -600, 300)
    v_only.set_editor_property("r", False)
    v_only.set_editor_property("g", True)
    mel.connect_material_expressions(coords, "", v_only, "")
    blend = mel.create_material_expression(material, unreal.MaterialExpressionLinearInterpolate, -350, 0)
    mel.connect_material_expressions(tip, "", blend, "A")    # V 0 = tip
    mel.connect_material_expressions(root, "", blend, "B")   # V 1 = root
    mel.connect_material_expressions(v_only, "", blend, "Alpha")
    mel.connect_material_property(blend, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = mel.create_material_expression(material, unreal.MaterialExpressionConstant, -350, 200)
    rough.set_editor_property("r", 0.85)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    mel.recompile_material(material)
    unreal.EditorAssetLibrary.save_asset(MAT)
    mesh.set_material(0, material)
    unreal.EditorAssetLibrary.save_asset(MESH)
    bounds = mesh.get_bounds()
    names = [str(n) for n in mel.get_vector_parameter_names(material)]
    log("mesh bounds box {} params {}".format(bounds.box_extent, names))
    if bounds.box_extent.z > 10 and "TipColor" in names:
        log("SUCCESS")
    else:
        log("FAILED: unexpected size or material")
