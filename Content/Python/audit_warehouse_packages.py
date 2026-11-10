"""Read-only: lists delivery packages placed by hand in the warehouse/test maps and their label data."""
import unreal

MAPS = ["/Game/Maps/DeliveryTestMap", "/Game/Maps/TestMap", "/Game/Maps/L_Neighborhood"]


def main():
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for path in MAPS:
        if not level_subsystem.load_level(path):
            print("[AuditPackages] could not load {}".format(path))
            continue
        packages = [a for a in actor_subsystem.get_all_level_actors() if isinstance(a, unreal.DeliveryPackage)]
        print("[AuditPackages] {}: {} placed packages".format(path, len(packages)))
        for p in packages:
            print("[AuditPackages]   {} class={} address={} recipient='{}' display='{}' required={}".format(
                p.get_actor_label(), p.get_class().get_name(), p.get_editor_property("delivery_address_id"),
                p.get_editor_property("recipient_name"), p.get_editor_property("display_address"),
                p.get_editor_property("required_for_round")))
    print("[AuditPackages] DONE")


if __name__ == "__main__":
    try:
        main()
    finally:
        unreal.SystemLibrary.quit_editor()
