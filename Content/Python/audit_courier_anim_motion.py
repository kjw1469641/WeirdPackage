"""Read-only: bone list and component-space motion of CourierA1 animations (feet, hands, pelvis)."""
import unreal

ANIMS = ("/Game/Character/CourierA1/V03/AN_A1_Idle", "/Game/Character/CourierA1/V03/AN_A1_Walk")


def log(message):
    print("[CourierMotion] {}".format(message))


def main():
    options = unreal.AnimPoseEvaluationOptions()
    for path in ANIMS:
        anim = unreal.EditorAssetLibrary.load_asset(path)
        frames = unreal.AnimationLibrary.get_num_frames(anim)
        pose0 = unreal.AnimPoseExtensions.get_anim_pose_at_frame(anim, 0, options)
        bones = [str(b) for b in unreal.AnimPoseExtensions.get_bone_names(pose0)]
        log("ANIM {} frames={} bones={}".format(path, frames, len(bones)))
        log("  bones: {}".format(", ".join(bones)))
        for bone in bones:
            parent = unreal.AnimPoseExtensions.get_parent_bone_name(pose0, bone) if hasattr(unreal.AnimPoseExtensions, "get_parent_bone_name") else ""
            ref = unreal.AnimPoseExtensions.get_ref_bone_pose(pose0, bone, unreal.AnimPoseSpaces.WORLD)
            t = ref.translation
            log("  ref {} parent={} at=({:.1f},{:.1f},{:.1f})".format(bone, parent, t.x, t.y, t.z))
        watch = [b for b in bones if any(k in b.lower() for k in ("foot", "toe", "hand", "pelvis", "spine", "head", "calf", "shin"))]
        for bone in watch:
            xs, ys, zs = [], [], []
            for frame in range(frames):
                pose = unreal.AnimPoseExtensions.get_anim_pose_at_frame(anim, frame, options)
                t = unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD).translation
                xs.append(t.x)
                ys.append(t.y)
                zs.append(t.z)
            log("  motion {} x[{:.1f},{:.1f}] y[{:.1f},{:.1f}] z[{:.1f},{:.1f}] range=({:.1f},{:.1f},{:.1f})".format(
                bone, min(xs), max(xs), min(ys), max(ys), min(zs), max(zs),
                max(xs) - min(xs), max(ys) - min(ys), max(zs) - min(zs)))
            if "foot" in bone.lower():
                log("  {} per-frame x: {}".format(bone, " ".join("{:.0f}".format(v) for v in xs)))
                log("  {} per-frame z: {}".format(bone, " ".join("{:.0f}".format(v) for v in zs)))
    log("DONE")


main()
