"""Editor-run (not a commandlet): renders CourierA1 poses to PNG for review. Saves nothing in the project.

Run: UnrealEditor.exe <uproject> -ExecCmds="py <this>" -unattended -RenderOffscreen
(-ExecutePythonScript quits right after the script returns, before any frame renders.)
The scene is built in a temp level, then Simulate-in-Editor runs it so the animation is really evaluated.
Output: E:/unreal/.wp-claude/scratch/courier_preview/*.png
"""
import math
import os
import time as _time
import unreal

OUT_DIR = "E:/unreal/.wp-claude/scratch/courier_preview"
MESH = "/Game/Character/CourierA1/V03/SK_Courier_A1"
IDLE = "/Game/Character/CourierA1/V03/AN_A1_Idle"
WALK = "/Game/Character/CourierA1/V03/AN_A1_Walk"


def log(message):
    unreal.log("[CourierPreview] {}".format(message))


os.makedirs(OUT_DIR, exist_ok=True)
level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
editor_subsystem = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
level_subsystem.new_level("/Temp/CourierPreview_{}".format(int(_time.time())))
log("level ready")

mesh = unreal.EditorAssetLibrary.load_asset(MESH)
idle = unreal.EditorAssetLibrary.load_asset(IDLE)
walk = unreal.EditorAssetLibrary.load_asset(WALK)


def spawn(cls, location, rotation=None, label=None):
    actor = actor_subsystem.spawn_actor_from_class(cls, location, rotation or unreal.Rotator(roll=0, pitch=0, yaw=0))
    if label:
        actor.set_actor_label(label)
    return actor


character = spawn(unreal.SkeletalMeshActor, unreal.Vector(0, 0, 0), label="PreviewCourier")
character.skeletal_mesh_component.set_skeletal_mesh_asset(mesh)
cube = spawn(unreal.StaticMeshActor, unreal.Vector(-60, -80, 15))
cube.static_mesh_component.set_static_mesh(unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Cube"))
cube.set_actor_scale3d(unreal.Vector(0.3, 0.3, 0.3))
floor = spawn(unreal.StaticMeshActor, unreal.Vector(0, 0, -1))
floor.static_mesh_component.set_static_mesh(unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Plane"))
floor.set_actor_scale3d(unreal.Vector(8, 8, 1))
key = spawn(unreal.DirectionalLight, unreal.Vector(0, 0, 400), unreal.Rotator(roll=0, pitch=-40, yaw=-140))
key.light_component.set_intensity(6.0)
fill = spawn(unreal.DirectionalLight, unreal.Vector(0, 0, 400), unreal.Rotator(roll=0, pitch=-20, yaw=60))
fill.light_component.set_intensity(2.5)
spawn(unreal.SceneCapture2D, unreal.Vector(400, 0, 95), label="PreviewCapture")

# (name, animation or None, time, camera yaw around the character; 0 = in front)
walk2 = unreal.EditorAssetLibrary.load_asset(WALK + "_Bouncy")
idle2 = unreal.EditorAssetLibrary.load_asset(IDLE + "_Soft")
def load(name):
    return unreal.EditorAssetLibrary.load_asset("/Game/Character/CourierA1/V03/" + name)


SHOTS = [("v10_00_warmup", unreal.EditorAssetLibrary.load_asset("/Game/Character/CourierA1/V03/AN_A1_Idle_Bent"), 0.0, 0),
         ("v10_idle_front", unreal.EditorAssetLibrary.load_asset("/Game/Character/CourierA1/V03/AN_A1_Idle_Bent"), 0.0, 0),
         ("v10_idle_34", unreal.EditorAssetLibrary.load_asset("/Game/Character/CourierA1/V03/AN_A1_Idle_Bent"), 0.0, 35),
         ("v10_idle_side", unreal.EditorAssetLibrary.load_asset("/Game/Character/CourierA1/V03/AN_A1_Idle_Bent"), 0.0, 90),
         ("v10_idle_back34", unreal.EditorAssetLibrary.load_asset("/Game/Character/CourierA1/V03/AN_A1_Idle_Bent"), 0.0, 145)]
FP_MESH = unreal.EditorAssetLibrary.load_asset("/Game/Character/CourierA1/V03/FP/SK_Courier_A1_FPArms")
FP_MATERIALS = [unreal.EditorAssetLibrary.load_asset("/Game/Character/CourierA1/V03/FP/M_FP_" + str(m.get_editor_property("material_slot_name")))
                for m in mesh.get_editor_property("materials")]
BODY_MATERIALS = [m.get_editor_property("material_interface") for m in mesh.get_editor_property("materials")]
state = {"phase": "start", "shot": 0, "wait": 0, "handle": None}
pie = {}


def find_by_label(world, label):
    for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
        if actor.get_actor_label() == label:
            return actor
    return None


def finish():
    unreal.unregister_slate_post_tick_callback(state["handle"])
    level_subsystem.editor_request_end_play()
    log("DONE")
    unreal.SystemLibrary.quit_editor()


def tick(delta_seconds):
    try:
        if state["phase"] == "start":
            level_subsystem.editor_play_simulate()
            state["phase"] = "wait_pie"
            return
        if state["phase"] == "wait_pie":
            world = editor_subsystem.get_game_world()
            state["wait"] += 1
            if not world or state["wait"] < 10:
                return
            pie["world"] = world
            pie["character"] = find_by_label(world, "PreviewCourier")
            pie["capture"] = find_by_label(world, "PreviewCapture")
            component = pie["character"].skeletal_mesh_component
            component.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
            capture = pie["capture"].capture_component2d
            target = unreal.RenderingLibrary.create_render_target2d(world, 900, 1100, unreal.TextureRenderTargetFormat.RTF_RGBA8)
            capture.set_editor_property("texture_target", target)
            capture.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
            capture.set_editor_property("capture_every_frame", False)
            capture.set_editor_property("fov_angle", 40.0)
            pie["target"] = target
            state["phase"] = "shots"
            state["wait"] = 0
            return
        if state["shot"] >= len(SHOTS):
            finish()
            return
        name, anim, time, yaw = SHOTS[state["shot"]]
        component = pie["character"].skeletal_mesh_component
        if state["wait"] == 0:
            component.set_skeletal_mesh_asset(FP_MESH if name.startswith("v7arms") else mesh)
            if anim:
                component.set_animation(anim)
                component.play(False)
                component.set_play_rate(0.0)
                component.set_position(time, False)
            else:
                component.stop()
                component.set_animation(None)
            distance = 420.0
            radians = math.radians(yaw)
            pie["capture"].set_actor_location(unreal.Vector(math.cos(radians) * distance, math.sin(radians) * distance, 95.0), False, False)
            pie["capture"].set_actor_rotation(unreal.Rotator(roll=0, pitch=-3, yaw=yaw + 180.0), False)
        state["wait"] += 1
        if state["wait"] < 8:
            return
        pie["capture"].capture_component2d.capture_scene()
        unreal.RenderingLibrary.export_render_target(pie["world"], pie["target"], OUT_DIR, name + ".png")
        log("saved {}".format(name))
        state["shot"] += 1
        state["wait"] = 0
    except Exception as error:  # noqa: BLE001
        log("ERROR {}".format(error))
        finish()


state["handle"] = unreal.register_slate_post_tick_callback(tick)
