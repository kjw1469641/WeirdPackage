"""Read-only: how SK_DeliveryTruck builds its normals (LOD build settings, import data)."""
import unreal

mesh = unreal.EditorAssetLibrary.load_asset("/Game/Vehicles/DeliveryTruck/SK_DeliveryTruck")
sub = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
infos = [sub.get_lod_build_settings(mesh, i) for i in range(sub.get_lod_count(mesh))]
for index, info in enumerate(infos):
    build = info
    values = {}
    for key in ("recompute_normals", "recompute_tangents", "use_mikk_t_space", "compute_weighted_normals",
                "use_full_precision_u_vs", "threshold_position", "threshold_tangent_normal"):
        try:
            values[key] = build.get_editor_property(key)
        except Exception as error:  # noqa: BLE001
            values[key] = "?({})".format(error)
    unreal.log("[TruckNormals] LOD{} build {}".format(index, values))
data = mesh.get_editor_property("asset_import_data")
unreal.log("[TruckNormals] import data class {}".format(data.get_class().get_name() if data else None))
if data:
    for key in ("normal_import_method", "normal_generation_method", "compute_weighted_normals"):
        try:
            unreal.log("[TruckNormals] import {} = {}".format(key, data.get_editor_property(key)))
        except Exception as error:  # noqa: BLE001
            unreal.log("[TruckNormals] import {} = ?({})".format(key, error))
unreal.log("[TruckNormals] DONE")
