"""Weird package labels: the plain name only, the same as the TV briefing and the journal (2026-12-02, 진우:
"물건 이름만 남기자"). No handling words ("파손 주의", "통풍 필요"): what a package does is for the couriers to find out.

Commandlet (editor closed). Verifies by reading back; saves only when every label is right. Ends with [PackageLabels] SUCCESS.
"""
import unreal

LABELS = {
    "/Game/DA/DA_Package_Carbonated": "탄산음료",
    "/Game/DA/DA_Package_FragileGlass": "유리 공예품",
    "/Game/DA/DA_Package_Flowers": "생화",
    "/Game/DA/DA_Package_VintageMirror": "골동품 거울",
    "/Game/DA/DA_Package_RecipientNameToy": "봉제 인형",
}


def log(message):
    unreal.log("[PackageLabels] {}".format(message))


def main():
    assets = {}
    for path, label in LABELS.items():
        definition = unreal.load_asset(path)
        if not definition:
            log("FAILED: missing {}".format(path))
            return
        before = str(definition.get_editor_property("exterior_label"))
        definition.set_editor_property("exterior_label", label)
        assets[path] = definition
        log("{}: '{}' -> '{}'".format(path.split("/")[-1], before, label))
    for path, label in LABELS.items():
        if str(assets[path].get_editor_property("exterior_label")) != label:
            log("FAILED: {} did not take the new label".format(path))
            return
    for path in LABELS:
        if not unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False):
            log("FAILED: could not save {}".format(path))
            return
    log("SUCCESS")


main()
