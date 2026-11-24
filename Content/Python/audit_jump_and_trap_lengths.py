"""Read-only: the courier's jump numbers (to work out how far a running jump goes) and the villa hole lengths the
generator blueprint and the placed generators actually use (they may override the C++ defaults). Ends with [JumpAudit] DONE."""
import unreal


def log(message):
    print("[JumpAudit] {}".format(message))


char_cls = unreal.EditorAssetLibrary.load_blueprint_class("/Game/Character/BP_DeliveryCharacter")
char = unreal.get_default_object(char_cls)
move = char.get_editor_property("character_movement")
world_gravity = 980.0
for name in ("jump_z_velocity", "gravity_scale", "air_control", "max_walk_speed", "braking_deceleration_falling", "falling_lateral_friction"):
    log("movement {} = {}".format(name, move.get_editor_property(name)))
for name in ("walk_speed", "sprint_speed"):
    log("character {} = {}".format(name, char.get_editor_property(name)))
vz = move.get_editor_property("jump_z_velocity")
g = world_gravity * move.get_editor_property("gravity_scale")
air = 2.0 * vz / g if g > 0 else 0.0
for speed in (char.get_editor_property("walk_speed"), char.get_editor_property("sprint_speed")):
    log("flat jump at {:.0f} cm/s: {:.2f} s in the air, {:.0f} cm".format(speed, air, speed * air))


def trap_values(obj, label):
    for name in ("floor_trap_length_by_level", "collapsed_floor_length_by_level"):
        v = obj.get_editor_property(name)
        log("{} {} = ({:.0f}, {:.0f}, {:.0f})".format(label, name, v.get_editor_property("level1"), v.get_editor_property("level2"), v.get_editor_property("level3")))


gen_cls = unreal.EditorAssetLibrary.load_blueprint_class("/Game/Villa/BP_VillaLayoutGenerator")
trap_values(unreal.get_default_object(gen_cls), "BP default")
level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
for map_path in ("/Game/Maps/L_Villa", "/Game/Maps/L_Neighborhood", "/Game/Maps/DeliveryTestMap", "/Game/Maps/TestMap"):
    if not unreal.EditorAssetLibrary.does_asset_exist(map_path):
        continue
    if not level_subsystem.load_level(map_path):
        log("could not open {}".format(map_path))
        continue
    for actor in actor_subsystem.get_all_level_actors():
        if isinstance(actor, unreal.VillaLayoutGenerator):
            trap_values(actor, "{} {}".format(map_path.split("/")[-1], actor.get_actor_label()))
log("DONE")
