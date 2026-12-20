"""Read-only: every ragdoll capsule of couriers A1, B, C, D in mesh component space (cm): bone, radius, the two
segment ends, from the reference pose. For checking whether the bodies hold the mesh (a body thinner than the mesh lets
the mesh sink into the floor). Ends with [CourierPhysDetail] DONE."""
import unreal

SETS = {
    "A1": ("/Game/Character/CourierA1/V03/SK_Courier_A1", "/Game/Character/CourierA1/V03/PA_Courier_A1"),
    "B": ("/Game/Character/CourierB/SK_Courier_B", "/Game/Character/CourierB/PA_Courier_B"),
    "C": ("/Game/Character/CourierC/SK_Courier_C", "/Game/Character/CourierC/PA_Courier_C"),
    "D": ("/Game/Character/CourierD/SK_Courier_D", "/Game/Character/CourierD/PA_Courier_D"),
}


def log(m):
    print("[CourierPhysDetail] {}".format(m))


for key, (mesh_path, pa_path) in SETS.items():
    mesh = unreal.load_asset(mesh_path)
    pa = unreal.load_asset(pa_path)
    pose = unreal.AnimPoseExtensions.get_reference_pose(mesh.get_editor_property("skeleton"))
    for b in [b for b in unreal.ObjectIterator(unreal.BodySetup) if b.get_outer() == pa]:
        bone = str(b.get_editor_property("bone_name"))
        t = unreal.AnimPoseExtensions.get_bone_pose(pose, bone, unreal.AnimPoseSpaces.WORLD)
        geom = b.get_editor_property("agg_geom")
        for s in geom.get_editor_property("sphyl_elems"):
            c = s.get_editor_property("center")
            r = s.get_editor_property("rotation")
            half = s.get_editor_property("length") * 0.5
            local = unreal.Transform(location=c, rotation=r)
            axis = local.transform_direction(unreal.Vector(0, 0, half))
            ends = [t.transform_location(c + axis), t.transform_location(c - axis)]
            sc = t.scale3d
            log("{} {:<11} r={:.2f}cm (raw {:.4f}, bone scale {:.2f}) end1=({:.1f},{:.1f},{:.1f}) end2=({:.1f},{:.1f},{:.1f})".format(
                key, bone, s.get_editor_property("radius") * sc.x, s.get_editor_property("radius"), sc.x,
                ends[0].x, ends[0].y, ends[0].z, ends[1].x, ends[1].y, ends[1].z))
log("DONE")
