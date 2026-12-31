"""Creates /Game/Warehouse/Materials/M_WarehouseTile: world-aligned square tiles with grout lines, usable on any
scaled cube (floor, wall or ceiling picks its plane from the surface normal), so tiles keep the same size everywhere.
Parameters: TileColor, TileColor2 (checker, mixed in by CheckerAmount), GroutColor, TileSize (cm), GroutWidth
(fraction of a tile), TileRoughness, GroutRoughness, Specular.
Commandlet (editor closed). Ends with [WarehouseTile] SUCCESS.
"""
import unreal

PATH = "/Game/Warehouse/Materials"
NAME = "M_WarehouseTile"
FULL = PATH + "/" + NAME
mel = unreal.MaterialEditingLibrary

HLSL = """
float3 n = abs(N);
float2 uv = (n.z > 0.5) ? P.xy : ((n.x > n.y) ? P.yz : P.xz);
uv /= max(Size, 1.0);
float2 f = frac(uv);
float2 d = min(f, 1.0 - f);
float edge = min(d.x, d.y);
float aa = max(fwidth(edge), 0.0005);
float grout = Grout > 0.0 ? 1.0 - smoothstep(Grout - aa, Grout + aa, edge) : 0.0;  // width 0: a plain colour, no hairline
float2 c = floor(uv);
float checker = abs(fmod(c.x + c.y, 2.0));
return float3(grout, checker, 0.0);
"""


def log(message):
    unreal.log("[WarehouseTile] {}".format(message))


def param(cls, name, value, x, y):
    node = mel.create_material_expression(material, cls, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", value)
    return node


if unreal.EditorAssetLibrary.does_asset_exist(FULL):
    material = unreal.EditorAssetLibrary.load_asset(FULL)
    mel.delete_all_material_expressions(material)
    log("rebuilding existing")
else:
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, PATH, unreal.Material, unreal.MaterialFactoryNew())
    log("created")

world_pos = mel.create_material_expression(material, unreal.MaterialExpressionWorldPosition, -1400, -200)
normal = mel.create_material_expression(material, unreal.MaterialExpressionVertexNormalWS, -1400, -60)
size = param(unreal.MaterialExpressionScalarParameter, "TileSize", 20.0, -1400, 80)
grout_width = param(unreal.MaterialExpressionScalarParameter, "GroutWidth", 0.04, -1400, 200)

custom = mel.create_material_expression(material, unreal.MaterialExpressionCustom, -1050, 0)
custom.set_editor_property("code", HLSL)
custom.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
custom.set_editor_property("description", "TileMask")
inputs = []
for input_name in ("P", "N", "Size", "Grout"):
    item = unreal.CustomInput()
    item.set_editor_property("input_name", input_name)
    inputs.append(item)
custom.set_editor_property("inputs", inputs)
mel.connect_material_expressions(world_pos, "", custom, "P")
mel.connect_material_expressions(normal, "", custom, "N")
mel.connect_material_expressions(size, "", custom, "Size")
mel.connect_material_expressions(grout_width, "", custom, "Grout")

grout_mask = mel.create_material_expression(material, unreal.MaterialExpressionComponentMask, -800, -80)
# Component masks start with R and G on: set every channel, or the checker mask also carries the grout (R).
for channel, on in (("r", True), ("g", False), ("b", False), ("a", False)):
    grout_mask.set_editor_property(channel, on)
mel.connect_material_expressions(custom, "", grout_mask, "")
checker_mask = mel.create_material_expression(material, unreal.MaterialExpressionComponentMask, -800, 80)
for channel, on in (("r", False), ("g", True), ("b", False), ("a", False)):
    checker_mask.set_editor_property(channel, on)
mel.connect_material_expressions(custom, "", checker_mask, "")

tile = param(unreal.MaterialExpressionVectorParameter, "TileColor", unreal.LinearColor(0.86, 0.88, 0.88, 1.0), -800, -400)
tile2 = param(unreal.MaterialExpressionVectorParameter, "TileColor2", unreal.LinearColor(0.86, 0.88, 0.88, 1.0), -800, -250)
grout_color = param(unreal.MaterialExpressionVectorParameter, "GroutColor", unreal.LinearColor(0.55, 0.58, 0.58, 1.0), -800, 250)
checker_amount = param(unreal.MaterialExpressionScalarParameter, "CheckerAmount", 0.0, -800, 400)

checker_weight = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -560, 150)
mel.connect_material_expressions(checker_mask, "", checker_weight, "A")
mel.connect_material_expressions(checker_amount, "", checker_weight, "B")
tile_mix = mel.create_material_expression(material, unreal.MaterialExpressionLinearInterpolate, -380, -300)
mel.connect_material_expressions(tile, "", tile_mix, "A")
mel.connect_material_expressions(tile2, "", tile_mix, "B")
mel.connect_material_expressions(checker_weight, "", tile_mix, "Alpha")
base = mel.create_material_expression(material, unreal.MaterialExpressionLinearInterpolate, -180, -150)
mel.connect_material_expressions(tile_mix, "", base, "A")
mel.connect_material_expressions(grout_color, "", base, "B")
mel.connect_material_expressions(grout_mask, "", base, "Alpha")
mel.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)

tile_rough = param(unreal.MaterialExpressionScalarParameter, "TileRoughness", 0.25, -560, 500)
grout_rough = param(unreal.MaterialExpressionScalarParameter, "GroutRoughness", 0.85, -560, 620)
rough = mel.create_material_expression(material, unreal.MaterialExpressionLinearInterpolate, -180, 450)
mel.connect_material_expressions(tile_rough, "", rough, "A")
mel.connect_material_expressions(grout_rough, "", rough, "B")
mel.connect_material_expressions(grout_mask, "", rough, "Alpha")
mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
specular = param(unreal.MaterialExpressionScalarParameter, "Specular", 0.5, -180, 650)
mel.connect_material_property(specular, "", unreal.MaterialProperty.MP_SPECULAR)

mel.recompile_material(material)

# Verify before saving.
names = [str(n) for n in mel.get_vector_parameter_names(material)] + [str(n) for n in mel.get_scalar_parameter_names(material)]
log("parameters: {}".format(sorted(names)))
wanted = ("TileColor", "TileColor2", "GroutColor", "TileSize", "GroutWidth", "CheckerAmount", "TileRoughness", "GroutRoughness", "Specular")
missing = [n for n in wanted if n not in names]
masks = [(grout_mask.get_editor_property("r"), grout_mask.get_editor_property("g")),
         (checker_mask.get_editor_property("r"), checker_mask.get_editor_property("g"))]
log("masks (r, g): grout {} checker {}".format(masks[0], masks[1]))
if masks != [(True, False), (False, True)]:
    missing.append("mask channels")
if missing:
    log("FAILED: missing {}".format(missing))
else:
    unreal.EditorAssetLibrary.save_asset(FULL)
    log("SUCCESS")
