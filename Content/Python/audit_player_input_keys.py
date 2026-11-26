"""Read-only: which keys IMC_Player maps to which actions (for the warehouse tutorial board text)."""
import unreal

imc = unreal.EditorAssetLibrary.load_asset("/Game/EnhancedInput/IMC_Player")
mappings = None
for getter in ("get_mappings",):
    if hasattr(imc, getter):
        mappings = getattr(imc, getter)()
if mappings is None:
    data = imc.get_editor_property("default_key_mappings")
    mappings = data.get_editor_property("mappings")
for mapping in mappings:
    action = mapping.get_editor_property("action")
    key = mapping.get_editor_property("key")
    unreal.log("[InputKeys] {} -> {}".format(action.get_name() if action else None, key.get_editor_property("key_name")))
unreal.log("[InputKeys] DONE")
