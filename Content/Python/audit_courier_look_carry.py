"""Read-only: carry numbers of every courier look (2026-12-21, C's hands 31 cm off the box grips).
Prints each look's data asset carry fields, its body mesh, the character BP's mesh scale and the reference-pose
positions (cm, mesh space) of the arm bones, with the shoulder-to-wrist length. Ends with [LookCarryAudit] SUCCESS."""
import unreal

EAL = unreal.EditorAssetLibrary
FIELDS = ("shoulder_position", "carry_reach", "carry_reach_pivot_forward", "max_arm_stretch", "first_person_arm_stretch")
KEYS = ("clav", "shoulder", "upperarm", "lowerarm", "forearm", "hand", "pelvis", "spine", "neck", "head")


def log(m):
    print("[LookCarryAudit] {}".format(m))


def bones(mesh):
    sk = mesh.get_editor_property("skeleton")
    pose = unreal.AnimPoseExtensions.get_reference_pose(sk)
    out = {}
    for n in unreal.AnimPoseExtensions.get_bone_names(pose):
        name = str(n)
        if any(k in name.lower() for k in KEYS):
            out[name] = unreal.AnimPoseExtensions.get_bone_pose(pose, n, unreal.AnimPoseSpaces.WORLD).translation
    return out


def main():
    bp = unreal.EditorAssetLibrary.load_blueprint_class("/Game/Character/BP_DeliveryCharacter")
    cdo = unreal.get_default_object(bp) if bp else None
    if cdo:
        for f in ("carry_reach", "carry_shoulder_offset", "carry_reach_pivot_forward", "carry_reach_pivot_up",
                  "carry_reach_pivot_forward_high", "held_package_body_clearance", "hand_surface_offset"):
            try:
                log("BP {} = {}".format(f, cdo.get_editor_property(f)))
            except Exception as e:
                log("BP {} ? {}".format(f, e))
        mesh_comp = cdo.get_editor_property("mesh")
        log("BP mesh scale {} loc {}".format(mesh_comp.get_editor_property("relative_scale3d"),
                                             mesh_comp.get_editor_property("relative_location")))
        try:
            looks = cdo.get_editor_property("courier_looks")
            log("BP looks {}".format([l.get_path_name() if l else None for l in looks]))
        except Exception as e:
            log("BP looks ? {}".format(e))
    for asset in EAL.list_assets("/Game/Character/CourierLooks", recursive=False):
        da = EAL.load_asset(asset)
        if not isinstance(da, unreal.CourierLookDefinition):
            continue
        log("== {}".format(da.get_name()))
        for f in FIELDS:
            log("  {} = {}".format(f, da.get_editor_property(f)))
        mesh = da.get_editor_property("mesh")
        log("  mesh {}".format(mesh.get_path_name() if mesh else None))
        if not mesh:
            continue
        b = bones(mesh)
        for name, t in b.items():
            log("  bone {} {:.1f} {:.1f} {:.1f}".format(name, t.x, t.y, t.z))
        up = next((n for n in b if n.lower().startswith("upperarm") and n.lower().endswith("l")), None)
        lo = next((n for n in b if n.lower().startswith("lowerarm") and n.lower().endswith("l")), None)
        hd = next((n for n in b if n.lower() == "hand_l"), None)
        if up and lo and hd:
            ua = (b[lo] - b[up]).length()
            la = (b[hd] - b[lo]).length()
            log("  arm upper {:.1f} lower {:.1f} total {:.1f}".format(ua, la, ua + la))
    log("SUCCESS")


main()
