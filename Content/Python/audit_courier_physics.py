"""Read-only: ragdoll bodies of couriers A1, B, C, D: per bone the shapes (sphere / capsule / box) and sizes, beside the
mesh's bounds. Ends with [CourierPhysAudit] DONE."""
import unreal

PAS = {
    "A1": "/Game/Character/CourierA1/V03/PA_Courier_A1",
    "B": "/Game/Character/CourierB/PA_Courier_B",
    "C": "/Game/Character/CourierC/PA_Courier_C",
    "D": "/Game/Character/CourierD/PA_Courier_D",
}


def log(m):
    print("[CourierPhysAudit] {}".format(m))


for key, path in PAS.items():
    pa = unreal.load_asset(path)
    if not pa:
        log("{} missing".format(key))
        continue
    for b in [b for b in unreal.ObjectIterator(unreal.BodySetup) if b.get_outer() == pa]:
        geom = b.get_editor_property("agg_geom")
        parts = []
        for s in geom.get_editor_property("sphyl_elems"):
            c = s.get_editor_property("center")
            parts.append("capsule r{:.1f} len{:.1f} at({:.0f},{:.0f},{:.0f})".format(
                s.get_editor_property("radius"), s.get_editor_property("length"), c.x, c.y, c.z))
        for s in geom.get_editor_property("sphere_elems"):
            parts.append("sphere r{:.1f}".format(s.get_editor_property("radius")))
        for s in geom.get_editor_property("box_elems"):
            parts.append("box {:.0f}x{:.0f}x{:.0f}".format(s.get_editor_property("x"), s.get_editor_property("y"), s.get_editor_property("z")))
        log("{} {:<11} {}".format(key, str(b.get_editor_property("bone_name")), "; ".join(parts)))
MESHES = {"A1": "/Game/Character/CourierA1/V03/SK_Courier_A1", "B": "/Game/Character/CourierB/SK_Courier_B",
          "C": "/Game/Character/CourierC/SK_Courier_C", "D": "/Game/Character/CourierD/SK_Courier_D"}
for key, path in MESHES.items():
    mesh = unreal.load_asset(path)
    pose = unreal.AnimPoseExtensions.get_reference_pose(mesh.get_editor_property("skeleton"))
    parts = []
    for bone in ("pelvis", "chest", "head", "upperarm_L", "forearm_L", "hand_L"):
        t = unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD)
        p = t.translation
        parts.append("{} ({:.1f},{:.1f},{:.1f})".format(bone, p.x, p.y, p.z))
    b = mesh.get_bounds()
    log("{} bones {} | bounds origin ({:.0f},{:.0f},{:.0f}) extent ({:.0f},{:.0f},{:.0f})".format(
        key, "; ".join(parts), b.origin.x, b.origin.y, b.origin.z, b.box_extent.x, b.box_extent.y, b.box_extent.z))
cdo = unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class("/Game/Character/BP_DeliveryCharacter"))
for comp in cdo.get_components_by_class(unreal.CameraComponent):
    log("camera {} rel {} parent {}".format(comp.get_name(), comp.get_editor_property("relative_location"),
                                            comp.get_attach_parent().get_name() if comp.get_attach_parent() else None))
mesh_comp = cdo.get_editor_property("mesh")
log("mesh rel {}".format(mesh_comp.get_editor_property("relative_location")))
log("DONE")
