"""Creates the CourierA1 ragdoll physics asset (capsules per bone, limited constraints) and assigns it to
SK_Courier_A1 (V03). Stumbles use it (AWeirdPackageCharacter::StartCourierRagdoll). Needs the C++ helper
UCourierEditorTools (the engine default MinBoneSize of 20 keeps only two bodies on this metre-unit rig).
Ends with [CourierPhys] SUCCESS."""
import unreal

MESH = "/Game/Character/CourierA1/V03/SK_Courier_A1"
ASSET = "/Game/Character/CourierA1/V03/PA_Courier_A1"
WANTED = {"pelvis", "spine", "chest", "head", "upperarm_L", "forearm_L", "upperarm_R", "forearm_R",
          "thigh_L", "calf_L", "thigh_R", "calf_R"}


def log(message):
    print("[CourierPhys] {}".format(message))


def bodies_of(pa):
    return [b for b in unreal.ObjectIterator(unreal.BodySetup) if b.get_outer() == pa]


def main():
    sk = unreal.load_asset(MESH)
    best = None
    for size in (0.05, 0.02, 0.01, 0.005):
        pa = unreal.CourierEditorTools.create_ragdoll_physics_asset(sk, ASSET, size)
        if not pa:
            log("create failed at min bone size {}".format(size))
            continue
        names = sorted(str(b.get_editor_property("bone_name")) for b in bodies_of(pa))
        missing = sorted(WANTED - set(names))
        log("min_bone_size={} bodies={} {} missing={}".format(size, len(names), names, missing))
        best = pa
        if not missing:
            break
    sk = unreal.load_asset(MESH)
    pa = sk.get_editor_property("physics_asset")
    if not best or not pa or pa.get_path_name() != best.get_path_name():
        log("FAILED: physics asset not assigned to the mesh, nothing saved")
        return
    names = set(str(b.get_editor_property("bone_name")) for b in bodies_of(pa))
    if not {"pelvis", "chest", "head", "thigh_L", "thigh_R"} <= names:
        log("FAILED: core bodies missing, nothing saved")
        return
    # The body on the first bone that keeps the limp body drawn where it lies (2026-12-20).
    import configure_courier_ragdoll_root_anchor as anchor
    if not anchor.add(sk, pa):
        log("FAILED: root anchor, nothing saved")
        return
    unreal.EditorAssetLibrary.save_loaded_asset(pa, False)
    unreal.EditorAssetLibrary.save_loaded_asset(sk, False)
    log("SUCCESS")


main()
