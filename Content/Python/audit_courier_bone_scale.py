"""Read-only: the first bones of couriers A1, B, C, D (reference pose): local and mesh-space translation and scale.
Bones scaled 100 (metre rigs) put the ragdoll's rendered bones off their physics bodies (2026-12-20).
Ends with [BoneScale] DONE."""
import unreal

MESHES = {"A1": "/Game/Character/CourierA1/V03/SK_Courier_A1", "B": "/Game/Character/CourierB/SK_Courier_B",
          "C": "/Game/Character/CourierC/SK_Courier_C", "D": "/Game/Character/CourierD/SK_Courier_D"}
for key, path in MESHES.items():
    mesh = unreal.load_asset(path)
    skel = mesh.get_editor_property("skeleton")
    pose = unreal.AnimPoseExtensions.get_reference_pose(skel)
    names = unreal.AnimPoseExtensions.get_bone_names(pose)
    for n in list(names)[:6]:
        l = unreal.AnimPoseExtensions.get_bone_pose(pose, n, unreal.AnimPoseSpaces.LOCAL)
        w = unreal.AnimPoseExtensions.get_bone_pose(pose, n, unreal.AnimPoseSpaces.WORLD)
        print("[BoneScale] {} {:<10} local t=({:.3f},{:.3f},{:.3f}) s=({:.2f},{:.2f},{:.2f}) r={} | mesh t=({:.1f},{:.1f},{:.1f}) s={:.2f}".format(
            key, str(n), l.translation.x, l.translation.y, l.translation.z, l.scale3d.x, l.scale3d.y, l.scale3d.z,
            l.rotation.rotator(), w.translation.x, w.translation.y, w.translation.z, w.scale3d.x))
print("[BoneScale] DONE")
