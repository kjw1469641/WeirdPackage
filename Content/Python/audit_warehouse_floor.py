"""Read-only: the warehouse map's Floor actor(s): mesh, scale, bounds, simple collision shapes, collision preset.
(Ragdoll bodies sinking through the floor, 2026-12-20.) Ends with [FloorAudit] DONE."""
import unreal

def log(m):
    print("[FloorAudit] {}".format(m))

unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level("/Game/Maps/DeliveryTestMap")
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
for a in actors:
    label = a.get_actor_label()
    if "floor" not in label.lower() and "ground" not in label.lower():
        continue
    for comp in a.get_components_by_class(unreal.StaticMeshComponent):
        sm = comp.static_mesh
        origin, extent = a.get_actor_bounds(False)
        log("{} comp={} mesh={} loc={} scale={} bounds origin={} extent={}".format(
            label, comp.get_name(), sm.get_path_name() if sm else None, a.get_actor_location(), a.get_actor_scale3d(), origin, extent))
        log("  profile={} collision_enabled={} obj_type={} resp_PhysicsBody={}".format(
            comp.get_collision_profile_name(), comp.get_collision_enabled(), comp.get_collision_object_type(),
            comp.get_collision_response_to_channel(unreal.CollisionChannel.ECC_PHYSICS_BODY)))
        if sm:
            bs = sm.get_editor_property("body_setup")
            geom = bs.get_editor_property("agg_geom")
            log("  trace_flag={} boxes={} convex={} spheres={}".format(
                bs.get_editor_property("collision_trace_flag"),
                [(b.get_editor_property("center"), b.get_editor_property("x"), b.get_editor_property("y"), b.get_editor_property("z")) for b in geom.get_editor_property("box_elems")],
                len(geom.get_editor_property("convex_elems")), len(geom.get_editor_property("sphere_elems"))))
            log("  mesh bounds={}".format(sm.get_bounds()))
log("DONE")
