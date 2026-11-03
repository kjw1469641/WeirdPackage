import unreal


FLASHLIGHT_ACTION_PATH = "/Game/EnhancedInput/IA_Flashlight"
PLAYER_MAPPING_CONTEXT_PATH = "/Game/EnhancedInput/IMC_Player"
DELIVERY_CHARACTER_BP_PATH = "/Game/Character/BP_DeliveryCharacter"
LOSS_VOLUME_BP_PATH = "/Game/testBP/BP_PackageLossVolume"
PACKAGE_DEFINITION_PATHS = (
    "/Game/DA/DA_Package_Carbonated",
    "/Game/DA/DA_Package_Flowers",
    "/Game/DA/DA_Package_FragileGlass",
    "/Game/DA/DA_Package_RecipientNameToy",
    "/Game/DA/DA_Package_VintageMirror",
)
LOSS_RATING_PENALTY = -0.5


def require_asset(path):
    asset = unreal.EditorAssetLibrary.load_asset(path)
    if asset is None:
        raise RuntimeError("Required asset was not found: {}".format(path))
    return asset


def save_asset(path):
    if not unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False):
        raise RuntimeError("Failed to save asset: {}".format(path))


def get_input_action_factory():
    factory_type = getattr(unreal, "InputAction_Factory", None)
    if factory_type is None:
        factory_type = getattr(unreal, "InputActionFactory", None)
    if factory_type is None:
        raise RuntimeError("The Enhanced Input action factory is unavailable.")
    return factory_type()


def ensure_flashlight_action():
    action = None
    if unreal.EditorAssetLibrary.does_asset_exist(FLASHLIGHT_ACTION_PATH):
        action = unreal.EditorAssetLibrary.load_asset(FLASHLIGHT_ACTION_PATH)
    else:
        action = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            "IA_Flashlight",
            "/Game/EnhancedInput",
            unreal.InputAction,
            get_input_action_factory(),
        )
    if action is None:
        raise RuntimeError("Failed to create IA_Flashlight.")

    action.set_editor_property("value_type", unreal.InputActionValueType.BOOLEAN)
    save_asset(FLASHLIGHT_ACTION_PATH)
    return action


def make_key(key_name):
    try:
        return unreal.Key(key_name)
    except TypeError:
        key = unreal.Key()
        key.set_editor_property("key_name", key_name)
        return key


def get_context_mappings(mapping_context):
    mapping_data = mapping_context.get_editor_property("default_key_mappings")
    return list(mapping_data.get_editor_property("mappings"))


def is_action_key_mapping(mapping, action, key_name):
    mapped_action = mapping.get_editor_property("action")
    mapped_key = mapping.get_editor_property("key")
    return mapped_action == action and str(mapped_key.get_editor_property("key_name")) == key_name


def ensure_mapping(action):
    mapping_context = require_asset(PLAYER_MAPPING_CONTEXT_PATH)
    flashlight_key = make_key("F")

    matching_count = sum(
        1 for mapping in get_context_mappings(mapping_context)
        if is_action_key_mapping(mapping, action, "F")
    )
    while matching_count > 1:
        mapping_context.unmap_key(action, flashlight_key)
        matching_count -= 1
    if matching_count == 0:
        mapping_context.map_key(action, flashlight_key)

    save_asset(PLAYER_MAPPING_CONTEXT_PATH)


def assign_action_to_character(action):
    character_class = unreal.EditorAssetLibrary.load_blueprint_class(DELIVERY_CHARACTER_BP_PATH)
    if character_class is None:
        raise RuntimeError("Failed to load BP_DeliveryCharacter generated class.")

    character_defaults = unreal.get_default_object(character_class)
    character_defaults.set_editor_property("flashlight_action", action)
    save_asset(DELIVERY_CHARACTER_BP_PATH)


def ensure_loss_volume_blueprint():
    if unreal.EditorAssetLibrary.does_asset_exist(LOSS_VOLUME_BP_PATH):
        return require_asset(LOSS_VOLUME_BP_PATH)

    parent_class = unreal.load_class(None, "/Script/WeirdPackage.PackageLossVolume")
    if parent_class is None:
        raise RuntimeError("Failed to load the PackageLossVolume C++ class.")

    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", parent_class)
    blueprint = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        "BP_PackageLossVolume",
        "/Game/testBP",
        unreal.Blueprint,
        factory,
    )
    if blueprint is None:
        raise RuntimeError("Failed to create BP_PackageLossVolume.")

    save_asset(LOSS_VOLUME_BP_PATH)
    return blueprint


def configure_package_definitions():
    for path in PACKAGE_DEFINITION_PATHS:
        package_definition = require_asset(path)
        package_definition.set_editor_property("loss_rating_penalty", LOSS_RATING_PENALTY)
        save_asset(path)


def verify_configuration(flashlight_action):
    if flashlight_action.get_editor_property("value_type") != unreal.InputActionValueType.BOOLEAN:
        raise RuntimeError("IA_Flashlight is not a Digital (Bool) input action.")

    mapping_context = require_asset(PLAYER_MAPPING_CONTEXT_PATH)
    has_mapping = False
    for mapping in get_context_mappings(mapping_context):
        if is_action_key_mapping(mapping, flashlight_action, "F"):
            has_mapping = True
            break
    if not has_mapping:
        raise RuntimeError("IMC_Player does not contain the IA_Flashlight -> F mapping.")

    character_class = unreal.EditorAssetLibrary.load_blueprint_class(DELIVERY_CHARACTER_BP_PATH)
    character_defaults = unreal.get_default_object(character_class)
    if character_defaults.get_editor_property("flashlight_action") != flashlight_action:
        raise RuntimeError("BP_DeliveryCharacter does not reference IA_Flashlight.")

    if not unreal.EditorAssetLibrary.does_asset_exist(LOSS_VOLUME_BP_PATH):
        raise RuntimeError("BP_PackageLossVolume was not created.")

    for path in PACKAGE_DEFINITION_PATHS:
        package_definition = require_asset(path)
        actual_penalty = package_definition.get_editor_property("loss_rating_penalty")
        if abs(actual_penalty - LOSS_RATING_PENALTY) > 0.0001:
            raise RuntimeError("Unexpected loss penalty on {}: {}".format(path, actual_penalty))

    print("[CodexSetup] VERIFIED: IA_Flashlight is Digital (Bool).")
    print("[CodexSetup] VERIFIED: IMC_Player maps IA_Flashlight to F.")
    print("[CodexSetup] VERIFIED: BP_DeliveryCharacter references IA_Flashlight.")
    print("[CodexSetup] VERIFIED: BP_PackageLossVolume exists.")
    print("[CodexSetup] VERIFIED: five package definitions use LossRatingPenalty = -0.5.")


def main():
    print("[CodexSetup] Configuring flashlight and package-loss assets...")
    flashlight_action = ensure_flashlight_action()
    ensure_mapping(flashlight_action)
    assign_action_to_character(flashlight_action)
    ensure_loss_volume_blueprint()
    configure_package_definitions()
    verify_configuration(flashlight_action)
    print("[CodexSetup] SUCCESS: flashlight and package-loss assets are configured.")


if __name__ == "__main__":
    main()
