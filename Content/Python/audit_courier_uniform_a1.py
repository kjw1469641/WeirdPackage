"""Read-only: CourierA1 V03 slot materials: default 'Param' colour, blend mode, two-sided, shading model, expressions."""
import unreal
MEL = unreal.MaterialEditingLibrary
for n in ["Cream_Trim", "CUSTOM_BodyColor", "CUSTOM_UniformColor", "Eye_Dark", "NicknamePlate", "Shoe_Brown"]:
    m = unreal.EditorAssetLibrary.load_asset("/Game/Character/CourierA1/V03/" + n)
    v = MEL.get_material_default_vector_parameter_value(m, "Param")
    exprs = [type(e).__name__ for e in (MEL.get_material_expressions(m) if hasattr(MEL, "get_material_expressions") else [])]
    unreal.log("[A1Mat] {} Param=({:.3f},{:.3f},{:.3f}) blend {} two_sided {} shading {} exprs {}".format(
        n, v.r, v.g, v.b, m.get_editor_property("blend_mode"), m.get_editor_property("two_sided"),
        m.get_editor_property("shading_model"), exprs))
unreal.log("[A1Mat] DONE")
