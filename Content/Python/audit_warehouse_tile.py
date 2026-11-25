"""Read-only: why the checker floor does not show (MI values, mask nodes) and what the dispatch terminal is made of."""
import unreal

mel = unreal.MaterialEditingLibrary


def log(message):
    unreal.log("[AuditTile] {}".format(message))


mi = unreal.EditorAssetLibrary.load_asset("/Game/Warehouse/Materials/MI_WarehouseFloor")
for name in ("TileColor", "TileColor2", "GroutColor"):
    log("MI {} = {}".format(name, mel.get_material_instance_vector_parameter_value(mi, name)))
for name in ("CheckerAmount", "TileSize", "GroutWidth"):
    log("MI {} = {}".format(name, mel.get_material_instance_scalar_parameter_value(mi, name)))
material = unreal.EditorAssetLibrary.load_asset("/Game/Warehouse/Materials/M_WarehouseTile")
for node in unreal.ObjectIterator(unreal.MaterialExpressionComponentMask):
    if node.get_outer() == material or node.get_outermost() == material.get_outermost():
        log("mask {} r={} g={} b={} a={}".format(node.get_name(), node.get_editor_property("r"), node.get_editor_property("g"),
                                                  node.get_editor_property("b"), node.get_editor_property("a")))
for node in unreal.ObjectIterator(unreal.MaterialExpressionCustom):
    if node.get_outermost() == material.get_outermost():
        log("custom output={} inputs={}".format(node.get_editor_property("output_type"),
                                                [i.get_editor_property("input_name") for i in node.get_editor_property("inputs")]))

cls = unreal.EditorAssetLibrary.load_blueprint_class("/Game/testBP/BP_DeliveryDispatchTerminal")
if cls:
    cdo = unreal.get_default_object(cls)
    log("terminal CDO hidden={}".format(cdo.get_editor_property("hidden")))
level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
level_subsystem.load_level("/Game/Maps/DeliveryTestMap")
for actor in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
    if "DispatchTerminal" in actor.get_class().get_name():
        log("terminal at {} hidden_in_game={}".format(actor.get_actor_location(), actor.get_editor_property("hidden")))
        for comp in actor.get_components_by_class(unreal.PrimitiveComponent):
            mesh = comp.static_mesh.get_name() if isinstance(comp, unreal.StaticMeshComponent) and comp.static_mesh else ""
            log("  {} {} visible={} hidden_in_game={} mesh={} rel={}".format(
                comp.get_name(), comp.get_class().get_name(), comp.get_editor_property("visible"),
                comp.get_editor_property("hidden_in_game"), mesh, comp.get_editor_property("relative_location")))
log("DONE")
