"""Read-only: the same seed must give the same villa (Lethal Company's multiplayer checklist).

Clients rebuild the villa from the replicated plan, so the plan itself must not depend on anything but the seed.
Generates each seed twice per size case, in between a different seed, and compares placements and doors.
Edits DA_VillaGeneration_Default in memory only (never saved)."""
import unreal

MAP = "/Game/Maps/DeliveryTestMap"
DEFINITION = "/Game/DA/DA_VillaGeneration_Default"
SEEDS = 20
CASES = (("R1-2", 12, 16, 1, 2, 3), ("R5-6", 22, 30, 2, 3, 9), ("R20", 40, 40, 5, 5, 10))


def log(message):
    print("[VillaDeterminism] {}".format(message))


def fingerprint(layout):
    rows = []
    for p in layout:
        t = p.get_editor_property("relative_transform")
        loc = t.translation
        rot = t.rotation.rotator()
        doors = tuple((d.get_editor_property("door_slot_index"), str(d.get_editor_property("delivery_address_id")),
                       d.get_editor_property("unit_number")) for d in p.get_editor_property("doors"))
        rows.append((p.get_editor_property("module_class").get_name(), round(loc.x), round(loc.y), round(loc.z),
                     round(rot.yaw), p.get_editor_property("parent_module_index"),
                     tuple(sorted(p.get_editor_property("open_exit_connector_indices"))),
                     tuple(sorted(p.get_editor_property("loop_exit_connector_indices"))), doors))
    return rows


def main():
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not level_subsystem.load_level(MAP):
        raise RuntimeError("Could not load {}".format(MAP))
    definition = unreal.EditorAssetLibrary.load_asset(DEFINITION)
    all_addresses = list(definition.get_editor_property("delivery_addresses"))
    generator_class = unreal.EditorAssetLibrary.load_blueprint_class("/Game/Villa/BP_VillaLayoutGenerator")
    generator = actor_subsystem.spawn_actor_from_class(generator_class, unreal.Vector(300000.0, 0.0, 0.0),
                                                       unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0))
    generator.set_editor_property("generation_definition", definition)
    mismatches = 0
    checked = 0
    for label, mod_min, mod_max, floor_min, floor_max, addresses in CASES:
        definition.set_editor_property("min_module_count", mod_min)
        definition.set_editor_property("max_module_count", mod_max)
        definition.set_editor_property("min_floors", floor_min)
        definition.set_editor_property("max_floors", floor_max)
        definition.set_editor_property("delivery_addresses", all_addresses[:addresses])
        for seed in range(1, SEEDS + 1):
            first_ok = generator.generate_villa_layout(seed)
            first = fingerprint(generator.get_editor_property("generated_layout")) if first_ok else None
            generator.generate_villa_layout(seed + 500)
            second_ok = generator.generate_villa_layout(seed)
            second = fingerprint(generator.get_editor_property("generated_layout")) if second_ok else None
            checked += 1
            if first_ok != second_ok or first != second:
                mismatches += 1
                log("  {} seed {}: MISMATCH ({} vs {} modules)".format(label, seed, len(first or []), len(second or [])))
        log("{}: {} seeds checked".format(label, SEEDS))
    generator.clear_generated_actors()
    actor_subsystem.destroy_actor(generator)
    log("DONE checked={} mismatches={}".format(checked, mismatches))


if __name__ == "__main__":
    main()
