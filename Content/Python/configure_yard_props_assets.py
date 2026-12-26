"""
Imports the realistic yard hazard props 진우 picked on 2026-12-26 (wooden parcel box, rusty robot mower, leg-hold trap,
garden gnome) and makes their materials. Run in the editor: run_yard_props_editor.py (FBX import crashes with -nullrhi).

Source: SourceArt/hazard_props/build_yard_props.py -- --export SourceArt/hazard_props/output --box wood --mower old
Textures: Poly Haven (CC0), folder WP_POLYHAVEN (default E:/unreal/.wp-claude/downloads/polyhaven).
"""
import os

import unreal

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SOURCE = os.path.join(ROOT, "SourceArt", "hazard_props", "output")
HAVEN = os.environ.get("WP_POLYHAVEN", "E:/unreal/.wp-claude/downloads/polyhaven")
DEST = "/Game/Neighborhood/HazardProps"
MASTER = "M_HazardProp"
eal, mel = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

# set name -> (diffuse, normal in DirectX convention, ARM)
TEXTURES = {
    "WeatheredPlanks": [HAVEN + "/weathered_planks/" + f for f in ("Diffuse.jpg", "nor_dx.jpg", "arm.jpg")],
    "RustyMetal": [HAVEN + "/rusty_metal_02/" + f for f in ("Diffuse.jpg", "nor_dx.jpg", "arm.jpg")],
    "Gnome": [HAVEN + "/garden_gnome/textures/garden_gnome_diff_2k.jpg", SOURCE + "/gnome_nor_dx.png", SOURCE + "/gnome_arm.png"],
}
# slot -> (texture set, tint, roughness override, metallic override, emissive). Same values as build_yard_props.py M().
MATERIALS = {
    "Wood": ("WeatheredPlanks", (1.9, 1.634, 1.254), None, None, None),
    "WoodDark": ("WeatheredPlanks", (1.05, 0.8925, 0.735), None, None, None),
    "Iron": ("RustyMetal", (0.23, 0.21, 0.20), 0.55, 0.7, None),
    "RustSteel": ("RustyMetal", (0.40, 0.33, 0.28), 0.5, 0.75, None),
    "ShellOld": ("RustyMetal", (0.80, 0.27, 0.05), 0.45, 0.0, None),
    "Hollow": (None, (0.004, 0.004, 0.004), 1.0, 0.0, None),
    "PlateBlue": (None, (0.01, 0.06, 0.26), 0.3, 0.0, None),
    "PlateWhite": (None, (0.75, 0.74, 0.70), 0.35, 0.0, None),
    "Black": (None, (0.018, 0.018, 0.02), 0.55, 0.0, None),
    "Rubber": (None, (0.012, 0.012, 0.012), 0.85, 0.0, None),
    "Steel": (None, (0.55, 0.56, 0.58), 0.28, 1.0, None),
    "ButtonRed": (None, (0.55, 0.01, 0.01), 0.3, 0.0, None),
    "LampWhite": (None, (0.9, 0.9, 0.85), 0.1, 0.0, (2.0, 1.84, 1.5)),
    "Lcd": (None, (0.03, 0.06, 0.03), 0.15, 0.0, (0.02, 0.10, 0.03)),
    "LampRed": (None, (0.8, 0.02, 0.01), 0.2, 0.0, (4.0, 0.12, 0.04)),
    "Gnome": ("Gnome", (1.0, 1.0, 1.0), None, 0.0, None),
}
# mesh -> (simple collision boxes, expected size in cm)
MESHES = {
    "SM_ParcelBox_Body": (1, (73.0, 91.6, 80.0)), "SM_ParcelBox_Lid": (0, (77.2, 96.8, 8.9)),
    "SM_LegTrap_Base": (0, (90.3, 36.0, 6.3)), "SM_LegTrap_Jaw": (0, (44.0, 19.5, 4.2)),
    "SM_RobotMower_Body": (1, (96.9, 72.8, 31.2)), "SM_RobotMower_Blade": (0, (54.6, 54.6, 1.5)),
    "SM_RobotMower_Lamp": (0, (8.8, 8.8, 6.0)), "SM_GardenGnome": (2, (31.5, 38.7, 89.8)),
}


def log(m):
    unreal.log("[YardProps] " + str(m))


def need(path):
    asset = eal.load_asset(path)
    if asset is None:
        raise RuntimeError("Missing " + path)
    return asset


def run_import(path, name, options=None):
    if not os.path.exists(path):
        raise RuntimeError("No file " + path)
    task = unreal.AssetImportTask()
    for key, value in (("filename", path), ("destination_path", DEST), ("destination_name", name), ("automated", True), ("save", False), ("replace_existing", True)):
        task.set_editor_property(key, value)
    if options:
        task.set_editor_property("options", options)
    tools.import_asset_tasks([task])
    return need(DEST + "/" + name)


def make_textures():
    made = {}
    for name, files in TEXTURES.items():
        made[name] = []
        for kind, path in zip(("D", "N", "ARM"), files):
            tex = run_import(path, "T_{}_{}".format(name, kind))
            tex.set_editor_property("srgb", kind == "D")
            tex.set_editor_property("compression_settings", {"D": unreal.TextureCompressionSettings.TC_DEFAULT, "N": unreal.TextureCompressionSettings.TC_NORMALMAP,
                                                             "ARM": unreal.TextureCompressionSettings.TC_MASKS}[kind])
            tex.set_editor_property("lod_group", {"N": unreal.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP}.get(kind, unreal.TextureGroup.TEXTUREGROUP_WORLD))
            made[name].append(tex)
    return made


def make_master(textures):
    path = DEST + "/" + MASTER
    material = eal.load_asset(path) or tools.create_asset(MASTER, DEST, unreal.Material, unreal.MaterialFactoryNew())
    mel.delete_all_material_expressions(material)
    P = unreal.MaterialProperty

    def node(cls, x, y, **props):
        e = mel.create_material_expression(material, cls, x, y)
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    def scalar(name, value, y):
        return node(unreal.MaterialExpressionScalarParameter, -700, y, parameter_name=name, default_value=value)

    def lerp(a, a_out, b, alpha, x, y):
        e = node(unreal.MaterialExpressionLinearInterpolate, x, y)
        mel.connect_material_expressions(a, a_out, e, "A"); mel.connect_material_expressions(b, "", e, "B"); mel.connect_material_expressions(alpha, "", e, "Alpha")
        return e

    planks = textures["WeatheredPlanks"]
    S = unreal.MaterialSamplerType
    d = node(unreal.MaterialExpressionTextureSampleParameter2D, -1100, -400, parameter_name="Diffuse", texture=planks[0], sampler_type=S.SAMPLERTYPE_COLOR)
    n = node(unreal.MaterialExpressionTextureSampleParameter2D, -1100, 300, parameter_name="Normal", texture=planks[1], sampler_type=S.SAMPLERTYPE_NORMAL)
    arm = node(unreal.MaterialExpressionTextureSampleParameter2D, -1100, 0, parameter_name="ARM", texture=planks[2], sampler_type=S.SAMPLERTYPE_MASKS)
    white = node(unreal.MaterialExpressionConstant3Vector, -1100, -600, constant=unreal.LinearColor(1, 1, 1, 1))
    flat = node(unreal.MaterialExpressionConstant3Vector, -1100, 500, constant=unreal.LinearColor(0, 0, 1, 1))
    plain = scalar("Plain", 0.0, -650)                       # 1: no textures, just the tint
    tint = node(unreal.MaterialExpressionVectorParameter, -700, -500, parameter_name="Tint", default_value=unreal.LinearColor(1, 1, 1, 1))
    base = lerp(d, "RGB", white, plain, -450, -500)
    mul = node(unreal.MaterialExpressionMultiply, -250, -450)
    mel.connect_material_expressions(base, "", mul, "A"); mel.connect_material_expressions(tint, "", mul, "B")
    # Camouflage (leg-hold trap, set at run time): toward the grass colour, keeping some of the rust's own light and dark.
    camo = node(unreal.MaterialExpressionVectorParameter, -700, -250, parameter_name="CamouflageColor", default_value=unreal.LinearColor(0.09, 0.16, 0.05, 1))
    amount = scalar("Camouflage", 0.0, -100)
    out = lerp(mul, "", camo, amount, -50, -400)
    mel.connect_material_property(out, "", P.MP_BASE_COLOR)
    mel.connect_material_property(lerp(n, "RGB", flat, plain, -450, 300), "", P.MP_NORMAL)
    for channel, name, prop, y in (("G", "Roughness", P.MP_ROUGHNESS, 0), ("B", "Metallic", P.MP_METALLIC, 150)):
        value, weight = scalar(name + "Value", 0.5, y), scalar(name + "Override", 0.0, y + 60)
        mel.connect_material_property(lerp(arm, channel, value, weight, -450, y), "", prop)
    glow = node(unreal.MaterialExpressionVectorParameter, -450, 600, parameter_name="Glow", default_value=unreal.LinearColor(0, 0, 0, 1))
    mel.connect_material_property(glow, "", P.MP_EMISSIVE_COLOR)
    mel.recompile_material(material)
    return material


def make_instances(master, textures):
    made = {}
    for slot, (tex, tint, rough, metal, glow) in MATERIALS.items():
        path = "{}/MI_Hazard_{}".format(DEST, slot)
        mi = eal.load_asset(path) or tools.create_asset("MI_Hazard_" + slot, DEST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(mi, master)
        if tex:
            for name, asset in zip(("Diffuse", "Normal", "ARM"), textures[tex]):
                mel.set_material_instance_texture_parameter_value(mi, name, asset)
        mel.set_material_instance_scalar_parameter_value(mi, "Plain", 0.0 if tex else 1.0)
        mel.set_material_instance_vector_parameter_value(mi, "Tint", unreal.LinearColor(tint[0], tint[1], tint[2], 1))
        for name, value in (("Roughness", rough), ("Metallic", metal)):
            mel.set_material_instance_scalar_parameter_value(mi, name + "Override", 0.0 if value is None else 1.0)
            mel.set_material_instance_scalar_parameter_value(mi, name + "Value", 0.5 if value is None else value)
        g = glow or (0, 0, 0)
        mel.set_material_instance_vector_parameter_value(mi, "Glow", unreal.LinearColor(g[0], g[1], g[2], 1))
        mel.update_material_instance(mi)
        made[slot] = mi
    return made


def make_mesh(name, boxes, size, materials):
    options = unreal.FbxImportUI()
    for key, value in (("import_mesh", True), ("import_as_skeletal", False), ("import_materials", False), ("import_textures", False), ("import_animations", False),
                       ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)):
        options.set_editor_property(key, value)
    data = options.get_editor_property("static_mesh_import_data")
    for key, value in (("combine_meshes", True), ("auto_generate_collision", True), ("convert_scene", True), ("convert_scene_unit", True)):
        data.set_editor_property(key, value)
    mesh = run_import(os.path.join(SOURCE, name + ".fbx"), name, options)
    sub = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    if not boxes:
        sub.remove_collisions(mesh)
    count = sub.get_simple_collision_count(mesh)
    slots = [str(m.get_editor_property("material_slot_name")) for m in mesh.get_editor_property("static_materials")]
    for index, slot in enumerate(slots):
        key = next((k for k in sorted(materials, key=len, reverse=True) if slot.startswith(k)), None)
        if key is None:
            raise RuntimeError("{} slot {} has no material".format(name, slot))
        mesh.set_material(index, materials[key])
    b = mesh.get_bounds(); got = [b.box_extent.x * 2, b.box_extent.y * 2, b.box_extent.z * 2]
    log("{} size={} origin=({:.1f},{:.1f},{:.1f}) collision={} slots={}".format(name, [round(v, 1) for v in got], b.origin.x, b.origin.y, b.origin.z, count, slots))
    if count != boxes or any(abs(a - e) > 1.0 for a, e in zip(got, size)):
        raise RuntimeError("{}: expected size {} and {} collision boxes".format(name, size, boxes))
    return mesh


def main():
    textures = make_textures()
    materials = make_instances(make_master(textures), textures)
    for name, (boxes, size) in MESHES.items():
        make_mesh(name, boxes, size, materials)
    for path in eal.list_assets(DEST, recursive=False):
        if not eal.save_asset(path.split(".")[0], only_if_is_dirty=False):
            raise RuntimeError("Could not save " + path)
    log("SUCCESS {} assets".format(len(eal.list_assets(DEST, recursive=False))))


if __name__ == "__main__":
    main()
