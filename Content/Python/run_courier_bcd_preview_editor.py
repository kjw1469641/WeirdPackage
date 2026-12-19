"""Editor-run (not a commandlet): renders couriers B, C, D side by side in Unreal to check the import (size, facing,
materials, animation). Saves nothing in the project.

Run: UnrealEditor.exe <uproject> -ExecCmds="py <this>" -unattended -RenderOffscreen
Output: E:/unreal/.wp-claude/scratch/ue_preview/*.png
"""
import math
import os
import time as _time
import unreal

OUT_DIR = "E:/unreal/.wp-claude/scratch/ue_preview"
COURIERS = ["B", "C", "D"]
SPACING = 160.0
EAL = unreal.EditorAssetLibrary


def log(message):
    unreal.log("[CourierBCDPreview] {}".format(message))


os.makedirs(OUT_DIR, exist_ok=True)
level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
editor_subsystem = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
level_subsystem.new_level("/Temp/CourierBCDPreview_{}".format(int(_time.time())))

meshes = {x: EAL.load_asset("/Game/Character/Courier{0}/SK_Courier_{0}".format(x)) for x in COURIERS}


CLIPS = ["Idle", "Walk_F", "Run_F", "Throw", "CarryPose", "Jump", "Downed"]
ANIMS = {(x, c): EAL.load_asset("/Game/Character/Courier{0}/Anims/AN_{0}_{1}".format(x, c)) for x in COURIERS for c in CLIPS}   # loaded before Simulate (loads during it return None)
log("anims loaded {}".format(sum(1 for a in ANIMS.values() if a)))


def anim(x, clip):
    return ANIMS.get((x, clip)) if clip else None


def spawn(cls, location, rotation=None, label=None):
    actor = actor_subsystem.spawn_actor_from_class(cls, location, rotation or unreal.Rotator(roll=0, pitch=0, yaw=0))
    if label:
        actor.set_actor_label(label)
    return actor


for i, x in enumerate(COURIERS):
    a = spawn(unreal.SkeletalMeshActor, unreal.Vector(0, (i - 1) * SPACING, 0), label="Courier" + x)
    a.skeletal_mesh_component.set_skeletal_mesh_asset(meshes[x])
floor = spawn(unreal.StaticMeshActor, unreal.Vector(0, 0, -1))
floor.static_mesh_component.set_static_mesh(EAL.load_asset("/Engine/BasicShapes/Plane"))
floor.set_actor_scale3d(unreal.Vector(12, 12, 1))
key = spawn(unreal.DirectionalLight, unreal.Vector(0, 0, 400), unreal.Rotator(roll=0, pitch=-40, yaw=-140))
key.light_component.set_intensity(6.0)
fill = spawn(unreal.DirectionalLight, unreal.Vector(0, 0, 400), unreal.Rotator(roll=0, pitch=-20, yaw=60))
fill.light_component.set_intensity(2.5)
spawn(unreal.SkyLight, unreal.Vector(0, 0, 300)).light_component.set_intensity(1.0)
spawn(unreal.SceneCapture2D, unreal.Vector(700, 0, 95), label="PreviewCapture")

# (name, clip or None (= T-pose rest), time, camera yaw; 0 = in front, +X)
SHOTS = [("00_warmup", "Idle", 0.0, 0), ("01_tpose_front", None, 0.0, 0), ("02_idle_front", "Idle", 0.0, 0),
         ("03_idle_34", "Idle", 0.0, 35), ("04_idle_side", "Idle", 0.0, 90), ("05_idle_back", "Idle", 0.0, 180),
         ("06_walk", "Walk_F", 0.15, 35), ("07_run", "Run_F", 0.1, 35), ("08_throw", "Throw", 0.2, 35),
         ("09_carry", "CarryPose", 0.0, 35), ("10_jump", "Jump", 0.3, 35), ("11_downed", "Downed", 0.5, 35)]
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
            pie["chars"] = {x: find_by_label(world, "Courier" + x) for x in COURIERS}
            pie["capture"] = find_by_label(world, "PreviewCapture")
            for c in pie["chars"].values():
                comp = c.skeletal_mesh_component
                comp.set_editor_property("visibility_based_anim_tick_option",
                                         unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES)
                comp.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
            capture = pie["capture"].capture_component2d
            target = unreal.RenderingLibrary.create_render_target2d(world, 1500, 900, unreal.TextureRenderTargetFormat.RTF_RGBA8)
            capture.set_editor_property("texture_target", target)
            capture.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
            capture.set_editor_property("capture_every_frame", True)
            capture.set_editor_property("fov_angle", 45.0)
            pie["target"] = target
            state["phase"] = "shots"
            state["wait"] = 0
            return
        if state["shot"] >= len(SHOTS):
            finish()
            return
        name, clip, time, yaw = SHOTS[state["shot"]]
        if state["wait"] == 0:
            for x, c in pie["chars"].items():
                comp = c.skeletal_mesh_component
                comp.set_skeletal_mesh_asset(meshes[x])
                comp.set_animation_mode(unreal.AnimationMode.ANIMATION_SINGLE_NODE)
                a = anim(x, clip)
                if a:
                    comp.set_animation(a)
                    comp.play(False)
                    comp.set_play_rate(0.0)
                    comp.set_position(time, False)
                else:
                    comp.stop()
                    comp.set_animation(None)
            distance = 620.0
            radians = math.radians(yaw)
            pie["capture"].set_actor_location(unreal.Vector(math.cos(radians) * distance, math.sin(radians) * distance, 100.0), False, False)
            pie["capture"].set_actor_rotation(unreal.Rotator(roll=0, pitch=-4, yaw=yaw + 180.0), False)
        state["wait"] += 1
        if state["wait"] < 8:
            return
        if state["wait"] == 8:                                   # capture, then let the render thread finish it
            for x, c in pie["chars"].items():
                comp = c.skeletal_mesh_component
                hand = comp.get_socket_location("hand_l")
                inst = comp.get_anim_instance()
                asset = inst.get_animation_asset() if inst and hasattr(inst, "get_animation_asset") else None
                a_ = anim(x, clip)
                log("{} {} asset {} pos {:.2f} hand_l {:.1f} {:.1f} {:.1f} can_play {} anim_skel {} mesh_skel {}".format(
                    name, x, asset.get_name() if asset else None, comp.get_position(), hand.x, hand.y, hand.z,
                    a_ is not None and a_.get_editor_property("skeleton") == meshes[x].get_editor_property("skeleton"),
                    a_.get_editor_property("skeleton").get_path_name() if a_ else None, meshes[x].get_editor_property("skeleton").get_path_name()))
            pie["capture"].capture_component2d.capture_scene()
            return
        if state["wait"] < 40:
            return
        unreal.RenderingLibrary.export_render_target(pie["world"], pie["target"], OUT_DIR, name + ".png")
        log("saved {}".format(name))
        state["shot"] += 1
        state["wait"] = 0
    except Exception as error:  # noqa: BLE001
        log("ERROR {}".format(error))
        finish()


state["handle"] = unreal.register_slate_post_tick_callback(tick)
