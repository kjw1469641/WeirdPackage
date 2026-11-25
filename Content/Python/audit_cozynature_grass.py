"""Read-only: size, LODs, materials and Nanite of the Cozy Nature grass meshes, their material parameters, the LOD
screen sizes, and the pack's landscape grass density. Prefix [CozyGrass]."""
import unreal

MESHES = ["/Game/CozyNature/Meshes/Foliage/SM_Grass1", "/Game/CozyNature/Meshes/Foliage/SM_Grass2"]
mel = unreal.MaterialEditingLibrary


def log(message):
    unreal.log("[CozyGrass] {}".format(message))


for path in MESHES:
    mesh = unreal.EditorAssetLibrary.load_asset(path)
    if not mesh:
        log("missing {}".format(path))
        continue
    bounds = mesh.get_bounds()
    nanite = mesh.get_editor_property("nanite_settings").get_editor_property("enabled")
    screen = [unreal.EditorStaticMeshLibrary.get_lod_screen_sizes(mesh)] if hasattr(unreal.EditorStaticMeshLibrary, "get_lod_screen_sizes") else []
    log("{}: extent {} lods {} screen sizes {} nanite {}".format(path.split("/")[-1], bounds.box_extent, mesh.get_num_lods(), screen, nanite))
    for slot in mesh.get_editor_property("static_materials"):
        mi = slot.get_editor_property("material_interface")
        if not mi:
            continue
        log("  material {} parent {}".format(mi.get_name(), mi.get_editor_property("parent").get_name() if isinstance(mi, unreal.MaterialInstance) else "-"))
        for name in mel.get_vector_parameter_names(mi):
            log("    vector {} = {}".format(name, mel.get_material_instance_vector_parameter_value(mi, name) if isinstance(mi, unreal.MaterialInstance) else "?"))
        for name in mel.get_scalar_parameter_names(mi):
            log("    scalar {} = {}".format(name, mel.get_material_instance_scalar_parameter_value(mi, name) if isinstance(mi, unreal.MaterialInstance) else "?"))
        for name in mel.get_texture_parameter_names(mi):
            value = mel.get_material_instance_texture_parameter_value(mi, name) if isinstance(mi, unreal.MaterialInstance) else None
            log("    texture {} = {}".format(name, value.get_path_name() if value else "-"))

for tex in ("/Game/CozyNature/Textures/Terrain/T_Grass_BC", "/Game/CozyNature/Textures/Foliage/T_Grass_A"):
    t = unreal.EditorAssetLibrary.load_asset(tex)
    log("texture {}: {}".format(tex.split("/")[-1], "{}x{}".format(t.blueprint_get_size_x(), t.blueprint_get_size_y()) if t else "missing"))
log("DONE")
