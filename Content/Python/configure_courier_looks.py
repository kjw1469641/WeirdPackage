"""Playable couriers A1, B, C, D (진우 2026-12-15: pick at a warehouse wardrobe, own first-person arms each).

1. /Game/Character/CourierLooks/DA_CourierLook_<X> (UCourierLookDefinition): mesh (with its ragdoll), first-person
   arms, shoulder, clips and clip speeds. A1 keeps UCourierAnimInstance's default clips (empty clip fields).
   Clip speeds: like A1 (waddle feet 97 cm/s -> 170, scurry 208 -> 310), 1.75x the walk's and 1.5x the run's
   planted-foot speed measured in Blender (B 127/308, C 105/259, D 120/295 cm/s, one gait cycle per clip).
   Shoulders: upperarm_L rest position in Blender (Y flipped for Unreal).
2. BP_DeliveryCharacter.CourierLooks = [A1, B, C, D].
3. DeliveryTestMap: an ACourierWardrobe on the entrance wall between the door and the shop, with a sign
   (labels CW_*, not WH_*, so configure_warehouse_interior.py does not delete them; re-running replaces them).
Needs the C++ classes (build first). Commandlet, editor closed. Verifies before saving; ends with [CourierLooks] SUCCESS.
"""
import unreal

EAL = unreal.EditorAssetLibrary
DA_DIR = "/Game/Character/CourierLooks"
BP = "/Game/Character/BP_DeliveryCharacter"
MAP = "/Game/Maps/DeliveryTestMap"
DIRS = ("F", "FL", "L", "BL", "B", "BR", "R", "FR")
WARDROBE_LOCATION = (-1470.0, -640.0, 0.0)   # entrance wall (x -1500), between the door (y -300) and the shop (y -1000)
SIGN_LOCATION = (-1490.0, -640.0, 250.0)

LOOKS = [
    # key, name, mesh, first-person arms, shoulder, walk / run clip speed
    ("A1", "택배원 A", "/Game/Character/CourierA1/V03/SK_Courier_A1", "/Game/Character/CourierA1/V03/FP/SK_Courier_A1_FPArms",
     (0.0, 32.0, 119.5), 0.0, 0.0),
    ("B", "택배원 B", "/Game/Character/CourierB/SK_Courier_B", "/Game/Character/CourierB/FP/SK_Courier_B_FPArms",
     (0.0, 16.1, 97.9), 222.0, 459.0),
    ("C", "택배원 C", "/Game/Character/CourierC/SK_Courier_C", "/Game/Character/CourierC/FP/SK_Courier_C_FPArms",
     (-1.7, 28.8, 95.0), 184.0, 386.0),
    ("D", "택배원 D", "/Game/Character/CourierD/SK_Courier_D", "/Game/Character/CourierD/FP/SK_Courier_D_FPArms",
     (2.1, 36.0, 106.0), 210.0, 440.0),
]
CLIP_FIELDS = {"idle_animation": "Idle", "fall_animation": "Fall", "carry_animation": "CarryPose",
               "carry_low_animation": "CarryLow", "jump_animation": "Jump", "land_animation": "Land",
               "downed_animation": "Downed", "throw_animation": "Throw", "interact_animation": "Interact",
               "hit_animation": "Hit", "stumble_animation": "Stumble"}


def log(message):
    print("[CourierLooks] {}".format(message))


def clip(key, name):
    path = "/Game/Character/Courier{0}/Anims/AN_{0}_{1}".format(key, name)
    asset = EAL.load_asset(path)
    if asset is None:
        raise RuntimeError("missing " + path)
    return asset


def make_look(key, name, mesh, arms, shoulder, walk_speed, run_speed):
    path = "{}/DA_CourierLook_{}".format(DA_DIR, key)
    if EAL.does_asset_exist(path):
        da = EAL.load_asset(path)
    else:
        factory = unreal.DataAssetFactory()
        factory.set_editor_property("data_asset_class", unreal.CourierLookDefinition)
        da = unreal.AssetToolsHelpers.get_asset_tools().create_asset("DA_CourierLook_{}".format(key), DA_DIR,
                                                                     unreal.CourierLookDefinition, factory)
    da.set_editor_property("display_name", name)
    da.set_editor_property("mesh", EAL.load_asset(mesh))
    da.set_editor_property("first_person_arms_mesh", EAL.load_asset(arms))
    da.set_editor_property("shoulder_position", unreal.Vector(*shoulder))
    da.set_editor_property("walk_clip_speed", walk_speed)
    da.set_editor_property("run_clip_speed", run_speed)
    if key != "A1":
        for field, clip_name in CLIP_FIELDS.items():
            da.set_editor_property(field, clip(key, clip_name))
        da.set_editor_property("walk_animations", [clip(key, "Walk_" + d) for d in DIRS])
        da.set_editor_property("run_animations", [clip(key, "Run_" + d) for d in DIRS])
        da.set_editor_property("walk_cycles", [1] * 8)
        da.set_editor_property("run_cycles", [1] * 8)
    return path, da


def check_look(da, key, mesh, arms):
    ok = da.get_editor_property("mesh") is not None and da.get_editor_property("mesh").get_path_name().startswith(mesh)
    ok = ok and da.get_editor_property("first_person_arms_mesh") is not None
    m = da.get_editor_property("mesh")
    if ok and m.get_editor_property("physics_asset") is None:
        log("{}: mesh has no physics asset".format(key))
        ok = False
    if ok and key != "A1":
        skel = m.get_editor_property("skeleton")
        clips = [da.get_editor_property(f) for f in CLIP_FIELDS] + list(da.get_editor_property("walk_animations")) \
            + list(da.get_editor_property("run_animations"))
        ok = len(clips) == len(CLIP_FIELDS) + 16 and all(c and c.get_editor_property("skeleton") == skel for c in clips)
        ok = ok and da.get_editor_property("first_person_arms_mesh").get_editor_property("skeleton") == skel
    return ok


def main():
    if not hasattr(unreal, "CourierLookDefinition") or not hasattr(unreal, "CourierWardrobe"):
        log("FAILED: C++ classes missing, build first")
        return
    looks = []
    for spec in LOOKS:
        path, da = make_look(*spec)
        if not check_look(da, spec[0], spec[2], spec[3]):
            log("FAILED: {} did not check out, nothing saved".format(spec[0]))
            return
        looks.append((path, da))
        log("{} ok: {}".format(spec[0], path))

    bp_class = EAL.load_blueprint_class(BP)
    cdo = unreal.get_default_object(bp_class)
    cdo.set_editor_property("courier_looks", [da for _, da in looks])
    unreal.BlueprintEditorLibrary.compile_blueprint(EAL.load_asset(BP))
    got = unreal.get_default_object(EAL.load_blueprint_class(BP)).get_editor_property("courier_looks")
    if [d.get_name() for d in got] != [da.get_name() for _, da in looks]:
        log("FAILED: BP courier_looks {}".format([d.get_name() for d in got]))
        return

    level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for path, _ in looks:
        EAL.save_asset(path, only_if_is_dirty=False)
    EAL.save_asset(BP, only_if_is_dirty=False)
    if not level.load_level(MAP):
        log("FAILED: could not open " + MAP)
        return
    for a in actors.get_all_level_actors():
        if a.get_actor_label().startswith("CW_"):
            actors.destroy_actor(a)
    wardrobe = actors.spawn_actor_from_class(unreal.CourierWardrobe, unreal.Vector(*WARDROBE_LOCATION),
                                             unreal.Rotator(roll=0, pitch=0, yaw=0))
    wardrobe.set_actor_label("CW_Wardrobe")
    wardrobe.set_folder_path("Warehouse/Wardrobe")
    sign = None
    if hasattr(unreal, "WarehouseSign"):
        sign = actors.spawn_actor_from_class(unreal.WarehouseSign, unreal.Vector(*SIGN_LOCATION),
                                             unreal.Rotator(roll=0, pitch=0, yaw=0))
        sign.set_actor_label("CW_Sign")
        sign.set_folder_path("Warehouse/Wardrobe")
        sign.set_editor_property("title", "옷장")
        sign.set_editor_property("line", "")
        sign.set_editor_property("band_color", unreal.LinearColor(0.24, 0.48, 0.23, 1.0))
        sign.set_editor_property("size", unreal.Vector2D(100, 48))
        sign.set_editor_property("brightness", 2.4)
        sign.set_editor_property("text_scale", 1.3)
    placed = [a for a in actors.get_all_level_actors() if a.get_actor_label().startswith("CW_")]
    if len(placed) != (2 if sign else 1):
        log("FAILED: placed {}".format([a.get_actor_label() for a in placed]))
        return
    if not level.save_current_level():
        log("FAILED: save_current_level")
        return
    log("wardrobe at {} sign {}".format(WARDROBE_LOCATION, bool(sign)))
    log("SUCCESS")


main()
