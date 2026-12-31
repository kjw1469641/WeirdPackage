"""Editor-run wrapper for configure_loading_textures.py (texture import needs Slate, so it crashes in the
-nullrhi commandlet). Run: UnrealEditor.exe <project> -ExecutePythonScript=<this> -unattended -RenderOffscreen."""
import runpy
import traceback
import unreal

try:
    runpy.run_path(r"E:\unreal\WeirdPackage\Content\Python\configure_loading_textures.py", run_name="__main__")
except Exception:
    traceback.print_exc()
    unreal.log_error("[Loading] FAILED")
finally:
    unreal.SystemLibrary.quit_editor()
