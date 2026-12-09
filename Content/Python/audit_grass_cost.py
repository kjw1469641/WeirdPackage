"""Read-only: what the neighbourhood grass clumps cost (LODs, triangles, Nanite, material blend mode, wind offset).
Commandlet. Ends with [GrassAudit] DONE.
"""
import unreal

MESHES = ["/Game/CozyNature/Meshes/Foliage/SM_Grass1", "/Game/CozyNature/Meshes/Foliage/SM_Grass2",
          "/Game/Neighborhood/Grass/SM_GrassClump"]
mel = unreal.MaterialEditingLibrary


def log(message):
    unreal.log("[GrassAudit] {}".format(message))


def base_material(material):
    while isinstance(material, unreal.MaterialInstance):
        material = material.get_editor_property("parent")
    return material


for path in MESHES:
    mesh = unreal.EditorAssetLibrary.load_asset(path)
    if not mesh:
        log("{} missing".format(path))
        continue
    lods = mesh.get_num_lods()
    tris = [mesh.get_num_triangles(i) for i in range(lods)]
    nanite = mesh.get_editor_property("nanite_settings").get_editor_property("enabled")
    bounds = mesh.get_bounds()
    log("{}: lods {} tris {} nanite {} extent {}".format(path, lods, tris, nanite, bounds.box_extent))
    for index, slot in enumerate(mesh.get_editor_property("static_materials")):
        material = slot.get_editor_property("material_interface")
        base = base_material(material)
        wpo = mel.get_material_property_input_node(base, unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET) if base else None
        log("  slot {} {} base {} blend {} two_sided {} wpo {}".format(
            index, material.get_path_name() if material else None, base.get_path_name() if base else None,
            base.get_editor_property("blend_mode") if base else None, base.get_editor_property("two_sided") if base else None,
            wpo.get_class().get_name() if wpo else None))
log("DONE")
