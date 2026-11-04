import runpy
import traceback
import unreal


SCRIPT = r"E:\unreal\WeirdPackage\Content\Python\fix_replace_truck_cargo_zone.py"


try:
    runpy.run_path(SCRIPT, run_name="__main__")
except Exception:
    traceback.print_exc()
    unreal.log_error("[ReplaceCargoZone] FAILED")
finally:
    unreal.SystemLibrary.quit_editor()
