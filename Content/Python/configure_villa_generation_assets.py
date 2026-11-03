import unreal


MODULE_FOLDER = "/Game/Villa/Modules"
MATERIAL_PATH = "/Game/Villa/Materials/M_VillaBlockout"
GENERATOR_BP_PATH = "/Game/Villa/BP_VillaLayoutGenerator"
PORTAL_BP_PATH = "/Game/Villa/BP_VillaEntrancePortal"
DEFINITION_PATH = "/Game/DA/DA_VillaGeneration_Default"
TEST_MAP_PATH = "/Game/Maps/L_Villa"
INTERIOR_ORIGIN = unreal.Vector(200000.0, 0.0, 0.0)


MODULE_SPECS = (
    {"name": "BP_VillaModule_Lobby", "kind": "LOBBY", "length": 1200.0, "width": 1200.0, "height": 400.0, "entry_width": 600.0, "connectors": ((1200.0, 0.0, 0.0, 0.0, 600.0, 400.0, "Interior"),), "can_deliver": False, "weight": 1.0},
    {"name": "BP_VillaModule_CorridorShort", "kind": "CORRIDOR", "length": 700.0, "width": 600.0, "height": 400.0, "connectors": ((700.0, 0.0, 0.0, 0.0, 600.0, 400.0, "Interior"),), "can_deliver": True, "weight": 1.8},
    {"name": "BP_VillaModule_CorridorLong", "kind": "CORRIDOR", "length": 1100.0, "width": 600.0, "height": 400.0, "connectors": ((1100.0, 0.0, 0.0, 0.0, 600.0, 400.0, "Interior"),), "can_deliver": True, "weight": 1.35},
    {"name": "BP_VillaModule_CornerLeft", "kind": "CORNER", "length": 600.0, "width": 600.0, "height": 400.0, "connectors": ((300.0, -300.0, 0.0, -90.0, 600.0, 400.0, "Interior"),), "can_deliver": True, "weight": 0.9},
    {"name": "BP_VillaModule_CornerRight", "kind": "CORNER", "length": 600.0, "width": 600.0, "height": 400.0, "connectors": ((300.0, 300.0, 0.0, 90.0, 600.0, 400.0, "Interior"),), "can_deliver": True, "weight": 0.9},
    {"name": "BP_VillaModule_TJunction", "kind": "JUNCTION", "length": 1200.0, "width": 1200.0, "height": 400.0, "connectors": ((600.0, -600.0, 0.0, -90.0, 600.0, 400.0, "Interior"), (600.0, 600.0, 0.0, 90.0, 600.0, 400.0, "Interior")), "can_deliver": True, "weight": 0.55},
    {"name": "BP_VillaModule_YJunction", "kind": "JUNCTION", "length": 1200.0, "width": 1200.0, "height": 400.0, "connectors": ((1200.0, 0.0, 0.0, 0.0, 600.0, 400.0, "Interior"), (600.0, 600.0, 0.0, 90.0, 600.0, 400.0, "Interior")), "can_deliver": True, "weight": 0.42},
    {"name": "BP_VillaModule_CrossJunction", "kind": "JUNCTION", "length": 1200.0, "width": 1200.0, "height": 400.0, "connectors": ((1200.0, 0.0, 0.0, 0.0, 600.0, 400.0, "Interior"), (600.0, -600.0, 0.0, -90.0, 600.0, 400.0, "Interior"), (600.0, 600.0, 0.0, 90.0, 600.0, 400.0, "Interior")), "can_deliver": True, "weight": 0.25},
    {"name": "BP_VillaModule_WideHall", "kind": "CORRIDOR", "length": 800.0, "width": 1200.0, "height": 400.0, "entry_width": 1200.0, "connectors": ((800.0, 0.0, 0.0, 0.0, 1200.0, 400.0, "Interior"),), "can_deliver": True, "weight": 0.55},
    {"name": "BP_VillaModule_Transition600To1200", "kind": "CORRIDOR", "length": 500.0, "width": 1200.0, "height": 400.0, "entry_width": 600.0, "connectors": ((500.0, 0.0, 0.0, 0.0, 1200.0, 400.0, "Interior"),), "can_deliver": False, "weight": 0.35},
    {"name": "BP_VillaModule_Transition1200To600", "kind": "CORRIDOR", "length": 500.0, "width": 1200.0, "height": 400.0, "entry_width": 1200.0, "connectors": ((500.0, 0.0, 0.0, 0.0, 600.0, 400.0, "Interior"),), "can_deliver": False, "weight": 0.7},
    {"name": "BP_VillaModule_StairStraight", "kind": "STAIR", "stair_style": "STRAIGHT_STEPS", "length": 1200.0, "width": 600.0, "height": 400.0, "vertical_rise": 420.0, "connectors": ((1200.0, 0.0, 420.0, 0.0, 600.0, 400.0, "Interior"),), "step_count": 16, "can_deliver": False, "weight": 0.38, "minimum_depth": 2},
    {"name": "BP_VillaModule_StairHalfTurn", "kind": "STAIR", "stair_style": "HALF_TURN", "length": 1100.0, "width": 1200.0, "height": 400.0, "vertical_rise": 420.0, "entry_location": (0.0, -300.0, 0.0), "connectors": ((0.0, 300.0, 420.0, 180.0, 600.0, 400.0, "Interior"),), "step_count": 16, "can_deliver": False, "weight": 0.34, "minimum_depth": 2},
    {"name": "BP_VillaModule_StairGrand", "kind": "STAIR", "stair_style": "GRAND", "length": 1500.0, "width": 1200.0, "height": 400.0, "vertical_rise": 420.0, "entry_width": 1200.0, "connectors": ((1500.0, 0.0, 420.0, 0.0, 1200.0, 400.0, "Interior"),), "step_count": 18, "can_deliver": False, "weight": 0.16, "minimum_depth": 3},
    {"name": "BP_VillaModule_AnomalyLong", "kind": "ANOMALY", "length": 1600.0, "width": 600.0, "height": 400.0, "connectors": ((1600.0, 0.0, 0.0, 0.0, 600.0, 400.0, "Interior"),), "can_deliver": True, "weight": 1.0, "is_anomaly": True, "minimum_depth": 2},
    {"name": "BP_VillaModule_AnomalySplit", "kind": "ANOMALY", "length": 1200.0, "width": 1200.0, "height": 400.0, "entry_width": 1200.0, "connectors": ((350.0, -600.0, 0.0, -90.0, 600.0, 400.0, "Interior"), (850.0, 600.0, 0.0, 90.0, 600.0, 400.0, "Interior")), "can_deliver": True, "weight": 0.8, "is_anomaly": True, "minimum_depth": 2},
    {"name": "BP_VillaModule_End600", "kind": "END_CAP", "length": 100.0, "width": 600.0, "height": 400.0, "entry_width": 600.0, "closes_exit": True, "can_deliver": False, "weight": 1.0, "terminal": True},
    {"name": "BP_VillaModule_End1200", "kind": "END_CAP", "length": 100.0, "width": 1200.0, "height": 400.0, "entry_width": 1200.0, "closes_exit": True, "can_deliver": False, "weight": 1.0, "terminal": True},
)


def save_asset(path):
    if not unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False):
        raise RuntimeError("Failed to save asset: {}".format(path))


def ensure_blueprint(asset_name, package_path, parent_class):
    asset_path = "{}/{}".format(package_path, asset_name)
    if unreal.EditorAssetLibrary.does_asset_exist(asset_path):
        blueprint = unreal.EditorAssetLibrary.load_asset(asset_path)
    else:
        factory = unreal.BlueprintFactory()
        factory.set_editor_property("parent_class", parent_class)
        blueprint = unreal.AssetToolsHelpers.get_asset_tools().create_asset(asset_name, package_path, unreal.Blueprint, factory)
    if blueprint is None:
        raise RuntimeError("Failed to create blueprint: {}".format(asset_path))
    return blueprint, asset_path


def enum_value(enum_type, value_name):
    value = getattr(enum_type, value_name, None)
    if value is None:
        raise RuntimeError("Enum value {}.{} is unavailable.".format(enum_type, value_name))
    return value


def make_connector(index, values):
    return unreal.VillaModuleConnector(
        connector_id="Exit_{}".format(index + 1),
        relative_location=unreal.Vector(values[0], values[1], values[2]),
        relative_rotation=unreal.Rotator(roll=0.0, pitch=0.0, yaw=values[3]),
        opening_width=values[4],
        opening_height=values[5],
        connection_type=values[6],
    )


def ensure_blockout_material():
    if unreal.EditorAssetLibrary.does_asset_exist(MATERIAL_PATH):
        material = unreal.EditorAssetLibrary.load_asset(MATERIAL_PATH)
    else:
        factory = unreal.MaterialFactoryNew()
        material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            "M_VillaBlockout", "/Game/Villa/Materials", unreal.Material, factory
        )
    if material is None:
        raise RuntimeError("Failed to create {}.".format(MATERIAL_PATH))

    # Use mesh UVs rather than world position so the checker remains stable in
    # the remote interior. Keep it two-sided, but let normal scene lighting
    # affect the blockout through the default lit shading model.
    unreal.MaterialEditingLibrary.delete_all_material_expressions(material)
    material.set_editor_property("two_sided", True)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    material.set_editor_property("used_with_instanced_static_meshes", True)

    checker_texture = unreal.load_asset(
        "/Engine/OpenWorldTemplate/LandscapeMaterial/T_GridChecker_A.T_GridChecker_A"
    )
    if checker_texture is None:
        raise RuntimeError("Failed to load the engine checker texture.")

    # Use the texture's native UVs. Avoid unary expression nodes here: UE 5.7
    # Python can save those nodes without their input links, which makes the
    # material fail SM6 compilation and silently fall back to DefaultMaterial.
    checker_sample = unreal.MaterialEditingLibrary.create_material_expression(
        material, unreal.MaterialExpressionTextureSample, -100, 0
    )
    checker_sample.set_editor_property("texture", checker_texture)
    unreal.MaterialEditingLibrary.connect_material_property(
        checker_sample, "RGB", unreal.MaterialProperty.MP_BASE_COLOR
    )
    # Preserve the small visibility floor used by the original blockout
    # material. It remains Default Lit, but unlit-facing walls no longer fall
    # to absolute black when only the directional light reaches the interior.
    visibility_floor = unreal.MaterialEditingLibrary.create_material_expression(
        material, unreal.MaterialExpressionConstant3Vector, 340, -180
    )
    visibility_floor.set_editor_property("constant", unreal.LinearColor(0.045, 0.048, 0.052, 1.0))
    unreal.MaterialEditingLibrary.connect_material_property(
        visibility_floor, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR
    )
    roughness = unreal.MaterialEditingLibrary.create_material_expression(
        material, unreal.MaterialExpressionConstant, 340, 180
    )
    roughness.set_editor_property("r", 0.85)
    unreal.MaterialEditingLibrary.connect_material_property(
        roughness, "", unreal.MaterialProperty.MP_ROUGHNESS
    )
    unreal.MaterialEditingLibrary.recompile_material(material)
    save_asset(MATERIAL_PATH)
    return material


def ensure_module_blueprints(blockout_material):
    module_parent = unreal.load_class(None, "/Script/WeirdPackage.VillaModule")
    if module_parent is None:
        raise RuntimeError("Failed to load VillaModule C++ class.")
    module_classes = {}
    for spec in MODULE_SPECS:
        _, asset_path = ensure_blueprint(spec["name"], MODULE_FOLDER, module_parent)
        generated_class = unreal.EditorAssetLibrary.load_blueprint_class(asset_path)
        if generated_class is None:
            raise RuntimeError("Failed to load generated class: {}".format(asset_path))
        defaults = unreal.get_default_object(generated_class)
        defaults.set_editor_property("module_kind", enum_value(unreal.VillaModuleKind, spec["kind"]))
        defaults.set_editor_property("module_length", spec["length"])
        defaults.set_editor_property("module_width", spec["width"])
        defaults.set_editor_property("module_height", spec["height"])
        entry_location = spec.get("entry_location", (0.0, 0.0, 0.0))
        defaults.set_editor_property("entry_relative_location", unreal.Vector(*entry_location))
        defaults.set_editor_property("entry_relative_rotation", unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0))
        defaults.set_editor_property("entry_opening_width", spec.get("entry_width", 600.0))
        defaults.set_editor_property("entry_opening_height", 400.0)
        defaults.set_editor_property("entry_connection_type", "Interior")
        defaults.set_editor_property("vertical_rise", spec.get("vertical_rise", 0.0))
        defaults.set_editor_property("stair_style", enum_value(unreal.VillaStairStyle, spec.get("stair_style", "RAMP")))
        defaults.set_editor_property("stair_step_count", spec.get("step_count", 14))
        defaults.set_editor_property("exit_yaw_offset", spec.get("exit_yaw", 0.0))
        defaults.set_editor_property("exit_connectors", [make_connector(index, values) for index, values in enumerate(spec.get("connectors", ()))])
        defaults.set_editor_property("selection_weight", spec.get("weight", 1.0))
        defaults.set_editor_property("minimum_depth", spec.get("minimum_depth", 0))
        defaults.set_editor_property("maximum_depth", spec.get("maximum_depth", 100))
        defaults.set_editor_property("is_anomaly_module", spec.get("is_anomaly", False))
        defaults.set_editor_property("terminal_module", spec.get("terminal", False))
        defaults.set_editor_property("has_left_wall", True)
        defaults.set_editor_property("has_right_wall", True)
        defaults.set_editor_property("build_connector_shell", True)
        defaults.set_editor_property("floor_connector_overlap", 12.0)
        defaults.set_editor_property("has_ceiling_light", True)
        defaults.set_editor_property("ceiling_light_intensity", 600.0)
        defaults.set_editor_property("blockout_material", blockout_material)
        defaults.set_editor_property("closes_exit", spec.get("closes_exit", False))
        defaults.set_editor_property("can_host_delivery", spec["can_deliver"])
        defaults.set_editor_property("delivery_marker_location", unreal.Vector(spec["length"] * 0.5, spec["width"] * 0.35, 75.0))
        save_asset(asset_path)
        module_classes[spec["name"]] = generated_class
    return module_classes


def ensure_generation_definition(module_classes):
    definition_class = unreal.load_class(None, "/Script/WeirdPackage.VillaGenerationDefinition")
    if definition_class is None:
        raise RuntimeError("Failed to load VillaGenerationDefinition C++ class.")
    if unreal.EditorAssetLibrary.does_asset_exist(DEFINITION_PATH):
        definition = unreal.EditorAssetLibrary.load_asset(DEFINITION_PATH)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", definition_class)
        definition = unreal.AssetToolsHelpers.get_asset_tools().create_asset("DA_VillaGeneration_Default", "/Game/DA", definition_class, factory)
    if definition is None:
        raise RuntimeError("Failed to create {}.".format(DEFINITION_PATH))
    definition.set_editor_property("floor_height", 420.0)
    definition.set_editor_property("max_placement_attempts_per_module", 32)
    definition.set_editor_property("placement_bounds_inset", 25.0)
    definition.set_editor_property("min_module_count", 28)
    definition.set_editor_property("max_module_count", 40)
    definition.set_editor_property("max_graph_depth", 18)
    definition.set_editor_property("max_generation_radius", 18000.0)
    definition.set_editor_property("max_open_connector_count", 18)
    definition.set_editor_property("max_layout_retries", 30)
    definition.set_editor_property("min_main_path_modules", 12)
    definition.set_editor_property("max_main_path_modules", 18)
    definition.set_editor_property("max_branch_depth", 5)
    definition.set_editor_property("min_anomaly_modules", 1)
    definition.set_editor_property("max_anomaly_modules", 3)
    definition.set_editor_property("entrance_modules", [module_classes["BP_VillaModule_Lobby"]])
    definition.set_editor_property("expansion_modules", [
        module_classes["BP_VillaModule_CorridorShort"], module_classes["BP_VillaModule_CorridorLong"],
        module_classes["BP_VillaModule_CornerLeft"], module_classes["BP_VillaModule_CornerRight"],
        module_classes["BP_VillaModule_TJunction"], module_classes["BP_VillaModule_YJunction"],
        module_classes["BP_VillaModule_CrossJunction"], module_classes["BP_VillaModule_WideHall"],
        module_classes["BP_VillaModule_Transition600To1200"],
        module_classes["BP_VillaModule_Transition1200To600"],
    ])
    definition.set_editor_property("anomaly_modules", [module_classes["BP_VillaModule_AnomalyLong"], module_classes["BP_VillaModule_AnomalySplit"]])
    # Preserve legacy pools for old editor utilities and existing assets.
    definition.set_editor_property("lobby_modules", [module_classes["BP_VillaModule_Lobby"]])
    definition.set_editor_property("corridor_modules", [
        module_classes["BP_VillaModule_CorridorShort"], module_classes["BP_VillaModule_CorridorLong"],
        module_classes["BP_VillaModule_CornerLeft"], module_classes["BP_VillaModule_CornerRight"],
    ])
    definition.set_editor_property("stair_modules", [
        module_classes["BP_VillaModule_StairStraight"],
        module_classes["BP_VillaModule_StairHalfTurn"], module_classes["BP_VillaModule_StairGrand"],
    ])
    # Unused sockets are now blocked by their owning module shell. End-cap
    # actors remain as legacy assets only and are not part of generation.
    definition.set_editor_property("end_cap_modules", [])
    definition.set_editor_property("delivery_addresses", [
        unreal.GeneratedVillaAddress(
            address_id="Delivery_{:02d}".format(index),
            display_address="{}호".format(100 + index),
        )
        for index in range(1, 7)
    ])
    save_asset(DEFINITION_PATH)
    return definition


def ensure_generator_blueprint(definition):
    generator_parent = unreal.load_class(None, "/Script/WeirdPackage.VillaLayoutGenerator")
    if generator_parent is None:
        raise RuntimeError("Failed to load VillaLayoutGenerator C++ class.")
    _, asset_path = ensure_blueprint("BP_VillaLayoutGenerator", "/Game/Villa", generator_parent)
    generator_class = unreal.EditorAssetLibrary.load_blueprint_class(asset_path)
    defaults = unreal.get_default_object(generator_class)
    defaults.set_editor_property("generation_definition", definition)
    defaults.set_editor_property("generate_on_begin_play", True)
    defaults.set_editor_property("use_random_seed", False)
    defaults.set_editor_property("generation_seed", 1337)
    save_asset(asset_path)
    return generator_class


def ensure_portal_blueprint():
    portal_parent = unreal.load_class(None, "/Script/WeirdPackage.VillaEntrancePortal")
    if portal_parent is None:
        raise RuntimeError("Failed to load VillaEntrancePortal C++ class.")
    _, asset_path = ensure_blueprint("BP_VillaEntrancePortal", "/Game/Villa", portal_parent)
    portal_class = unreal.EditorAssetLibrary.load_blueprint_class(asset_path)
    if portal_class is None:
        raise RuntimeError("Failed to load BP_VillaEntrancePortal generated class.")
    save_asset(asset_path)
    return portal_class


def ensure_test_map(generator_class, portal_class, definition):
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if unreal.EditorAssetLibrary.does_asset_exist(TEST_MAP_PATH):
        if not level_subsystem.load_level(TEST_MAP_PATH):
            raise RuntimeError("Failed to load existing test map: {}".format(TEST_MAP_PATH))
    elif not level_subsystem.new_level(TEST_MAP_PATH):
        raise RuntimeError("Failed to create test map: {}".format(TEST_MAP_PATH))
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    existing_actors = actor_subsystem.get_all_level_actors()
    delivery_game_mode = unreal.EditorAssetLibrary.load_blueprint_class("/Game/Game/BP_DeliveryGameMode")
    if delivery_game_mode is None:
        raise RuntimeError("Failed to load /Game/Game/BP_DeliveryGameMode.")
    editor_world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    editor_world.get_world_settings().set_editor_property("default_game_mode", delivery_game_mode)

    generators = [actor for actor in existing_actors if actor.get_class() == generator_class]
    if not generators:
        generator = actor_subsystem.spawn_actor_from_class(generator_class, INTERIOR_ORIGIN, unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0))
        if generator is None:
            raise RuntimeError("Failed to place BP_VillaLayoutGenerator in L_Villa.")
        generator.set_actor_label("Villa Layout Generator")
        generators.append(generator)
    for generator in generators:
        generator.set_actor_location(INTERIOR_ORIGIN, False, False)
        generator.set_editor_property("generation_definition", definition)
        generator.set_editor_property("generate_on_begin_play", True)
        generator.set_editor_property("use_random_seed", False)
        generator.set_editor_property("generation_seed", 1337)

    if not any(isinstance(actor, unreal.PlayerStart) for actor in existing_actors):
        player_start = actor_subsystem.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-250.0, 0.0, 120.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0))
        if player_start is not None:
            player_start.set_actor_label("Villa Player Start")
    directional_lights = [actor for actor in existing_actors if isinstance(actor, unreal.DirectionalLight)]
    if not directional_lights:
        directional_light = actor_subsystem.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0.0, 0.0, 1000.0), unreal.Rotator(roll=0.0, pitch=-35.0, yaw=-45.0))
        if directional_light is not None:
            directional_light.set_actor_label("Villa Blockout Light")
            directional_lights.append(directional_light)
    for directional_light in directional_lights:
        light_component = directional_light.get_component_by_class(unreal.DirectionalLightComponent)
        if light_component is not None:
            light_component.set_editor_property("intensity", 1.0)

    # Remove the temporary diagnostic volume. Project auto exposure is already
    # disabled, so this volume only adds another variable to the test map.
    interior_exposure_volumes = [
        actor for actor in existing_actors
        if isinstance(actor, unreal.PostProcessVolume)
        and actor.get_actor_label() == "Villa Interior Exposure"
    ]
    for interior_exposure in interior_exposure_volumes:
        actor_subsystem.destroy_actor(interior_exposure)

    portals = [actor for actor in existing_actors if actor.get_class() == portal_class]
    while len(portals) < 2:
        portal = actor_subsystem.spawn_actor_from_class(portal_class, unreal.Vector(0.0, 0.0, 110.0), unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0))
        if portal is None:
            raise RuntimeError("Failed to place a villa entrance portal.")
        portals.append(portal)
    for extra_portal in portals[2:]:
        actor_subsystem.destroy_actor(extra_portal)
    exterior_portal, interior_portal = portals[:2]
    exterior_portal.set_actor_label("Villa Exterior Door")
    exterior_portal.set_actor_location(unreal.Vector(0.0, 0.0, 110.0), False, False)
    exterior_portal.set_editor_property("interior_side", False)
    interior_portal.set_actor_label("Villa Interior Door")
    interior_portal.set_actor_location(unreal.Vector(200000.0, 0.0, 110.0), False, False)
    interior_portal.set_editor_property("interior_side", True)
    exterior_portal.set_editor_property("paired_portal", interior_portal)
    interior_portal.set_editor_property("paired_portal", exterior_portal)
    if not level_subsystem.save_current_level():
        raise RuntimeError("Failed to save {}.".format(TEST_MAP_PATH))


def verify_assets(module_classes, definition, generator_class):
    expected_paths = ["{}/{}".format(MODULE_FOLDER, spec["name"]) for spec in MODULE_SPECS]
    expected_paths.append(MATERIAL_PATH)
    expected_paths.extend((DEFINITION_PATH, GENERATOR_BP_PATH, PORTAL_BP_PATH, TEST_MAP_PATH))
    missing_paths = [path for path in expected_paths if not unreal.EditorAssetLibrary.does_asset_exist(path)]
    if missing_paths:
        raise RuntimeError("Missing generated assets: {}".format(", ".join(missing_paths)))
    if len(definition.get_editor_property("expansion_modules")) != 10:
        raise RuntimeError("The default villa definition does not contain ten expansion choices.")
    if len(definition.get_editor_property("anomaly_modules")) != 2:
        raise RuntimeError("The default villa definition does not contain two anomaly choices.")
    if unreal.get_default_object(generator_class).get_editor_property("generation_definition") != definition:
        raise RuntimeError("BP_VillaLayoutGenerator does not reference the default definition.")
    if len(module_classes) != len(MODULE_SPECS):
        raise RuntimeError("Unexpected villa module blueprint count.")


def delete_removed_ramp_assets():
    for asset_path in (
        "/Game/Villa/Modules/BP_VillaModule_StairRamp",
        "/Game/Villa/Modules/BP_VillaModule_Stair",
        "/Game/Villa/Modules/BP_VillaModule_End",
    ):
        if unreal.EditorAssetLibrary.does_asset_exist(asset_path):
            if not unreal.EditorAssetLibrary.delete_asset(asset_path):
                raise RuntimeError("Failed to delete removed ramp module: {}".format(asset_path))


def main():
    print("[CodexVilla] Creating procedural villa interior assets...")
    blockout_material = ensure_blockout_material()
    module_classes = ensure_module_blueprints(blockout_material)
    definition = ensure_generation_definition(module_classes)
    generator_class = ensure_generator_blueprint(definition)
    portal_class = ensure_portal_blueprint()
    ensure_test_map(generator_class, portal_class, definition)
    delete_removed_ramp_assets()
    verify_assets(module_classes, definition, generator_class)
    print("[CodexVilla] VERIFIED: modules, definition, generator, paired door, and L_Villa exist.")
    print("[CodexVilla] SUCCESS: branching procedural villa interior is configured.")


if __name__ == "__main__":
    main()
