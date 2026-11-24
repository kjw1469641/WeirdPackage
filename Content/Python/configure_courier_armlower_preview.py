"""Preview only: copies of the idle, walk and run clips with the upper arms turned toward the body by ARM_LOWER degrees,
the same turn the anim graph's IdleArmLower adds in game (component-space rotation about the forward axis), so it can be
compared on walking and running too before the game applies it there (진우 2026-11-24: "0도랑 -6도 … 걷기 달리기 들기 idle").

Env: WP_ARM_LOWER (degrees toward the body; the game's -6 means 6 here), WP_ARM_OUT (folder). The game's own clips are
not touched. Ends with [ArmLowerPreview] SUCCESS."""
import os
import unreal
import courier_anim_lib as lib

ARM_LOWER = float(os.environ.get("WP_ARM_LOWER", "6"))
OUT = os.environ.get("WP_ARM_OUT", "/Game/Character/CourierA1/V03/PreviewArm6/")
SOURCES = (("/Game/Character/CourierA1/V03/AN_A1_Idle_Bent", "AN_A1_Idle"),
           ("/Game/Character/CourierA1/V03/Preview/AN_A1_Waddle_F", "AN_A1_Waddle_F"),
           ("/Game/Character/CourierA1/V03/Preview/AN_A1_Scurry_F", "AN_A1_Scurry_F"))


def log(message):
    print("[ArmLowerPreview] {}".format(message))


FPS = 60


def read_local_60(anim):
    """Local poses every 1/60 s over the whole clip (lib.read_local counts at the 30 fps sampling rate and halved the
    60-key walk and run clips)."""
    options = unreal.AnimPoseEvaluationOptions()
    count = int(round(unreal.AnimationLibrary.get_sequence_length(anim) * FPS)) + 1
    frames = []
    for index in range(count):
        pose = unreal.AnimPoseExtensions.get_anim_pose_at_time(anim, index / float(FPS), options)
        local = {}
        for bone in lib.ORDER:
            t = unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.LOCAL)
            r = t.rotation
            local[bone] = ((t.translation.x, t.translation.y, t.translation.z), (r.x, r.y, r.z, r.w))
        frames.append(local)
    return frames


def write_60(dst, frames):
    anim = unreal.EditorAssetLibrary.load_asset(dst)
    controller = anim.get_editor_property("controller")
    controller.open_bracket(unreal.Text("Arm lower preview"), True)
    controller.set_frame_rate(unreal.FrameRate(FPS, 1), True)
    controller.set_number_of_frames(unreal.FrameNumber(len(frames) - 1), True)
    for bone in lib.ORDER:
        positions = [unreal.Vector(*f[bone][0]) for f in frames]
        rotations = [unreal.Quat(*f[bone][1]) for f in frames]
        scales = [unreal.Vector(lib.RIG_SCALE, lib.RIG_SCALE, lib.RIG_SCALE) if bone == "A1_Rig" else unreal.Vector(1, 1, 1) for _ in frames]
        if not controller.set_bone_track_keys(bone, positions, rotations, scales, True):
            raise RuntimeError("set_bone_track_keys failed for {} on {}".format(bone, dst))
    controller.close_bracket(True)
    unreal.EditorAssetLibrary.save_asset(dst, only_if_is_dirty=False)


def main():
    unreal.EditorAssetLibrary.make_directory(OUT)
    for src, name in SOURCES:
        anim = unreal.EditorAssetLibrary.load_asset(src)
        frames = read_local_60(anim)
        length = unreal.AnimationLibrary.get_sequence_length(anim)
        for pose in frames:
            # A down-pointing left arm swings out with +X, the right arm with -X (courier_anim_lib): toward the body is
            # -X on the left, +X on the right.
            lib.rotate_component(pose, "upperarm_L", "X", -ARM_LOWER)
            lib.rotate_component(pose, "upperarm_R", "X", ARM_LOWER)
        dst = OUT + name
        if unreal.EditorAssetLibrary.does_asset_exist(dst):
            unreal.EditorAssetLibrary.delete_asset(dst)
        # Duplicate the source itself so the copy keeps its frame rate and length.
        if not unreal.EditorAssetLibrary.duplicate_asset(src, dst):
            raise RuntimeError("could not copy {}".format(src))
        write_60(dst, frames)
        copy_length = unreal.AnimationLibrary.get_sequence_length(unreal.EditorAssetLibrary.load_asset(dst))
        profile = lib.load_body_profile()
        worst = max(max(lib.arm_penetration(f, profile, side)[0] for side in ("L", "R")) for f in frames)
        log("{} -> {} keys={} length {:.3f}s (source {:.3f}s), upper arm into body at worst {:.1f} cm".format(
            src.split("/")[-1], dst, len(frames), copy_length, length, worst))
        if abs(copy_length - length) > 0.02:
            raise RuntimeError("length changed for {}".format(src))
    log("SUCCESS")


main()
