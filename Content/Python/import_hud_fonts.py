"""Imports the paper-HUD fonts (Google Fonts, SIL OFL 1.1) as font faces and composite fonts in /Game/UI/Fonts:
F_NotoSansKR (Regular, Bold) for body text and F_NanumPenScript (Regular) for the handwritten stamp.
Sources: E:/unreal/.wp-claude/downloads/{notosanskr,nanumpenscript}. Verifies before saving; ends with [HudFonts] SUCCESS.
"""
import unreal

DEST = "/Game/UI/Fonts"
DOWNLOADS = "E:/unreal/.wp-claude/downloads"
FACES = {
    "NotoSansKR_Regular": DOWNLOADS + "/notosanskr/NotoSansKR-Regular.ttf",
    "NotoSansKR_Bold": DOWNLOADS + "/notosanskr/NotoSansKR-Bold.ttf",
    "NanumPenScript_Regular": DOWNLOADS + "/nanumpen/NanumPenScript-Regular.ttf",
}
FONTS = {
    "F_NotoSansKR": [("Regular", "NotoSansKR_Regular"), ("Bold", "NotoSansKR_Bold")],
    "F_NanumPenScript": [("Regular", "NanumPenScript_Regular")],
}
eal = unreal.EditorAssetLibrary


def log(message):
    unreal.log("[HudFonts] {}".format(message))


def import_faces():
    tasks = []
    for name, path in FACES.items():
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", path)
        task.set_editor_property("destination_path", DEST)
        task.set_editor_property("destination_name", name)
        task.set_editor_property("automated", True)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("save", True)
        tasks.append(task)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    faces = {}
    for name in FACES:
        asset = eal.load_asset(DEST + "/" + name)
        log("face {} -> {}".format(name, asset.get_class().get_name() if asset else None))
        faces[name] = asset
    return faces


def make_font(name, entries, faces):
    full = DEST + "/" + name
    font = eal.load_asset(full) if eal.does_asset_exist(full) else unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        name, DEST, unreal.Font, unreal.FontFactory())
    font.set_editor_property("font_cache_type", unreal.FontCacheType.RUNTIME)
    text = "(DefaultTypeface=(Fonts=({})))".format(",".join(
        '(Name="{}",Font=(FontFaceAsset="{}"))'.format(typeface, faces[face].get_path_name()) for typeface, face in entries))
    composite = unreal.CompositeFont()
    composite.import_text(text)
    font.set_editor_property("composite_font", composite)
    return font


def main():
    faces = import_faces()
    if any(not isinstance(face, unreal.FontFace) for face in faces.values()):
        log("FAILED: a font face did not import")
        return
    ok = True
    for name, entries in FONTS.items():
        font = make_font(name, entries, faces)
        exported = font.get_editor_property("composite_font").export_text()
        good = all(face in exported for _, face in entries)
        log("{}: {} ({})".format(name, "ok" if good else "MISSING FACES", exported[:300]))
        ok = ok and good
        if good:
            eal.save_asset(DEST + "/" + name)
    log("SUCCESS" if ok else "FAILED")


main()
