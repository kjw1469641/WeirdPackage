import unreal


for type_name in sorted(name for name in dir(unreal) if "skeleton" in name.lower() or "skeletalmesh" in name.lower()):
    value = getattr(unreal, type_name)
    for method_name in sorted(name for name in dir(value) if "bone" in name.lower() or "reference" in name.lower() or "skeleton" in name.lower()):
        method = getattr(value, method_name, None)
        doc = getattr(method, "__doc__", None)
        if doc:
            print("[SkeletonAPI] {}.{}: {}".format(type_name, method_name, doc))

for subsystem_name in ("SkeletalMeshEditorSubsystem", "AnimationBlueprintLibrary"):
    subsystem_type = getattr(unreal, subsystem_name, None)
    if subsystem_type is None:
        continue
    target = unreal.get_editor_subsystem(subsystem_type) if "Subsystem" in subsystem_name else subsystem_type
    for method_name in sorted(name for name in dir(target) if "bone" in name.lower() or "reference" in name.lower() or "skeleton" in name.lower()):
        method = getattr(target, method_name, None)
        doc = getattr(method, "__doc__", None)
        print("[SkeletonAPI] {}.{}: {}".format(subsystem_name, method_name, doc))
