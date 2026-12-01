"""
Imports the hand cart (손수레, 2026-12-01) meshes and makes their flat-colour materials.
Run in the editor (FBX import crashes in the -nullrhi commandlet): run_hand_cart_assets_editor.py.

Source FBX: SourceArt/hand_cart/build_hand_cart.py (Blender, colour variant A that 진우 picked: green deck,
ivory handle, red tyres). The body's UBX_ boxes (deck, two posts, top bar) and USP_ spheres (wheels) become
its simple collision.
"""
import os

import unreal

SOURCE_DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))),
                          "SourceArt", "hand_cart", "output")
DESTINATION = "/Game/Vehicles/HandCart"
TILE = "/Game/Warehouse/Materials/M_WarehouseTile"

# Same linear colours as variant A in build_hand_cart.py: name -> (colour, roughness, specular)
MATERIALS = {
    "Deck": ((0.16, 0.42, 0.06), 0.55, 0.4),
    "DeckDark": ((0.08, 0.24, 0.03), 0.6, 0.3),
    "Handle": ((0.78, 0.74, 0.56), 0.45, 0.5),
    "Metal": ((0.45, 0.47, 0.50), 0.3, 0.8),
    "Tyre": ((0.58, 0.025, 0.02), 0.6, 0.3),
    "Hub": ((0.30, 0.32, 0.35), 0.35, 0.6),
}

# mesh -> (slot names in FBX order, expected simple collision count or None)
MESHES = {
    "SM_HandCart_Body": (("Deck", "DeckDark", "Handle", "Metal"), 8),
    "SM_HandCart_Caster": (("Metal",), None),
    "SM_HandCart_Wheel": (("Tyre", "Hub"), None),
}


def log(message):
    print("[HandCart] {}".format(message))


def require(path):
    asset = unreal.EditorAssetLibrary.load_asset(path)
    if asset is None:
        raise RuntimeError("Missing {}".format(path))
    return asset


def make_material(name, color, roughness, specular):
    path = "{}/MI_HandCart_{}".format(DESTINATION, name)
    mel = unreal.MaterialEditingLibrary
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        mi = require(path)
    else:
        mi = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            "MI_HandCart_{}".format(name), DESTINATION, unreal.MaterialInstanceConstant,
            unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, require(TILE))
    mel.set_material_instance_vector_parameter_value(mi, "TileColor", unreal.LinearColor(color[0], color[1], color[2], 1.0))
    mel.set_material_instance_scalar_parameter_value(mi, "GroutWidth", 0.0)
    mel.set_material_instance_scalar_parameter_value(mi, "TileSize", 1000.0)
    mel.set_material_instance_scalar_parameter_value(mi, "TileRoughness", roughness)
    mel.set_material_instance_scalar_parameter_value(mi, "Specular", specular)
    return path, mi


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
    # Interchange only keeps the UBX_/USP_ shapes when collision import is on.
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
    instances = {}
    saved = []
    for name, (color, roughness, specular) in MATERIALS.items():
        path, mi = make_material(name, color, roughness, specular)
        instances[name] = mi
        saved.append(path)

    for name, (slots, expected_collision) in MESHES.items():
        mesh = import_mesh(name)
        slot_names = [str(m.get_editor_property("material_slot_name")) for m in mesh.get_editor_property("static_materials")]
        log("{} slots={}".format(name, slot_names))
        for index, slot in enumerate(slot_names):
            # Slot names come from the Blender material names (sometimes with a suffix).
            key = next((s for s in sorted(slots, key=len, reverse=True) if slot.startswith(s)), None)
            if key is None:
                raise RuntimeError("{} slot {} has no material".format(name, slot))
            mesh.set_material(index, instances[key])
        bounds = mesh.get_bounds()
        collision = unreal.EditorStaticMeshLibrary.get_simple_collision_count(mesh)
        log("{} bounds origin={} extent={} simple_collision={}".format(name, bounds.origin, bounds.box_extent, collision))
        if expected_collision is not None and collision != expected_collision:
            raise RuntimeError("{} has {} simple collision shapes, expected {}".format(name, collision, expected_collision))
        if expected_collision is None:
            # Casters and wheels are decoration; the body's spheres do the rolling.
            body_setup = mesh.get_editor_property("body_setup")
            if body_setup:
                body_setup.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX)
        saved.append(DESTINATION + "/" + name)

    for path in saved:
        if not unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False):
            raise RuntimeError("Could not save {}".format(path))
    log("SUCCESS")


if __name__ == "__main__":
    main()
