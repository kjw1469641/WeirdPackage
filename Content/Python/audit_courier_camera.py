"""Read-only (2026-12-21, per-courier camera height): the character BP's capsule, body mesh and camera placement, and
the first-person arms settings. Ends with [CameraAudit] SUCCESS."""
import unreal


def log(m):
    print("[CameraAudit] {}".format(m))


def main():
    bp_path = "/Game/Character/BP_DeliveryCharacter"
    bp = unreal.EditorAssetLibrary.load_blueprint_class(bp_path)
    cdo = unreal.get_default_object(bp)
    capsule = cdo.get_editor_property("capsule_component")
    log("capsule half {} radius {}".format(capsule.get_editor_property("capsule_half_height"),
                                         capsule.get_editor_property("capsule_radius")))
    mesh = cdo.get_editor_property("mesh")
    log("mesh loc {} rot {} scale {}".format(mesh.get_editor_property("relative_location"),
                                           mesh.get_editor_property("relative_rotation"),
                                           mesh.get_editor_property("relative_scale3d")))
    for f in ("base_eye_height", "crouched_eye_height", "first_person_shoulder_offset", "first_person_arms_scale",
              "carry_shoulder_offset", "flashlight_offset"):
        try:
            log("cdo {} = {}".format(f, cdo.get_editor_property(f)))
        except Exception as e:
            log("cdo {} ? {}".format(f, e))
    # Blueprint-added components (the camera lives there).
    sub = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    blueprint = unreal.load_asset(bp_path)
    handles = sub.k2_gather_subobject_data_for_blueprint(blueprint)
    for h in handles:
        data = unreal.SubobjectDataBlueprintFunctionLibrary.get_data(h)
        obj = unreal.SubobjectDataBlueprintFunctionLibrary.get_object(data)
        if isinstance(obj, unreal.SceneComponent):
            parent = obj.get_attach_parent()
            log("comp {} ({}) loc {} rot {} parent {} socket {}".format(
                obj.get_name(), obj.get_class().get_name(), obj.get_editor_property("relative_location"),
                obj.get_editor_property("relative_rotation"), parent.get_name() if parent else "-",
                obj.get_attach_socket_name()))
    log("SUCCESS")


main()
