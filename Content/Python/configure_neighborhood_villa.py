"""
Adds the villa interior to /Game/Maps/L_Neighborhood (2026-11-05).

Places BP_VillaLayoutGenerator far from the neighbourhood (like L_Villa). At play time the
NeighborhoodGenerator reserves a villa lot, builds the exterior and spawns the paired entrance portals
(exterior door at the facade, interior door at this generator's origin). Re-running is safe.

Run in the editor (UnrealEditor.exe -ExecutePythonScript=...), editor closed beforehand.
"""
import unreal

MAP_PATH = "/Game/Maps/L_Neighborhood"
VILLA_GENERATOR_BP = "/Game/Villa/BP_VillaLayoutGenerator"
INTERIOR_ORIGIN = unreal.Vector(200000.0, 0.0, 0.0)


def log(message):
    print("[NeighborhoodVilla] {}".format(message))


def main():
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not level_subsystem.load_level(MAP_PATH):
        raise RuntimeError("Could not load " + MAP_PATH)

    villa_class = unreal.EditorAssetLibrary.load_blueprint_class(VILLA_GENERATOR_BP)
    if villa_class is None:
        raise RuntimeError("Could not load " + VILLA_GENERATOR_BP)

    actors = actor_subsystem.get_all_level_actors()
    villas = [a for a in actors if isinstance(a, unreal.VillaLayoutGenerator)]
    if len(villas) > 1:
        raise RuntimeError("More than one villa generator in the map: {}".format([a.get_actor_label() for a in villas]))
    if villas:
        villa = villas[0]
        log("villa generator already present: {}".format(villa.get_actor_label()))
    else:
        villa = actor_subsystem.spawn_actor_from_class(villa_class, INTERIOR_ORIGIN, unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0))
        if villa is None:
            raise RuntimeError("Could not spawn the villa generator")
        villa.set_actor_label("Villa Layout Generator (interior)")
        log("spawned villa generator at {}".format(INTERIOR_ORIGIN))

    generators = [a for a in actors if isinstance(a, unreal.NeighborhoodGenerator)]
    if len(generators) != 1:
        raise RuntimeError("Expected one NeighborhoodGenerator, found {}".format(len(generators)))
    generator = generators[0]
    generator.call_method("PreviewInEditor")
    if not generator.get_editor_property("has_villa_lot"):
        raise RuntimeError("Preview placed no villa lot")
    lot = generator.get_editor_property("villa_lot")
    log("preview villa lot cell=({}, {}) facing={} houses={}".format(
        lot.get_editor_property("cell").x, lot.get_editor_property("cell").y,
        lot.get_editor_property("facing_direction"), len(generator.get_editor_property("houses"))))

    if not level_subsystem.save_current_level():
        raise RuntimeError("Could not save " + MAP_PATH)
    villas = [a for a in actor_subsystem.get_all_level_actors() if isinstance(a, unreal.VillaLayoutGenerator)]
    if len(villas) != 1:
        raise RuntimeError("Villa generator missing after save")
    log("SUCCESS")


if __name__ == "__main__":
    try:
        main()
    finally:
        unreal.SystemLibrary.quit_editor()
