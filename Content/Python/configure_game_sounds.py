"""Imports SourceArt/sfx/sounds/*.wav (make_sfx.py ... game <box>, make_real.py, make_hazards.py, make_steps.py and make_breaks.py ... game) into /Game/Audio and wires them up (2026-12-23).

- SA_Near / SA_Box / SA_Loud / SA_Far: how far each sound carries. Set on the sound itself, so every way of playing it gets it.
- DA_GameSounds (UGameSoundSet): footsteps (per floor), flashlight, boxes, dark corridor, hazards, truck, rain.
- DA_Package_FragileGlass / Carbonated: warning and outcome cues. Documents / Flowers / RecipientNameToy: broken.
Re-running re-imports over the same assets but keeps volumes already changed by hand in DA_GameSounds.
Needs the editor (sound import uses Slate): run through run_game_sounds_editor.py. Ends with [GameSounds] SUCCESS.
"""
import glob
import os
import unreal

DEST = "/Game/Audio"
SRC = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "SourceArt", "sfx", "sounds")
eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

# inner radius (full volume), falloff (cm)
REACH = {"SA_Near": (150, 1300), "SA_Box": (250, 2200), "SA_Loud": (600, 6000), "SA_Far": (2000, 1500)}
REACH_OF = {"Step": "SA_Near", "Flashlight": "SA_Near", "Box": "SA_Box", "Glass": "SA_Box", "SodaWarn": "SA_Box", "SodaBoom": "SA_Loud", "Far": "SA_Far",
            "Dog": "SA_Loud", "Mower": "SA_Box", "Fence": "SA_Box", "FloorCreak": "SA_Box", "FloorFall": "SA_Loud",
            "TruckEngine": "SA_Loud", "TruckDoor": "SA_Box", "CargoDoor": "SA_Box", "Rain": "SA_Box",
            "PaperBreak": "SA_Box", "FlowerBreak": "SA_Box", "ToyBreak": "SA_Box"}
LOOPS = {"SW_DarkHum", "SW_MowerLoop", "SW_FenceBuzz", "SW_TruckEngine", "SW_RainLoop"}
# entry: (name prefix of its takes, first volume, pitch jitter)
ENTRIES = {"footstep": ("SW_Step_", 0.7, 0.07), "flashlight": ("SW_Flashlight", 0.6, 0.02),
           "box_pick": ("SW_BoxPick_", 0.7, 0.06), "box_soft": ("SW_BoxSoft_", 0.8, 0.06), "box_drop": ("SW_BoxDrop_", 0.9, 0.06),
           "box_hit": ("SW_BoxHit_", 1.0, 0.05), "dark_ambience": ("SW_DarkHum", 0.45, 0.0), "dark_distant": ("SW_Far", 0.6, 0.08),
           "dog_voice": (("SW_DogBark", "SW_DogGrowl"), 0.9, 0.05), "dog_bite": ("SW_DogBite", 1.0, 0.05),
           "mower_loop": ("SW_MowerLoop", 0.6, 0.0), "mower_hit": ("SW_MowerHit", 1.0, 0.05),
           "fence_loop": ("SW_FenceBuzz", 0.7, 0.0), "fence_shock": ("SW_FenceShock", 1.0, 0.04),
           "floor_creak": ("SW_FloorCreak", 1.0, 0.06), "floor_collapse": ("SW_FloorFall", 1.0, 0.04),
           "truck_engine": ("SW_TruckEngine", 0.4, 0.0), "truck_door": ("SW_TruckDoor", 0.8, 0.04), "cargo_door": ("SW_CargoDoor", 0.8, 0.03), "rain_loop": ("SW_RainLoop", 0.8, 0.0)}
# floor tag: (name prefix, first volume, materials of floors placed in a map; the others are tagged in code)
FLOORS = {"FloorTile": ("SW_StepTile_", 0.7, ("/Game/Warehouse/Materials/MI_WarehouseFloor",)), "FloorRoad": ("SW_StepRoad_", 0.7, ()),
          "FloorGrass": ("SW_StepGrass_", 0.7, ("/Engine/EngineMaterials/WorldGridMaterial",)),  # the neighbourhood's ground plane
          "FloorSteel": ("SW_StepSteel_", 0.7, ()), "FloorWood": ("SW_StepWood_", 0.7, ())}
CUES = {"/Game/DA/DA_Package_FragileGlass": {"warning_feedback": ("SW_GlassWarn", 0.9, 1.0), "outcome_feedback": ("SW_GlassBreak", 1.0, 1.0)},
        "/Game/DA/DA_Package_Carbonated": {"warning_feedback": ("SW_SodaWarn", 0.7, 1.0), "critical_feedback": ("SW_SodaWarn", 1.0, 1.25),
                                           "outcome_feedback": ("SW_SodaBoom", 1.0, 1.0)},
        # A torn box, with a little of what was inside (make_breaks.py). The mirror's cue is set in configure_package_fragility.py.
        "/Game/DA/DA_Package_Documents": {"damage_feedback": ("SW_PaperBreak", 1.0, 1.0)},
        "/Game/DA/DA_Package_Flowers": {"damage_feedback": ("SW_FlowerBreak", 1.0, 1.0)},
        "/Game/DA/DA_Package_RecipientNameToy": {"damage_feedback": ("SW_ToyBreak", 1.0, 1.0)}}


def log(message):
    unreal.log("[GameSounds] {}".format(message))


def load(name):
    asset = eal.load_asset(DEST + "/" + name)
    if not asset:
        raise RuntimeError("missing " + name)
    return asset


def create(name, cls, factory):
    path = DEST + "/" + name
    return (eal.load_asset(path), False) if eal.does_asset_exist(path) else (tools.create_asset(name, DEST, cls, factory), True)


def main():
    names = sorted(os.path.splitext(os.path.basename(p))[0] for p in glob.glob(os.path.join(SRC, "SW_*.wav")))
    if len(names) != 67:
        raise RuntimeError("expected 67 wav files, found {}".format(len(names)))
    tasks = []
    for name in names:
        task = unreal.AssetImportTask()
        for key, value in dict(filename=os.path.join(SRC, name + ".wav"), destination_path=DEST, destination_name=name,
                               replace_existing=True, automated=True, save=False).items():
            task.set_editor_property(key, value)
        tasks.append(task)
    tools.import_asset_tasks(tasks)

    dirty = []
    for name, (inner, falloff) in REACH.items():
        asset, _ = create(name, unreal.SoundAttenuation, unreal.SoundAttenuationFactory())
        settings = asset.get_editor_property("attenuation")
        settings.set_editor_property("attenuation_shape", unreal.AttenuationShape.SPHERE)
        settings.set_editor_property("attenuation_shape_extents", unreal.Vector(inner, 0, 0))
        settings.set_editor_property("falloff_distance", float(falloff))
        settings.set_editor_property("distance_algorithm", unreal.AttenuationDistanceModel.NATURAL_SOUND)
        asset.set_editor_property("attenuation", settings)
        check = asset.get_editor_property("attenuation")
        if abs(check.get_editor_property("falloff_distance") - falloff) > 1 or abs(check.get_editor_property("attenuation_shape_extents").x - inner) > 1:
            raise RuntimeError("attenuation not stored: " + name)
        dirty.append(asset)
    for name in names:
        wave = load(name)
        wave.set_editor_property("looping", name in LOOPS)
        for prefix, reach in REACH_OF.items():
            if name.startswith("SW_" + prefix):
                wave.set_editor_property("attenuation_settings", load(reach))
        dirty.append(wave)

    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", unreal.GameSoundSet)
    sounds, is_new = create("DA_GameSounds", unreal.GameSoundSet, factory)
    for entry, (prefix, volume, jitter) in ENTRIES.items():
        value = sounds.get_editor_property(entry)
        first = is_new or not value.get_editor_property("sounds")
        value.set_editor_property("sounds", [load(n) for n in names if n.startswith(prefix)])
        if first:
            value.set_editor_property("volume", volume)
            value.set_editor_property("pitch_jitter", jitter)
        sounds.set_editor_property(entry, value)
        check = sounds.get_editor_property(entry)
        count = len(check.get_editor_property("sounds"))
        log("{}: {} takes, volume {:.2f}".format(entry, count, check.get_editor_property("volume")))
        if count != sum(n.startswith(prefix) for n in names) or count == 0:
            raise RuntimeError("takes not stored: " + entry)
    old = {str(f.get_editor_property("floor")): f.get_editor_property("sound") for f in sounds.get_editor_property("floor_footsteps")}
    floors = []
    for floor, (prefix, volume, materials) in FLOORS.items():
        entry = unreal.FloorFootsteps()
        value = unreal.GameSound()
        value.set_editor_property("sounds", [load(n) for n in names if n.startswith(prefix)])
        value.set_editor_property("volume", old[floor].get_editor_property("volume") if floor in old else volume)
        value.set_editor_property("pitch_jitter", old[floor].get_editor_property("pitch_jitter") if floor in old else 0.05)
        entry.set_editor_property("floor", floor)
        entry.set_editor_property("materials", [eal.load_asset(m) for m in materials])
        entry.set_editor_property("sound", value)
        floors.append(entry)
    sounds.set_editor_property("floor_footsteps", floors)
    for entry in sounds.get_editor_property("floor_footsteps"):
        name = str(entry.get_editor_property("floor"))
        takes = entry.get_editor_property("sound").get_editor_property("sounds")
        materials = [m.get_path_name() for m in entry.get_editor_property("materials") if m]
        log("{}: {} takes, volume {:.2f}, materials {}".format(name, len(takes), entry.get_editor_property("sound").get_editor_property("volume"), materials))
        if len(takes) != 5 or len(materials) != len(FLOORS[name][2]):
            raise RuntimeError("floor not stored: " + name)
    dirty.append(sounds)

    for path, cues in CUES.items():
        package = eal.load_asset(path)
        for field, (name, volume, pitch) in cues.items():
            cue = package.get_editor_property(field)
            cue.set_editor_property("sound", load(name))
            cue.set_editor_property("volume_multiplier", volume)
            cue.set_editor_property("pitch_multiplier", pitch)
            package.set_editor_property(field, cue)
            if package.get_editor_property(field).get_editor_property("sound") != load(name):
                raise RuntimeError("cue not stored: {} {}".format(path, field))
        dirty.append(package)

    for asset in dirty:
        if not eal.save_loaded_asset(asset, only_if_is_dirty=False):
            raise RuntimeError("could not save " + asset.get_name())
    log("SUCCESS: {} sounds".format(len(names)))


main()
