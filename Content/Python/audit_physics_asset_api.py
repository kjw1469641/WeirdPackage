import unreal


for name in sorted(name for name in dir(unreal) if "physics" in name.lower() or "bodysetup" in name.lower()):
    print("[PhysicsAPI] unreal.{}".format(name))

for subsystem_name in (
    "PhysicsAssetEditorSubsystem",
    "SkeletalMeshEditorSubsystem",
):
    subsystem_type = getattr(unreal, subsystem_name, None)
    if subsystem_type is None:
        continue
    subsystem = unreal.get_editor_subsystem(subsystem_type)
    print("[PhysicsAPI] subsystem={}".format(subsystem_name))
    for name in sorted(name for name in dir(subsystem) if "body" in name.lower() or "physics" in name.lower() or "asset" in name.lower()):
        print("[PhysicsAPI] {}.{}".format(subsystem_name, name))
        value = getattr(subsystem, name)
        if getattr(value, "__doc__", None):
            print("[PhysicsAPI] DOC {}.{}: {}".format(subsystem_name, name, value.__doc__))

factory_type = getattr(unreal, "PhysicsAssetFactory", None)
if factory_type:
    factory = factory_type()
    print("[PhysicsAPI] factory properties={}".format(sorted(name for name in dir(factory) if "mesh" in name.lower() or "target" in name.lower())))
