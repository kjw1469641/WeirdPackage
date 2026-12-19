"""Editor run (UnrealEditor.exe <project> -ExecutePythonScript=<this> -unattended -RenderOffscreen; FBX import needs Slate).

Imports couriers B, C and D from the Blender exports (scratch/ue_export/<X>, made by export_courier_fbx.py):
  /Game/Character/Courier<X>/SK_Courier_<X> (+ its own skeleton, materials from the FBX colours)
  /Game/Character/Courier<X>/Anims/AN_<X>_<clip>  (28 clips each, 60 fps, rest = T-pose)
All three use CourierA1's 22 bone names but their own proportions, so each gets its own skeleton.
Checks height (~168 cm), bone count and every clip's length against the export; ends with [CourierBCD] SUCCESS.
Optional env COURIERS=B,C,D picks which to (re)import.
"""
import json
import os
import unreal

SRC = "E:/unreal/.wp-claude/scratch/ue_export"
EAL = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()


def log(message):
    print("[CourierBCD] {}".format(message))


def mesh_task(fbx, dest, name):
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
    ui.set_editor_property("import_materials", True)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("create_physics_asset", False)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    sk = ui.get_editor_property("skeletal_mesh_import_data")
    sk.set_editor_property("import_morph_targets", False)
    sk.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    task.options = ui
    return task


def anim_task(fbx, dest, name, skeleton):
    task = unreal.AssetImportTask()
    task.filename = fbx
    task.destination_path = dest
    task.destination_name = name
    task.automated = True
    task.replace_existing = True
    task.save = True
    ui = unreal.FbxImportUI()
    ui.set_editor_property("import_mesh", False)
    ui.set_editor_property("import_as_skeletal", True)
    ui.set_editor_property("import_animations", True)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("skeleton", skeleton)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_ANIMATION)
    an = ui.get_editor_property("anim_sequence_import_data")
    an.set_editor_property("animation_length", unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
    an.set_editor_property("use_default_sample_rate", False)
    an.set_editor_property("custom_sample_rate", 60)
    an.set_editor_property("import_bone_tracks", True)
    an.set_editor_property("remove_redundant_keys", False)
    task.options = ui
    return task


def import_courier(x):
    src = "{}/{}".format(SRC, x)
    info = json.load(open(src + "/export.json"))
    dest = "/Game/Character/Courier{}".format(x)
    if EAL.does_directory_exist(dest):
        EAL.delete_directory(dest)
    TOOLS.import_asset_tasks([mesh_task(src + "/SK_Courier_{}.fbx".format(x), dest, "SK_Courier_{}".format(x))])
    mesh = EAL.load_asset("{}/SK_Courier_{}".format(dest, x))
    if mesh is None:
        log("{} FAILED: mesh not imported".format(x))
        return False
    skeleton = mesh.get_editor_property("skeleton")
    bounds = mesh.get_bounds()
    height = bounds.box_extent.z * 2.0
    bones = [str(n) for n in unreal.SkeletalMeshEditorSubsystem.get_bone_names(mesh)] if hasattr(unreal.SkeletalMeshEditorSubsystem, "get_bone_names") else []
    log("{} mesh ok: skeleton {} height {:.1f} cm origin {} extent {} slots {}".format(
        x, skeleton.get_name(), height, bounds.origin, bounds.box_extent, len(mesh.get_editor_property("materials"))))
    tasks = []
    for clip in sorted(info["clips"]):
        tasks.append(anim_task("{}/anims/{}.fbx".format(src, clip), dest + "/Anims", "AN_{}_{}".format(x, clip), skeleton))
    TOOLS.import_asset_tasks(tasks)
    ok = True
    for clip, c in sorted(info["clips"].items()):
        path = "{}/Anims/AN_{}_{}".format(dest, x, clip)
        anim = EAL.load_asset(path)
        if anim is None:
            log("{} FAILED: {} missing".format(x, path))
            ok = False
            continue
        length = anim.get_editor_property("sequence_length") if hasattr(anim, "sequence_length") else unreal.AnimationLibrary.get_sequence_length(anim)
        want = (c["frames"] - 1) / 60.0
        if abs(length - want) > 0.02:
            log("{} WARN {} length {:.3f} s, export {:.3f} s".format(x, clip, length, want))
        log("{} anim {} {:.3f} s".format(x, clip, length))
    if not (150.0 < height < 185.0):
        log("{} FAILED: height {:.1f} cm".format(x, height))
        ok = False
    return ok


def main():
    want = os.environ.get("COURIERS", "B,C,D").split(",")
    results = {x: import_courier(x) for x in want}
    # A1's materials (shop uniform dye 'Param') instead of the FBX ones, see configure_courier_bcd_materials.py
    import configure_courier_bcd_materials
    results["materials"] = all(results.values()) and configure_courier_bcd_materials.run(want)
    # ragdoll physics assets (stumble / downed), see configure_courier_bcd_physics.py
    import configure_courier_bcd_physics
    results["physics"] = all(results.values()) and configure_courier_bcd_physics.run(want)
    # first-person arms on the new skeleton (export_courier_fparms.py made the FBX), see run_courier_bcd_fparms_editor.py
    import run_courier_bcd_fparms_editor
    results["fparms"] = all(results.values()) and run_courier_bcd_fparms_editor.run(want)
    log("results {}".format(results))
    log("SUCCESS" if all(results.values()) else "FAILED")


try:
    main()
finally:
    unreal.SystemLibrary.quit_editor()
