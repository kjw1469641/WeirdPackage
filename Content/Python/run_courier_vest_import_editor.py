"""Editor run (UnrealEditor.exe <project> -ExecutePythonScript=<this> -unattended -RenderOffscreen; FBX import needs Slate).

Replaces only the body meshes of couriers A1, B and C with the ones whose vest keeps its original borders (진우 2026-12-30
"바꿔야지"; the 12-20 low-poly vests were cut off at the front, neck and hem). Blender files Courier_A1_AnimSet_v07_vest,
Courier_B_AnimSet_v07_vest, Courier_C_AnimSet_v13_vest, exported to scratch/ue_export/_vest_1230/<X>.
Skeletons, animations, first-person arms, materials and physics assets stay. Everything is checked against the old mesh
first; nothing is saved unless all three pass. Ends with [CourierVest] SUCCESS. Optional env COURIERS=A,B,C.
"""
import os
import unreal

SRC = "E:/unreal/.wp-claude/scratch/ue_export/_vest_1230"
BODIES = {
    "A": ("/Game/Character/CourierA1/V03", "SK_Courier_A1"),
    "B": ("/Game/Character/CourierB", "SK_Courier_B"),
    "C": ("/Game/Character/CourierC", "SK_Courier_C"),
}
EAL = unreal.EditorAssetLibrary
KEPT = ["skeleton", "physics_asset", "shadow_physics_asset", "post_process_anim_blueprint", "lod_settings",
        "positive_bounds_extension", "negative_bounds_extension", "enable_per_poly_collision", "min_lod"]


def log(message):
    print("[CourierVest] {}".format(message))


def slots(mesh):
    return [(str(s.get_editor_property("material_slot_name")), s.get_editor_property("material_interface"))
            for s in mesh.get_editor_property("materials")]


def kept(mesh):
    out = {}
    for name in KEPT:
        try:
            value = mesh.get_editor_property(name)
        except Exception:
            continue
        out[name] = value.get_path_name() if isinstance(value, unreal.Object) else (value.export_text() if hasattr(value, "export_text") else str(value))
    return out


def replace(x):
    dest, name = BODIES[x]
    path = "{}/{}".format(dest, name)
    mesh = EAL.load_asset(path)
    skeleton, physics = mesh.get_editor_property("skeleton"), mesh.get_editor_property("physics_asset")
    old_slots, old_kept, old_height = slots(mesh), kept(mesh), mesh.get_bounds().box_extent.z * 2.0
    old_vertices = unreal.EditorSkeletalMeshLibrary.get_num_verts(mesh, 0)

    task = unreal.AssetImportTask()
    task.filename = "{}/{}/SK_Courier_{}.fbx".format(SRC, x, x)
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
    if not list(task.imported_object_paths):
        log("{} FAILED: nothing imported".format(x))
        return None

    mesh = EAL.load_asset(path)
    ok = True
    materials, new_slots = dict(old_slots), []
    for slot in mesh.get_editor_property("materials"):
        slot_name = slot.get_editor_property("material_slot_name")
        if materials.get(str(slot_name)) is None:
            log("{} FAILED: no old material for slot {}".format(x, slot_name))
            ok = False
        new = unreal.SkeletalMaterial()
        new.set_editor_property("material_slot_name", slot_name)
        new.set_editor_property("material_interface", materials.get(str(slot_name)))
        new_slots.append(new)
    mesh.set_editor_property("materials", new_slots)
    mesh.set_editor_property("physics_asset", physics)

    if sorted(n for n, _ in slots(mesh)) != sorted(n for n, _ in old_slots):
        log("{} FAILED: slots {} were {}".format(x, [n for n, _ in slots(mesh)], [n for n, _ in old_slots]))
        ok = False
    log("{} slots {} (order kept: {})".format(x, [(n, m.get_name() if m else None) for n, m in slots(mesh)], slots(mesh) == old_slots))
    for key, value in kept(mesh).items():
        if old_kept.get(key) != value:
            log("{} FAILED: {} was {} now {}".format(x, key, old_kept.get(key), value))
            ok = False
    height = mesh.get_bounds().box_extent.z * 2.0
    if abs(height - old_height) > 0.5:
        ok = False
        log("{} FAILED: height".format(x))
    log("{} height {:.1f} -> {:.1f} cm, vertices {} -> {}".format(x, old_height, height, old_vertices,
                                                               unreal.EditorSkeletalMeshLibrary.get_num_verts(mesh, 0)))
    return path if ok else None


def main():
    done = [replace(x) for x in os.environ.get("COURIERS", "A,B,C").split(",")]
    if None in done:
        return False
    return all(EAL.save_asset(path, only_if_is_dirty=False) for path in done)


try:
    log("SUCCESS" if main() else "FAILED (nothing saved)")
finally:
    unreal.SystemLibrary.quit_editor()
