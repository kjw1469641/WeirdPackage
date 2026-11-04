import runpy
import traceback
import unreal


SCRIPT = r"E:\unreal\WeirdPackage\Content\Python\configure_delivery_truck_cargo_assets.py"


try:
    runpy.run_path(SCRIPT, run_name="__main__")
except Exception:
    traceback.print_exc()
    unreal.log_error("[TruckCargo] FAILED")
finally:
    unreal.SystemLibrary.quit_editor()
