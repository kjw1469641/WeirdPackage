import runpy
import traceback
import unreal


SCRIPT = r"E:\unreal\WeirdPackage\Content\Python\import_delivery_truck_asset.py"


try:
    runpy.run_path(SCRIPT, run_name="__main__")
except Exception:
    traceback.print_exc()
finally:
    unreal.SystemLibrary.quit_editor()
