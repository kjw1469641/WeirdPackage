"""Rebuilds only M_TvScreen (the warehouse TV and sign screen material) with the footprint-averaging filter
(2026-12-08: text on the TV broke up from afar because the widget picture has no mipmaps).
Commandlet (editor closed). Ends with [TvFilter] SUCCESS.
"""
import unreal
import configure_tv_tutorial_assets as tv

PATH = tv.DEST + "/M_TvScreen"


def log(message):
    unreal.log("[TvFilter] {}".format(message))


def main():
    if not tv.make_screen_material():
        log("FAILED: parameters missing")
        return
    mat = unreal.EditorAssetLibrary.load_asset(PATH)
    mel = unreal.MaterialEditingLibrary
    customs = [e for e in unreal.ObjectIterator(unreal.MaterialExpressionCustom) if e.get_outer() == mat]
    log("custom nodes {}".format(len(customs)))
    # Shader statistics read 0 in a -nullrhi commandlet, so the compile is checked in game (a broken material
    # shows the grey default checker on the TV).
    if len(customs) != 1:
        log("FAILED: expected one custom node")
        return
    log("SUCCESS")


if __name__ == "__main__":
    main()
