"""
Read-only: prints DebugForcedHazards on L_Neighborhood's generator, so a test setting is not left in the map
(2026-11-11).
"""
import unreal

MAP_PATH = "/Game/Maps/L_Neighborhood"


def main():
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not level_subsystem.load_level(MAP_PATH):
        raise RuntimeError("Could not load " + MAP_PATH)
    for actor in actor_subsystem.get_all_level_actors():
        if isinstance(actor, unreal.NeighborhoodGenerator):
            forced = actor.get_editor_property("debug_forced_hazards")
            print("[DebugHazards] {} forced={}".format(actor.get_name(), [str(h) for h in forced]))
    print("[DebugHazards] SUCCESS")


if __name__ == "__main__":
    main()
