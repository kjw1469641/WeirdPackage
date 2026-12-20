"""Couriers B, C, D: ragdoll physics assets like CourierA1's (configure_courier_physics_asset.py): capsules per bone,
limited constraints, made by UCourierEditorTools and assigned to the mesh. Stumbles, downs and hits use it
(AWeirdPackageCharacter::PlayRagdoll). /Game/Character/Courier<X>/PA_Courier_<X>.
run_courier_bcd_import_editor.py calls run() after the import (the import deletes the folder). Commandlet or editor;
env COURIERS=B,C,D. Saves only when every courier has its core bodies; ends with [CourierPhysBCD] SUCCESS."""
import os
import unreal

WANTED = {"pelvis", "spine", "chest", "head", "upperarm_L", "forearm_L", "upperarm_R", "forearm_R",
          "thigh_L", "calf_L", "thigh_R", "calf_R"}
CORE = {"pelvis", "chest", "head", "thigh_L", "thigh_R"}


def log(message):
    print("[CourierPhysBCD] {}".format(message))


def bodies_of(pa):
    return [b for b in unreal.ObjectIterator(unreal.BodySetup) if b.get_outer() == pa]


def make(x):
    mesh_path = "/Game/Character/Courier{0}/SK_Courier_{0}".format(x)
    asset = "/Game/Character/Courier{0}/PA_Courier_{0}".format(x)
    sk = unreal.load_asset(mesh_path)
    if not sk:
        log("{} FAILED: no mesh".format(x))
        return None
    best = None
    for size in (0.05, 0.02, 0.01):      # metre rigs like A1: 0.05 keeps every limb
        pa = unreal.CourierEditorTools.create_ragdoll_physics_asset(sk, asset, size)
        if not pa:
            log("{} create failed at min bone size {}".format(x, size))
            continue
        names = sorted(str(b.get_editor_property("bone_name")) for b in bodies_of(pa))
        missing = sorted(WANTED - set(names))
        log("{} min_bone_size={} bodies={} {} missing={}".format(x, size, len(names), names, missing))
        best = pa
        if not missing:
            break
    sk = unreal.load_asset(mesh_path)
    pa = sk.get_editor_property("physics_asset")
    if not best or not pa or pa.get_path_name() != best.get_path_name():
        log("{} FAILED: physics asset not assigned to the mesh".format(x))
        return None
    names = set(str(b.get_editor_property("bone_name")) for b in bodies_of(pa))
    if not CORE <= names:
        log("{} FAILED: core bodies missing {}".format(x, sorted(CORE - names)))
        return None
    widen_head(x, pa)
    # The body on the first bone that keeps the limp body drawn where it lies (2026-12-20).
    import configure_courier_ragdoll_root_anchor as anchor
    if not anchor.add(sk, pa):
        log("{} FAILED: root anchor".format(x))
        return None
    return sk, pa


# B's head is far wider than the fitted capsule: lying on its side, the mesh sank into the floor (2026-12-15 showcase).
# The capsule gets this much more radius, its length shortened so its height (length + 2 radius) stays the same.
HEAD_WIDEN = {"B": 1.25}


def widen_head(x, pa):
    factor = HEAD_WIDEN.get(x)
    if not factor:
        return
    for body in bodies_of(pa):
        if str(body.get_editor_property("bone_name")) != "head":
            continue
        geom = body.get_editor_property("agg_geom")
        caps = list(geom.get_editor_property("sphyl_elems"))
        if not caps:
            return
        c = caps[0]
        r, length = c.get_editor_property("radius"), c.get_editor_property("length")
        new_r = r * factor
        c.set_editor_property("radius", new_r)
        c.set_editor_property("length", max(0.0, length + 2.0 * r - 2.0 * new_r))
        geom.set_editor_property("sphyl_elems", [c] + caps[1:])
        body.set_editor_property("agg_geom", geom)
        got = body.get_editor_property("agg_geom").get_editor_property("sphyl_elems")[0]
        log("{} head capsule r {:.4f} len {:.4f} -> r {:.4f} len {:.4f}".format(
            x, r, length, got.get_editor_property("radius"), got.get_editor_property("length")))


def run(couriers):
    done = [make(x) for x in couriers]
    if not all(done):
        log("FAILED: nothing saved")
        return False
    for sk, pa in done:
        unreal.EditorAssetLibrary.save_loaded_asset(pa, False)
        unreal.EditorAssetLibrary.save_loaded_asset(sk, False)
    log("SUCCESS")
    return True


if __name__ == "__main__":
    run([c for c in os.environ.get("COURIERS", "B,C,D").split(",") if c])
