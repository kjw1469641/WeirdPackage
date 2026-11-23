"""Puts the CourierA1 mesh and the native UCourierAnimInstance on BP_DeliveryCharacter.

- Mesh /Game/Character/CourierA1/V03/SK_Courier_A1 (faces +X, so no -90 yaw like the UE mannequin).
- Feet on the capsule bottom: capsule half height 88, mesh soles about 2.5 cm above its origin -> z -90.
- The owner does not see their own body (first-person camera sits inside the big head) but keeps its shadow.
Reads everything back and only saves when it matches.
"""
import unreal

BP = "/Game/Character/BP_DeliveryCharacter"
MESH = "/Game/Character/CourierA1/V03/SK_Courier_A1"


def log(message):
    print("[CourierChar] {}".format(message))


def main():
    mesh = unreal.EditorAssetLibrary.load_asset(MESH)
    blueprint = unreal.EditorAssetLibrary.load_asset(BP)
    cdo = unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class(BP))
    component = cdo.get_editor_property("mesh")
    anim_class = unreal.CourierAnimInstance.static_class()

    component.set_editor_property("skeletal_mesh_asset", mesh)
    component.set_editor_property("animation_mode", unreal.AnimationMode.ANIMATION_BLUEPRINT)
    component.set_editor_property("anim_class", anim_class)
    component.set_editor_property("relative_location", unreal.Vector(0.0, 0.0, -90.0))
    component.set_editor_property("relative_rotation", unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0))
    component.set_editor_property("owner_no_see", True)
    component.set_editor_property("cast_hidden_shadow", True)
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)

    check = unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class(BP)).get_editor_property("mesh")
    got_mesh = check.get_editor_property("skeletal_mesh_asset")
    got_anim = check.get_editor_property("anim_class")
    loc = check.get_editor_property("relative_location")
    ok = (got_mesh == mesh and got_anim == anim_class and abs(loc.z + 90.0) < 0.01
          and check.get_editor_property("owner_no_see") and check.get_editor_property("cast_hidden_shadow"))
    log("mesh={} anim={} loc={} owner_no_see={}".format(got_mesh.get_path_name() if got_mesh else None,
        got_anim.get_name() if got_anim else None, loc, check.get_editor_property("owner_no_see")))
    if not ok:
        log("FAILED: values did not stick, not saving")
        return
    unreal.EditorAssetLibrary.save_asset(BP, only_if_is_dirty=False)
    log("SUCCESS")


main()
