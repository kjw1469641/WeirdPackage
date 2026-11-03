import unreal


GAME_MODE_BP_PATH = "/Game/Game/BP_DeliveryGameMode"
WAREHOUSE_MAP_PATH = "/Game/Maps/DeliveryTestMap"
DELIVERY_MAP_PATH = "/Game/Maps/L_Villa"
ARRIVAL_ANCHOR_BP_PATH = "/Game/testBP/BP_DeliveryTruckArrivalAnchor"
ARRIVAL_LOCATION = unreal.Vector(-800.0, 0.0, 120.0)
ARRIVAL_ROTATION = unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0)


def require_asset(path):
    asset = unreal.EditorAssetLibrary.load_asset(path)
    if asset is None:
        raise RuntimeError("Missing asset: {}".format(path))
    return asset


def require_blueprint_class(path):
    blueprint_class = unreal.EditorAssetLibrary.load_blueprint_class(path)
    if blueprint_class is None:
        raise RuntimeError("Missing Blueprint class: {}".format(path))
    return blueprint_class


def configure_game_mode_maps(game_mode_class, warehouse_world, delivery_world):
    defaults = unreal.get_default_object(game_mode_class)
    defaults.set_editor_property("warehouse_map", warehouse_world)
    defaults.set_editor_property("delivery_map", delivery_world)
    if not unreal.EditorAssetLibrary.save_loaded_asset(
        unreal.EditorAssetLibrary.load_asset(GAME_MODE_BP_PATH), only_if_is_dirty=False
    ):
        raise RuntimeError("Failed to save {}.".format(GAME_MODE_BP_PATH))


def configure_map(path, game_mode_class, arrival_anchor_class=None):
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not level_subsystem.load_level(path):
        raise RuntimeError("Failed to load {}.".format(path))

    editor_world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    editor_world.get_world_settings().set_editor_property("default_game_mode", game_mode_class)

    anchors = []
    if arrival_anchor_class is not None:
        actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        anchors = [
            actor
            for actor in actor_subsystem.get_all_level_actors()
            if actor.get_class() == arrival_anchor_class
        ]
        if not anchors:
            anchor = actor_subsystem.spawn_actor_from_class(
                arrival_anchor_class, ARRIVAL_LOCATION, ARRIVAL_ROTATION
            )
            if anchor is None:
                raise RuntimeError("Failed to place the delivery arrival anchor.")
            anchor.set_actor_label("Delivery Truck Arrival Anchor")
            anchors.append(anchor)

    if not level_subsystem.save_current_level():
        raise RuntimeError("Failed to save {}.".format(path))
    return anchors


def soft_reference_matches(reference, expected_path):
    # Loading a map replaces the editor world's UObject instance. Soft world
    # properties must therefore be compared by asset path, not object identity.
    return expected_path in str(reference)


def verify(game_mode_class, warehouse_world, delivery_world, arrival_anchor_class):
    defaults = unreal.get_default_object(game_mode_class)
    if not soft_reference_matches(defaults.get_editor_property("warehouse_map"), WAREHOUSE_MAP_PATH):
        raise RuntimeError("BP_DeliveryGameMode does not reference DeliveryTestMap as WarehouseMap.")
    if not soft_reference_matches(defaults.get_editor_property("delivery_map"), DELIVERY_MAP_PATH):
        raise RuntimeError("BP_DeliveryGameMode does not reference L_Villa as DeliveryMap.")

    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not level_subsystem.load_level(DELIVERY_MAP_PATH):
        raise RuntimeError("Failed to reload {} for verification.".format(DELIVERY_MAP_PATH))
    editor_world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    if editor_world.get_world_settings().get_editor_property("default_game_mode") != game_mode_class:
        raise RuntimeError("L_Villa does not use BP_DeliveryGameMode.")

    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    anchors = [
        actor
        for actor in actor_subsystem.get_all_level_actors()
        if actor.get_class() == arrival_anchor_class
    ]
    if not anchors:
        raise RuntimeError("L_Villa has no BP_DeliveryTruckArrivalAnchor.")

    print("[CodexDeliveryTravel] VERIFIED: warehouse map = DeliveryTestMap")
    print("[CodexDeliveryTravel] VERIFIED: delivery map = L_Villa")
    print("[CodexDeliveryTravel] VERIFIED: arrival anchor count = {}".format(len(anchors)))


def main():
    print("[CodexDeliveryTravel] Configuring warehouse-to-villa travel...")
    game_mode_class = require_blueprint_class(GAME_MODE_BP_PATH)
    arrival_anchor_class = require_blueprint_class(ARRIVAL_ANCHOR_BP_PATH)
    warehouse_world = require_asset(WAREHOUSE_MAP_PATH)
    delivery_world = require_asset(DELIVERY_MAP_PATH)

    configure_game_mode_maps(game_mode_class, warehouse_world, delivery_world)
    configure_map(WAREHOUSE_MAP_PATH, game_mode_class)
    configure_map(DELIVERY_MAP_PATH, game_mode_class, arrival_anchor_class)
    verify(game_mode_class, warehouse_world, delivery_world, arrival_anchor_class)
    print("[CodexDeliveryTravel] SUCCESS")


if __name__ == "__main__":
    main()
