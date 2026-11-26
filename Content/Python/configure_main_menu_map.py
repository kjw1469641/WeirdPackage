"""Makes /Game/Maps/L_MainMenu, the main menu map (진우 2026-11-26: clipboard menu "A", warehouse as backdrop):
a copy of DeliveryTestMap with its game mode set to AMainMenuGameMode and a camera tagged "MenuCamera" looking
from the entrance door into the room (the clipboard covers the left side). Re-running copies the warehouse again.
Needs the C++ build with AMainMenuGameMode. Commandlet (editor closed). Ends with [MainMenuMap] SUCCESS.
GameDefaultMap in Config/DefaultEngine.ini is set to this map separately (text edit).
"""
import unreal

SOURCE = "/Game/Maps/DeliveryTestMap"
TARGET = "/Game/Maps/L_MainMenu"
CAMERA_FROM = unreal.Vector(-1250, -300, 165)
CAMERA_TO = unreal.Vector(1100, -560, 130)
eal = unreal.EditorAssetLibrary
level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def log(message):
    unreal.log("[MainMenuMap] {}".format(message))


def main():
    if not hasattr(unreal, "MainMenuGameMode"):
        log("FAILED: MainMenuGameMode missing (build first)")
        return
    if eal.does_asset_exist(TARGET):
        eal.delete_asset(TARGET)
    if not eal.duplicate_asset(SOURCE, TARGET):
        log("FAILED: could not copy {}".format(SOURCE))
        return
    if not level_subsystem.load_level(TARGET):
        log("FAILED: could not open {}".format(TARGET))
        return
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    settings = world.get_world_settings()
    settings.set_editor_property("default_game_mode", unreal.MainMenuGameMode.static_class())

    rotation = unreal.MathLibrary.find_look_at_rotation(CAMERA_FROM, CAMERA_TO)
    camera = actor_subsystem.spawn_actor_from_class(unreal.CameraActor, CAMERA_FROM, rotation)
    camera.set_actor_label("MenuCamera")
    camera.tags = [unreal.Name("MenuCamera")]
    camera.camera_component.set_editor_property("field_of_view", 80.0)

    ok = (settings.get_editor_property("default_game_mode").get_name() == "MainMenuGameMode"
          and "MenuCamera" in [str(t) for t in camera.tags])
    log("game mode {}, camera tags {}".format(settings.get_editor_property("default_game_mode").get_name(), [str(t) for t in camera.tags]))
    if not ok:
        log("FAILED: verification failed, not saved")
        return
    if level_subsystem.save_current_level():
        log("SUCCESS")
    else:
        log("FAILED: save_current_level returned False")


main()
