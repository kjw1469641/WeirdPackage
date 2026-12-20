"""Couriers A1, B, C, D: a small collision-free body on the first bone, locked to the pelvis
(UCourierEditorTools.AddRagdollRootAnchor). The rigs carry a 100x scale on their first bone, and without a body there the
engine drew the ragdoll a pelvis height off its physics bodies: sunk into the floor while lying and getting up
(2026-12-20). configure_courier_bcd_physics.py and configure_courier_physics_asset.py call add() after making the asset.
Commandlet or editor; env COURIERS=A1,B,C,D. Saves only when every asset checks out; ends with [RootAnchor] SUCCESS."""
import os
import unreal

SETS = {
    "A1": ("/Game/Character/CourierA1/V03/SK_Courier_A1", "/Game/Character/CourierA1/V03/PA_Courier_A1"),
    "B": ("/Game/Character/CourierB/SK_Courier_B", "/Game/Character/CourierB/PA_Courier_B"),
    "C": ("/Game/Character/CourierC/SK_Courier_C", "/Game/Character/CourierC/PA_Courier_C"),
    "D": ("/Game/Character/CourierD/SK_Courier_D", "/Game/Character/CourierD/PA_Courier_D"),
}
RADIUS = 0.03   # bone units: 3 cm at the rigs' scale 100
MASS = 1.0      # kg, against a body of about 70


def log(message):
    print("[RootAnchor] {}".format(message))


def add(sk, pa):
    """Adds the anchor and checks it; returns True when the asset has it."""
    root = str(unreal.AnimPoseExtensions.get_bone_names(
        unreal.AnimPoseExtensions.get_reference_pose(sk.get_editor_property("skeleton")))[0])
    if not unreal.CourierEditorTools.add_ragdoll_root_anchor(pa, sk, RADIUS, MASS):
        log("{} FAILED: anchor not added".format(pa.get_name()))
        return False
    lines = [str(s) for s in unreal.CourierEditorTools.describe_ragdoll(pa)]
    body = [s for s in lines if s.startswith("body {} ".format(root))]
    joint = [s for s in lines if s.startswith("joint ") and s.split(" ")[1].endswith(">" + root)]
    ok = len(body) == 1 and "spheres=1" in body[0] and "collision=off" in body[0] and len(joint) == 1 and joint[0].endswith("locked=1")
    log("{} root={} body={} joint={} -> {}".format(pa.get_name(), root, body, joint, "ok" if ok else "BAD"))
    return ok


def run(couriers):
    done = []
    for x in couriers:
        sk = unreal.load_asset(SETS[x][0])
        pa = unreal.load_asset(SETS[x][1])
        if not sk or not pa:
            log("{} FAILED: missing mesh or physics asset".format(x))
            return False
        if not add(sk, pa):
            log("FAILED: nothing saved")
            return False
        done.append(pa)
    for pa in done:
        unreal.EditorAssetLibrary.save_loaded_asset(pa, False)
    log("SUCCESS")
    return True


if __name__ == "__main__":
    run([c for c in os.environ.get("COURIERS", "A1,B,C,D").split(",") if c])
