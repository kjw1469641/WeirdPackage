"""Editor-run (not a commandlet): renders every key of CourierA1 walk/run clips, front and side, to PNG frames for gait
comparison videos (ffmpeg afterwards). Saves nothing in the project.

Run: UnrealEditor.exe <uproject> -ExecCmds="py <this>" -unattended -RenderOffscreen
Clips: GAIT_SETS below (label -> folder). Output: E:/unreal/.wp-claude/scratch/gait_frames/<label>_<gait>_<view>_<nn>.png
"""
import math
import os
import time as _time
import unreal

OUT_DIR = "E:/unreal/.wp-claude/scratch/gait_frames"
MESH = "/Game/Character/CourierA1/V03/SK_Courier_A1"
FPS = 60.0
GAIT_SETS = [("orig", "/Game/Character/CourierA1/V03/Preview/"),
             ("calm50", "/Game/Character/CourierA1/V03/PreviewCalm50/"),
             ("calm30", "/Game/Character/CourierA1/V03/PreviewCalm30/")]
# Override: WP_GAIT_SETS="label=/Game/path/;label2=/Game/path2/" (ExecCmds runs in the editor's own environment).
if os.environ.get("WP_GAIT_SETS"):
    GAIT_SETS = [tuple(part.split("=", 1)) for part in os.environ["WP_GAIT_SETS"].split(";") if "=" in part]
GAITS = ["Waddle_F", "Scurry_F"]
VIEWS = [("front", 0.0), ("side", 90.0)]
# Overrides: WP_GAITS="Idle,Waddle_F" (clip names after AN_A1_), WP_GAIT_VIEWS="front" (front and/or side).
if os.environ.get("WP_GAITS"):
    GAITS = [g for g in os.environ["WP_GAITS"].split(",") if g]
if os.environ.get("WP_GAIT_VIEWS"):
    VIEWS = [v for v in VIEWS if v[0] in os.environ["WP_GAIT_VIEWS"].split(",")]


def log(message):
    unreal.log("[GaitFrames] {}".format(message))


os.makedirs(OUT_DIR, exist_ok=True)
level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
editor_subsystem = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
level_subsystem.new_level("/Temp/GaitFrames_{}".format(int(_time.time())))
mesh = unreal.EditorAssetLibrary.load_asset(MESH)


def spawn(cls, location, rotation=None, label=None):
    actor = actor_subsystem.spawn_actor_from_class(cls, location, rotation or unreal.Rotator(roll=0, pitch=0, yaw=0))
    if label:
        actor.set_actor_label(label)
    return actor


character = spawn(unreal.SkeletalMeshActor, unreal.Vector(0, 0, 0), label="GaitCourier")
character.skeletal_mesh_component.set_skeletal_mesh_asset(mesh)
floor = spawn(unreal.StaticMeshActor, unreal.Vector(0, 0, -1))
floor.static_mesh_component.set_static_mesh(unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Plane"))
floor.set_actor_scale3d(unreal.Vector(8, 8, 1))
key = spawn(unreal.DirectionalLight, unreal.Vector(0, 0, 400), unreal.Rotator(roll=0, pitch=-40, yaw=-140))
key.light_component.set_intensity(6.0)
fill = spawn(unreal.DirectionalLight, unreal.Vector(0, 0, 400), unreal.Rotator(roll=0, pitch=-20, yaw=60))
fill.light_component.set_intensity(2.5)
spawn(unreal.SceneCapture2D, unreal.Vector(400, 0, 80), label="GaitCapture")

# Every shot: (file name, clip, time, camera yaw). A warm-up shot first (the first capture comes out dark).
SHOTS = []
for label, folder in GAIT_SETS:
    for gait in GAITS:
        anim = unreal.EditorAssetLibrary.load_asset(folder + "AN_A1_" + gait)
        if anim is None:
            log("missing {}{}".format(folder, gait))
            continue
        frames = int(round(unreal.AnimationLibrary.get_sequence_length(anim) * FPS))
        for view, yaw in VIEWS:
            for index in range(frames):
                SHOTS.append(("{}_{}_{}_{:02d}".format(label, gait, view, index), anim, index / FPS, yaw))
SHOTS.insert(0, ("warmup", SHOTS[0][1], 0.0, 0.0))
log("{} shots".format(len(SHOTS)))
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
            pie["character"] = find_by_label(world, "GaitCourier")
            pie["capture"] = find_by_label(world, "GaitCapture")
            pie["character"].skeletal_mesh_component.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
            capture = pie["capture"].capture_component2d
            target = unreal.RenderingLibrary.create_render_target2d(world, 480, 560, unreal.TextureRenderTargetFormat.RTF_RGBA8)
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
            component.set_animation(anim)
            component.play(False)
            component.set_play_rate(0.0)
            component.set_position(time, False)
            distance = 330.0
            radians = math.radians(yaw)
            pie["capture"].set_actor_location(unreal.Vector(math.cos(radians) * distance, math.sin(radians) * distance, 80.0), False, False)
            pie["capture"].set_actor_rotation(unreal.Rotator(roll=0, pitch=-4, yaw=yaw + 180.0), False)
        state["wait"] += 1
        if state["wait"] < 4:
            return
        pie["capture"].capture_component2d.capture_scene()
        unreal.RenderingLibrary.export_render_target(pie["world"], pie["target"], OUT_DIR, name + ".png")
        state["shot"] += 1
        state["wait"] = 0
    except Exception as error:  # noqa: BLE001
        log("ERROR {}".format(error))
        finish()


state["handle"] = unreal.register_slate_post_tick_callback(tick)
