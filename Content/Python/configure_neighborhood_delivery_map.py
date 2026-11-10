"""
Makes the generated neighbourhood the delivery map (2026-11-10).

- BP_DeliveryGameMode.DeliveryMap -> /Game/Maps/L_Neighborhood (WarehouseMap unchanged).
- L_Neighborhood: the round end zone moves beside the truck on the start plaza (it sat behind the
  truck, where the cargo ramp comes down), lifted so its volume stands on the ground.

Run in the editor (UnrealEditor.exe -ExecutePythonScript=...), editor closed beforehand.
"""
import unreal

GAME_MODE_BP = "/Game/Game/BP_DeliveryGameMode"
DELIVERY_MAP = "/Game/Maps/L_Neighborhood"
END_ZONE_BP = "/Game/testBP/BP_DeliveryRoundEndZone"
END_ZONE_LOCATION = unreal.Vector(-200.0, -450.0, 100.0)


def log(message):
    print("[NeighborhoodDeliveryMap] {}".format(message))


def main():
    # Load the level before touching any world object: holding a UWorld reference across
    # load_level makes the editor abort with "World Memory Leaks".
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not level_subsystem.load_level(DELIVERY_MAP):
        raise RuntimeError("Could not load " + DELIVERY_MAP)

    game_mode_class = unreal.EditorAssetLibrary.load_blueprint_class(GAME_MODE_BP)
    end_zone_class = unreal.EditorAssetLibrary.load_blueprint_class(END_ZONE_BP)
    if game_mode_class is None or end_zone_class is None:
        raise RuntimeError("Missing game mode or end zone asset")

    zones = [a for a in actor_subsystem.get_all_level_actors() if a.get_class() == end_zone_class]
    if len(zones) != 1:
        raise RuntimeError("Expected one round end zone, found {}".format(len(zones)))
    zones[0].set_actor_location(END_ZONE_LOCATION, False, False)
    if not level_subsystem.save_current_level():
        raise RuntimeError("Could not save " + DELIVERY_MAP)

    defaults = unreal.get_default_object(game_mode_class)
    log("delivery map before: {}".format(defaults.get_editor_property("delivery_map")))
    defaults.set_editor_property("delivery_map", unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world())
    if DELIVERY_MAP not in str(defaults.get_editor_property("delivery_map")):
        raise RuntimeError("DeliveryMap was not set")
    if not unreal.EditorAssetLibrary.save_loaded_asset(unreal.EditorAssetLibrary.load_asset(GAME_MODE_BP), only_if_is_dirty=False):
        raise RuntimeError("Could not save " + GAME_MODE_BP)

    # Re-read both.
    defaults = unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class(GAME_MODE_BP))
    if DELIVERY_MAP not in str(defaults.get_editor_property("delivery_map")):
        raise RuntimeError("DeliveryMap did not persist")
    zone_location = [a for a in actor_subsystem.get_all_level_actors() if a.get_class() == end_zone_class][0].get_actor_location()
    if (zone_location - END_ZONE_LOCATION).length() > 1.0:
        raise RuntimeError("End zone did not move")
    log("delivery map = {}, warehouse map = {}".format(
        defaults.get_editor_property("delivery_map"), defaults.get_editor_property("warehouse_map")))
    log("end zone at {}".format(zone_location))
    log("SUCCESS")


if __name__ == "__main__":
    try:
        main()
    finally:
        unreal.SystemLibrary.quit_editor()
