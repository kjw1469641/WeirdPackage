"""Read-only: with MisplacedUnitChance the villa's order plates sometimes name another floor than the door's own.

Generates a 2-3 floor villa (round 5-6 size, 9 order addresses) for 30 seeds at chances 0, 0.3 and 1, and counts order
doors whose plate number's floor (unit // 100) is not the door's floor (or the other floor of a half-floor slot).
Expected: 0 at chance 0, about 30 % at 0.3, nearly all at 1 (a door can only move to a floor the villa has).
Decoy plates are not affected. Same seed twice must give the same plates (determinism). Edits
DA_VillaGeneration_Default in memory only (never saved). Ends with [MisplacedUnits] DONE ... and SUCCESS / FAILED."""
import unreal

MAP = "/Game/Maps/DeliveryTestMap"
DEFINITION = "/Game/DA/DA_VillaGeneration_Default"
SEEDS = 30


def log(message):
    print("[MisplacedUnits] {}".format(message))


def doors_of(layout):
    rows = []
    for p in layout:
        module = unreal.get_default_object(p.get_editor_property("module_class"))
        slots = module.get_editor_property("door_slots")
        floor = p.get_editor_property("floor_index") + 1
        for d in p.get_editor_property("doors"):
            slot = slots[d.get_editor_property("door_slot_index")]
            alt = floor + 1 if slot.get_editor_property("half_floor") else floor  # bHalfFloor in C++
            rows.append((str(d.get_editor_property("delivery_address_id")) != "None", d.get_editor_property("unit_number"), floor, alt))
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
    definition.set_editor_property("min_module_count", 22)
    definition.set_editor_property("max_module_count", 30)
    definition.set_editor_property("min_floors", 2)
    definition.set_editor_property("max_floors", 3)
    definition.set_editor_property("delivery_addresses", all_addresses[:9])
    ok = True
    for chance in (0.0, 0.3, 1.0):
        definition.set_editor_property("misplaced_unit_chance", chance)
        orders = moved = decoys = decoys_moved = mismatches = failed = 0
        for seed in range(1, SEEDS + 1):
            if not generator.generate_villa_layout(seed):
                failed += 1
                continue
            first = doors_of(generator.get_editor_property("generated_layout"))
            generator.generate_villa_layout(seed + 500)
            generator.generate_villa_layout(seed)
            if doors_of(generator.get_editor_property("generated_layout")) != first:
                mismatches += 1
            for is_order, unit, floor, alt in first:
                off = unit // 100 not in (floor, alt)
                if is_order:
                    orders += 1
                    moved += 1 if off else 0
                else:
                    decoys += 1
                    decoys_moved += 1 if off else 0
        share = moved / float(max(orders, 1))
        log("chance {:.1f}: order plates on another floor {}/{} ({:.0%}), decoys {}/{}, determinism mismatches {}, failed {}".format(
            chance, moved, orders, share, decoys_moved, decoys, mismatches, failed))
        if mismatches or decoys_moved or (chance == 0.0 and moved) or (chance > 0.0 and abs(share - chance) > 0.15 and chance < 1.0):
            ok = False
    generator.clear_generated_actors()
    actor_subsystem.destroy_actor(generator)
    log("SUCCESS" if ok else "FAILED")


if __name__ == "__main__":
    main()
