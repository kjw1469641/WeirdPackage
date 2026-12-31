"""
Imports the paper box and its broken looks (open; pressed, for the truck's shelves), makes their flat-colour materials and puts the box on every package blueprint
(진우 2026-12-31). Run in the editor (FBX import crashes in the -nullrhi commandlet): run_package_box_editor.py.

Source FBX: SourceArt/package_box/build_package_box.py (Blender). The box is exactly as big as the engine cube it replaces;
nothing is saved unless its bounds and its single box collision say so. Ends with [PackageBox] SUCCESS.
"""
import os

import unreal

SOURCE_DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "SourceArt", "package_box", "output")
DESTINATION = "/Game/Packages"
TILE = "/Game/Warehouse/Materials/M_WarehouseTile"
BLUEPRINTS = ["/Game/testBP/" + n for n in ("BP_DeliveryPackage", "BP_Package_Carbonated", "BP_Package_Documents", "BP_Package_Flowers",
                                            "BP_Package_FragileGlass", "BP_Package_RecipientNameToy", "BP_Package_VintageMirror")]
# slot -> (linear colour, roughness, specular), in the slot order of the meshes
MATERIALS = {
    "Card": ((0.50, 0.30, 0.145), 0.9, 0.2),
    "Inside": ((0.36, 0.21, 0.10), 0.95, 0.2),
    "Tape": ((0.74, 0.60, 0.38), 0.45, 0.4),
    "Label": ((0.85, 0.85, 0.81), 0.7, 0.3),
    "Ink": ((0.03, 0.03, 0.03), 0.7, 0.3),
}
eal = unreal.EditorAssetLibrary


def log(message):
    print("[PackageBox] {}".format(message))


def require(path):
    asset = eal.load_asset(path)
    if asset is None:
        raise RuntimeError("Missing {}".format(path))
    return asset


def make_material(name, color, roughness, specular):
    asset_name = "MI_PackageBox_" + name
    path = DESTINATION + "/" + asset_name
    mel = unreal.MaterialEditingLibrary
    mi = require(path) if eal.does_asset_exist(path) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        asset_name, DESTINATION, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, require(TILE))
    mel.set_material_instance_vector_parameter_value(mi, "TileColor", unreal.LinearColor(color[0], color[1], color[2], 1.0))
    for parameter, value in (("GroutWidth", 0.0), ("TileSize", 1000.0), ("TileRoughness", roughness), ("Specular", specular)):
        mel.set_material_instance_scalar_parameter_value(mi, parameter, value)
    return path, mi


def import_mesh(name, instances):
    options = unreal.FbxImportUI()
    for key, value in (("import_mesh", True), ("import_as_skeletal", False), ("import_materials", False), ("import_textures", False),
                       ("import_animations", False), ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)):
        options.set_editor_property(key, value)
    data = options.get_editor_property("static_mesh_import_data")
    for key, value in (("combine_meshes", True), ("auto_generate_collision", False), ("convert_scene", True), ("convert_scene_unit", True)):
        data.set_editor_property(key, value)
    task = unreal.AssetImportTask()
    for key, value in (("filename", os.path.join(SOURCE_DIR, name + ".fbx")), ("destination_path", DESTINATION), ("destination_name", name),
                       ("automated", True), ("save", False), ("replace_existing", True), ("options", options)):
        task.set_editor_property(key, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    mesh = require(DESTINATION + "/" + name)
    slots = [str(s.get_editor_property("material_slot_name")) for s in mesh.get_editor_property("static_materials")]
    if slots != list(MATERIALS):
        raise RuntimeError("{} slots are {}, expected {}".format(name, slots, list(MATERIALS)))
    for index, slot in enumerate(slots):
        mesh.set_material(index, instances[slot])
    return mesh


def main():
    saved, instances = [], {}
    for name, values in MATERIALS.items():
        path, instances[name] = make_material(name, *values)
        saved.append(path)

    meshes = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    box, broken, pressed = (import_mesh(name, instances) for name in ("SM_PackageBox", "SM_PackageBoxBroken", "SM_PackageBoxPressed"))
    for mesh in (box, broken, pressed):
        meshes.remove_collisions(mesh)
        saved.append(mesh.get_path_name().split(".")[0])
    meshes.add_simple_collisions(box, unreal.ScriptCollisionShapeType.BOX)
    bounds, cube = box.get_bounds(), require("/Engine/EngineMeshes/Cube").get_bounds()
    log("box extent {} cube extent {} broken extent {}".format(bounds.box_extent, cube.box_extent, broken.get_bounds().box_extent))
    if (bounds.box_extent - cube.box_extent).length() > 0.2 or (bounds.origin - cube.origin).length() > 0.2:
        raise RuntimeError("SM_PackageBox must be the size of the engine cube")
    counts = [meshes.get_simple_collision_count(m) for m in (box, broken, pressed)]
    if counts != [1, 0, 0]:
        raise RuntimeError("collision shapes are {}, expected [1, 0, 0]".format(counts))

    for path in BLUEPRINTS:
        blueprint = require(path)
        component = unreal.get_default_object(eal.load_blueprint_class(path)).get_editor_property("package_mesh")
        scale = component.get_editor_property("relative_scale3d")
        component.set_editor_property("static_mesh", box)
        component.set_editor_property("override_materials", [])
        unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
        component = unreal.get_default_object(eal.load_blueprint_class(path)).get_editor_property("package_mesh")
        if component.get_editor_property("static_mesh") != box or len(component.get_editor_property("override_materials")) \
                or (component.get_editor_property("relative_scale3d") - scale).length() > 0.0001:
            raise RuntimeError("{} did not take the box".format(path))
        saved.append(path)

    for path in saved:
        if not eal.save_asset(path, only_if_is_dirty=False):
            raise RuntimeError("Could not save {}".format(path))
    log("SUCCESS")


if __name__ == "__main__":
    main()
