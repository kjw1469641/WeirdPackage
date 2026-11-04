"""
Places the dispatch pieces around the delivery truck (2026-11-04):

- L_Villa: drops the DeliveryTruckArrivalAnchor onto the ground. It used to mark the old cargo
  zone's centre (120 cm up); the truck now spawns on it and would fall.
- DeliveryTestMap: the dispatch terminal sat inside the truck body (where the cargo zone was).
  It is moved beside the truck's rear, on whichever side is free.

Run in the editor: run_fix_truck_dispatch_placement_editor.py
"""
import unreal


VILLA_MAP = "/Game/Maps/L_Villa"
WAREHOUSE_MAP = "/Game/Maps/DeliveryTestMap"
# Truck-local candidate spots for the terminal: beside the rear wheels, clear of the 165 cm half-width.
TERMINAL_OFFSETS = (unreal.Vector(-290.0, -240.0, 0.0), unreal.Vector(-290.0, 240.0, 0.0))
TERMINAL_HALF_EXTENT = unreal.Vector(60.0, 60.0, 80.0)
OBJECT_TYPES = [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1, unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY2,
                unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY4]


def log(message):
    print("[DispatchPlacement] {}".format(message))


def editor_world():
    return unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()


def ground_z(world, location, ignore):
    hit = unreal.SystemLibrary.line_trace_single(
        world, location + unreal.Vector(0.0, 0.0, 10.0), location - unreal.Vector(0.0, 0.0, 3000.0),
        unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, ignore, unreal.DrawDebugTrace.NONE, True)
    if not hit:
        raise RuntimeError("No ground under {}".format(location))
    return hit.to_tuple()[4].z


def find_one(actors, class_fragment, exact=False):
    found = [a for a in actors if (a.get_class().get_name() == class_fragment if exact else class_fragment in a.get_class().get_name())]
    if len(found) != 1:
        raise RuntimeError("Expected one {}, found {}".format(class_fragment, [a.get_actor_label() for a in found]))
    return found[0]


def main():
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    level_subsystem.load_level(VILLA_MAP)
    anchor = find_one(actor_subsystem.get_all_level_actors(), "DeliveryTruckArrivalAnchor")
    location = anchor.get_actor_location()
    location.z = ground_z(editor_world(), location, [anchor])
    anchor.set_actor_location(location, False, False)
    if not level_subsystem.save_current_level():
        raise RuntimeError("Could not save {}".format(VILLA_MAP))
    log("villa anchor -> {}".format(anchor.get_actor_location()))

    level_subsystem.load_level(WAREHOUSE_MAP)
    world = editor_world()
    actors = actor_subsystem.get_all_level_actors()
    truck = find_one(actors, "BP_DeliveryTruck_C", exact=True)
    terminal = find_one(actors, "DispatchTerminal")
    ignore = [truck, terminal]
    for offset in TERMINAL_OFFSETS:
        spot = truck.get_actor_transform().transform_location(offset)
        spot.z = ground_z(world, spot, ignore)
        centre = spot + unreal.Vector(0.0, 0.0, TERMINAL_HALF_EXTENT.z + 5.0)
        blockers = unreal.SystemLibrary.box_overlap_actors(world, centre, TERMINAL_HALF_EXTENT, OBJECT_TYPES, None, ignore) or []
        if blockers:
            log("spot {} blocked by {}".format(offset, [a.get_actor_label() for a in blockers]))
            continue
        # Keep the terminal's own height offset above the ground (it was placed 7 cm up).
        spot.z += terminal.get_actor_location().z
        terminal.set_actor_location(spot, False, False)
        if not level_subsystem.save_current_level():
            raise RuntimeError("Could not save {}".format(WAREHOUSE_MAP))
        log("terminal -> {} (truck-local {})".format(terminal.get_actor_location(), offset))
        log("SUCCESS")
        return
    raise RuntimeError("No free spot beside the truck for the terminal")


if __name__ == "__main__":
    try:
        main()
    finally:
        unreal.SystemLibrary.quit_editor()
