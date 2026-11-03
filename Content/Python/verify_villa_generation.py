import unreal


TEST_MAP = "/Game/Maps/DeliveryTestMap"
TEST_SEEDS = (1337, 42, 9001, 20261027)


def main():
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not level_subsystem.load_level(TEST_MAP):
        raise RuntimeError("Could not load {}".format(TEST_MAP))

    generator_class = unreal.EditorAssetLibrary.load_blueprint_class(
        "/Game/Villa/BP_VillaLayoutGenerator"
    )
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    generators = [
        actor for actor in actor_subsystem.get_all_level_actors()
        if actor.get_class() == generator_class
    ]
    temporary_generator = None
    if not generators:
        temporary_generator = actor_subsystem.spawn_actor_from_class(
            generator_class,
            unreal.Vector(200000.0, 0.0, 0.0),
            unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0),
        )
        if temporary_generator is None:
            raise RuntimeError("Failed to create a temporary villa generator for verification.")
        temporary_generator.set_editor_property(
            "generation_definition",
            unreal.EditorAssetLibrary.load_asset("/Game/DA/DA_VillaGeneration_Default"),
        )
        generators.append(temporary_generator)
    if len(generators) != 1:
        raise RuntimeError("Expected one villa generator, found {}".format(len(generators)))

    generator = generators[0]
    for seed in TEST_SEEDS:
        if not generator.generate_villa_layout(seed):
            raise RuntimeError("Villa generation failed for seed {}".format(seed))
        layout = generator.get_editor_property("generated_layout")
        if not layout:
            raise RuntimeError("Seed {} generated an empty layout".format(seed))
        root_count = sum(
            1 for placement in layout
            if placement.get_editor_property("parent_module_index") == -1
        )
        main_count = sum(
            1 for placement in layout
            if placement.get_editor_property("main_path")
        )
        delivery_count = sum(
            1 for placement in layout
            if str(placement.get_editor_property("delivery_address_id")) != "None"
        )
        if root_count != 1 or main_count < 3 or delivery_count != 6:
            raise RuntimeError(
                "Seed {} contract failed: roots={} main={} deliveries={}".format(
                    seed, root_count, main_count, delivery_count
                )
            )
        unreal.log(
            "[CodexVillaVerify] Seed={} Modules={} MainPath={} Delivery={}".format(
                seed, len(layout), main_count, delivery_count
            )
        )

    generator.clear_generated_actors()
    if temporary_generator is not None:
        actor_subsystem.destroy_actor(temporary_generator)
    unreal.log("[CodexVillaVerify] SUCCESS: all deterministic proxy plans passed")


if __name__ == "__main__":
    main()
