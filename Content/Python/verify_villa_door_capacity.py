"""Read-only: can each round band's villa hold its villa address cap with decoy doors outnumbering them?
Edits DA_VillaGeneration_Default in memory only (never saved) and generates seeds 1..SEEDS per case."""
import unreal

MAP = "/Game/Maps/DeliveryTestMap"
DEFINITION = "/Game/DA/DA_VillaGeneration_Default"
SEEDS = 40
# True: allow unlimited decoys, so the door count shows how many doors each villa size can hold.
MEASURE_CAPACITY = False

# (label, modules min, modules max, floors min, floors max, villa addresses = the band's MaximumVillaAddresses)
CASES = (
    ("R1-2", 12, 16, 1, 2, 3),
    ("R3-4", 16, 22, 2, 2, 6),
    ("R5-6", 22, 30, 2, 3, 9),
    ("R7-8", 28, 36, 3, 4, 9),
    ("R9-10", 32, 40, 3, 4, 10),
    ("R15", 40, 40, 4, 5, 10),
    ("R20", 40, 40, 5, 5, 10),
)


def log(message):
    print("[VillaDoors] {}".format(message))


def main():
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not level_subsystem.load_level(MAP):
        raise RuntimeError("Could not load {}".format(MAP))
    definition = unreal.EditorAssetLibrary.load_asset(DEFINITION)
    all_addresses = list(definition.get_editor_property("delivery_addresses"))
    decoys = definition.get_editor_property("max_decoy_doors")
    generator_class = unreal.EditorAssetLibrary.load_blueprint_class("/Game/Villa/BP_VillaLayoutGenerator")
    generator = actor_subsystem.spawn_actor_from_class(generator_class, unreal.Vector(300000.0, 0.0, 0.0),
                                                       unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0))
    generator.set_editor_property("generation_definition", definition)
    total_failures = 0
    for label, mod_min, mod_max, floor_min, floor_max, addresses in CASES:
        definition.set_editor_property("min_module_count", mod_min)
        definition.set_editor_property("max_module_count", mod_max)
        definition.set_editor_property("min_floors", floor_min)
        definition.set_editor_property("max_floors", floor_max)
        definition.set_editor_property("delivery_addresses", all_addresses[:addresses])
        definition.set_editor_property("max_decoy_doors", 99 if MEASURE_CAPACITY else decoys)
        ok = 0
        totals = []
        short = 0
        modules = []
        for seed in range(1, SEEDS + 1):
            if not generator.generate_villa_layout(seed):
                log("  {} seed {}: generation failed".format(label, seed))
                continue
            layout = generator.get_editor_property("generated_layout")
            doors = [d for p in layout for d in p.get_editor_property("doors")]
            totals.append(len(doors))
            real = sum(1 for d in doors if str(d.get_editor_property("delivery_address_id")) != "None")
            fake = len(doors) - real
            if real == addresses and (MEASURE_CAPACITY or fake > real):
                ok += 1
                modules.append(len(layout))
            else:
                short += 1
                log("  {} seed {}: {} of {} address doors, {} decoys".format(label, seed, real, addresses, fake))
        failures = SEEDS - ok
        total_failures += failures
        log("{}: modules {}-{} floors {}-{} addresses {} (+{} decoys): {}/{} ok, built modules {}-{}".format(
            label, mod_min, mod_max, floor_min, floor_max, addresses, decoys, ok, SEEDS,
            min(modules) if modules else "-", max(modules) if modules else "-"))
        if totals:
            log("  {} door capacity: min {} avg {:.1f} max {}".format(label, min(totals), sum(totals) / len(totals), max(totals)))
    generator.clear_generated_actors()
    actor_subsystem.destroy_actor(generator)
    log("DONE failures={}".format(total_failures))


if __name__ == "__main__":
    main()
