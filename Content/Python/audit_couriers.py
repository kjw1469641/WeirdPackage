"""Read-only: compares the imported couriers B, C, D with the game's A1 on what the game relies on (2026-12-10):
bones, sockets, size, triangles, material slots (the uniform slot CUSTOM_UniformColor and its "Param" colour),
two-sided materials, physics asset, the clips the anim instance uses. Commandlet. Ends with [AuditCouriers] DONE.
"""
import unreal

EAL = unreal.EditorAssetLibrary
MESHES = {
    "A1": "/Game/Character/CourierA1/SK_Courier_A1",
    "B": "/Game/Character/CourierB/SK_Courier_B",
    "C": "/Game/Character/CourierC/SK_Courier_C",
    "D": "/Game/Character/CourierD/SK_Courier_D",
}


def log(message):
    unreal.log("[AuditCouriers] {}".format(message))


def base_material(material):
    while isinstance(material, unreal.MaterialInstance):
        material = material.get_editor_property("parent")
    return material


bones = {}
for key, path in MESHES.items():
    mesh = EAL.load_asset(path)
    if not mesh:
        log("{} missing".format(key))
        continue
    skeleton = mesh.get_editor_property("skeleton")
    bounds = mesh.get_bounds()
    phys = mesh.get_editor_property("physics_asset")
    sockets = [str(mesh.get_socket_by_index(i).get_editor_property("socket_name")) for i in range(mesh.num_sockets())]
    sub = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
    lods = sub.get_lod_count(mesh) if sub else -1
    verts = [sub.get_num_verts(mesh, i) for i in range(lods)] if sub and lods > 0 else []
    log("{}: skeleton {} height {:.1f} extent {} physics {} sockets {} lods {} verts {}".format(
        key, skeleton.get_name(), bounds.box_extent.z * 2, bounds.box_extent, phys.get_name() if phys else None, sockets, lods, verts))
    for index, slot in enumerate(mesh.get_editor_property("materials")):
        material = slot.get_editor_property("material_interface")
        base = base_material(material)
        params = []
        two_sided = None
        if base:
            try:
                params = [str(n) for n in unreal.MaterialEditingLibrary.get_vector_parameter_names(base)]
                two_sided = base.get_editor_property("two_sided")
            except Exception as error:
                params = ["?{}".format(error)]
        log("  slot {} '{}' material {} params {} two_sided {}".format(
            index, slot.get_editor_property("material_slot_name"), material.get_path_name() if material else None, params, two_sided))

# Bones via the anim library on one clip per courier (track names = bones).
for key in ("A1", "B", "C", "D"):
    folder = "/Game/Character/CourierA1/V03" if key == "A1" else "/Game/Character/Courier{}/Anims".format(key)
    assets = EAL.list_assets(folder, recursive=True, include_folder=False)
    clips = [a for a in assets if "/AN_" in a]
    log("{}: {} clips, e.g. {}".format(key, len(clips), [c.split("/")[-1].split(".")[0] for c in clips[:40]]))
    if clips:
        seq = EAL.load_asset(clips[0])
        names = sorted(str(n) for n in unreal.AnimationLibrary.get_animation_track_names(seq))
        bones[key] = names
        log("{}: {} tracks {}".format(key, len(names), names))
for key in ("B", "C", "D"):
    if key in bones and "A1" in bones:
        log("{} bones not in A1 {}, A1 bones missing {}".format(key, sorted(set(bones[key]) - set(bones["A1"])), sorted(set(bones["A1"]) - set(bones[key]))))
log("DONE")
