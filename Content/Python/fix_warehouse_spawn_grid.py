"""Moves warehouse spawn points 07-18 into a clean 2x6 grid below 01-06 (DeliveryTestMap). Verifies before saving."""
import unreal

MAP = "/Game/Maps/DeliveryTestMap"
COLUMNS_X = (-140.0, -270.0, -400.0, -530.0, -660.0, -790.0)
ROWS_Y = (-1060.0, -1200.0)
MIN_SPACING = 120.0


def log(message):
    print("[SpawnGrid] {}".format(message))


def main():
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not level_subsystem.load_level(MAP):
        raise RuntimeError("Could not load {}".format(MAP))
    points = {str(a.get_editor_property("spawn_point_id")): a for a in actor_subsystem.get_all_level_actors()
              if isinstance(a, unreal.DeliveryPackageSpawnPoint)}
    for index in range(7, 19):
        actor = points.get("Warehouse_{:02d}".format(index))
        if actor is None:
            raise RuntimeError("Missing Warehouse_{:02d}".format(index))
        row, column = divmod(index - 7, 6)
        actor.set_actor_location(unreal.Vector(COLUMNS_X[column], ROWS_Y[row], 0.0), False, False)

    locations = {k: a.get_actor_location() for k, a in points.items()}
    keys = sorted(locations)
    for i, a in enumerate(keys):
        for b in keys[i + 1:]:
            la, lb = locations[a], locations[b]
            distance = ((la.x - lb.x) ** 2 + (la.y - lb.y) ** 2) ** 0.5
            if distance < MIN_SPACING and not (a in ("Warehouse_01", "Warehouse_02") and b in ("Warehouse_01", "Warehouse_02")):
                raise RuntimeError("{} and {} are only {:.0f} apart".format(a, b, distance))
    for k in keys:
        log("{} ({:.0f}, {:.0f}, {:.0f})".format(k, locations[k].x, locations[k].y, locations[k].z))
    if not level_subsystem.save_current_level():
        raise RuntimeError("Failed to save {}".format(MAP))
    log("SUCCESS")


if __name__ == "__main__":
    main()
