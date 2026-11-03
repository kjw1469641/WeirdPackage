"""Read-only audit of TestMap spawn actors near the delivery truck."""
import unreal


MAP_PATH = "/Game/Maps/TestMap"


if not unreal.EditorLoadingAndSavingUtils.load_map(MAP_PATH):
    raise RuntimeError("Could not load {}".format(MAP_PATH))

actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
for actor in actors:
    class_name = actor.get_class().get_name()
    actor_name = actor.get_name()
    if (
        "DeliveryTruck" in class_name
        or "DeliveryTruck" in actor_name
        or "PlayerStart" in class_name
        or "WeirdPackageCharacter" in class_name
    ):
        location = actor.get_actor_location()
        rotation = actor.get_actor_rotation()
        print(
            "[TruckSpawnAudit] {} class={} location=({:.1f}, {:.1f}, {:.1f}) "
            "rotation=({:.1f}, {:.1f}, {:.1f})".format(
                actor_name,
                class_name,
                location.x,
                location.y,
                location.z,
                rotation.roll,
                rotation.pitch,
                rotation.yaw,
            )
        )

