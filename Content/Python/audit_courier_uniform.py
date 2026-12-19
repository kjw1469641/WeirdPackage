"""Read-only: how couriers A1, B, C, D colour their uniform.
Per mesh: material slots, the material in each, its parent chain, scalar/vector parameters and their values.
Also the player character BP's mesh component: which mesh and any override materials.
Ends with [CourierUniform] DONE."""
import unreal

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
MESHES = {
    "A1": "/Game/Character/CourierA1/V03/SK_Courier_A1",
    "B": "/Game/Character/CourierB/SK_Courier_B",
    "C": "/Game/Character/CourierC/SK_Courier_C",
    "D": "/Game/Character/CourierD/SK_Courier_D",
}


def log(m):
    unreal.log("[CourierUniform] {}".format(m))


def describe(mat):
    if mat is None:
        return "None"
    chain = [mat.get_path_name()]
    cur = mat
    while isinstance(cur, unreal.MaterialInstance):
        cur = cur.get_editor_property("parent")
        chain.append(cur.get_path_name() if cur else "None")
        if cur is None:
            break
    vec = []
    try:
        for n in MEL.get_vector_parameter_names(mat):
            v = MEL.get_material_instance_vector_parameter_value(mat, n) if isinstance(mat, unreal.MaterialInstance) else None
            vec.append("{}={}".format(n, "({:.3f},{:.3f},{:.3f})".format(v.r, v.g, v.b) if v else "-"))
    except Exception as e:
        vec.append("err {}".format(e))
    sca = []
    try:
        sca = [str(n) for n in MEL.get_scalar_parameter_names(mat)]
    except Exception:
        pass
    return "{} | vec {} | scalar {}".format(" <- ".join(chain), vec, sca)


for key, path in MESHES.items():
    mesh = EAL.load_asset(path)
    if not mesh:
        log("{} missing {}".format(key, path))
        continue
    for i, slot in enumerate(mesh.get_editor_property("materials")):
        log("{} slot {} '{}' : {}".format(key, i, slot.get_editor_property("material_slot_name"),
                                           describe(slot.get_editor_property("material_interface"))))

for p in ["/Game/Character/CourierA1/V03/M_CUSTOM_UniformColor", "/Game/Character/CourierA1/V03/CUSTOM_UniformColor",
          "/Game/Character/CourierA1/M_CUSTOM_UniformColor", "/Game/Character/CourierA1/V03/M_CUSTOM_BodyColor"]:
    a = EAL.load_asset(p)
    log("asset {} : {} {}".format(p, type(a).__name__ if a else None, describe(a) if a else ""))

# player character blueprints that inherit WeirdPackageCharacter
reg = unreal.AssetRegistryHelpers.get_asset_registry()
for ad in reg.get_assets_by_path("/Game/testBP", recursive=True):
    if str(ad.asset_class_path.asset_name) != "Blueprint":
        continue
    bp = ad.get_asset()
    gen = bp.generated_class() if bp else None
    if not gen:
        continue
    cdo = unreal.get_default_object(gen)
    if not isinstance(cdo, unreal.Character):
        continue
    sk = cdo.get_editor_property("mesh")
    log("BP {} mesh {} overrides {}".format(ad.package_name, sk.get_editor_property("skeletal_mesh_asset").get_path_name()
                                             if sk.get_editor_property("skeletal_mesh_asset") else None,
                                             [m.get_path_name() if m else None for m in sk.get_editor_property("override_materials")]))
log("DONE")
