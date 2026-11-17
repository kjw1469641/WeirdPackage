"""
Per-module generation rules (2026-11-16, from the Lethal Company / R.E.P.O. map analysis):
- MaxPerVilla: the grand stair stays special, one per villa.
- Depth weighting: extra-long corridors and cross junctions gather deeper inside (long straights carry the big
  hazards, crossings make the far end more confusing), rarer near the entrance.
Run with the editor closed. Read back before saving; SUCCESS at the end.
"""
import unreal

MODULE_ROOT = "/Game/Villa/Modules"
RULES = {
    "BP_VillaModule_StairGrand": dict(max_per_villa=1),
    "BP_VillaModule_CorridorExtraLong": dict(shallow_weight_scale=0.5, deep_weight_scale=1.5),
    "BP_VillaModule_CrossJunction": dict(shallow_weight_scale=0.5, deep_weight_scale=1.5),
}


def log(message):
    print("[VillaModuleRules] {}".format(message))


def find_path(name):
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    for data in registry.get_assets_by_path(MODULE_ROOT, recursive=True):
        if str(data.asset_name) == name:
            return str(data.package_name)
    raise RuntimeError("Module {} not found".format(name))


def main():
    for name, rules in RULES.items():
        path = find_path(name)
        blueprint = unreal.EditorAssetLibrary.load_asset(path)
        module = unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class(path))
        for key, value in rules.items():
            module.set_editor_property(key, value)
        unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
        saved = unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class(path))
        for key, value in rules.items():
            if abs(float(saved.get_editor_property(key)) - float(value)) > 1e-4:
                raise RuntimeError("{}.{} did not apply".format(name, key))
        if not unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False):
            raise RuntimeError("Could not save {}".format(path))
        log("{}: {}".format(name, rules))
    log("SUCCESS")


if __name__ == "__main__":
    main()
