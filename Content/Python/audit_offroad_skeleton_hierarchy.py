import unreal


SOURCE_MESH_PATH = "/Game/Vehicles/OffroadCar/SKM_Offroad"

print("[OffroadHierarchy] modifier_api={}".format(sorted(dir(unreal.SkeletonModifier))))
modifier = unreal.SkeletonModifier()
for name in sorted(dir(modifier)):
    value = getattr(modifier, name)
    if callable(value) and not name.startswith("_"):
        doc = getattr(value, "__doc__", None)
        if doc:
            print("[OffroadHierarchy] DOC {}: {}".format(name, doc))

mesh = unreal.EditorAssetLibrary.load_asset(SOURCE_MESH_PATH)
if mesh is None:
    raise RuntimeError("Missing {}".format(SOURCE_MESH_PATH))

if not modifier.set_skeletal_mesh(mesh):
    raise RuntimeError("Could not initialize SkeletonModifier")

for bone_name in modifier.get_all_bone_names():
    parent = None
    for candidate in ("get_parent_name", "get_bone_parent", "get_parent_bone"):
        method = getattr(modifier, candidate, None)
        if callable(method):
            parent = method(bone_name)
            break
    print("[OffroadHierarchy] bone={} parent={} local={}".format(
        bone_name, parent, modifier.get_bone_transform(bone_name, False)
    ))
