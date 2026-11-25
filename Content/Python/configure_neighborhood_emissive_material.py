"""Creates /Game/Neighborhood/Materials/M_NeighborhoodEmissive: a glowing flat colour for lit windows (and later lamps).
Parameters: Color (vector), Intensity (scalar). Base colour black, so it reads only by its own light at night.
Commandlet (editor closed). Ends with [EmissiveMat] SUCCESS.
"""
import unreal

PATH = "/Game/Neighborhood/Materials"
NAME = "M_NeighborhoodEmissive"
FULL = PATH + "/" + NAME
mel = unreal.MaterialEditingLibrary


def log(message):
    unreal.log("[EmissiveMat] {}".format(message))


if unreal.EditorAssetLibrary.does_asset_exist(FULL):
    material = unreal.EditorAssetLibrary.load_asset(FULL)
    mel.delete_all_material_expressions(material)
    log("rebuilding existing")
else:
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())
    log("created")

color = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -600, 0)
color.set_editor_property("parameter_name", "Color")
color.set_editor_property("default_value", unreal.LinearColor(1.0, 0.72, 0.38, 1.0))
intensity = mel.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -600, 220)
intensity.set_editor_property("parameter_name", "Intensity")
intensity.set_editor_property("default_value", 4.0)
multiply = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -300, 80)
mel.connect_material_expressions(color, "", multiply, "A")
mel.connect_material_expressions(intensity, "", multiply, "B")
mel.connect_material_property(multiply, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
black = mel.create_material_expression(material, unreal.MaterialExpressionConstant3Vector, -300, -160)
black.set_editor_property("constant", unreal.LinearColor(0.0, 0.0, 0.0, 1.0))
mel.connect_material_property(black, "", unreal.MaterialProperty.MP_BASE_COLOR)
mel.recompile_material(material)

# Verify before saving.
names = [str(n) for n in mel.get_vector_parameter_names(material)] + [str(n) for n in mel.get_scalar_parameter_names(material)]
log("parameters: {}".format(names))
ok = "Color" in names and "Intensity" in names
if ok:
    unreal.EditorAssetLibrary.save_asset(FULL)

# M_NeighborhoodWindow: a window pane that is dark (PaneColor) or lit (LitColor x Intensity), per instance:
# per-instance custom data 0 is the light (0 off, 1 on), so the generator can switch any window at runtime.
WIN = PATH + "/M_NeighborhoodWindow"
if unreal.EditorAssetLibrary.does_asset_exist(WIN):
    window = unreal.EditorAssetLibrary.load_asset(WIN)
    mel.delete_all_material_expressions(window)
else:
    window = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_NeighborhoodWindow", PATH, unreal.Material, unreal.MaterialFactoryNew())
pane = mel.create_material_expression(window, unreal.MaterialExpressionVectorParameter, -700, -200)
pane.set_editor_property("parameter_name", "PaneColor")
pane.set_editor_property("default_value", unreal.LinearColor(0.025, 0.03, 0.045, 1.0))
mel.connect_material_property(pane, "", unreal.MaterialProperty.MP_BASE_COLOR)
lit = mel.create_material_expression(window, unreal.MaterialExpressionVectorParameter, -700, 0)
lit.set_editor_property("parameter_name", "LitColor")
lit.set_editor_property("default_value", unreal.LinearColor(1.0, 0.6, 0.28, 1.0))
power = mel.create_material_expression(window, unreal.MaterialExpressionScalarParameter, -700, 200)
power.set_editor_property("parameter_name", "Intensity")
power.set_editor_property("default_value", 3.0)
light_on = mel.create_material_expression(window, unreal.MaterialExpressionPerInstanceCustomData, -700, 360)
light_on.set_editor_property("data_index", 0)
first = mel.create_material_expression(window, unreal.MaterialExpressionMultiply, -420, 60)
mel.connect_material_expressions(lit, "", first, "A")
mel.connect_material_expressions(power, "", first, "B")
second = mel.create_material_expression(window, unreal.MaterialExpressionMultiply, -220, 160)
mel.connect_material_expressions(first, "", second, "A")
mel.connect_material_expressions(light_on, "", second, "B")
mel.connect_material_property(second, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
window.set_editor_property("used_with_instanced_static_meshes", True)
material.set_editor_property("used_with_instanced_static_meshes", True)
mel.recompile_material(window)
mel.recompile_material(material)
unreal.EditorAssetLibrary.save_asset(FULL)
win_names = [str(n) for n in mel.get_vector_parameter_names(window)] + [str(n) for n in mel.get_scalar_parameter_names(window)]
log("window parameters: {}".format(win_names))
if ok and all(n in win_names for n in ("PaneColor", "LitColor", "Intensity")):
    unreal.EditorAssetLibrary.save_asset(WIN)
    log("SUCCESS")
else:
    log("FAILED: parameters missing, window material not saved")
