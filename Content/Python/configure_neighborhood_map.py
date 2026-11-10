"""
Creates /Game/Maps/L_Neighborhood, the generated delivery neighbourhood (2026-11-05).

The start plaza is at the origin: NeighborhoodGenerator, DeliveryTruckArrivalAnchor, DeliveryRoundEndZone
and a delivery truck (so the map can be played directly; a dispatched truck moves onto the anchor).
Roads are generated at BeginPlay from the round seed; the generator's "Preview In Editor" button
shows a layout in the editor.

Run in the editor after building (needs ANeighborhoodGenerator): run_configure_neighborhood_map_editor.py
"""
import unreal


MAP_PATH = "/Game/Maps/L_Neighborhood"
GAME_MODE_BP = "/Game/Game/BP_DeliveryGameMode"
ANCHOR_BP = "/Game/testBP/BP_DeliveryTruckArrivalAnchor"
END_ZONE_BP = "/Game/testBP/BP_DeliveryRoundEndZone"
TRUCK_BP = "/Game/testBP/BP_DeliveryTruck"
GROUND_SIZE_M = 800.0


def log(message):
    print("[NeighborhoodMap] {}".format(message))


def spawn(actor_subsystem, cls, location, label, rotation=None):
    actor = actor_subsystem.spawn_actor_from_class(cls, location, rotation or unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0))
    if actor is None:
        raise RuntimeError("Could not spawn {}".format(label))
    actor.set_actor_label(label)
    return actor


def main():
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
        raise RuntimeError("{} already exists; not overwriting it".format(MAP_PATH))
    if not level_subsystem.new_level(MAP_PATH):
        raise RuntimeError("Could not create {}".format(MAP_PATH))

    origin = unreal.Vector(0.0, 0.0, 0.0)
    sun = spawn(actor_subsystem, unreal.DirectionalLight, unreal.Vector(0.0, 0.0, 1000.0), "Sun",
                unreal.Rotator(roll=0.0, pitch=-50.0, yaw=30.0))
    sun.get_component_by_class(unreal.DirectionalLightComponent).set_editor_property("atmosphere_sun_light", True)
    spawn(actor_subsystem, unreal.SkyAtmosphere, origin, "Sky Atmosphere")
    sky_light = spawn(actor_subsystem, unreal.SkyLight, unreal.Vector(0.0, 0.0, 500.0), "Sky Light")
    sky_light.get_component_by_class(unreal.SkyLightComponent).set_editor_property("real_time_capture", True)

    ground = spawn(actor_subsystem, unreal.StaticMeshActor, unreal.Vector(0.0, 0.0, 0.0), "Ground")
    ground_mesh = ground.get_component_by_class(unreal.StaticMeshComponent)
    ground_mesh.set_static_mesh(unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Plane"))
    ground.set_actor_scale3d(unreal.Vector(GROUND_SIZE_M, GROUND_SIZE_M, 1.0))

    spawn(actor_subsystem, unreal.PlayerStart, unreal.Vector(-300.0, 450.0, 100.0), "Player Start")
    generator = spawn(actor_subsystem, unreal.NeighborhoodGenerator, origin, "Neighborhood Generator")
    spawn(actor_subsystem, unreal.EditorAssetLibrary.load_blueprint_class(ANCHOR_BP), origin, "Delivery Truck Arrival Anchor")
    spawn(actor_subsystem, unreal.EditorAssetLibrary.load_blueprint_class(END_ZONE_BP), unreal.Vector(-300.0, 0.0, 0.0), "Round End Zone")
    spawn(actor_subsystem, unreal.EditorAssetLibrary.load_blueprint_class(TRUCK_BP), origin, "Delivery Truck")

    world_settings = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_world_settings()
    world_settings.set_editor_property("default_game_mode", unreal.EditorAssetLibrary.load_blueprint_class(GAME_MODE_BP))

    generator.call_method("PreviewInEditor")
    if not level_subsystem.save_current_level():
        raise RuntimeError("Could not save {}".format(MAP_PATH))
    log("generator road cells={} lot slots={}".format(
        len(generator.get_editor_property("road_cells")), len(generator.get_editor_property("lot_slots"))))
    log("SUCCESS")


if __name__ == "__main__":
    try:
        main()
    finally:
        unreal.SystemLibrary.quit_editor()
