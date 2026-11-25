"""Editor-run (not a commandlet): look preview of a delivery/warehouse map. Opens the map, simulates (the neighbourhood
and villa generate as in play), takes shots of the map as it is ("base"), then changes the lighting in the simulated
world only and takes the same shots again ("dream"). Saves nothing in the project.

Run: UnrealEditor.exe <uproject> -ExecCmds="py <this>" -unattended -RenderOffscreen
Env: WP_LOOK_MAP (default /Game/Maps/L_Neighborhood), WP_LOOK_TAG (output prefix, default "nb"),
     WP_LOOK_PHASES (default "base,dream").
Output: E:/unreal/.wp-claude/scratch/look/<tag>_<phase>_<shot>.png and the log lines "[LookPreview]".

Dream look (진우 2026-11-25, Docs/Claude/DREAMCORE_LOOK.md): outside = the same pre-dawn always, dark, lit by orange
sodium streetlights in thick fog; villa inside = old yellowish fluorescent light.
"""
import math
import os
import unreal

OUT_DIR = "E:/unreal/.wp-claude/scratch/look"
MAP = os.environ.get("WP_LOOK_MAP", "/Game/Maps/L_Neighborhood")
TAG = os.environ.get("WP_LOOK_TAG", "nb")
PHASES = [p for p in os.environ.get("WP_LOOK_PHASES", "base,dream").split(",") if p]
LAMP_POOL = 48
SHOT_W, SHOT_H = 1280, 720
SETTLE_TICKS = 45  # frames each shot is rendered before it is saved (exposure, Lumen, fog settle)

# Look values (first pass; tuned from the shots).
SODIUM = unreal.LinearColor(1.0, 0.52, 0.18, 1.0)
LAMP_CANDELA = 380.0
LAMP_RADIUS = 3200.0
GLOW_CANDELA = 30.0
LAMP_HEIGHT = 620.0
FOG_DENSITY = float(os.environ.get("WP_LOOK_FOG", "0.3"))
FOG_COLOR = unreal.LinearColor(0.06, 0.07, 0.1, 1.0)
SKY_LIGHT = 0.06
MOON = 0.02
VILLA_FLUORESCENT = unreal.LinearColor(1.0, 0.86, 0.52, 1.0)


def log(message):
    unreal.log("[LookPreview] {}".format(message))


os.makedirs(OUT_DIR, exist_ok=True)
level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
editor_subsystem = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
level_subsystem.load_level(MAP)


def spawn(cls, location, label, rotation=None):
    actor = actor_subsystem.spawn_actor_from_class(cls, location, rotation or unreal.Rotator(roll=0, pitch=0, yaw=0))
    actor.set_actor_label(label)
    return actor


# Helpers placed in the editor world (not saved); the simulated world gets copies of them.
PARK = unreal.Vector(0, 0, -50000)
spawn(unreal.SceneCapture2D, PARK, "LookCapture")
spawn(unreal.PostProcessVolume, PARK, "LookPPV")
spawn(unreal.ExponentialHeightFog, PARK, "LookFog")
cylinder = unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Cylinder")
# Loaded before simulating (loading it inside the simulated world gave None).
BASE_MATERIAL = unreal.load_object(None, "/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")
log("base material: {}".format(BASE_MATERIAL))
for index in range(LAMP_POOL):
    lamp = spawn(unreal.SpotLight, PARK, "LookLamp{:02d}".format(index))
    lamp.root_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    pole = spawn(unreal.StaticMeshActor, PARK, "LookPole{:02d}".format(index))
    pole.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    pole.static_mesh_component.set_static_mesh(cylinder)
    pole.set_actor_scale3d(unreal.Vector(0.12, 0.12, LAMP_HEIGHT / 100.0))
    glow = spawn(unreal.PointLight, PARK, "LookGlow{:02d}".format(index))
    glow.root_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    # Lamp head: a flattened sphere the glow light sits just under, so the head shows as a bright blob (with bloom).
    head = spawn(unreal.StaticMeshActor, PARK, "LookHead{:02d}".format(index))
    head.static_mesh_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    head.static_mesh_component.set_static_mesh(unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Sphere"))
    head.static_mesh_component.set_cast_shadow(False)
    head.set_actor_scale3d(unreal.Vector(0.6, 0.6, 0.25))
    porch = spawn(unreal.PointLight, PARK, "LookPorch{:02d}".format(index))
    porch.root_component.set_mobility(unreal.ComponentMobility.MOVABLE)
# Drifting fog patches for the "patches" style (local fog volumes, UE 5.3+), parked until used.
PATCH_POOL = 40
HAS_LOCAL_FOG = hasattr(unreal, "LocalFogVolume")
if HAS_LOCAL_FOG:
    for index in range(PATCH_POOL):
        patch = spawn(unreal.LocalFogVolume, PARK, "LookPatch{:02d}".format(index))
        patch.root_component.set_mobility(unreal.ComponentMobility.MOVABLE)
log("local fog volumes: {}".format(HAS_LOCAL_FOG))

# Generator overrides for comparisons, set in the editor world before simulating (the simulated copy keeps them):
# WP_LOOK_GEN="grass_top_color=0.3,0.6,0.1;grass_scale=0.6,0.9;grass_spacing=35"  (3 numbers: colour, 2: range, 1: number)
GEN_OVERRIDES = os.environ.get("WP_LOOK_GEN", "")
if GEN_OVERRIDES:
    editor_world = editor_subsystem.get_editor_world()
    generators = [a for a in unreal.GameplayStatics.get_all_actors_of_class(editor_world, unreal.Actor)
                  if "NeighborhoodGenerator" in a.get_class().get_name()]
    for generator in generators:
        for item in GEN_OVERRIDES.split(";"):
            if "=" not in item:
                continue
            key, raw = item.split("=", 1)
            numbers = [float(v) for v in raw.split(",")]
            value = (unreal.LinearColor(numbers[0], numbers[1], numbers[2], 1.0) if len(numbers) == 3
                     else unreal.Vector2D(numbers[0], numbers[1]) if len(numbers) == 2 else numbers[0])
            generator.set_editor_property(key.strip(), value)
        log("generator overrides: {}".format(GEN_OVERRIDES))

state = {"phase": "start", "wait": 0, "shot": 0, "handle": None}
sim = {}

FOG_STYLES = ("even", "ground", "patches")


def apply_fog_style(world, style, density=None):
    """even: one thick layer everywhere. ground: dense mist low down thinning with height, plus a light haze.
    patches: a light haze and lumps of fog along the streets. inside: almost none (villa)."""
    fog = by_label(world, "LookFog").component
    second = fog.get_editor_property("second_fog_data")
    values = {"even": (density or FOG_DENSITY, 0.35, 0.0, 0.2),
              "ground": (1.4, 4.0, 0.07, 0.25),
              "patches": (0.07, 0.35, 0.0, 0.2),
              "inside": (0.004, 0.35, 0.0, 0.2)}[style]
    second.set_editor_property("fog_density", values[2])
    second.set_editor_property("fog_height_falloff", values[3])
    fog.set_editor_property("second_fog_data", second)
    fog.set_fog_height_falloff(values[1])
    fog.set_fog_density(values[0])
    show_patches = style == "patches"
    for index in range(PATCH_POOL if HAS_LOCAL_FOG else 0):
        patch = by_label(world, "LookPatch{:02d}".format(index))
        if patch:
            patch.set_actor_hidden_in_game(not show_patches or index >= sim.get("patch_count", 0))

def all_actors(world, cls=unreal.Actor):
    return unreal.GameplayStatics.get_all_actors_of_class(world, cls)


def by_label(world, label):
    for actor in all_actors(world):
        if actor.get_actor_label() == label:
            return actor
    return None


def finish():
    unreal.unregister_slate_post_tick_callback(state["handle"])
    level_subsystem.editor_request_end_play()
    log("DONE")
    unreal.SystemLibrary.quit_editor()


def describe_world(world):
    counts = {}
    for actor in all_actors(world):
        name = actor.get_class().get_name()
        counts[name] = counts.get(name, 0) + 1
    log("actor classes: " + ", ".join("{}={}".format(k, v) for k, v in sorted(counts.items(), key=lambda kv: -kv[1])[:40]))
    for cls in (unreal.DirectionalLight, unreal.SkyLight, unreal.ExponentialHeightFog, unreal.SkyAtmosphere, unreal.PostProcessVolume):
        for actor in all_actors(world, cls):
            if actor.get_actor_label().startswith("Look"):
                continue
            info = "{} '{}' at {}".format(cls.__name__, actor.get_actor_label(), actor.get_actor_location())
            if cls is unreal.DirectionalLight:
                comp = actor.light_component
                info += " intensity={} rot={}".format(comp.intensity, actor.get_actor_rotation())
            if cls is unreal.SkyLight:
                info += " intensity={}".format(actor.light_component.intensity)
            if cls is unreal.ExponentialHeightFog:
                info += " density={}".format(actor.component.fog_density)
            log(info)
    local = {}
    for comp_cls in (unreal.PointLightComponent, unreal.SpotLightComponent, unreal.RectLightComponent):
        for actor in all_actors(world):
            for comp in actor.get_components_by_class(comp_cls):
                key = actor.get_class().get_name()
                local[key] = local.get(key, 0) + 1
    log("local light components by owner class: {}".format(local))


def find_generator(world, class_name):
    for actor in all_actors(world):
        if actor.get_class().get_name().startswith(class_name):
            return actor
    return None


def plan_shots(world):
    shots = []
    gen = find_generator(world, "NeighborhoodGenerator") or find_generator(world, "BP_NeighborhoodGenerator")
    if gen:
        cells = gen.get_editor_property("road_cells")
        cell_size = gen.get_editor_property("cell_size")
        origin = gen.get_actor_location()
        log("neighbourhood: {} road cells, cell {} at {}".format(len(cells), cell_size, origin))
        for prop in ("villa_size", "villa_front_offset", "villa_exterior_min_floors", "house_roof_color", "fence_color", "meadow_color"):
            try:
                log("  {} = {}".format(prop, gen.get_editor_property(prop)))
            except Exception as error:  # noqa: BLE001
                log("  {}: {}".format(prop, error))
        sim["roads"] = []
        for cell in cells:
            point = cell.get_editor_property("cell")
            connections = cell.get_editor_property("connections")
            alley = cell.get_editor_property("alley")
            location = gen.get_cell_world_location(point)
            sim["roads"].append((location, connections, alley))
        shots.append(("overview", origin + unreal.Vector(-3500, -3500, 3200), unreal.Rotator(roll=0, pitch=-32, yaw=45)))
        street = [r for r in sim["roads"] if not r[2]]
        for index, (location, connections, alley) in enumerate(street[1:4]):
            direction = next((d for d in range(4) if connections & (1 << d)), 0)
            yaw = direction * 90.0
            back = unreal.Vector(-math.cos(math.radians(yaw)) * 600, -math.sin(math.radians(yaw)) * 600, 170)
            shots.append(("street{}".format(index), location + back, unreal.Rotator(roll=0, pitch=-3, yaw=yaw)))
        # Houses and the villa tower seen from the road in front of them (facing: 0 +X, 1 +Y, 2 -X, 3 -Y).
        def from_road(cell, facing, distance, side, height, pitch):
            yaw = facing * 90.0
            out = unreal.Vector(math.cos(math.radians(yaw)), math.sin(math.radians(yaw)), 0)
            across = unreal.Vector(-out.y, out.x, 0)
            spot = gen.get_cell_world_location(cell) + out * distance + across * side + unreal.Vector(0, 0, height)
            return spot, unreal.Rotator(roll=0, pitch=pitch, yaw=yaw + 180.0 - math.degrees(math.atan2(side, distance)) * 0.6)
        houses = gen.get_editor_property("houses")
        for index, house in enumerate(list(houses)[:2]):
            spot, rot = from_road(house.get_editor_property("cell"), house.get_editor_property("facing_direction"), 2300, 700, 170, 6)
            shots.append(("house{}".format(index), spot, rot))
            # The gate straight on from the road (the fence line is about 1140 cm out from the lot centre).
            spot, rot = from_road(house.get_editor_property("cell"), house.get_editor_property("facing_direction"), 1750, 0, 165, 4)
            shots.append(("gate{}".format(index), spot, rot))
        if gen.get_editor_property("has_villa_lot"):
            lot = gen.get_editor_property("villa_lot")
            spot, rot = from_road(lot.get_editor_property("cell"), lot.get_editor_property("facing_direction"), 3200, 500, 170, 38)
            shots.append(("tower", spot, rot))
    modules = [a for a in all_actors(world) if a.get_class().get_name().startswith("VillaModule") or "VillaModule" in a.get_class().get_name()]
    log("villa modules: {}".format(len(modules)))
    for module in modules[:2]:
        for comp in module.get_components_by_class(unreal.StaticMeshComponent):
            mesh = comp.static_mesh.get_name() if comp.static_mesh else "-"
            mats = [m.get_name() if m else "-" for m in comp.get_materials()]
            log("  module {} comp {} mesh {} mats {}".format(module.get_class().get_name(), comp.get_name(), mesh, mats))
    sim["villa_modules"] = modules
    picked = 0
    for module in modules[2:]:
        name = module.get_class().get_name()
        if picked >= 3:
            break
        if "Corridor" in name or "Hall" in name or "Long" in name:
            origin, extent = module.get_actor_bounds(False)
            yaw = 0.0 if extent.x >= extent.y else 90.0
            start = origin - unreal.Vector(math.cos(math.radians(yaw)) * extent.x * 0.85, math.sin(math.radians(yaw)) * extent.y * 0.85, 0)
            shots.append(("villa{}".format(picked), unreal.Vector(start.x, start.y, origin.z - extent.z + 165), unreal.Rotator(roll=0, pitch=-2, yaw=yaw)))
            log("villa shot {} in {} bounds {} {}".format(picked, name, origin, extent))
            picked += 1
    if not shots:
        shots.append(("view", unreal.Vector(0, -1500, 400), unreal.Rotator(roll=0, pitch=-10, yaw=90)))
    return shots


def apply_dream(world):
    for actor in all_actors(world, unreal.DirectionalLight):
        actor.light_component.set_intensity(MOON)
        actor.light_component.set_light_color(unreal.LinearColor(0.55, 0.65, 1.0, 1.0))
        # Positive pitch points the light up: the sun is just below the horizon (pre-dawn sky).
        actor.set_actor_rotation(unreal.Rotator(roll=0, pitch=6, yaw=actor.get_actor_rotation().yaw), False)
    for actor in all_actors(world, unreal.SkyLight):
        actor.light_component.set_intensity(SKY_LIGHT)
        actor.light_component.set_light_color(unreal.LinearColor(0.45, 0.55, 0.9, 1.0))
        actor.light_component.recapture_sky()
    fogs = [a for a in all_actors(world, unreal.ExponentialHeightFog)]
    for fog in fogs:
        comp = fog.component
        comp.set_fog_density(FOG_DENSITY if fog.get_actor_label() == "LookFog" else 0.0)
        comp.set_fog_inscattering_color(FOG_COLOR)
        comp.set_volumetric_fog(True)
        comp.set_fog_height_falloff(0.35)
        comp.set_volumetric_fog_scattering_distribution(0.4)
    fog = by_label(world, "LookFog")
    fog.set_actor_location(unreal.Vector(0, 0, 0), False, False)
    # Fog patches along the streets (hidden unless the "patches" style is on).
    if HAS_LOCAL_FOG:
        import random
        rng = random.Random(11)
        count = 0
        for location, connections, alley in sim.get("roads", []):
            for _ in range(3):
                if count >= PATCH_POOL:
                    break
                patch = by_label(world, "LookPatch{:02d}".format(count))
                spot = location + unreal.Vector(rng.uniform(-1100, 1100), rng.uniform(-1100, 1100), rng.uniform(60, 160))
                patch.set_actor_location(spot, False, False)
                patch.set_actor_scale3d(unreal.Vector(rng.uniform(6, 11), rng.uniform(6, 11), rng.uniform(1.5, 3.0)))
                comp = patch.get_component_by_class(unreal.LocalFogVolumeComponent)
                for prop, value in (("radial_fog_extinction", 1.2), ("height_fog_extinction", 0.0),
                                    ("fog_albedo", unreal.LinearColor(0.55, 0.6, 0.7, 1.0))):
                    try:
                        comp.set_editor_property(prop, value)
                    except Exception as error:  # noqa: BLE001
                        log("patch {}: {}".format(prop, error))
                count += 1
        sim["patch_count"] = count
        log("fog patches: {}".format(count))
    ppv = by_label(world, "LookPPV")
    ppv.set_editor_property("unbound", True)
    ppv.set_editor_property("priority", 100.0)
    settings = ppv.get_editor_property("settings")
    for prop, value in (("override_auto_exposure_method", True), ("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL),
                        ("override_auto_exposure_bias", True), ("auto_exposure_bias", 9.5),
                        ("override_auto_exposure_apply_physical_camera_exposure", True), ("auto_exposure_apply_physical_camera_exposure", False),
                        ("override_bloom_intensity", True), ("bloom_intensity", 1.8),
                        ("override_vignette_intensity", True), ("vignette_intensity", 0.55),
                        ("override_film_grain_intensity", True), ("film_grain_intensity", 0.25)):
        settings.set_editor_property(prop, value)
    ppv.set_editor_property("settings", settings)
    # Streetlights along the roads: two per road cell, on alternating sides. Since 2026-11-25 the generator makes its own
    # street lamps and porch lights (bNightLights); then these preview ones stay parked.
    index = 0
    generator = find_generator(world, "NeighborhoodGenerator") or find_generator(world, "BP_NeighborhoodGenerator")
    own_lights = False
    try:
        own_lights = bool(generator and generator.get_editor_property("night_lights"))
    except Exception:  # noqa: BLE001
        pass
    log("generator night lights: {}".format(own_lights))
    for location, connections, alley in ([] if own_lights else sim.get("roads", [])):
        along_x = bool(connections & 0b0101) or not (connections & 0b1010)
        for k, (along, side) in enumerate(((-0.25, 1), (0.25, -1))):
            if index >= LAMP_POOL or (alley and k == 1):
                break
            half = 500.0 if not alley else 180.0
            if along_x:
                position = location + unreal.Vector(along * 2400, side * half, 0)
            else:
                position = location + unreal.Vector(side * half, along * 2400, 0)
            lamp = by_label(world, "LookLamp{:02d}".format(index))
            pole = by_label(world, "LookPole{:02d}".format(index))
            pole.set_actor_location(unreal.Vector(position.x, position.y, position.z + LAMP_HEIGHT * 0.5), False, False)  # the cylinder pivot is its centre
            lamp.set_actor_location(unreal.Vector(position.x, position.y, position.z + LAMP_HEIGHT), False, False)
            lamp.set_actor_rotation(unreal.Rotator(roll=0, pitch=-90, yaw=0), False)
            comp = lamp.spot_light_component
            comp.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
            comp.set_intensity(LAMP_CANDELA)
            comp.set_light_color(SODIUM)
            comp.set_attenuation_radius(LAMP_RADIUS)
            comp.set_outer_cone_angle(75.0)
            # A small light at the lamp head so the fog glows around it.
            glow = by_label(world, "LookGlow{:02d}".format(index))
            glow.set_actor_location(unreal.Vector(position.x, position.y, position.z + LAMP_HEIGHT - 20), False, False)
            glow_comp = glow.point_light_component
            glow_comp.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
            glow_comp.set_intensity(GLOW_CANDELA)
            glow_comp.set_light_color(SODIUM)
            glow_comp.set_attenuation_radius(1900.0)
            glow_comp.set_volumetric_scattering_intensity(6.0)
            glow_comp.set_cast_shadows(False)
            head = by_label(world, "LookHead{:02d}".format(index))
            head.set_actor_location(unreal.Vector(position.x, position.y, position.z + LAMP_HEIGHT + 5), False, False)
            glow.set_actor_location(unreal.Vector(position.x, position.y, position.z + LAMP_HEIGHT - 12), False, False)
            comp.set_inner_cone_angle(20.0)
            comp.set_volumetric_scattering_intensity(0.8)
            comp.set_cast_shadows(index < 16)
            index += 1
    log("streetlights placed: {}".format(index))
    # A warm porch light over every front door (houses show in the fog, and the door is easy to find).
    gen = find_generator(world, "NeighborhoodGenerator") or find_generator(world, "BP_NeighborhoodGenerator")
    porches = 0
    if gen and not own_lights:
        front = gen.get_editor_property("house_front_offset")
        for index, house in enumerate(list(gen.get_editor_property("houses"))[:LAMP_POOL]):
            yaw = math.radians(house.get_editor_property("facing_direction") * 90.0)
            out = unreal.Vector(math.cos(yaw), math.sin(yaw), 0)
            spot = gen.get_cell_world_location(house.get_editor_property("cell")) + out * (front + 70) + unreal.Vector(0, 0, 270)
            light = by_label(world, "LookPorch{:02d}".format(index))
            light.set_actor_location(spot, False, False)
            comp = light.point_light_component
            comp.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
            comp.set_intensity(35.0)
            comp.set_light_color(unreal.LinearColor(1.0, 0.7, 0.4, 1.0))
            comp.set_attenuation_radius(900.0)
            comp.set_volumetric_scattering_intensity(2.0)
            comp.set_cast_shadows(False)
            porches += 1
    log("porch lights: {}".format(porches))
    # Villa: old yellowish fluorescent light in every module light, and flat stand-in surfaces instead of the green
    # blockout checker (old beige wallpaper, red carpet, off-white ceiling) so the light reads.
    tinted = 0
    base_material = BASE_MATERIAL
    surfaces = {"wall": (0.78, 0.64, 0.38), "floor": (0.36, 0.08, 0.06), "ceiling": (0.8, 0.76, 0.62)}
    logged = [False]
    for module in sim.get("villa_modules", []):
        for comp_cls in (unreal.PointLightComponent, unreal.SpotLightComponent, unreal.RectLightComponent):
            for comp in module.get_components_by_class(comp_cls):
                comp.set_light_color(VILLA_FLUORESCENT)
                # Brightness and reach: AVillaModule::CeilingLightBrightness / CeilingLightReach since 2026-11-25.
                tinted += 1
        for comp in module.get_components_by_class(unreal.StaticMeshComponent):
            name = (comp.get_name() + " " + (comp.static_mesh.get_name() if comp.static_mesh else "")).lower()
            key = "floor" if ("floor" in name or "ground" in name or "stair" in name) else "ceiling" if ("ceiling" in name or "roof" in name) else "wall"
            color = surfaces[key]
            for slot in range(comp.get_num_materials()):
                comp.set_material(slot, base_material)
                mid = comp.create_dynamic_material_instance(slot)
                if mid:
                    mid.set_vector_parameter_value("Color", unreal.LinearColor(color[0], color[1], color[2], 1.0))
                if not logged[0]:
                    logged[0] = True
                    log("material swap: set -> {}, mid -> {} parent {}".format(
                        comp.get_material(slot).get_name() if comp.get_material(slot) else "-",
                        mid.get_name() if mid else None, mid.get_editor_property("parent").get_name() if mid else None))
    log("villa lights tinted: {}".format(tinted))
    try:
        log("BasicShapeMaterial vector params: {}".format(unreal.MaterialEditingLibrary.get_vector_parameter_names(base_material)))
    except Exception as error:  # noqa: BLE001
        log("param names: {}".format(error))
    for module in sim.get("villa_modules", [])[:1]:
        for comp in module.get_components_by_class(unreal.StaticMeshComponent)[:3]:
            log("  after: {} {} mats {}".format(module.get_name(), comp.get_name(), [m.get_name() if m else "-" for m in comp.get_materials()]))
        for comp_cls in (unreal.PointLightComponent, unreal.SpotLightComponent, unreal.RectLightComponent):
            for comp in module.get_components_by_class(comp_cls):
                log("  light {} {} color {} intensity {}".format(comp_cls.__name__, comp.get_name(), comp.get_editor_property("light_color"), comp.intensity))
    # Every light near the first villa shot, whoever owns it.
    if sim.get("shots"):
        for actor in all_actors(world):
            for comp_cls in (unreal.PointLightComponent, unreal.SpotLightComponent, unreal.RectLightComponent):
                for comp in actor.get_components_by_class(comp_cls):
                    location = comp.get_world_location()
                    if location.x > 150000 and not actor.get_actor_label().startswith("Look"):
                        sim.setdefault("villa_light_owners", set()).add(actor.get_class().get_name())
        log("lights in the villa area belong to: {}".format(sim.get("villa_light_owners")))


def tick(delta_seconds):
    try:
        if state["phase"] == "start":
            unreal.SystemLibrary.execute_console_command(None, "r.VolumetricFog 1")
            level_subsystem.editor_play_simulate()
            state["phase"] = "wait_sim"
            return
        if state["phase"] == "wait_sim":
            world = editor_subsystem.get_game_world()
            state["wait"] += 1
            if not world or state["wait"] < 90:
                return
            sim["world"] = world
            describe_world(world)
            sim["shots"] = plan_shots(world)
            log("shots: {}".format([s[0] for s in sim["shots"]]))
            capture = by_label(world, "LookCapture")
            target = unreal.RenderingLibrary.create_render_target2d(world, SHOT_W, SHOT_H, unreal.TextureRenderTargetFormat.RTF_RGBA8)
            comp = capture.capture_component2d
            comp.set_editor_property("texture_target", target)
            comp.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
            # Captured by hand every tick while a shot settles (every-frame capture gave black shots offscreen); the
            # rendering state persists so exposure and temporal effects build up between those captures.
            comp.set_editor_property("capture_every_frame", False)
            comp.set_editor_property("always_persist_rendering_state", True)
            comp.set_editor_property("fov_angle", 75.0)
            # Scene captures leave volumetric fog off unless asked.
            flags = []
            for flag in ("VolumetricFog", "Fog", "Bloom", "EyeAdaptation"):
                setting = unreal.EngineShowFlagsSetting()
                setting.set_editor_property("show_flag_name", flag)
                setting.set_editor_property("enabled", True)
                flags.append(setting)
            comp.set_editor_property("show_flag_settings", flags)
            sim["capture"], sim["target"] = capture, target
            # "dream" runs once per exposure in WP_LOOK_EVS (manual exposure compensation, EV).
            evs = [e for e in os.environ.get("WP_LOOK_EVS", "0,2,4").split(",") if e]
            # Optional fog sweep (WP_LOOK_FOGS="0.08,0.15"): outdoor shots once per fog density, named ..._fog<d>.
            fogs = [f for f in os.environ.get("WP_LOOK_FOGS", "").split(",") if f]
            only = [s for s in os.environ.get("WP_LOOK_SHOTS", "").split(",") if s]
            sim["queue"] = []
            for phase in PHASES:
                for ev in (evs if phase == "dream" else [None]):
                    for shot in sim["shots"]:
                        if only and shot[0] not in only:
                            continue
                        label = phase if ev is None else "dream_ev{}".format(ev)
                        if ev is not None and fogs and not shot[0].startswith("villa"):
                            # Each entry is a density ("0.15") or a style name ("even", "ground", "patches").
                            for fog in fogs:
                                value = fog if fog in FOG_STYLES else float(fog)
                                sim["queue"].append((label + "_fog" + fog, shot, (ev, value)))
                        else:
                            sim["queue"].append((label, shot, None if ev is None else (ev, None)))
            state["phase"] = "shots"
            state["wait"] = 0
            return
        if state["shot"] >= len(sim["queue"]):
            finish()
            return
        phase, (name, location, rotation), ev_fog = sim["queue"][state["shot"]]
        ev, fog_override = ev_fog if ev_fog else (None, None)
        if state["wait"] == 0:
            if phase.startswith("dream") and not sim.get("dream_applied"):
                apply_dream(sim["world"])
                sim["dream_applied"] = True
            if ev is not None:
                # Inside the villa: one step brighter and almost no fog (the height fog covers the whole map).
                inside = name.startswith("villa")
                ppv = by_label(sim["world"], "LookPPV")
                settings = ppv.get_editor_property("settings")
                settings.set_editor_property("auto_exposure_bias", float(ev) + (2.0 if inside else 0.0))
                # Inside: a yellowed grade (old tubes, aged paper); outside: neutral.
                settings.set_editor_property("override_color_gain", True)
                settings.set_editor_property("color_gain", unreal.Vector4(1.08, 1.0, 0.72, 1.0) if inside else unreal.Vector4(1.0, 1.0, 1.0, 1.0))
                ppv.set_editor_property("settings", settings)
                if isinstance(fog_override, str):
                    apply_fog_style(sim["world"], "inside" if inside else fog_override)
                else:
                    # Default: the thin haze with patches 진우 picked (2026-11-25); a number keeps the even fog at that density.
                    apply_fog_style(sim["world"], "inside" if inside else ("even" if fog_override else "patches"), fog_override)
                # The outdoor blue sky light leaks into the villa and greys its walls.
                for sky in all_actors(sim["world"], unreal.SkyLight):
                    sky.light_component.set_intensity(0.0 if inside else SKY_LIGHT)
            sim["capture"].set_actor_location(location, False, False)
            sim["capture"].set_actor_rotation(rotation, False)
        state["wait"] += 1
        sim["capture"].capture_component2d.capture_scene()
        if state["wait"] < SETTLE_TICKS:
            return
        unreal.RenderingLibrary.export_render_target(sim["world"], sim["target"], OUT_DIR, "{}_{}_{}.png".format(TAG, phase, name))
        log("saved {}_{}_{}".format(TAG, phase, name))
        state["shot"] += 1
        state["wait"] = 0
    except Exception as error:  # noqa: BLE001
        log("ERROR {}".format(error))
        finish()


state["handle"] = unreal.register_slate_post_tick_callback(tick)
