"""
Gives the straight villa modules unit-door slots on both side walls (2026-11-05).

Only straight corridors and halls carry doors; corners, junctions, stairs and the lobby have none, so
unit numbers no longer appear in the middle of junctions. The generator numbers a few of these slots
per villa (order addresses + MaxDecoyDoors) and draws a door panel and delivery zone for each.

Run with the commandlet after building (needs AVillaModule::DoorSlots).
"""
import unreal


MODULE_ROOT = "/Game/Villa/Modules/"
# module -> door positions along the module (cm from its entry); a slot is made on each side wall.
DOOR_POSITIONS = {
    "BP_VillaModule_CorridorShort": (350.0,),
    "BP_VillaModule_CorridorLong": (300.0, 800.0),
    "BP_VillaModule_WideHall": (250.0, 550.0),
    "BP_VillaModule_AnomalyLong": (500.0, 1100.0),
}


def log(message):
    print("[VillaDoors] {}".format(message))


def find_blueprint(name):
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    for data in registry.get_assets_by_path(MODULE_ROOT.rstrip("/"), recursive=True):
        if str(data.asset_name) == name:
            return str(data.package_name)
    raise RuntimeError("Module {} not found under {}".format(name, MODULE_ROOT))


def slot(x, y, yaw):
    door = unreal.VillaDoorSlot()
    text = "(RelativeLocation=(X={:.1f},Y={:.1f},Z=0.0),RelativeRotation=(Pitch=0.0,Yaw={:.1f},Roll=0.0))".format(x, y, yaw)
    if not door.import_text(text):
        raise RuntimeError("Could not import door slot {}".format(text))
    return door


def main():
    for name, positions in DOOR_POSITIONS.items():
        path = find_blueprint(name)
        blueprint = unreal.EditorAssetLibrary.load_asset(path)
        module = unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class(path))
        # Door sits on the inner face of the side wall; X of the slot points into the corridor.
        wall_y = module.get_editor_property("module_width") * 0.5 - module.get_editor_property("surface_thickness")
        slots = []
        for x in positions:
            slots.append(slot(x, -wall_y, 90.0))
            slots.append(slot(x, wall_y, -90.0))
        module.set_editor_property("door_slots", slots)
        unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
        if not unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False):
            raise RuntimeError("Could not save {}".format(path))
        saved = unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class(path)).get_editor_property("door_slots")
        if len(saved) != len(slots):
            raise RuntimeError("{} has {} door slots after save, expected {}".format(name, len(saved), len(slots)))
        log("{}: {} door slots, wall y=+-{:.0f}".format(name, len(saved), wall_y))
    log("SUCCESS")


if __name__ == "__main__":
    main()
