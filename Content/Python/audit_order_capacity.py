"""Read-only: what limits the round's order count (spawn points, order slots, names, pool caps, villa doors)."""
import unreal

ROUND_PATH = "/Game/DA/DA_Round_Test"
WAREHOUSE_MAP = "/Game/Maps/DeliveryTestMap"


def log(message):
    print("[OrderCapacity] {}".format(message))


def main():
    definition = unreal.EditorAssetLibrary.load_asset(ROUND_PATH)
    slots = definition.get_editor_property("order_slots")
    log("order slots: {}".format(len(slots)))
    for slot in slots:
        log("  {} spawn={} address={}".format(slot.get_editor_property("order_id"),
                                              slot.get_editor_property("spawn_point_id"),
                                              slot.get_editor_property("delivery_address_id")))
    log("recipient names: {}".format(len(definition.get_editor_property("recipient_name_pool"))))
    total_cap = 0
    for candidate in definition.get_editor_property("package_selection_pool"):
        cap = candidate.get_editor_property("maximum_selections_per_round")
        total_cap += cap
        log("  pool {} cap={} from R{}".format(candidate.get_editor_property("package_class").get_name(), cap,
                                              candidate.get_editor_property("minimum_round_number")))
    log("pool cap total: {}".format(total_cap))
    log("display floors {}-{}, rooms {}-{}".format(
        definition.get_editor_property("min_display_address_floor"), definition.get_editor_property("max_display_address_floor"),
        definition.get_editor_property("min_display_room_number"), definition.get_editor_property("max_display_room_number")))

    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if level_subsystem.load_level(WAREHOUSE_MAP):
        points = [a for a in actor_subsystem.get_all_level_actors() if isinstance(a, unreal.DeliveryPackageSpawnPoint)]
        log("warehouse spawn points: {}".format(len(points)))
        for point in sorted(points, key=lambda a: str(a.get_editor_property("spawn_point_id"))):
            loc = point.get_actor_location()
            rot = point.get_actor_rotation()
            log("  {} label={} loc=({:.0f},{:.0f},{:.0f}) yaw={:.0f} folder={}".format(
                point.get_editor_property("spawn_point_id"), point.get_actor_label(), loc.x, loc.y, loc.z, rot.yaw,
                point.get_folder_path()))
        trucks = [a for a in actor_subsystem.get_all_level_actors() if isinstance(a, unreal.DeliveryTruck)]
        for truck in trucks:
            loc = truck.get_actor_location()
            log("truck {} loc=({:.0f},{:.0f},{:.0f}) yaw={:.0f}".format(truck.get_actor_label(), loc.x, loc.y, loc.z,
                                                                      truck.get_actor_rotation().yaw))
    log("DONE")


if __name__ == "__main__":
    main()
