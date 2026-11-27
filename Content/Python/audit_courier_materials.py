"""Read-only: lists the courier body's material slots, their materials and colour parameters (for shop cosmetics)."""
import unreal

MESH = "/Game/Character/CourierA1/V03/SK_Courier_A1"
mel = unreal.MaterialEditingLibrary


def log(message):
    unreal.log("[CourierMats] {}".format(message))


mesh = unreal.EditorAssetLibrary.load_asset(MESH)
for index, slot in enumerate(mesh.get_editor_property("materials")):
    material = slot.get_editor_property("material_interface")
    name = str(slot.get_editor_property("material_slot_name"))
    params = []
    if material:
        base = material
        parent = material.get_base_material() if hasattr(material, "get_base_material") else material
        for p in mel.get_vector_parameter_names(parent) if parent else []:
            params.append(str(p))
        log("{} {} -> {} (base {}) vector params {}".format(index, name, material.get_path_name(),
                                                            parent.get_path_name() if parent else None, params))
    else:
        log("{} {} -> None".format(index, name))
log("DONE")
