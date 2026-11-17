"""
Puts every villa module's sockets on one 600 cm lattice (2026-11-16), so unused exits of different modules can meet
face to face and the generator can join them into loops.

Lattice, in 600 cm cells: a 600-wide socket sits on the middle of a cell edge, a 1200-wide socket on the line between
two cells. So lengths are multiples of 600, and 1200-wide rooms entered through a 600 opening take it off-centre
(EntryRelativeLocation Y = -300), like the half-turn stair already does. Junctions become 2x2-cell rooms with the
entrance on one half and side exits over the far cells.

Only lengths, entry offsets, exit sockets, door slots and the delivery marker change. Run with the editor closed;
every module is read back and checked against the lattice before the script reports SUCCESS.
"""
import unreal

MODULE_ROOT = "/Game/Villa/Modules"
UNIT = 600.0

# name -> length, entry (x, y), exits [(x, y, z, yaw, width)], door x positions (None = keep slots as they are)
SPECS = {
    "BP_VillaModule_CorridorShort": dict(length=600.0, entry=(0.0, 0.0), exits=[(600.0, 0.0, 0.0, 0.0, 600.0)], doors=(300.0,)),
    "BP_VillaModule_CorridorLong": dict(length=1200.0, entry=(0.0, 0.0), exits=[(1200.0, 0.0, 0.0, 0.0, 600.0)], doors=(300.0, 900.0)),
    "BP_VillaModule_WideHall": dict(length=1200.0, entry=(0.0, 0.0), exits=[(1200.0, 0.0, 0.0, 0.0, 1200.0)], doors=(300.0, 900.0)),
    "BP_VillaModule_AnomalyLong": dict(length=1800.0, entry=(0.0, 0.0), exits=[(1800.0, 0.0, 0.0, 0.0, 600.0)], doors=(600.0, 1200.0)),
    "BP_VillaModule_AnomalySplit": dict(length=1200.0, entry=(0.0, 0.0),
                                        exits=[(300.0, -600.0, 0.0, -90.0, 600.0), (900.0, 600.0, 0.0, 90.0, 600.0)], doors=None),
    "BP_VillaModule_TJunction": dict(length=1200.0, entry=(0.0, -300.0),
                                     exits=[(900.0, -600.0, 0.0, -90.0, 600.0), (900.0, 600.0, 0.0, 90.0, 600.0)], doors=None),
    "BP_VillaModule_YJunction": dict(length=1200.0, entry=(0.0, -300.0),
                                     exits=[(1200.0, -300.0, 0.0, 0.0, 600.0), (900.0, 600.0, 0.0, 90.0, 600.0)], doors=None),
    "BP_VillaModule_CrossJunction": dict(length=1200.0, entry=(0.0, -300.0),
                                         exits=[(1200.0, -300.0, 0.0, 0.0, 600.0), (900.0, -600.0, 0.0, -90.0, 600.0),
                                                (900.0, 600.0, 0.0, 90.0, 600.0)], doors=None),
    "BP_VillaModule_Transition600To1200": dict(length=600.0, entry=(0.0, -300.0), exits=[(600.0, 0.0, 0.0, 0.0, 1200.0)], doors=None),
    "BP_VillaModule_Transition1200To600": dict(length=600.0, entry=(0.0, 0.0), exits=[(600.0, -300.0, 0.0, 0.0, 600.0)], doors=None),
    "BP_VillaModule_StairGrand": dict(length=1800.0, entry=(0.0, 0.0), exits=[(1800.0, 0.0, 420.0, 0.0, 1200.0)], doors=None),
    "BP_VillaModule_StairHalfTurn": dict(length=1200.0, entry=(0.0, -300.0), exits=[(0.0, 300.0, 420.0, 180.0, 600.0)], doors=None),
}


def log(message):
    print("[VillaGrid] {}".format(message))


def find_path(name):
    registry = unreal.AssetRegistryHelpers.get_asset_registry()
    for data in registry.get_assets_by_path(MODULE_ROOT, recursive=True):
        if str(data.asset_name) == name:
            return str(data.package_name)
    raise RuntimeError("Module {} not found".format(name))


def on_lattice(value, half):
    v = value / UNIT - (0.5 if half else 0.0)
    return abs(v - round(v)) < 1e-3


def socket_on_lattice(entry_width, entry_xy, exit_xy, exit_yaw, exit_width):
    """Exit socket relative to an entry that faces +X; see the module docstring for the lattice."""
    x, y = exit_xy[0] - entry_xy[0], exit_xy[1] - entry_xy[1]
    entry_narrow = abs(entry_width - 600.0) < 1.0
    exit_narrow = abs(exit_width - 600.0) < 1.0
    if round(exit_yaw / 90.0) % 2 == 0:
        return on_lattice(x, False) and on_lattice(y, entry_narrow != exit_narrow)
    return on_lattice(y, entry_narrow) and on_lattice(x, exit_narrow)


def door_slot(x, y, yaw):
    slot = unreal.VillaDoorSlot()
    text = "(RelativeLocation=(X={:.1f},Y={:.1f},Z=0.0),RelativeRotation=(Pitch=0.0,Yaw={:.1f},Roll=0.0),bHalfFloor=False)".format(x, y, yaw)
    if not slot.import_text(text):
        raise RuntimeError("Could not import door slot {}".format(text))
    return slot


def configure(name, spec):
    path = find_path(name)
    blueprint = unreal.EditorAssetLibrary.load_asset(path)
    module = unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class(path))
    old_exits = list(module.get_editor_property("exit_connectors"))
    if len(old_exits) != len(spec["exits"]):
        raise RuntimeError("{} has {} exits, spec has {}".format(name, len(old_exits), len(spec["exits"])))
    entry_width = module.get_editor_property("entry_opening_width")
    for x, y, _, yaw, width in spec["exits"]:
        if not socket_on_lattice(entry_width, spec["entry"], (x, y), yaw, width):
            raise RuntimeError("{} spec exit ({}, {}) is off the lattice".format(name, x, y))

    exits = []
    for old, (x, y, z, yaw, width) in zip(old_exits, spec["exits"]):
        if abs(old.get_editor_property("opening_width") - width) > 1.0:
            raise RuntimeError("{} exit width changed: {} -> {}".format(name, old.get_editor_property("opening_width"), width))
        exits.append(unreal.VillaModuleConnector(
            connector_id=old.get_editor_property("connector_id"),
            relative_location=unreal.Vector(x, y, z),
            relative_rotation=unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw),
            opening_width=width,
            opening_height=old.get_editor_property("opening_height"),
            connection_type=old.get_editor_property("connection_type"),
        ))
    module.set_editor_property("module_length", spec["length"])
    module.set_editor_property("entry_relative_location", unreal.Vector(spec["entry"][0], spec["entry"][1], 0.0))
    module.set_editor_property("exit_connectors", exits)
    marker = module.get_editor_property("delivery_marker_location")
    module.set_editor_property("delivery_marker_location", unreal.Vector(spec["length"] * 0.5, marker.y, marker.z))
    if spec["doors"] is not None:
        old_slots = list(module.get_editor_property("door_slots"))
        wall_y = abs(old_slots[0].get_editor_property("relative_location").y) if old_slots else \
            module.get_editor_property("module_width") * 0.5 - module.get_editor_property("surface_thickness")
        slots = []
        for x in spec["doors"]:
            slots.append(door_slot(x, -wall_y, 90.0))
            slots.append(door_slot(x, wall_y, -90.0))
        module.set_editor_property("door_slots", slots)
    unreal.BlueprintEditorLibrary.compile_blueprint(blueprint)

    # Read back before saving; a mismatch leaves the asset unsaved.
    saved = unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class(path))
    if abs(saved.get_editor_property("module_length") - spec["length"]) > 0.1:
        raise RuntimeError("{} length did not apply".format(name))
    entry = saved.get_editor_property("entry_relative_location")
    for e, (x, y, z, yaw, width) in zip(saved.get_editor_property("exit_connectors"), spec["exits"]):
        loc = e.get_editor_property("relative_location")
        if abs(loc.x - x) > 0.1 or abs(loc.y - y) > 0.1 or abs(loc.z - z) > 0.1:
            raise RuntimeError("{} exit did not apply".format(name))
        if not socket_on_lattice(entry_width, (entry.x, entry.y), (loc.x, loc.y), e.get_editor_property("relative_rotation").yaw, width):
            raise RuntimeError("{} exit is off the lattice after apply".format(name))
    if spec["doors"] is not None and len(saved.get_editor_property("door_slots")) != len(spec["doors"]) * 2:
        raise RuntimeError("{} door slots did not apply".format(name))
    if not unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False):
        raise RuntimeError("Could not save {}".format(path))
    log("{}: length {:.0f}, entry y {:.0f}, exits {}".format(name, spec["length"], spec["entry"][1],
                                                            [(x, y) for x, y, _, _, _ in spec["exits"]]))


def main():
    for name, spec in SPECS.items():
        configure(name, spec)
    log("SUCCESS")


if __name__ == "__main__":
    main()
