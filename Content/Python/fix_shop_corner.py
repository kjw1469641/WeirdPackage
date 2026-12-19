"""The shop corner after the terminal became the parcel vending machine (2026-12-09): in the warehouse map and the
main menu map (its copy), clear the old grey paint on WH_Shop_Terminal and remove the green screen panel that
build_shop put on the old placeholder's front. Commandlet (editor closed). Checks after the change, saves only
when it holds; ends with [ShopCorner] SUCCESS.
"""
import unreal

MAPS = ["/Game/Maps/DeliveryTestMap", "/Game/Maps/L_MainMenu"]
level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def log(message):
    unreal.log("[ShopCorner] {}".format(message))


def is_screen_panel(actor):
    """The old green screen: a thin box in the shop folder at the placeholder's face height (z 112)."""
    if not isinstance(actor, unreal.StaticMeshActor) or not str(actor.get_folder_path()).endswith("Shop"):
        return False
    scale = actor.get_actor_scale3d()
    return abs(actor.get_actor_location().z - 112.0) < 1.0 and abs(scale.y - 0.7) < 0.01 and abs(scale.z - 0.44) < 0.01


def fix_map(path):
    if not level_subsystem.load_level(path):
        log("FAILED: could not open {}".format(path))
        return False
    actors = actor_subsystem.get_all_level_actors()
    terminals = [a for a in actors if a.get_actor_label() == "WH_Shop_Terminal"]
    panels = [a for a in actors if is_screen_panel(a)]
    log("{}: terminals {}, screen panels {}".format(path, len(terminals), len(panels)))
    if len(terminals) != 1:
        log("FAILED: expected one WH_Shop_Terminal")
        return False
    for comp in terminals[0].get_components_by_class(unreal.StaticMeshComponent):
        comp.set_editor_property("override_materials", [])
    for panel in panels:
        actor_subsystem.destroy_actor(panel)
    # Check.
    body = terminals[0].get_components_by_class(unreal.StaticMeshComponent)[0]
    mesh = body.get_editor_property("static_mesh")
    left = [a for a in actor_subsystem.get_all_level_actors() if is_screen_panel(a)]
    overrides = body.get_editor_property("override_materials")
    log("{}: body mesh {}, overrides {}, panels left {}".format(path, mesh.get_name() if mesh else None, len(overrides), len(left)))
    if left or overrides or not mesh or mesh.get_name() != "SM_ShopVendingMachine":
        log("FAILED: check failed in {}, not saved".format(path))
        return False
    return level_subsystem.save_current_level()


def main():
    ok = all([fix_map(path) for path in MAPS])
    log("SUCCESS" if ok else "FAILED")


main()
