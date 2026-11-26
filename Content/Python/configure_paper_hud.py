"""Switches the in-game UI to the code-built paper HUD (진우 picked "B 송장 종이", 2026-11-26):
- BP_WeirdPackagePlayerController.DeliveryHUDWidgetClass = UDeliveryPaperHUDWidget (was WBP_DeliveryHUD)
- BP_DeliveryCharacter's InteractionPromptWidget component: widget class UInteractionPromptWidget (code-built yellow
  tape, was WBP_PackageInteractionPrompt) drawn at its desired size.
Needs the C++ build with those classes. Commandlet (editor closed). Verifies before saving; ends with [PaperHUD] SUCCESS.
"""
import unreal

PC_BP = "/Game/Character/BP_WeirdPackagePlayerController"
CHAR_BP = "/Game/Character/BP_DeliveryCharacter"
eal = unreal.EditorAssetLibrary


def log(message):
    unreal.log("[PaperHUD] {}".format(message))


def main():
    if not hasattr(unreal, "DeliveryPaperHUDWidget"):
        log("FAILED: DeliveryPaperHUDWidget class missing (build first)")
        return
    pc_class = eal.load_blueprint_class(PC_BP)
    pc = unreal.get_default_object(pc_class)
    old = pc.get_editor_property("delivery_hud_widget_class")
    pc.set_editor_property("delivery_hud_widget_class", unreal.DeliveryPaperHUDWidget.static_class())
    log("HUD class {} -> {}".format(old.get_name() if old else None, pc.get_editor_property("delivery_hud_widget_class").get_name()))

    char_class = eal.load_blueprint_class(CHAR_BP)
    character = unreal.get_default_object(char_class)
    prompt = character.get_editor_property("interaction_prompt_widget")
    old_prompt = prompt.get_editor_property("widget_class")
    prompt.set_editor_property("widget_class", unreal.InteractionPromptWidget.static_class())
    prompt.set_editor_property("draw_at_desired_size", True)
    log("prompt class {} -> {}, desired size {}".format(old_prompt.get_name() if old_prompt else None,
                                                        prompt.get_editor_property("widget_class").get_name(),
                                                        prompt.get_editor_property("draw_at_desired_size")))

    ok = (pc.get_editor_property("delivery_hud_widget_class").get_name() == "DeliveryPaperHUDWidget"
          and prompt.get_editor_property("widget_class").get_name() == "InteractionPromptWidget")
    if not ok:
        log("FAILED: verification failed, nothing saved")
        return
    for path in (PC_BP, CHAR_BP):
        unreal.BlueprintEditorLibrary.compile_blueprint(eal.load_asset(path))
        eal.save_asset(path)
    log("SUCCESS")


main()
