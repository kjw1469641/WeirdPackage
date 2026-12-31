"""Imports the travel loading screen pictures (SourceArt/loading_screen/T_Load*.png) into /Game/UI/Loading.

UI textures: no mipmaps, UI group, never streamed, clamped, uncompressed. Re-running re-imports over the same assets.
Import needs Slate, so run it through run_loading_textures_editor.py. Ends with [Loading] SUCCESS.
"""
import os
import unreal

DEST = "/Game/UI/Loading"
SRC = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "SourceArt", "loading_screen")
NAMES = tuple(sorted(n[:-4] for n in os.listdir(SRC) if n.startswith("T_Load") and n.endswith(".png")))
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
        unreal.log_error("[Loading] missing " + path)
        good = False
        continue
    for key, value in (("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI),
                       ("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON),
                       ("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS), ("never_stream", True), ("srgb", True),
                       ("address_x", unreal.TextureAddress.TA_CLAMP), ("address_y", unreal.TextureAddress.TA_CLAMP)):
        texture.set_editor_property(key, value)
    good = eal.save_asset(path, only_if_is_dirty=False) and good
    unreal.log("[Loading] {} {}x{}".format(name, texture.blueprint_get_size_x(), texture.blueprint_get_size_y()))
unreal.log("[Loading] SUCCESS") if good else unreal.log_error("[Loading] FAILED")
