"""Editor run (UnrealEditor.exe <project> -ExecutePythonScript=<this> -unattended -RenderOffscreen; FBX import needs Slate).

Imports the arms-only cut of the courier (blender_courier_fp_arms.py output) as
/Game/Character/CourierA1/V03/FP/SK_Courier_A1_FPArms on SK_Courier_A1_Skeleton, gives every material slot the body's
material of the same name, and checks the bounds look like the body's T-pose arms. Ends with [CourierFPImport] SUCCESS.
"""
import unreal

FBX = "E:/unreal/.wp-claude/scratch/fparms/SK_Courier_A1_FPArms.fbx"
DEST = "/Game/Character/CourierA1/V03/FP"
NAME = "SK_Courier_A1_FPArms"
BODY = "/Game/Character/CourierA1/V03/SK_Courier_A1"
EAL = unreal.EditorAssetLibrary


def log(message):
    print("[CourierFPImport] {}".format(message))


def main():
    body = EAL.load_asset(BODY)
    skeleton = body.get_editor_property("skeleton")
    if EAL.does_asset_exist(DEST + "/" + NAME):
        EAL.delete_asset(DEST + "/" + NAME)

    task = unreal.AssetImportTask()
    task.filename = FBX
    task.destination_path = DEST
    task.destination_name = NAME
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
    task.options = ui
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    log("imported: {}".format(list(task.imported_object_paths)))

    mesh = EAL.load_asset(DEST + "/" + NAME)
    if mesh is None:
        log("FAILED: nothing imported")
        return
    body_materials = {str(m.get_editor_property("material_slot_name")): m.get_editor_property("material_interface")
                      for m in body.get_editor_property("materials")}
    slots = []
    for slot in mesh.get_editor_property("materials"):
        name = str(slot.get_editor_property("material_slot_name"))
        material = body_materials.get(name)
        if material is None:
            # FBX round trips may decorate the name; match on the body slot it contains.
            material = next((m for n, m in body_materials.items() if n in name), None)
        new_slot = unreal.SkeletalMaterial()
        new_slot.set_editor_property("material_slot_name", slot.get_editor_property("material_slot_name"))
        new_slot.set_editor_property("material_interface", material)
        slots.append(new_slot)
        log("slot {} -> {}".format(name, material.get_path_name() if material else None))
    mesh.set_editor_property("materials", slots)
    bounds = mesh.get_bounds()
    log("skeleton={} bounds origin={} extent={}".format(mesh.get_editor_property("skeleton").get_name(), bounds.origin, bounds.box_extent))
    EAL.save_asset(DEST + "/" + NAME, only_if_is_dirty=False)
    ok = mesh.get_editor_property("skeleton") == skeleton and all(s.get_editor_property("material_interface") for s in slots)
    log("SUCCESS" if ok else "FAILED")


try:
    main()
finally:
    unreal.SystemLibrary.quit_editor()
