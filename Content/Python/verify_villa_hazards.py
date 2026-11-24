"""Read-only: villa corridor hazard placement over many seeds (never saves).
Spawns BP_VillaLayoutGenerator in DeliveryTestMap with the generator's fallback hazard settings per case and checks
that hazards fit: no stacking past the cap, no duplicate type per corridor, holes clear of numbered door zones and of
each other, jumpable floor traps and unjumpable collapsed floors."""
import unreal

MAP = "/Game/Maps/DeliveryTestMap"
DEFINITION = "/Game/DA/DA_VillaGeneration_Default"
SEEDS = 20

# (label, modules min, max, floors min, max, hazards, per corridor, level)
CASES = (
    ("R3-4", 16, 22, 2, 2, 2, 1, 1),
    ("R5-6", 22, 30, 2, 3, 3, 2, 2),
    ("R9-10", 32, 40, 3, 4, 5, 3, 2),
    ("R11+", 32, 40, 3, 4, 6, 4, 3),
)
# Longest gap a running jump clears. PIE 2026-11-16 (running 800): a collapsed floor of 720 was cleared from the edge,
# hence 780 then. Since 2026-11-19 the run is 500: 500 cm/s x 0.86 s in the air (JumpZVelocity 420) + ~70 cm of
# capsule width at take-off and landing = about 500 (audit_jump_and_trap_lengths.py, 2026-11-24).
JUMP_REACH = 500.0
# A walking jump (300 cm/s): about 325. A floor trap has to be longer than this (only a running jump clears it).
WALK_JUMP_REACH = 325.0
DOOR_MARGIN = 110.0


def log(message):
    print("[VillaHazards] {}".format(message))


def main():
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not level_subsystem.load_level(MAP):
        raise RuntimeError("Could not load {}".format(MAP))
    definition = unreal.EditorAssetLibrary.load_asset(DEFINITION)
    generator_class = unreal.EditorAssetLibrary.load_blueprint_class("/Game/Villa/BP_VillaLayoutGenerator")
    generator = actor_subsystem.spawn_actor_from_class(generator_class, unreal.Vector(300000.0, 0.0, 0.0),
                                                       unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0))
    generator.set_editor_property("generation_definition", definition)
    errors = 0
    for label, mod_min, mod_max, floor_min, floor_max, hazards, per_corridor, level in CASES:
        definition.set_editor_property("min_module_count", mod_min)
        definition.set_editor_property("max_module_count", mod_max)
        definition.set_editor_property("min_floors", floor_min)
        definition.set_editor_property("max_floors", floor_max)
        generator.set_editor_property("fallback_min_villa_hazards", hazards)
        generator.set_editor_property("fallback_max_villa_hazards", hazards)
        generator.set_editor_property("fallback_max_villa_hazards_per_corridor", per_corridor)
        generator.set_editor_property("fallback_villa_hazard_level", level)
        placed_total = 0
        stacked_max = 0
        by_type = {}
        split_modules = 0
        long_modules = 0
        half_floor_numbers = set()
        half_floor_modules = 0
        for seed in range(1, SEEDS + 1):
            if not generator.generate_villa_layout(seed):
                log("  {} seed {}: generation failed".format(label, seed))
                continue
            layout = generator.get_editor_property("generated_layout")
            for placement in layout:
                name = placement.get_editor_property("module_class").get_name()
                long_modules += 1 if "ExtraLong" in name else 0
                if "SplitLevel" in name:
                    split_modules += 1
                if placement.get_editor_property("half_floor"):
                    # Half floor: a whole floor of corridors whose doors carry the numbers of the floor below.
                    half_floor_modules += 1
                    floor = placement.get_editor_property("floor_index") + 1
                    for door in placement.get_editor_property("doors"):
                        unit = door.get_editor_property("unit_number")
                        if unit and unit // 100 != floor:
                            errors += 1
                            log("  {} seed {}: half-floor door {} is not floor {}".format(label, seed, unit, floor))
                        if unit:
                            half_floor_numbers.add(unit)
            sets = [a for a in actor_subsystem.get_all_level_actors() if isinstance(a, unreal.VillaCorridorHazards)]
            for hazard_set in sets:
                index = hazard_set.get_editor_property("placement_index")
                placement = layout[index]
                module = unreal.get_default_object(placement.get_editor_property("module_class"))
                entries = list(hazard_set.get_editor_property("entries"))
                types = [str(e.get_editor_property("type")) for e in entries]
                placed_total += len(entries)
                stacked_max = max(stacked_max, len(entries))
                for t in types:
                    by_type[t] = by_type.get(t, 0) + 1
                problems = []
                if len(entries) > per_corridor:
                    problems.append("{} hazards > cap {}".format(len(entries), per_corridor))
                if len(set(types)) != len(types):
                    problems.append("duplicate type {}".format(types))
                length = module.get_editor_property("module_length")
                slots = module.get_editor_property("door_slots")
                door_width = module.get_editor_property("door_width")
                spans = []
                for e in entries:
                    kind = str(e.get_editor_property("type"))
                    if "BLACKOUT" in kind.upper():
                        continue
                    start = e.get_editor_property("start_x")
                    end = start + e.get_editor_property("length")
                    if start < 0 or end > length:
                        problems.append("{} outside module ({:.0f}-{:.0f} of {:.0f})".format(kind, start, end, length))
                    for other in spans:
                        if start < other[1] and end > other[0]:
                            problems.append("{} overlaps another stretch".format(kind))
                    spans.append((start, end))
                    hole = "FLOOR_TRAP" in kind.upper() or "COLLAPSED" in kind.upper()
                    if hole:
                        for door in placement.get_editor_property("doors"):
                            x = slots[door.get_editor_property("door_slot_index")].get_editor_property("relative_location").x
                            if start < x + door_width * 0.5 + DOOR_MARGIN and end > x - door_width * 0.5 - DOOR_MARGIN:
                                problems.append("{} cuts the zone of door {}".format(kind, door.get_editor_property("display_address")))
                    gap = end - start
                    if "FLOOR_TRAP" in kind.upper() and gap >= JUMP_REACH:
                        problems.append("floor trap too long to jump ({:.0f})".format(gap))
                    if "FLOOR_TRAP" in kind.upper() and gap <= WALK_JUMP_REACH:
                        problems.append("floor trap jumpable from a walk ({:.0f})".format(gap))
                    if "COLLAPSED" in kind.upper() and gap <= JUMP_REACH + 80.0:
                        problems.append("collapsed floor jumpable ({:.0f})".format(gap))
                if problems:
                    errors += len(problems)
                    log("  {} seed {} module {}: {}".format(label, seed, index, "; ".join(problems)))
        log("{}: wanted {} x {} seeds, placed {} (max {} in one corridor) {}".format(
            label, hazards, SEEDS, placed_total, stacked_max, by_type))
        log("  {}: extra-long corridors {}, half flights {}, half-floor modules {}, half-floor doors {}".format(
            label, long_modules, split_modules, half_floor_modules, sorted(half_floor_numbers)))
    generator.clear_generated_actors()
    actor_subsystem.destroy_actor(generator)
    log("DONE errors={}".format(errors))


if __name__ == "__main__":
    main()
