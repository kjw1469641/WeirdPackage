"""Couriers B, C, D: use CourierA1's materials so the shop uniform dye works on them too.

The FBX import gives B/C/D instances of Interchange's FBXLegacyPhongSurfaceMaterial (colour in 'DiffuseColor').
The game dyes the uniform by setting the vector parameter 'Param' on slot 'CUSTOM_UniformColor'
(AWeirdPackageCharacter::ApplyShopLook), which only CourierA1's materials have. Per slot:
  - same colour as A1's material of that slot name -> A1's material itself (uniform, trim, eyes, plate, shoes)
  - other colour (body) -> MI_<X>_<slot> parented to A1's material with 'Param' = the courier's colour
The old FBX instances are deleted when nothing else references them.
Run after run_courier_bcd_import_editor.py (it calls run() itself). Commandlet or editor; env COURIERS=B,C,D.
Verifies by reading back; saves only when every courier passes; ends with [CourierMats] SUCCESS.
"""
import os
import unreal

EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
A1_DIR = "/Game/Character/CourierA1/V03"
A1_SLOTS = ["Cream_Trim", "CUSTOM_BodyColor", "CUSTOM_UniformColor", "Eye_Dark", "NicknamePlate", "Shoe_Brown"]
UNIFORM = "CUSTOM_UniformColor"


def log(message):
    print("[CourierMats] {}".format(message))


def a1_slot_for(name):
    """FBX slot name -> A1 slot name (D's body slot is called D_BodyColor)."""
    if name in A1_SLOTS:
        return name
    if name.endswith("BodyColor"):
        return "CUSTOM_BodyColor"
    return None


def colour_of(mat):
    """The slot colour: 'DiffuseColor' of an FBX instance, else 'Param'. Only parameters the material really has:
    asking for a missing one returns black without an error."""
    names = [str(p) for p in MEL.get_vector_parameter_names(mat)]
    for p in ("DiffuseColor", "Param"):
        if p in names:
            if isinstance(mat, unreal.MaterialInstance):
                return MEL.get_material_instance_vector_parameter_value(mat, p)
            return MEL.get_material_default_vector_parameter_value(mat, p)
    return None


def same(a, b):
    return a is not None and b is not None and max(abs(a.r - b.r), abs(a.g - b.g), abs(a.b - b.b)) < 1e-3


def configure(x, a1):
    dest = "/Game/Character/Courier{}".format(x)
    mesh = EAL.load_asset("{}/SK_Courier_{}".format(dest, x))
    if mesh is None:
        log("{} FAILED: no mesh".format(x))
        return None
    slots = list(mesh.get_editor_property("materials"))
    new_slots, old, report = [], [], []
    for slot in slots:
        name = str(slot.get_editor_property("material_slot_name"))
        mat = slot.get_editor_property("material_interface")
        key = a1_slot_for(name)
        col = colour_of(mat) if mat else None
        if key is None or col is None:
            log("{} FAILED: slot {} has no A1 counterpart or colour".format(x, name))
            return None
        parent = a1[key]
        if same(col, colour_of(parent)):
            target = parent
        else:
            mi_name = "MI_{}_{}".format(x, key.replace("CUSTOM_", ""))
            path = "{}/{}".format(dest, mi_name)
            mi = EAL.load_asset(path) if EAL.does_asset_exist(path) else \
                TOOLS.create_asset(mi_name, dest, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
            MEL.set_material_instance_parent(mi, parent)
            MEL.set_material_instance_vector_parameter_value(mi, "Param", unreal.LinearColor(col.r, col.g, col.b, 1.0))
            MEL.update_material_instance(mi)
            target = mi
        if mat and mat != target and mat.get_path_name().startswith(dest + "/"):
            old.append(mat.get_path_name().split(".")[0])
        slot.set_editor_property("material_interface", target)   # slot is a copy: the list is set back below
        new_slots.append(slot)
        report.append("{}->{} ({:.3f},{:.3f},{:.3f})".format(name, target.get_name(), col.r, col.g, col.b))
        EXPECT[(x, name)] = col
    mesh.set_editor_property("materials", new_slots)
    log("{} {}".format(x, ", ".join(report)))
    return mesh, old


EXPECT = {}


def verify(x, a1):
    mesh = EAL.load_asset("/Game/Character/Courier{0}/SK_Courier_{0}".format(x))
    ok = True
    for s in mesh.get_editor_property("materials"):
        name = str(s.get_editor_property("material_slot_name"))
        got = colour_of(s.get_editor_property("material_interface"))
        if not same(got, EXPECT.get((x, name))):
            log("{} FAILED: slot {} colour {} expected {}".format(x, name, got, EXPECT.get((x, name))))
            ok = False
    names = [str(s.get_editor_property("material_slot_name")) for s in mesh.get_editor_property("materials")]
    if UNIFORM not in names:
        log("{} FAILED: no {} slot".format(x, UNIFORM))
        ok = False
    for s in mesh.get_editor_property("materials"):
        m = s.get_editor_property("material_interface")
        base = m.get_base_material() if m else None
        if base is None or not base.get_path_name().startswith(A1_DIR + "/"):
            log("{} FAILED: slot {} base {}".format(x, s.get_editor_property("material_slot_name"),
                                                     base.get_path_name() if base else None))
            ok = False
        elif "Param" not in [str(p) for p in MEL.get_vector_parameter_names(m)]:
            log("{} FAILED: slot {} has no Param".format(x, s.get_editor_property("material_slot_name")))
            ok = False
    return ok


def run(couriers):
    a1 = {n: EAL.load_asset("{}/{}".format(A1_DIR, n)) for n in A1_SLOTS}
    if not all(a1.values()):
        log("FAILED: A1 materials missing {}".format([n for n, m in a1.items() if not m]))
        return False
    done = {}
    for x in couriers:
        r = configure(x, a1)
        if r is None:
            return False
        done[x] = r
    if not all(verify(x, a1) for x in couriers):
        log("FAILED: verify, nothing saved")
        return False
    for x, (mesh, old) in done.items():
        EAL.save_loaded_asset(mesh)
        EAL.save_directory("/Game/Character/Courier{}".format(x), only_if_is_dirty=True, recursive=False)
        for path in sorted(set(old)):
            refs = [r for r in (EAL.find_package_referencers_for_asset(path, load_assets_to_confirm=True) or [])
                    if not str(r).startswith(path)]
            if refs:
                log("{} kept {} (referenced by {})".format(x, path, refs))
            elif EAL.delete_asset(path):
                log("{} deleted unused {}".format(x, path))
    log("SUCCESS")
    return True


if __name__ == "__main__":
    run([c for c in os.environ.get("COURIERS", "B,C,D").split(",") if c])
