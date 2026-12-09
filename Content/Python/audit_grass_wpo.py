"""Read-only: the node chain feeding World Position Offset in the Cozy Nature grass material (M_Grass).
Commandlet. Ends with [GrassWPO] DONE.
"""
import unreal

mel = unreal.MaterialEditingLibrary
PATH = "/Game/CozyNature/Materials/Foliage/M_Grass"


def log(message):
    unreal.log("[GrassWPO] {}".format(message))


def describe(expr):
    name = expr.get_class().get_name().replace("MaterialExpression", "")
    for prop in ("parameter_name", "function", "const_a", "r", "default_value"):
        try:
            value = expr.get_editor_property(prop)
        except Exception:
            continue
        if value is not None and value != "":
            if prop == "function":
                value = value.get_path_name()
            return "{} {}={}".format(name, prop, value)
    return name


def walk(mat, expr, depth, seen):
    if expr is None or depth > 12:
        return
    key = expr.get_path_name()
    log("{}{}{}".format("  " * depth, describe(expr), " (again)" if key in seen else ""))
    if key in seen:
        return
    seen.add(key)
    for child in mel.get_inputs_for_material_expression(mat, expr):
        walk(mat, child, depth + 1, seen)


mat = unreal.EditorAssetLibrary.load_asset(PATH)
walk(mat, mel.get_material_property_input_node(mat, unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET), 0, set())
for prop in ("blend_mode", "two_sided", "opacity_mask_clip_value", "dithered_lod_transition", "used_with_instanced_static_meshes"):
    try:
        log("{} = {}".format(prop, mat.get_editor_property(prop)))
    except Exception as error:
        log("{} ? {}".format(prop, error))
for mi in ("/Game/CozyNature/MaterialsInstances/Foliage/MI_Grass1",):
    inst = unreal.EditorAssetLibrary.load_asset(mi)
    for p in inst.get_editor_property("scalar_parameter_values"):
        log("{} scalar {} = {}".format(mi, p.get_editor_property("parameter_info").get_editor_property("name"), p.get_editor_property("parameter_value")))
log("DONE")
