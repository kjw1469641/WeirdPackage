"""Imports the paper UI pictures (SourceArt/ui_paper/*.png, made by build_ui_textures.py) into /Game/UI/Paper.

UI textures: no mipmaps, UI group, never streamed, clamped, uncompressed. Re-running re-imports over the same assets.
Import needs Slate, so run it through run_ui_paper_textures_editor.py. Ends with [UiPaper] SUCCESS.
"""
import os
import unreal

DEST = "/Game/UI/Paper"
SRC = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "SourceArt", "ui_paper")
NAMES = ("T_UiPaper", "T_UiShadow", "T_UiFade", "T_UiStampRing")
eal = unreal.EditorAssetLibrary

tasks = []
for name in NAMES:
    task = unreal.AssetImportTask()
    for key, value in (("filename", os.path.join(SRC, name + ".png")), ("destination_path", DEST), ("destination_name", name),
                       ("replace_existing", True), ("automated", True), ("save", False)):
        task.set_editor_property(key, value)
    tasks.append(task)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)

good = True
for name in NAMES:
    path = DEST + "/" + name
    texture = eal.load_asset(path)
    if not texture:
        unreal.log_error("[UiPaper] missing " + path)
        good = False
        continue
    for key, value in (("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI),
                       ("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON),
                       ("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS), ("never_stream", True), ("srgb", True),
                       ("address_x", unreal.TextureAddress.TA_CLAMP), ("address_y", unreal.TextureAddress.TA_CLAMP)):
        texture.set_editor_property(key, value)
    good = eal.save_asset(path, only_if_is_dirty=False) and good
    unreal.log("[UiPaper] {} {}x{}".format(name, texture.blueprint_get_size_x(), texture.blueprint_get_size_y()))
unreal.log("[UiPaper] SUCCESS") if good else unreal.log_error("[UiPaper] FAILED")
