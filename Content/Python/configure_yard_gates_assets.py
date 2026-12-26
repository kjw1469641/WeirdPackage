"""
Imports the white wooden gate, the spark at its latch, the overgrown hedge pieces and the motion sensor 진우 picked on
2026-12-26, with their materials. Run in the editor: run_yard_gates_editor.py (FBX import crashes with -nullrhi).

Source: SourceArt/hazard_props/build_yard_gates.py -- --export SourceArt/hazard_props/output
Needs /Game/Neighborhood/HazardProps (configure_yard_props_assets.py): its master material and metal instances are reused.
The game's C++ classes load these meshes, so to remake M_HedgeLeaf delete its file with the editor closed first.
"""
import os

import unreal

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SOURCE = os.path.join(ROOT, "SourceArt", "hazard_props", "output")
DEST = "/Game/Neighborhood/YardGates"
PROPS = "/Game/Neighborhood/HazardProps"
eal, mel = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

# slot -> (colour, roughness, glow). The gate colour is only a stand-in: the game paints the leaves in the fence's colour.
PLAIN = {
    "GateWhite": ((0.80, 0.79, 0.74), 0.55, (0, 0, 0)),
    "SensorBody": ((0.72, 0.71, 0.67), 0.4, (0, 0, 0)),
    "SensorLed": ((0.05, 0.005, 0.005), 0.2, (0, 0, 0)),
    "Spark": ((0.5, 0.7, 1.0), 0.2, (14.0, 24.0, 40.0)),
}
SHARED = ("Iron", "RustSteel", "PlateWhite")
# mesh -> (simple collision boxes, expected size in cm, nanite)
MESHES = {
    "SM_GardenGate_Left": (1, (12.5, 109.8, 145.0), False), "SM_GardenGate_Right": (1, (15.8, 113.8, 145.0), False),
    "SM_GateSpark": (0, (17.4, 11.2, 13.2), False), "SM_MotionSensor": (0, (11.6, 64.0, 28.5), False),
    "SM_Hedge_0": (0, (84.6, 112.9, 272.1), True), "SM_Hedge_1": (0, (85.6, 113.0, 273.0), True), "SM_Hedge_2": (0, (84.1, 113.0, 272.1), True),
}
# UV u picks the colour, v the brightness (hedge_segment in build_yard_gates.py): dark, mid, light, dead, twig, core.
LEAF_CODE = """
const float3 Colors[6] = { float3(0.012, 0.045, 0.010), float3(0.030, 0.105, 0.018), float3(0.085, 0.200, 0.030),
    float3(0.200, 0.100, 0.030), float3(0.060, 0.040, 0.025), float3(0.004, 0.010, 0.003) };
return Colors[clamp((int)floor(UV.x * 8.0), 0, 5)] * lerp(0.7, 1.3, saturate(UV.y));
"""


def log(m):
    unreal.log("[YardGates] " + str(m))


def need(path):
    asset = eal.load_asset(path)
    if asset is None:
        raise RuntimeError("Missing " + path)
    return asset


def make_plain():
    made = {slot: need("{}/MI_Hazard_{}".format(PROPS, slot)) for slot in SHARED}
    master = need(PROPS + "/M_HazardProp")
    for slot, (tint, rough, glow) in PLAIN.items():
        name = "MI_Gate_" + slot
        mi = eal.load_asset(DEST + "/" + name) or tools.create_asset(name, DEST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(mi, master)
        for key, value in (("Plain", 1.0), ("RoughnessOverride", 1.0), ("RoughnessValue", rough), ("MetallicOverride", 1.0), ("MetallicValue", 0.0)):
            mel.set_material_instance_scalar_parameter_value(mi, key, value)
        mel.set_material_instance_vector_parameter_value(mi, "Tint", unreal.LinearColor(tint[0], tint[1], tint[2], 1))
        mel.set_material_instance_vector_parameter_value(mi, "Glow", unreal.LinearColor(glow[0], glow[1], glow[2], 1))
        mel.update_material_instance(mi)
        made[slot] = mi
    return made


def make_leaf():
    path = DEST + "/M_HedgeLeaf"
    if eal.does_asset_exist(path):
        log("M_HedgeLeaf kept as it is")
        return need(path)
    material = tools.create_asset("M_HedgeLeaf", DEST, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("two_sided", True)
    uv = mel.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -700, 0)
    code = mel.create_material_expression(material, unreal.MaterialExpressionCustom, -400, 0)
    entry = unreal.CustomInput()
    entry.set_editor_property("input_name", "UV")
    code.set_editor_property("inputs", [entry])
    code.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    code.set_editor_property("code", LEAF_CODE)
    if not mel.connect_material_expressions(uv, "", code, "UV"):
        raise RuntimeError("Could not connect the leaf UV")
    mel.connect_material_property(code, "", unreal.MaterialProperty.MP_BASE_COLOR)
    for value, prop, y in ((0.45, unreal.MaterialProperty.MP_ROUGHNESS, 200), (0.35, unreal.MaterialProperty.MP_SPECULAR, 300)):
        node = mel.create_material_expression(material, unreal.MaterialExpressionConstant, -400, y)
        node.set_editor_property("r", value)
        mel.connect_material_property(node, "", prop)
    for usage in (unreal.MaterialUsage.MATUSAGE_NANITE, unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES):
        mel.set_material_usage(material, usage)
    mel.recompile_material(material)
    return material


def make_mesh(name, boxes, size, nanite, materials):
    options = unreal.FbxImportUI()
    for key, value in (("import_mesh", True), ("import_as_skeletal", False), ("import_materials", False), ("import_textures", False), ("import_animations", False),
                       ("mesh_type_to_import", unreal.FBXImportType.FBXIT_STATIC_MESH)):
        options.set_editor_property(key, value)
    data = options.get_editor_property("static_mesh_import_data")
    for key, value in (("combine_meshes", True), ("auto_generate_collision", True), ("convert_scene", True), ("convert_scene_unit", True)):
        data.set_editor_property(key, value)
    path = os.path.join(SOURCE, name + ".fbx")
    if not os.path.exists(path):
        raise RuntimeError("No file " + path)
    task = unreal.AssetImportTask()
    for key, value in (("filename", path), ("destination_path", DEST), ("destination_name", name), ("automated", True), ("save", False), ("replace_existing", True), ("options", options)):
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])
    mesh = need(DEST + "/" + name)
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
    settings = mesh.get_editor_property("nanite_settings")
    settings.set_editor_property("enabled", nanite)
    if nanite:
        # Loose leaves: keep the hedge as full from afar as it is up close.
        settings.set_editor_property("shape_preservation", unreal.NaniteShapePreservation.PRESERVE_AREA)
    sub.set_nanite_settings(mesh, settings, apply_changes=True)
    b = mesh.get_bounds()
    got = [b.box_extent.x * 2, b.box_extent.y * 2, b.box_extent.z * 2]
    log("{} size={} origin=({:.1f},{:.1f},{:.1f}) collision={} nanite={} slots={}".format(
        name, [round(v, 1) for v in got], b.origin.x, b.origin.y, b.origin.z, count, mesh.get_editor_property("nanite_settings").get_editor_property("enabled"), slots))
    if count != boxes or any(abs(a - e) > 1.0 for a, e in zip(got, size)):
        raise RuntimeError("{}: expected size {} and {} collision boxes".format(name, size, boxes))


def main():
    materials = make_plain()
    materials["HedgeLeaf"] = make_leaf()
    for name, (boxes, size, nanite) in MESHES.items():
        make_mesh(name, boxes, size, nanite, materials)
    for path in eal.list_assets(DEST, recursive=False):
        if not eal.save_asset(path.split(".")[0], only_if_is_dirty=False):
            raise RuntimeError("Could not save " + path)
    log("SUCCESS {} assets".format(len(eal.list_assets(DEST, recursive=False))))


if __name__ == "__main__":
    main()
