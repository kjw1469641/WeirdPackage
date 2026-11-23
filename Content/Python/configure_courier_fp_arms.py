"""First-person arms materials for the CourierA1 (the owner sees only their own arms, see AWeirdPackageCharacter::FirstPersonArms).

The arms component uses the same skeletal mesh and follows the body's pose; these materials hide everything except the arms.
The mesh's reference pose is a T-pose (arms straight out along +-Y at shoulder height, upperarm joint at |Y| = 32 cm,
z = 123.5), so a vertex belongs to an arm when its pre-skinned position is far out to the side at shoulder height.

Creates /Game/Character/CourierA1/V03/FP/M_FP_<slot> for every material slot of SK_Courier_A1: a copy of the slot's
material, masked, with the arm test (UCourierEditorTools.add_first_person_arm_mask, C++ because the pre-skinned position
node is not creatable from Python). Ends with [CourierFP] SUCCESS.
"""
import unreal

MESH = "/Game/Character/CourierA1/V03/SK_Courier_A1"
FP_DIR = "/Game/Character/CourierA1/V03/FP/"
ARM_MIN_SIDE = 38.0     # cm out from the middle (shoulder joint at 32): keeps the shoulder and the body hidden
ARM_MIN_Z = 100.0
ARM_MAX_Z = 150.0


def log(message):
    print("[CourierFP] {}".format(message))


def build(source, dst_path):
    if unreal.EditorAssetLibrary.does_asset_exist(dst_path) and not unreal.EditorAssetLibrary.delete_asset(dst_path):
        raise RuntimeError("could not replace " + dst_path)
    material = unreal.EditorAssetLibrary.duplicate_asset(source.get_path_name(), dst_path)
    if material is None:
        raise RuntimeError("could not create " + dst_path)
    if not unreal.CourierEditorTools.add_first_person_arm_mask(material, ARM_MIN_SIDE, ARM_MIN_Z, ARM_MAX_Z):
        raise RuntimeError("mask failed on " + dst_path)
    unreal.MaterialEditingLibrary.recompile_material(material)
    unreal.EditorAssetLibrary.save_asset(dst_path, only_if_is_dirty=False)
    return material


def main():
    mesh = unreal.EditorAssetLibrary.load_asset(MESH)
    if mesh is None:
        log("FAILED: no mesh")
        return
    ok = True
    for slot in mesh.get_editor_property("materials"):
        source = slot.get_editor_property("material_interface")
        name = str(slot.get_editor_property("material_slot_name"))
        if source is None:
            log("slot {} has no material".format(name))
            ok = False
            continue
        base = source.get_base_material()
        dst = FP_DIR + "M_FP_" + name
        build(base, dst)
        check = unreal.EditorAssetLibrary.load_asset(dst)
        masked = check.get_editor_property("blend_mode") == unreal.BlendMode.BLEND_MASKED
        count = unreal.MaterialEditingLibrary.get_num_material_expressions(check)
        log("{} <- {} masked={} expressions={}".format(dst, base.get_path_name(), masked, count))
        ok = ok and masked and count >= 4
    log("SUCCESS" if ok else "FAILED")


main()
