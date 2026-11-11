"""
Clears DebugForcedHazards on L_Neighborhood's generator (a test setting saved into the map, 2026-11-11).
Run in the offscreen editor; quits when done.
"""
import unreal

MAP_PATH = "/Game/Maps/L_Neighborhood"


def main():
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not level_subsystem.load_level(MAP_PATH):
        raise RuntimeError("Could not load " + MAP_PATH)
    generators = [a for a in actor_subsystem.get_all_level_actors() if isinstance(a, unreal.NeighborhoodGenerator)]
    if len(generators) != 1:
        raise RuntimeError("Expected one generator, found {}".format(len(generators)))
    generator = generators[0]
    print("[DebugHazards] before={}".format([str(h) for h in generator.get_editor_property("debug_forced_hazards")]))
    generator.set_editor_property("debug_forced_hazards", [])
    if generator.get_editor_property("debug_forced_hazards"):
        raise RuntimeError("debug_forced_hazards did not clear")
    if not level_subsystem.save_current_level():
        raise RuntimeError("Could not save " + MAP_PATH)
    print("[DebugHazards] SUCCESS")


if __name__ == "__main__":
    try:
        main()
    except Exception as error:
        unreal.log_error("[DebugHazards] FAILED: {}".format(error))
    finally:
        unreal.SystemLibrary.quit_editor()
