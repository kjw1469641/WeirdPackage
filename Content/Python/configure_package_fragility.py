"""How each kind of package takes a blow (EPackageFragility; the speeds are on ADeliveryPackage).

Normal: documents, flowers, toy. Fragile: glass, mirror, soda (진우 2026-12-30). A broken mirror sounds like the glass.
Every kind in /Game/DA must be listed here. Saves only when everything checks out. Safe to run again.
"""
import unreal

TAG = "[Fragility]"
F = unreal.PackageFragility
GRADES = {
    "DA_Package_Flowers": F.NORMAL,
    "DA_Package_RecipientNameToy": F.NORMAL,
    "DA_Package_Documents": F.NORMAL,
    "DA_Package_Carbonated": F.FRAGILE,
    "DA_Package_FragileGlass": F.FRAGILE,
    "DA_Package_VintageMirror": F.FRAGILE,
}
eal = unreal.EditorAssetLibrary
found = {p.split(".")[-1] for p in eal.list_assets("/Game/DA", False) if "/DA_Package_" in p}
if found != set(GRADES):
    raise RuntimeError("{} kinds without a grade, or missing: {}".format(TAG, sorted(found ^ set(GRADES))))
assets = {name: eal.load_asset("/Game/DA/" + name) for name in GRADES}
for name, grade in GRADES.items():
    assets[name].set_editor_property("fragility", grade)
# The glass itself plays its break as the outcome of its rule; the mirror's rule is the copy, so its break is "damage".
glass_break = assets["DA_Package_FragileGlass"].get_editor_property("outcome_feedback").export_text()
cue = unreal.WorldFeedbackCue()
cue.import_text(glass_break)
assets["DA_Package_VintageMirror"].set_editor_property("damage_feedback", cue)

errors = [n for n, g in GRADES.items() if assets[n].get_editor_property("fragility") != g]
if assets["DA_Package_VintageMirror"].get_editor_property("damage_feedback").export_text() != glass_break or "SW_GlassBreak" not in glass_break:
    errors.append("mirror sound: " + glass_break)
if errors:
    raise RuntimeError("{} verify failed, nothing saved: {}".format(TAG, errors))
for name in GRADES:
    if not eal.save_asset("/Game/DA/" + name, only_if_is_dirty=False):
        raise RuntimeError("{} save failed {}".format(TAG, name))
    unreal.log("{} {} {}".format(TAG, name, GRADES[name]))
unreal.log(TAG + " SUCCESS")
