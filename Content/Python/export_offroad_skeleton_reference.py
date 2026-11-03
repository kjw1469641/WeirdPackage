import unreal


SKELETAL_MESH_PATH = "/Game/Vehicles/OffroadCar/SKM_Offroad"
OUTPUT_PATH = r"E:\ETC\delivery-truck\reference\SKM_Offroad_Reference.fbx"


def main():
    skeletal_mesh = unreal.EditorAssetLibrary.load_asset(SKELETAL_MESH_PATH)
    if skeletal_mesh is None:
        raise RuntimeError("Missing {}.".format(SKELETAL_MESH_PATH))

    task = unreal.AssetExportTask()
    task.set_editor_property("object", skeletal_mesh)
    task.set_editor_property("filename", OUTPUT_PATH)
    task.set_editor_property("automated", True)
    task.set_editor_property("prompt", False)
    task.set_editor_property("replace_identical", True)
    task.set_editor_property("write_empty_files", False)
    if not unreal.Exporter.run_asset_export_task(task):
        raise RuntimeError("Failed to export the offroad skeletal mesh reference.")
    print("[TruckReference] exported={}".format(OUTPUT_PATH))


if __name__ == "__main__":
    main()
