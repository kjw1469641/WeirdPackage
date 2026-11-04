"""
Replaces the old TruckCargoZone with the delivery truck's cargo slots (2026-11-04).

- Removes every TruckCargoZone actor from DeliveryTestMap and TestMap.
- Places BP_DeliveryTruck in DeliveryTestMap on the ground under the old zone (if it has no truck yet).
- Deletes /Game/testBP/BP_TruckCargoZone.

Run in the editor, before the C++ TruckCargoZone class is removed:
  run_fix_replace_truck_cargo_zone_editor.py
"""
import unreal


MAPS = ("/Game/Maps/DeliveryTestMap", "/Game/Maps/TestMap")
WAREHOUSE_MAP = "/Game/Maps/DeliveryTestMap"
TRUCK_BP_PATH = "/Game/testBP/BP_DeliveryTruck"
ZONE_BP_PATH = "/Game/testBP/BP_TruckCargoZone"


def log(message):
    print("[ReplaceCargoZone] {}".format(message))


def ground_under(world, location):
    start = location + unreal.Vector(0.0, 0.0, 50.0)
    end = location - unreal.Vector(0.0, 0.0, 2000.0)
    hit = unreal.SystemLibrary.line_trace_single(world, start, end, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1,
                                                 False, [], unreal.DrawDebugTrace.NONE, True)
    if hit:
        return hit.to_tuple()[4].z  # impact point
    return location.z


def main():
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    truck_class = unreal.EditorAssetLibrary.load_blueprint_class(TRUCK_BP_PATH)
    if truck_class is None:
        raise RuntimeError("Missing {}".format(TRUCK_BP_PATH))

    for map_path in MAPS:
        if not level_subsystem.load_level(map_path):
            raise RuntimeError("Could not load {}".format(map_path))
        world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        actors = actor_subsystem.get_all_level_actors()
        zones = [a for a in actors if "TruckCargoZone" in a.get_class().get_name()]
        trucks = [a for a in actors if a.get_class() == truck_class]
        log("{}: zones={} trucks={}".format(map_path, [z.get_actor_label() for z in zones], [t.get_actor_label() for t in trucks]))

        if map_path == WAREHOUSE_MAP and not trucks:
            if not zones:
                raise RuntimeError("No cargo zone in {} to place the truck at".format(map_path))
            zone = zones[0]
            location = zone.get_actor_location()
            location.z = ground_under(world, location)
            rotation = unreal.Rotator(roll=0.0, pitch=0.0, yaw=zone.get_actor_rotation().yaw)
            truck = actor_subsystem.spawn_actor_from_class(truck_class, location, rotation)
            if truck is None:
                raise RuntimeError("Could not spawn the truck in {}".format(map_path))
            truck.set_actor_label("DeliveryTruck")
            log("placed truck at {} yaw {:.1f}".format(location, rotation.yaw))

        for zone in zones:
            actor_subsystem.destroy_actor(zone)
        if not level_subsystem.save_current_level():
            raise RuntimeError("Could not save {}".format(map_path))
        remaining = [a for a in actor_subsystem.get_all_level_actors() if "TruckCargoZone" in a.get_class().get_name()]
        if remaining:
            raise RuntimeError("{} still has cargo zones: {}".format(map_path, remaining))

    if unreal.EditorAssetLibrary.does_asset_exist(ZONE_BP_PATH):
        if not unreal.EditorAssetLibrary.delete_asset(ZONE_BP_PATH):
            raise RuntimeError("Could not delete {}".format(ZONE_BP_PATH))
    log("SUCCESS")


if __name__ == "__main__":
    main()
