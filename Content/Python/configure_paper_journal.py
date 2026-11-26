"""Switches the journal and the round-end confirmation to the code-built clipboard look (진우 picked
"A 클립보드 장부", 2026-11-26): BP_WeirdPackagePlayerController.DeliveryJournalWidgetClass = UDeliveryJournalWidget and
RoundEndConfirmationWidgetClass = UDeliveryRoundEndConfirmationWidget (both build their own tree when there is no
widget blueprint). The old WBP_DeliveryJournal / WBP_RoundEndConfirmation stay. Needs the C++ build.
Commandlet (editor closed). Verifies before saving; ends with [PaperJournal] SUCCESS.
"""
import unreal

PC_BP = "/Game/Character/BP_WeirdPackagePlayerController"
eal = unreal.EditorAssetLibrary


def log(message):
    unreal.log("[PaperJournal] {}".format(message))


def main():
    pc = unreal.get_default_object(eal.load_blueprint_class(PC_BP))
    changes = (("delivery_journal_widget_class", unreal.DeliveryJournalWidget),
               ("round_end_confirmation_widget_class", unreal.DeliveryRoundEndConfirmationWidget))
    for prop, cls in changes:
        old = pc.get_editor_property(prop)
        pc.set_editor_property(prop, cls.static_class())
        log("{}: {} -> {}".format(prop, old.get_name() if old else None, pc.get_editor_property(prop).get_name()))
    ok = all(pc.get_editor_property(prop).get_name() == cls.static_class().get_name() for prop, cls in changes)
    if not ok:
        log("FAILED: verification failed, not saved")
        return
    unreal.BlueprintEditorLibrary.compile_blueprint(eal.load_asset(PC_BP))
    eal.save_asset(PC_BP)
    log("SUCCESS")


main()
