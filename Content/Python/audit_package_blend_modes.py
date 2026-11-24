"""Read-only: which materials the package boxes use and whether they are translucent (the held box hides / shows the
first-person arms behind it). Ends with [PkgMat] DONE."""
import unreal


def log(message):
    print("[PkgMat] {}".format(message))


seen = set()
for asset in unreal.EditorAssetLibrary.list_assets("/Game", recursive=True, include_folder=False):
    name = asset.split("/")[-1].split(".")[0]
    if not name.startswith("BP_Package") and not name.startswith("BP_DeliveryPackage"):
        continue
    bp = unreal.EditorAssetLibrary.load_asset(asset)
    cls = unreal.EditorAssetLibrary.load_blueprint_class(asset) if bp else None
    cdo = unreal.get_default_object(cls) if cls else None
    if cdo is None:
        continue
    for comp in cdo.get_components_by_class(unreal.StaticMeshComponent):
        mats = comp.get_materials() if hasattr(comp, "get_materials") else []
        for m in mats:
            if m is None:
                continue
            base = m.get_base_material() if hasattr(m, "get_base_material") else m
            key = (name, m.get_path_name())
            if key in seen:
                continue
            seen.add(key)
            blend = base.get_editor_property("blend_mode") if base else None
            log("{} comp={} mat={} base={} blend={}".format(name, comp.get_name(), m.get_path_name(), base.get_path_name() if base else None, blend))
log("DONE")
