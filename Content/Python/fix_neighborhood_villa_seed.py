"""
L_Neighborhood's villa generator used its fixed GenerationSeed (1337) every round because the placed
instance had bUseRandomSeed off. Turns it on so the villa follows the round world seed (2026-11-10).
"""
import unreal

MAP_PATH = "/Game/Maps/L_Neighborhood"


def main():
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not level_subsystem.load_level(MAP_PATH):
        raise RuntimeError("Could not load " + MAP_PATH)
    villas = [a for a in actor_subsystem.get_all_level_actors() if isinstance(a, unreal.VillaLayoutGenerator)]
    if len(villas) != 1:
        raise RuntimeError("Expected one villa generator, found {}".format(len(villas)))
    villa = villas[0]
    print("[VillaSeed] before use_random_seed={} seed={}".format(
        villa.get_editor_property("use_random_seed"), villa.get_editor_property("generation_seed")))
    villa.set_editor_property("use_random_seed", True)
    if not level_subsystem.save_current_level():
        raise RuntimeError("Could not save " + MAP_PATH)
    if not villa.get_editor_property("use_random_seed"):
        raise RuntimeError("use_random_seed did not stick")
    print("[VillaSeed] SUCCESS")


if __name__ == "__main__":
    try:
        main()
    finally:
        unreal.SystemLibrary.quit_editor()
