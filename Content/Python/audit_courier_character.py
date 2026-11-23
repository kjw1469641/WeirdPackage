"""Read-only: what is inside Content/Character/CourierA1 (mesh, skeleton, animations, materials)."""
import unreal

ROOTS = ("/Game/Character/CourierA1", "/Game/Character/CourierA1/V03")


def log(message):
    print("[CourierAudit] {}".format(message))


def audit_mesh(path):
    mesh = unreal.EditorAssetLibrary.load_asset(path)
    if not mesh:
        return
    skeleton = mesh.get_editor_property("skeleton")
    bounds = mesh.get_bounds()
    log("MESH {} skeleton={} bounds_origin={} extent={}".format(
        path, skeleton.get_path_name() if skeleton else None, bounds.origin, bounds.box_extent))
    try:
        lods = unreal.SkeletalMeshEditorSubsystem and unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
        log("  lods={} verts(LOD0)={}".format(lods.get_lod_count(mesh), lods.get_num_verts(mesh, 0)))
    except Exception as error:  # noqa: BLE001
        log("  lod info unavailable: {}".format(error))
    for index, material in enumerate(mesh.get_editor_property("materials")):
        mi = material.get_editor_property("material_interface")
        log("  slot {} {} -> {}".format(index, material.get_editor_property("material_slot_name"),
                                        mi.get_path_name() if mi else None))
    physics = mesh.get_editor_property("physics_asset")
    log("  physics_asset={}".format(physics.get_path_name() if physics else None))
    if skeleton:
        names = [str(n) for n in unreal.SkeletalMeshEditorSubsystem.get_bone_names(mesh)] if hasattr(unreal.SkeletalMeshEditorSubsystem, "get_bone_names") else []
        if not names:
            try:
                names = [str(n) for n in mesh.get_editor_property("ref_skeleton").get_editor_property("raw_ref_bone_info")]
            except Exception:  # noqa: BLE001
                names = []
        log("  bones={} {}".format(len(names), ", ".join(names[:80])))


def audit_anim(path):
    anim = unreal.EditorAssetLibrary.load_asset(path)
    if not anim:
        return
    skeleton = anim.get_editor_property("skeleton")
    lib = unreal.AnimationLibrary
    length = anim.get_editor_property("sequence_length") if hasattr(anim, "sequence_length") else lib.get_sequence_length(anim)
    frames = lib.get_num_frames(anim)
    rate = round(frames / length, 2) if length > 0 else 0
    root_motion = anim.get_editor_property("enable_root_motion")
    tracks = lib.get_animation_track_names(anim)
    log("ANIM {} skeleton={} length={:.3f}s frames={} rate={} root_motion={} tracks={}".format(
        path, skeleton.get_path_name() if skeleton else None, length, frames, rate, root_motion, len(tracks)))
    # How far the root and pelvis move over the clip (in place vs. moving walk).
    for bone in [str(t) for t in tracks][:3]:
        try:
            first = lib.get_bone_pose_for_frame(anim, bone, 0, True)
            last = lib.get_bone_pose_for_frame(anim, bone, max(frames - 1, 0), True)
            log("  track {} first={} last={}".format(bone, first.translation, last.translation))
        except Exception as error:  # noqa: BLE001
            log("  track {} pose unavailable: {}".format(bone, error))


def main():
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    for root in ROOTS:
        for data in registry.get_assets_by_path(root, recursive=False):
            cls = str(data.asset_class_path.asset_name)
            path = "{}.{}".format(data.package_name, data.asset_name)
            if cls == "SkeletalMesh":
                audit_mesh(path)
            elif cls == "AnimSequence":
                audit_anim(path)
            else:
                log("ASSET {} {}".format(cls, path))
    log("DONE")


main()
