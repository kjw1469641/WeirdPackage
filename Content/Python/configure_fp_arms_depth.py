"""Set FirstPersonArmsDepthScale on BP_DeliveryCharacter (first-person arms drawn over the world, depth squeezed).

Too small a value pushes the arms inside the camera's near clip plane and they vanish; 1 turns the feature off.
"""
import unreal

VALUE = 1.0
BP = "/Game/Character/BP_DeliveryCharacter"

cls = unreal.EditorAssetLibrary.load_blueprint_class(BP)
cdo = unreal.get_default_object(cls)
cdo.set_editor_property("FirstPersonArmsDepthScale", VALUE)
bp = unreal.EditorAssetLibrary.load_asset(BP)
unreal.BlueprintEditorLibrary.compile_blueprint(bp)
cdo = unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class(BP))
got = cdo.get_editor_property("FirstPersonArmsDepthScale")
if abs(got - VALUE) > 1e-4:
    unreal.log_error("[FPDepth] value did not stick: {}".format(got))
else:
    unreal.EditorAssetLibrary.save_asset(BP, only_if_is_dirty=False)
    unreal.log("[FPDepth] FirstPersonArmsDepthScale={} SUCCESS".format(got))
