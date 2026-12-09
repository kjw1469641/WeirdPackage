"""Imports the warehouse TV art and sounds into /Game/UI/TvTutorial (STORY.md, 2026-12-01).

Sources: SourceArt/tv_tutorial (make_tv_tutorial_art.py + render_tv_tutorial_art.ps1):
- slides/png/slide_01..12.png -> T_TvSlide_01..12, background.png -> T_TvBackground, chief.png -> T_TvChief,
  idle.png -> T_TvIdle (main menu backdrop)
  (UI textures: no mipmaps, UI group, never streamed, UserInterface2D compression)
- sounds/blip.wav, chime.wav, jingle.wav -> SW_TvBlip, SW_TvChime, SW_TvJingle
- M_TvScreen: the TV screen material (widget picture averaged over each screen pixel x tint, unclamped so the
  screen can glow). fix_tv_screen_filter.py rebuilds only this material.
Re-running re-imports over the same assets. Commandlet (editor closed). Verifies by loading; ends with [TvAssets] SUCCESS.
"""
import os
import unreal

DEST = "/Game/UI/TvTutorial"
SRC = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "SourceArt", "tv_tutorial")
eal = unreal.EditorAssetLibrary

TEXTURES = [("slides/png/slide_%02d.png" % i, "T_TvSlide_%02d" % i) for i in range(1, 13)]
TEXTURES += [("slides/png/background.png", "T_TvBackground"), ("slides/png/chief.png", "T_TvChief"),
             ("slides/png/idle.png", "T_TvIdle")]
SCREEN_GAIN = float(os.environ.get("WP_TV_GAIN", "3.0"))
# Box filter over the screen pixel's footprint in the picture (up to MAX_TAPS x MAX_TAPS bilinear taps).
FOOTPRINT_AVERAGE_HLSL = """
float W, H;
Tex.GetDimensions(W, H);
float2 dx = ddx(UV);
float2 dy = ddy(UV);
int nx = clamp((int)ceil(length(dx * float2(W, H))), 1, 10);
int ny = clamp((int)ceil(length(dy * float2(W, H))), 1, 10);
float3 sum = 0;
[loop] for (int i = 0; i < nx; i++)
{
    [loop] for (int j = 0; j < ny; j++)
    {
        float2 o = dx * ((i + 0.5) / nx - 0.5) + dy * ((j + 0.5) / ny - 0.5);
        sum += Tex.SampleLevel(TexSampler, UV + o, 0).rgb;
    }
}
return sum / (nx * ny);
"""
SOUNDS = [("sounds/blip.wav", "SW_TvBlip"), ("sounds/chime.wav", "SW_TvChime"), ("sounds/jingle.wav", "SW_TvJingle")]


def log(message):
    unreal.log("[TvAssets] {}".format(message))


def import_files(pairs):
    tasks = []
    for rel, name in pairs:
        path = os.path.join(SRC, rel)
        if not os.path.exists(path):
            log("FAILED: missing source {}".format(path))
            return False
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", path)
        task.set_editor_property("destination_path", DEST)
        task.set_editor_property("destination_name", name)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("automated", True)
        task.set_editor_property("save", False)
        tasks.append(task)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    return True


def make_screen_material():
    """M_TvScreen: unlit opaque, emissive = widget picture (SlateUI) x TintColorAndOpacity. The engine's widget
    materials clamp the tint at 1, so the TV stayed dim in the warehouse (EV -4); this one lets AWarehouseTv's
    ScreenBrightness (the tint) go above 1."""
    path = DEST + "/M_TvScreen"
    mel = unreal.MaterialEditingLibrary
    if eal.does_asset_exist(path):
        # The placed TV references it, so it cannot be deleted: rebuild its graph in place.
        mat = eal.load_asset(path)
        mel.delete_all_material_expressions(mat)
    else:
        mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_TvScreen", DEST, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    # The widget render target has no mipmaps, so from afar one screen pixel skipped over ~10 picture pixels and the
    # text broke up and shimmered (2026-12-08). The custom node averages every picture pixel the screen pixel covers.
    tex = mel.create_material_expression(mat, unreal.MaterialExpressionTextureObjectParameter, -900, 0)
    tex.set_editor_property("parameter_name", "SlateUI")
    tex.set_editor_property("texture", eal.load_asset(DEST + "/T_TvBackground"))
    uv = mel.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -900, 200)
    filt = mel.create_material_expression(mat, unreal.MaterialExpressionCustom, -600, 0)
    filt.set_editor_property("description", "FootprintAverage")
    filt.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    inputs = []
    for name in ("Tex", "UV"):
        custom_input = unreal.CustomInput()
        custom_input.set_editor_property("input_name", name)
        inputs.append(custom_input)
    filt.set_editor_property("inputs", inputs)
    filt.set_editor_property("code", FOOTPRINT_AVERAGE_HLSL)
    mel.connect_material_expressions(tex, "", filt, "Tex")
    mel.connect_material_expressions(uv, "", filt, "UV")
    tint = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -700, 320)
    tint.set_editor_property("parameter_name", "TintColorAndOpacity")
    tint.set_editor_property("default_value", unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
    mul = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -350, 120)
    mel.connect_material_expressions(filt, "", mul, "A")
    mel.connect_material_expressions(tint, "RGB", mul, "B")
    # Extra gain on top (the warehouse's manual exposure pressed the screen down to grey; tune here without a build).
    gain = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -350, 360)
    gain.set_editor_property("parameter_name", "ScreenGain")
    gain.set_editor_property("default_value", SCREEN_GAIN)
    out = mel.create_material_expression(mat, unreal.MaterialExpressionMultiply, -150, 160)
    mel.connect_material_expressions(mul, "", out, "A")
    mel.connect_material_expressions(gain, "", out, "B")
    mel.connect_material_property(out, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(mat)
    eal.save_asset(path, only_if_is_dirty=False)
    names = [str(n) for n in mel.get_texture_parameter_names(mat)] + [str(n) for n in mel.get_vector_parameter_names(mat)]
    log("M_TvScreen parameters {}".format(names))
    return "SlateUI" in names and "TintColorAndOpacity" in names


def main():
    if not import_files(TEXTURES) or not import_files(SOUNDS):
        return
    ok = True
    for _, name in TEXTURES:
        path = DEST + "/" + name
        texture = eal.load_asset(path)
        if not isinstance(texture, unreal.Texture2D):
            log("FAILED: {} did not import as a texture".format(path))
            ok = False
            continue
        texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
        texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        texture.set_editor_property("never_stream", True)
        eal.save_asset(path, only_if_is_dirty=False)
        log("{} {}x{}".format(name, texture.blueprint_get_size_x(), texture.blueprint_get_size_y()))
    for _, name in SOUNDS:
        path = DEST + "/" + name
        sound = eal.load_asset(path)
        if not isinstance(sound, unreal.SoundWave):
            log("FAILED: {} did not import as a sound".format(path))
            ok = False
            continue
        eal.save_asset(path, only_if_is_dirty=False)
        log("{} {:.2f}s".format(name, sound.get_editor_property("duration")))
    ok = make_screen_material() and ok
    log("SUCCESS" if ok else "FAILED: see above")


if __name__ == "__main__":
    main()
