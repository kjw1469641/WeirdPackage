"""Read-only: package blueprints, their definitions and materials, and the round package pool."""
import unreal

TAG = "[PkgAudit]"
BP_DIR = "/Game/testBP"


def log(message):
    unreal.log("{} {}".format(TAG, message))


for path in sorted(unreal.EditorAssetLibrary.list_assets(BP_DIR, recursive=False)):
    name = path.split("/")[-1].split(".")[0]
    if not name.startswith("BP_Package_") and name != "BP_DeliveryPackage":
        continue
    bp = unreal.EditorAssetLibrary.load_asset(path)
    cls = unreal.EditorAssetLibrary.load_blueprint_class(path.split(".")[0])
    cdo = unreal.get_default_object(cls)
    parent = None
    definition = cdo.get_editor_property("package_definition")
    mesh = cdo.get_editor_property("package_mesh").get_editor_property("static_mesh")
    log("{} parent={} def={} mesh={}".format(
        name, parent.get_name() if parent else None,
        definition.get_path_name() if definition else None,
        mesh.get_path_name() if mesh else None))
    if definition:
        log("    rule={} material={} wet=({}, {}) label='{}'".format(
            definition.get_editor_property("handling_rule"),
            definition.get_editor_property("material"),
            definition.get_editor_property("wet_warning_time"),
            definition.get_editor_property("wet_damage_time"),
            definition.get_editor_property("exterior_label")))

round_def = unreal.EditorAssetLibrary.load_asset("/Game/DA/DA_Round_Test")
for candidate in round_def.get_editor_property("package_selection_pool"):
    cls = candidate.get_editor_property("package_class")
    log("pool {} mand={} opt={} tier={} minRound={} max={} reward={}".format(
        cls.get_name() if cls else None,
        candidate.get_editor_property("mandatory_weight"),
        candidate.get_editor_property("optional_weight"),
        candidate.get_editor_property("difficulty_tier"),
        candidate.get_editor_property("minimum_round_number"),
        candidate.get_editor_property("maximum_selections_per_round"),
        candidate.get_editor_property("rating_reward_multiplier")))
log("DONE")
