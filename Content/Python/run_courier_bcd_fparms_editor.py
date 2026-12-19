"""Editor run (UnrealEditor.exe <project> -ExecutePythonScript=<this> -unattended -RenderOffscreen; FBX import needs Slate).

First-person arms of couriers B, C, D (like CourierA1's run_courier_fp_arms_import_editor.py): imports
scratch/ue_export/<X>/SK_Courier_<X>_FPArms.fbx (export_courier_fparms.py) onto the body's skeleton as
/Game/Character/Courier<X>/FP/SK_Courier_<X>_FPArms, gives every slot the body's material of the same slot name, and
checks the skeleton and that the arms reach out to the sides (T-pose). run_courier_bcd_import_editor.py calls run()
after importing the bodies (it deletes the folder). Env COURIERS=B,C,D. Ends with [CourierFPBCD] SUCCESS.
"""
import os
import unreal

SRC = "E:/unreal/.wp-claude/scratch/ue_export"
EAL = unreal.EditorAssetLibrary


def log(message):
    print("[CourierFPBCD] {}".format(message))


def import_arms(x):
    fbx = "{0}/{1}/SK_Courier_{1}_FPArms.fbx".format(SRC, x)
    dest = "/Game/Character/Courier{}/FP".format(x)
    name = "SK_Courier_{}_FPArms".format(x)
    body = EAL.load_asset("/Game/Character/Courier{0}/SK_Courier_{0}".format(x))
    if body is None or not os.path.exists(fbx):
        log("{} FAILED: body or {} missing".format(x, fbx))
        return False
    skeleton = body.get_editor_property("skeleton")
    if EAL.does_asset_exist(dest + "/" + name):
        EAL.delete_asset(dest + "/" + name)
    task = unreal.AssetImportTask()
    task.filename = fbx
    task.destination_path = dest
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = True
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
    mesh = EAL.load_asset(dest + "/" + name)
    if mesh is None:
        log("{} FAILED: nothing imported".format(x))
        return False
    body_materials = {str(m.get_editor_property("material_slot_name")): m.get_editor_property("material_interface")
                      for m in body.get_editor_property("materials")}
    slots = []
    for slot in mesh.get_editor_property("materials"):
        sname = str(slot.get_editor_property("material_slot_name"))
        material = body_materials.get(sname) or next((m for n, m in body_materials.items() if n in sname), None)
        slot.set_editor_property("material_interface", material)
        slots.append(slot)
        log("{} slot {} -> {}".format(x, sname, material.get_path_name() if material else None))
    mesh.set_editor_property("materials", slots)
    bounds = mesh.get_bounds()
    EAL.save_asset(dest + "/" + name, only_if_is_dirty=False)
    ok = (mesh.get_editor_property("skeleton") == skeleton and all(s.get_editor_property("material_interface") for s in slots)
          and bounds.box_extent.y > 40.0)
    log("{} skeleton {} origin {} extent {} {}".format(x, mesh.get_editor_property("skeleton").get_name(), bounds.origin,
                                                       bounds.box_extent, "ok" if ok else "FAILED"))
    return ok


def run(couriers):
    results = {x: import_arms(x) for x in couriers}
    log("results {}".format(results))
    log("SUCCESS" if all(results.values()) else "FAILED")
    return all(results.values())


if __name__ == "__main__":
    try:
        run([c for c in os.environ.get("COURIERS", "B,C,D").split(",") if c])
    finally:
        unreal.SystemLibrary.quit_editor()
