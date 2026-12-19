"""Editor run (UnrealEditor.exe <project> -ExecutePythonScript=<this> -unattended -RenderOffscreen; FBX import needs Slate).

Replaces only the meshes of courier A1 with the low-poly A (진우 2026-12-20 "A도 해줘", Blender
scratch/courier_a/Courier_A1_AnimSet_v06_fixstyle.blend, exported with KEEP_RIG_NAME=1 so the top bone stays 'A1_Rig'):
  /Game/Character/CourierA1/V03/SK_Courier_A1          <- scratch/ue_export/A/SK_Courier_A.fbx
  /Game/Character/CourierA1/V03/FP/SK_Courier_A1_FPArms <- scratch/ue_export/A/SK_Courier_A_FPArms.fbx
Both go onto the existing SK_Courier_A1_Skeleton, so every A1 animation (made in Unreal) keeps working.
Material slots get the old mesh's material of the same slot name, the body keeps its physics asset.
Checks skeleton, slots, physics asset and height (~168 cm) before saving; ends with [CourierA1LP] SUCCESS.
"""
import unreal

SRC = "E:/unreal/.wp-claude/scratch/ue_export/A"
V03 = "/Game/Character/CourierA1/V03"
EAL = unreal.EditorAssetLibrary


def log(m):
    print("[CourierA1LP] {}".format(m))


def slot_map(mesh):
    return {str(s.get_editor_property("material_slot_name")): s.get_editor_property("material_interface")
            for s in mesh.get_editor_property("materials")}


def import_onto(fbx, dest, name, skeleton):
    task = unreal.AssetImportTask()
    task.filename = fbx
    task.destination_path = dest
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = False
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", True)
    ui.set_editor_property("import_as_skeletal", True)
    ui.set_editor_property("import_animations", False)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("create_physics_asset", False)
    ui.set_editor_property("skeleton", skeleton)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    sk = ui.get_editor_property("skeletal_mesh_import_data")
    sk.set_editor_property("import_morph_targets", False)
    sk.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    task.options = ui
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    log("{} imported {}".format(name, list(task.imported_object_paths)))
    return EAL.load_asset("{}/{}".format(dest, name))


def replace(dest, name, fbx, skeleton, materials, physics):
    mesh = import_onto(fbx, dest, name, skeleton)
    if mesh is None:
        log("{} FAILED: nothing imported".format(name))
        return None
    slots, ok = [], True
    for s in mesh.get_editor_property("materials"):
        n = str(s.get_editor_property("material_slot_name"))
        m = materials.get(n) or next((v for k, v in materials.items() if k in n), None)
        if m is None:
            log("{} FAILED: no old material for slot {}".format(name, n))
            ok = False
        new = unreal.SkeletalMaterial()
        new.set_editor_property("material_slot_name", s.get_editor_property("material_slot_name"))
        new.set_editor_property("material_interface", m)
        slots.append(new)
        log("{} slot {} -> {}".format(name, n, m.get_path_name() if m else None))
    mesh.set_editor_property("materials", slots)
    if physics is not None:
        mesh.set_editor_property("physics_asset", physics)
    if mesh.get_editor_property("skeleton") != skeleton:
        log("{} FAILED: skeleton {}".format(name, mesh.get_editor_property("skeleton")))
        ok = False
    b = mesh.get_bounds()
    log("{} bounds origin {} extent {}".format(name, b.origin, b.box_extent))
    return mesh if ok else None


def main():
    body_path = V03 + "/SK_Courier_A1"
    fp_path = V03 + "/FP/SK_Courier_A1_FPArms"
    body = EAL.load_asset(body_path)
    skeleton = body.get_editor_property("skeleton")
    body_mats = slot_map(body)
    physics = body.get_editor_property("physics_asset")
    log("old body slots {} physics {}".format(sorted(body_mats), physics.get_name() if physics else None))

    new_body = replace(V03, "SK_Courier_A1", SRC + "/SK_Courier_A.fbx", skeleton, body_mats, physics)
    if new_body is None:
        return False
    height = new_body.get_bounds().box_extent.z * 2.0
    if not (160.0 < height < 176.0):
        log("FAILED: height {:.1f} cm".format(height))
        return False
    if new_body.get_editor_property("physics_asset") != physics:
        log("FAILED: physics asset lost")
        return False
    new_fp = replace(V03 + "/FP", "SK_Courier_A1_FPArms", SRC + "/SK_Courier_A_FPArms.fbx", skeleton, body_mats, None)
    if new_fp is None:
        return False
    log("height {:.1f} cm".format(height))
    EAL.save_asset(body_path, only_if_is_dirty=False)
    EAL.save_asset(fp_path, only_if_is_dirty=False)
    return True


try:
    log("SUCCESS" if main() else "FAILED (nothing saved)")
finally:
    unreal.SystemLibrary.quit_editor()
