"""Creates /Game/Villa/Materials/M_VillaDarkness: the darkness that fills a blackout corridor (AVillaCorridorHazards).
Put on a cube stretched over the corridor. Every pixel turns black by how far the view ray travels inside the cube
before it hits something: clear up to ClearDistance (cm), pitch black from DarkDistance on. Works from outside (the
corridor is a black mouth) and from inside (only what is near can be seen). Drawn once, on the cube's back faces.
Commandlet (editor closed). Ends with [VillaDarkness] SUCCESS.
"""
import unreal

PATH = "/Game/Villa/Materials"
NAME = "M_VillaDarkness"
FULL = PATH + "/" + NAME
mel = unreal.MaterialEditingLibrary

# LC / LP: camera and this pixel in the cube's own space (-50..50). t runs from the camera (0) to this back face (1).
HLSL = """
float3 d = LP - LC;
d = float3(abs(d.x) < 1e-4 ? 1e-4 : d.x, abs(d.y) < 1e-4 ? 1e-4 : d.y, abs(d.z) < 1e-4 ? 1e-4 : d.z);
float3 a = (-50.0 - LC) / d;
float3 b = (50.0 - LC) / d;
float3 lo = min(a, b);
float3 hi = max(a, b);
float tIn = max(0.0, max(lo.x, max(lo.y, lo.z)));
float tOut = min(hi.x, min(hi.y, hi.z));
float tScene = SceneD / max(PixelD, 0.01);
float inside = max(0.0, min(tOut, tScene) - tIn) * Dist;
float dark = smoothstep(Clear, max(Dark, Clear + 1.0), inside);
return Side < 0.0 ? dark : 0.0;
"""


def log(message):
    unreal.log("[VillaDarkness] {}".format(message))


if unreal.EditorAssetLibrary.does_asset_exist(FULL):
    material = unreal.EditorAssetLibrary.load_asset(FULL)
    mel.delete_all_material_expressions(material)
    log("rebuilding existing")
else:
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())
    log("created")

for prop, value in (("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT),
                    ("shading_model", unreal.MaterialShadingModel.MSM_UNLIT),
                    ("two_sided", True), ("disable_depth_test", True), ("use_translucency_vertex_fog", False)):
    material.set_editor_property(prop, value)


def node(cls, x, y):
    return mel.create_material_expression(material, cls, x, y)


def to_local(source, y):
    transform = node(unreal.MaterialExpressionTransformPosition, -1000, y)
    transform.set_editor_property("transform_source_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
    transform.set_editor_property("transform_type", unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    assert mel.connect_material_expressions(source, "", transform, "")
    return transform


def scalar(name, value, y):
    parameter = node(unreal.MaterialExpressionScalarParameter, -1000, y)
    parameter.set_editor_property("parameter_name", name)
    parameter.set_editor_property("default_value", value)
    return parameter


camera = node(unreal.MaterialExpressionCameraPositionWS, -1300, -300)
pixel = node(unreal.MaterialExpressionWorldPosition, -1300, -150)
distance = node(unreal.MaterialExpressionDistance, -1000, 0)
assert mel.connect_material_expressions(camera, "", distance, "A")
assert mel.connect_material_expressions(pixel, "", distance, "B")

sources = [("LC", to_local(camera, -300)), ("LP", to_local(pixel, -150)), ("Dist", distance),
           ("SceneD", node(unreal.MaterialExpressionSceneDepth, -1000, 120)),
           ("PixelD", node(unreal.MaterialExpressionPixelDepth, -1000, 220)),
           ("Side", node(unreal.MaterialExpressionTwoSidedSign, -1000, 320)),
           ("Clear", scalar("ClearDistance", 120.0, 420)), ("Dark", scalar("DarkDistance", 450.0, 540))]
custom = node(unreal.MaterialExpressionCustom, -600, 0)
custom.set_editor_property("code", HLSL)
custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT1)
custom.set_editor_property("description", "DarknessAlongView")
items = []
for name, _ in sources:
    item = unreal.CustomInput()
    item.set_editor_property("input_name", name)
    items.append(item)
custom.set_editor_property("inputs", items)
for name, source in sources:
    assert mel.connect_material_expressions(source, "", custom, name), name

black = node(unreal.MaterialExpressionConstant3Vector, -600, -200)
black.set_editor_property("constant", unreal.LinearColor(0.0, 0.0, 0.0, 1.0))
assert mel.connect_material_property(black, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
assert mel.connect_material_property(custom, "", unreal.MaterialProperty.MP_OPACITY)
mel.recompile_material(material)

names = sorted(str(n) for n in mel.get_scalar_parameter_names(material))
if names != ["ClearDistance", "DarkDistance"]:
    raise RuntimeError("[VillaDarkness] parameters are {}".format(names))
if not unreal.EditorAssetLibrary.save_asset(FULL, False):
    raise RuntimeError("[VillaDarkness] save failed")
log("SUCCESS")
