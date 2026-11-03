import unreal


TRUCK_BP_PATH = "/Game/testBP/BP_DeliveryTruck"


def safe(obj, name):
    try:
        return obj.get_editor_property(name)
    except Exception as error:
        return "<unavailable: {}>".format(error)


blueprint = unreal.EditorAssetLibrary.load_asset(TRUCK_BP_PATH)
truck_class = unreal.EditorAssetLibrary.load_blueprint_class(TRUCK_BP_PATH)
truck = unreal.get_default_object(truck_class)

for component in truck.get_components_by_class(unreal.ActorComponent):
    print("[LegacyAudit] component={} class={} parent={} location={} rotation={} scale={}".format(
        component.get_name(),
        component.get_class().get_name(),
        safe(component, "attach_parent"),
        safe(component, "relative_location"),
        safe(component, "relative_rotation"),
        safe(component, "relative_scale3d"),
    ))
    for property_name in ("static_mesh", "skeletal_mesh_asset", "anim_class", "physics_asset_override"):
        value = safe(component, property_name)
        if not isinstance(value, str) or not value.startswith("<unavailable"):
            print("[LegacyAudit] {}.{}={}".format(component.get_name(), property_name, value))

subsystem = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
print("[LegacyAudit] subsystem_api={}".format(sorted(
    name for name in dir(subsystem)
    if "subobject" in name.lower() or "delete" in name.lower() or "gather" in name.lower()
)))
for name in sorted(dir(subsystem)):
    if "subobject" not in name.lower() and "delete" not in name.lower() and "gather" not in name.lower():
        continue
    value = getattr(subsystem, name)
    if callable(value) and getattr(value, "__doc__", None):
        print("[LegacyAudit] DOC {}: {}".format(name, value.__doc__))

handles = subsystem.k2_gather_subobject_data_for_blueprint(blueprint)
library = unreal.SubobjectDataBlueprintFunctionLibrary
for handle in handles:
    data = library.get_data(handle)
    obj = library.get_object(data)
    print("[LegacyAudit] subobject={} class={} handle={}".format(
        obj.get_name() if obj else "None",
        obj.get_class().get_name() if obj else "None",
        handle,
    ))
