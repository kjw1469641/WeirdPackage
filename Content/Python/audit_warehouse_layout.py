"""Read-only: lists every actor in the warehouse map with class, location and world bounds (for the dreamcore interior)."""
import unreal

MAP = "/Game/Maps/DeliveryTestMap"


def main():
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not level_subsystem.load_level(MAP):
        print("[WarehouseLayout] could not load {}".format(MAP))
        return
    actors = actor_subsystem.get_all_level_actors()
    print("[WarehouseLayout] {} actors".format(len(actors)))
    for a in sorted(actors, key=lambda x: x.get_class().get_name()):
        loc = a.get_actor_location()
        rot = a.get_actor_rotation()
        origin, extent = a.get_actor_bounds(False)
        extra = ""
        if isinstance(a, unreal.StaticMeshActor):
            smc = a.static_mesh_component
            mesh = smc.static_mesh
            mats = [m.get_name() if m else "None" for m in smc.get_materials()]
            extra = " mesh={} mats={} scale={}".format(mesh.get_name() if mesh else None, mats, a.get_actor_scale3d())
        elif isinstance(a, unreal.Light):
            lc = a.light_component
            extra = " intensity={} color={}".format(lc.intensity, lc.light_color)
        print("[WarehouseLayout] {} | {} | loc=({:.0f},{:.0f},{:.0f}) yaw={:.0f} | bounds origin=({:.0f},{:.0f},{:.0f}) ext=({:.0f},{:.0f},{:.0f}){}".format(
            a.get_actor_label(), a.get_class().get_name(), loc.x, loc.y, loc.z, rot.yaw,
            origin.x, origin.y, origin.z, extent.x, extent.y, extent.z, extra))
    print("[WarehouseLayout] DONE")


if __name__ == "__main__":
    try:
        main()
    finally:
        unreal.SystemLibrary.quit_editor()
