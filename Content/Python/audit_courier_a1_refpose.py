"""Read-only: CourierA1 V03 mesh facts before replacing its mesh (2026-12-20 low-poly A).
Prints the skeleton's reference pose (world positions of every bone, cm), the mesh's material slots, physics asset,
vertex count of LOD0, bounds and other assets that point at the mesh. Ends with [A1Ref] SUCCESS."""
import unreal

BODY = "/Game/Character/CourierA1/V03/SK_Courier_A1"
FP = "/Game/Character/CourierA1/V03/FP/SK_Courier_A1_FPArms"
EAL = unreal.EditorAssetLibrary


def log(m):
    print("[A1Ref] {}".format(m))


def describe(path):
    mesh = EAL.load_asset(path)
    sk = mesh.get_editor_property("skeleton")
    log("{} skeleton {}".format(path, sk.get_path_name()))
    for s in mesh.get_editor_property("materials"):
        mi = s.get_editor_property("material_interface")
        log("  slot {} -> {}".format(s.get_editor_property("material_slot_name"), mi.get_path_name() if mi else None))
    pa = mesh.get_editor_property("physics_asset")
    log("  physics {}".format(pa.get_path_name() if pa else None))
    b = mesh.get_bounds()
    log("  bounds origin {} extent {}".format(b.origin, b.box_extent))
    try:
        log("  lod0 verts {}".format(unreal.SkeletalMeshEditorSubsystem.get_num_verts(mesh, 0)))
    except Exception as e:
        log("  verts ? {}".format(e))
    for p in ("post_process_anim_blueprint", "shadow_physics_asset", "lod_settings", "default_animating_rig"):
        try:
            log("  {} {}".format(p, mesh.get_editor_property(p)))
        except Exception:
            pass
    refs = EAL.find_package_referencers_for_asset(path, False)
    log("  referenced by {}".format(list(refs)))
    return mesh, sk


mesh, sk = describe(BODY)
describe(FP)
pose = unreal.AnimPoseExtensions.get_reference_pose(sk)
for n in unreal.AnimPoseExtensions.get_bone_names(pose):
    t = unreal.AnimPoseExtensions.get_bone_pose(pose, n, unreal.AnimPoseSpaces.WORLD)
    loc = t.translation
    log("bone {} {:.2f} {:.2f} {:.2f}".format(n, loc.x, loc.y, loc.z))
log("SUCCESS")
