"""Read-only: does each round band's road size leave lots for its house count?
Opens L_Neighborhood, sets the generator's fallback road/house sizes per case (in memory, never saved)
and generates seeds 1..SEEDS. A case fails when fewer houses are placed than asked for."""
import unreal

MAP_PATH = "/Game/Maps/L_Neighborhood"
SEEDS = 40

# (label, road cells min, road cells max, alley chance, houses) - houses = the band's most houses.
CASES = (
    ("R1-2", 6, 8, 0.0, 4),
    ("R3-4", 10, 13, 0.2, 6),
    ("R5-8", 14, 17, 0.3, 8),
    ("R9+", 16, 20, 0.4, 9),
    ("Endless", 24, 30, 0.4, 12),
)


def log(message):
    print("[LotCapacity] {}".format(message))


def main():
    if not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(MAP_PATH):
        raise RuntimeError("Could not load " + MAP_PATH)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    generator = next(a for a in actors if isinstance(a, unreal.NeighborhoodGenerator))
    total_failures = 0
    for label, road_min, road_max, alley, houses in CASES:
        generator.set_editor_property("fallback_min_road_cells", road_min)
        generator.set_editor_property("fallback_max_road_cells", road_max)
        generator.set_editor_property("fallback_alley_chance", alley)
        generator.set_editor_property("fallback_min_house_count", houses)
        generator.set_editor_property("fallback_max_house_count", houses)
        placed = []
        free = []
        failures = 0
        for seed in range(1, SEEDS + 1):
            if not generator.generate_neighborhood(seed):
                failures += 1
                continue
            count = len(generator.get_editor_property("houses"))
            placed.append(count)
            free.append(len(generator.get_editor_property("lot_slots")) - count)
            if count < houses:
                failures += 1
                log("  {} seed {}: {} of {} houses".format(label, seed, count, houses))
        total_failures += failures
        log("{}: road {}-{} houses {}: {}/{} ok, lots left over min {} avg {:.1f}".format(
            label, road_min, road_max, houses, SEEDS - failures, SEEDS,
            min(free) if free else "-", sum(free) / len(free) if free else 0.0))
    log("DONE failures={}".format(total_failures))


if __name__ == "__main__":
    main()
