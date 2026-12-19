"""Commandlet (read-only): why do the imported B/C/D clips not move the meshes? Prints each skeleton's bones and one
clip's skeleton, track names and a sampled bone transform. Ends with [AuditBCD] DONE."""
import unreal

EAL = unreal.EditorAssetLibrary


def log(m):
    print("[AuditBCD] {}".format(m))


for x in ("D",):
    mesh = EAL.load_asset("/Game/Character/Courier{0}/SK_Courier_{0}".format(x))
    sk = mesh.get_editor_property("skeleton")
    log("{} mesh skeleton {}".format(x, sk.get_path_name()))
    for clip in ("Idle", "Run_F"):
        a = EAL.load_asset("/Game/Character/Courier{0}/Anims/AN_{0}_{1}".format(x, clip))
        log("{} {} skeleton {} len {:.3f} frames {}".format(x, clip, a.get_editor_property("skeleton").get_path_name(),
                                                         unreal.AnimationLibrary.get_sequence_length(a),
                                                         unreal.AnimationLibrary.get_num_frames(a)))
        names = unreal.AnimationLibrary.get_animation_track_names(a)
        log("  tracks {} {}".format(len(names), [str(n) for n in names][:30]))
        for bone in ("root", "upperarm_L", "thigh_L"):
            try:
                t0 = unreal.AnimationLibrary.get_bone_pose_for_frame(a, bone, 0, True)
                t5 = unreal.AnimationLibrary.get_bone_pose_for_frame(a, bone, 5, True)
                log("  {} f0 {} f5 {}".format(bone, t0.rotation, t5.rotation))
            except Exception as e:  # noqa: BLE001
                log("  {} pose error {}".format(bone, e))
log("DONE")
