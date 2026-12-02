import runpy
import traceback
import unreal


SCRIPT = r"E:\unreal\WeirdPackage\Content\Python\configure_cushion_assets.py"


try:
    runpy.run_path(SCRIPT, run_name="__main__")
except Exception:
    traceback.print_exc()
    unreal.log_error("[CushionAssets] FAILED")
finally:
    unreal.SystemLibrary.quit_editor()
