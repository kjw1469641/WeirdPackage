"""
M_WarehouseTile drew a hairline every TileSize even where GroutWidth is 0 (plain colours: boxes, cushions, shop mat, cart).
Swaps the code of its Custom node for the one in configure_warehouse_tile_material.py; nothing is rebuilt, because
delete_all_material_expressions asserts on an existing material (2026-12-31). Commandlet. Ends with [TileHairline] SUCCESS.
"""
import os
import re

import unreal

PATH = "/Game/Warehouse/Materials/M_WarehouseTile"
mel = unreal.MaterialEditingLibrary
with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "configure_warehouse_tile_material.py"), encoding="utf-8") as source:
    HLSL = re.search(r'HLSL = """(.*?)"""', source.read(), re.S).group(1)

material = unreal.EditorAssetLibrary.load_asset(PATH)
queue, customs, seen = [mel.get_material_property_input_node(material, unreal.MaterialProperty.MP_BASE_COLOR)], [], set()
while queue:
    node = queue.pop()
    if node is None or node.get_name() in seen:
        continue
    seen.add(node.get_name())
    if isinstance(node, unreal.MaterialExpressionCustom):
        customs.append(node)
    queue.extend(mel.get_inputs_for_material_expression(material, node))
if len(customs) != 1 or "Grout > 0.0" not in HLSL:
    raise RuntimeError("[TileHairline] FAILED: {} custom nodes among {}".format(len(customs), sorted(seen)))
customs[0].set_editor_property("code", HLSL)
mel.recompile_material(material)
if customs[0].get_editor_property("code") != HLSL or not unreal.EditorAssetLibrary.save_asset(PATH, only_if_is_dirty=False):
    raise RuntimeError("[TileHairline] FAILED: not saved")
print("[TileHairline] SUCCESS")
