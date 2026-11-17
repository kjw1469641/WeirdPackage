"""
Adds two villa modules and puts them in DA_VillaGeneration_Default's pools, gated by round (2026-11-15).

  BP_VillaModule_CorridorExtraLong: 2400 cm straight corridor. Doors sit near the ends (300 and 2100 on
    both walls) so the middle leaves room for stacked corridor hazards, including a collapsed floor.
  BP_VillaModule_SplitLevel: one flight of stairs that rises half a floor (210 cm). The generator builds a whole
    half floor of corridors at its top ("1.5 floor"), whose doors carry the numbers of the floor below, and another
    half flight leads on to the next floor (2026-11-16; it used to be a single landing corridor with doors).

Both join the pools from round 5 (UVillaGenerationDefinition::RoundGatedModules). Verifies before saving.
Run with the commandlet after building (needs EVillaStairStyle::SplitLevel and FVillaDoorSlot::bHalfFloor).
"""
import unreal

MODULE_FOLDER = "/Game/Villa/Modules"
MATERIAL_PATH = "/Game/Villa/Materials/M_VillaBlockout"
DEFINITION_PATH = "/Game/DA/DA_VillaGeneration_Default"
GATE_ROUND = 5

LONG = "BP_VillaModule_CorridorExtraLong"
SPLIT = "BP_VillaModule_SplitLevel"
SPECS = {
    LONG: dict(kind="CORRIDOR", style="RAMP", length=2400.0, width=600.0, rise=0.0, steps=14, weight=0.35, min_depth=2,
               doors=((300.0, 0.0, False), (2100.0, 0.0, False))),
    # Half a floor (FloorHeight 420 / 2) over 600 cm, like the straight stair's slope. No doors.
    SPLIT: dict(kind="STAIR", style="STRAIGHT_STEPS", length=600.0, width=600.0, rise=210.0, steps=8, weight=0.3, min_depth=2,
                doors=()),
}


def log(message):
    print("[VillaNewModules] {}".format(message))


def ensure_blueprint(name, parent_class):
    path = "{}/{}".format(MODULE_FOLDER, name)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        blueprint = unreal.EditorAssetLibrary.load_asset(path)
    else:
        factory = unreal.BlueprintFactory()
        factory.set_editor_property("parent_class", parent_class)
        blueprint = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, MODULE_FOLDER, unreal.Blueprint, factory)
    if blueprint is None:
        raise RuntimeError("Could not create {}".format(path))
    return blueprint, path


def connector(length, rise, width):
    return unreal.VillaModuleConnector(
        connector_id="Exit_1",
        relative_location=unreal.Vector(length, 0.0, rise),
        relative_rotation=unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0),
        opening_width=width,
        opening_height=400.0,
        connection_type="Interior",
    )


def door_slot(x, y, z, yaw, half_floor):
    slot = unreal.VillaDoorSlot()
    text = "(RelativeLocation=(X={:.1f},Y={:.1f},Z={:.1f}),RelativeRotation=(Pitch=0.0,Yaw={:.1f},Roll=0.0),bHalfFloor={})".format(
        x, y, z, yaw, "True" if half_floor else "False")
    if not slot.import_text(text):
        raise RuntimeError("Could not import door slot {}".format(text))
    return slot


def configure_module(name, spec, material, parent_class):
    blueprint, path = ensure_blueprint(name, parent_class)
    generated = unreal.EditorAssetLibrary.load_blueprint_class(path)
    module = unreal.get_default_object(generated)
    module.set_editor_property("module_kind", getattr(unreal.VillaModuleKind, spec["kind"]))
    module.set_editor_property("module_length", spec["length"])
    module.set_editor_property("module_width", spec["width"])
    module.set_editor_property("module_height", 400.0)
    module.set_editor_property("entry_relative_location", unreal.Vector(0.0, 0.0, 0.0))
    module.set_editor_property("entry_relative_rotation", unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0))
    module.set_editor_property("entry_opening_width", spec["width"])
    module.set_editor_property("entry_opening_height", 400.0)
    module.set_editor_property("entry_connection_type", "Interior")
    module.set_editor_property("vertical_rise", spec["rise"])
    module.set_editor_property("stair_style", getattr(unreal.VillaStairStyle, spec["style"]))
    module.set_editor_property("stair_step_count", spec["steps"])
    module.set_editor_property("exit_yaw_offset", 0.0)
    module.set_editor_property("exit_connectors", [connector(spec["length"], spec["rise"], spec["width"])])
    module.set_editor_property("selection_weight", spec["weight"])
    module.set_editor_property("minimum_depth", spec["min_depth"])
    module.set_editor_property("maximum_depth", 100)
    module.set_editor_property("is_anomaly_module", False)
    module.set_editor_property("terminal_module", False)
    module.set_editor_property("has_left_wall", True)
    module.set_editor_property("has_right_wall", True)
    module.set_editor_property("build_connector_shell", True)
    module.set_editor_property("floor_connector_overlap", 12.0)
    module.set_editor_property("has_ceiling_light", True)
    module.set_editor_property("ceiling_light_intensity", 600.0)
    module.set_editor_property("blockout_material", material)
    module.set_editor_property("closes_exit", False)
    module.set_editor_property("can_host_delivery", bool(spec["doors"]))
    module.set_editor_property("delivery_marker_location", unreal.Vector(spec["length"] * 0.5, spec["width"] * 0.35, 75.0))
    wall_y = spec["width"] * 0.5 - module.get_editor_property("surface_thickness")
    slots = []
    for x, z, half in spec["doors"]:
        slots.append(door_slot(x, -wall_y, z, 90.0, half))
        slots.append(door_slot(x, wall_y, z, -90.0, half))
    module.set_editor_property("door_slots", slots)
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)
    if not unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False):
        raise RuntimeError("Could not save {}".format(path))

    saved = unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class(path))
    saved_slots = list(saved.get_editor_property("door_slots"))
    if len(saved_slots) != len(slots) or abs(saved.get_editor_property("module_length") - spec["length"]) > 0.1             or abs(saved.get_editor_property("vertical_rise") - spec["rise"]) > 0.1:
        raise RuntimeError("{} did not save as expected".format(name))
    if any(s.get_editor_property("half_floor") != half for s, (_, _, half) in zip(saved_slots[::2], spec["doors"])):
        raise RuntimeError("{} half-floor flags did not save".format(name))
    log("{}: length {:.0f}, {} door slots, style {}".format(name, spec["length"], len(saved_slots), spec["style"]))
    return unreal.EditorAssetLibrary.load_blueprint_class(path)


def main():
    parent_class = unreal.load_class(None, "/Script/WeirdPackage.VillaModule")
    material = unreal.EditorAssetLibrary.load_asset(MATERIAL_PATH)
    definition = unreal.EditorAssetLibrary.load_asset(DEFINITION_PATH)
    if parent_class is None or material is None or definition is None:
        raise RuntimeError("Missing VillaModule class, blockout material or villa definition")

    long_class = configure_module(LONG, SPECS[LONG], material, parent_class)
    split_class = configure_module(SPLIT, SPECS[SPLIT], material, parent_class)

    def add_to(pool_name, module_class):
        pool = list(definition.get_editor_property(pool_name))
        if module_class not in pool:
            pool.append(module_class)
        definition.set_editor_property(pool_name, pool)

    add_to("expansion_modules", long_class)
    add_to("corridor_modules", long_class)
    add_to("stair_modules", split_class)
    gates = []
    for module_class in (long_class, split_class):
        # EditDefaultsOnly struct fields cannot be set one by one from Python; import the struct as text.
        gate = unreal.VillaRoundGatedModule()
        text = "(ModuleClass=\"{}\",MinimumRound={})".format(module_class.get_path_name(), GATE_ROUND)
        if not gate.import_text(text):
            raise RuntimeError("Could not import gate {}".format(text))
        gates.append(gate)
    definition.set_editor_property("round_gated_modules", gates)

    if long_class not in list(definition.get_editor_property("expansion_modules")) \
            or split_class not in list(definition.get_editor_property("stair_modules")) \
            or len(definition.get_editor_property("round_gated_modules")) != 2:
        raise RuntimeError("Villa definition pools did not update")
    if not unreal.EditorAssetLibrary.save_asset(DEFINITION_PATH, only_if_is_dirty=False):
        raise RuntimeError("Could not save {}".format(DEFINITION_PATH))
    log("pools: expansion {}, stairs {}, gated from round {}".format(
        len(definition.get_editor_property("expansion_modules")), len(definition.get_editor_property("stair_modules")), GATE_ROUND))
    log("SUCCESS")


if __name__ == "__main__":
    main()
