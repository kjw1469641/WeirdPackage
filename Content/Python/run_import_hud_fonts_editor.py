"""Editor-run wrapper for import_hud_fonts.py (font import needs Slate, so it crashes in the -nullrhi commandlet)."""
import runpy
import traceback
import unreal

try:
    runpy.run_path(r"E:\unreal\WeirdPackage\Content\Python\import_hud_fonts.py", run_name="__main__")
except Exception:
    traceback.print_exc()
    unreal.log_error("[HudFonts] FAILED")
finally:
    unreal.SystemLibrary.quit_editor()
