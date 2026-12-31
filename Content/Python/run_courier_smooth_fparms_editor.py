"""Editor run (UnrealEditor.exe <project> -ExecutePythonScript=<this> -unattended -RenderOffscreen; FBX import needs Slate).

Smooth first-person arms for couriers A1, B, C, D (진우 2026-12-31 "이대로 넣어"): replaces only the four
SK_Courier_<X>_FPArms meshes with scratch/ue_export/<X>/SK_Courier_<X>_FPArms.fbx, made by
scratch/ue_export/export_courier_fparms_smooth.py (skin arms from before the low-poly change, current sleeves).
Bodies, skeletons, materials and animations are not touched. All four are imported and checked first (same skeleton,
same slots and materials, size within 1 cm); nothing is saved if one fails. Ends with [SmoothFPArms] SUCCESS.
"""
import os
import unreal

SRC = "E:/unreal/.wp-claude/scratch/ue_export/{0}/SK_Courier_{0}_FPArms.fbx"
ARMS = {
    "A": "/Game/Character/CourierA1/V03/FP/SK_Courier_A1_FPArms",
    "B": "/Game/Character/CourierB/FP/SK_Courier_B_FPArms",
    "C": "/Game/Character/CourierC/FP/SK_Courier_C_FPArms",
    "D": "/Game/Character/CourierD/FP/SK_Courier_D_FPArms",
}
EAL = unreal.EditorAssetLibrary


def log(message):
    print("[SmoothFPArms] {}".format(message))


def slots_of(mesh):
    return [(str(s.get_editor_property("material_slot_name")), s.get_editor_property("material_interface"))
            for s in mesh.get_editor_property("materials")]


def replace(x):
    path, fbx = ARMS[x], SRC.format(x)
    old = EAL.load_asset(path)
    if old is None or not os.path.exists(fbx):
        log("{} FAILED: mesh or fbx missing".format(x))
        return False
    skeleton, old_slots, old_extent = old.get_editor_property("skeleton"), slots_of(old), old.get_bounds().box_extent
    task = unreal.AssetImportTask()
    task.filename = fbx
    task.destination_path, task.destination_name = path.rsplit("/", 1)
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
    data = ui.get_editor_property("skeletal_mesh_import_data")
    data.set_editor_property("import_morph_targets", False)
    data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    task.options = ui
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    mesh = EAL.load_asset(path)
    if mesh is None:
        log("{} FAILED: nothing imported".format(x))
        return False
    materials, slots = dict(old_slots), []
    for s in mesh.get_editor_property("materials"):
        slot = unreal.SkeletalMaterial()
        slot.set_editor_property("material_slot_name", s.get_editor_property("material_slot_name"))
        slot.set_editor_property("material_interface", materials.get(str(s.get_editor_property("material_slot_name"))))
        slots.append(slot)
    mesh.set_editor_property("materials", slots)
    extent = mesh.get_bounds().box_extent
    off = max(abs(a - b) for a, b in zip(old_extent.to_tuple(), extent.to_tuple()))
    ok = (mesh.get_editor_property("skeleton") == skeleton and slots_of(mesh) == old_slots
          and all(m for _, m in old_slots) and off < 1.0)
    subsystem = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
    log("{} {} verts, slots {}, size off {:.2f} cm {}".format(x, subsystem.get_num_verts(mesh, 0), [n for n, _ in slots_of(mesh)],
                                                             off, "ok" if ok else "FAILED"))
    return ok


def main():
    if not all([replace(x) for x in ARMS]):
        return False
    return all([EAL.save_asset(p, only_if_is_dirty=False) for p in ARMS.values()])


try:
    log("SUCCESS" if main() else "FAILED (nothing saved)")
finally:
    unreal.SystemLibrary.quit_editor()
