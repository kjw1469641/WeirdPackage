"""Applies the pre-dawn dreamcore look (진우 2026-11-25, Docs/Claude/DREAMCORE_LOOK.md, look previews 1-9) to
/Game/Maps/L_Neighborhood:
  - sun just below the horizon and very dim, blue sky light at 0.06
  - thin volumetric height fog (style "3 옅은 안개": 0.07, falloff 0.35, dark blue inscattering)
  - unbound post process "DawnLook": manual exposure EV 0 (was 2 until 2026-11-26), bloom 1.8, vignette 0.55, film grain 0.25
  - a box post process "VillaInterior" round the villa interior (far away in the same map): EV 1 and a yellowed grade
Street lamps and porch lights come from ANeighborhoodGenerator (bNightLights), villa tubes from AVillaModule.
Commandlet (editor closed). Verifies after editing and saves only then. Ends with [DawnLook] SUCCESS.
"""
import unreal

MAP = "/Game/Maps/L_Neighborhood"
LABEL_FOG = "DawnFog"
LABEL_PPV = "DawnLook"
LABEL_VILLA_PPV = "VillaInterior"
# The game renders about 2-3 stops brighter than the look-preview scene capture these were picked with. 진우 picked
# 2 stops down from the preview values in game shots (2026-11-26): street EV 2 -> 0, villa interior EV 3 -> 1.
STREET_EV = 0.0
VILLA_EV = 1.0


def log(message):
    unreal.log("[DawnLook] {}".format(message))


level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if not level_subsystem.load_level(MAP):
    raise SystemExit(log("FAILED: could not load {}".format(MAP)))
actors = actor_subsystem.get_all_level_actors()


def find(cls, label=None):
    for actor in actors:
        if isinstance(actor, cls) and (label is None or actor.get_actor_label() == label):
            return actor
    return None


def spawn(cls, label, location=unreal.Vector(0, 0, 0)):
    actor = find(cls, label)
    if actor is None:
        actor = actor_subsystem.spawn_actor_from_class(cls, location)
        actor.set_actor_label(label)
        log("spawned {}".format(label))
    return actor


# Sun and sky.
sun = find(unreal.DirectionalLight)
sky = find(unreal.SkyLight)
if not sun or not sky:
    raise SystemExit(log("FAILED: sun or sky light missing"))
sun.light_component.set_editor_property("intensity", 0.02)
sun.light_component.set_editor_property("light_color", unreal.Color(r=188, g=207, b=255, a=255))
sun.set_actor_rotation(unreal.Rotator(roll=0, pitch=6, yaw=sun.get_actor_rotation().yaw), False)
sky.light_component.set_editor_property("intensity", 0.06)
sky.light_component.set_editor_property("light_color", unreal.Color(r=178, g=196, b=243, a=255))

# Fog.
fog = spawn(unreal.ExponentialHeightFog, LABEL_FOG)
fog_comp = fog.component
fog_comp.set_editor_property("fog_density", 0.07)
fog_comp.set_editor_property("fog_height_falloff", 0.35)
fog_comp.set_editor_property("fog_inscattering_luminance", unreal.LinearColor(0.06, 0.07, 0.1, 1.0))
fog_comp.set_editor_property("enable_volumetric_fog", True)
fog_comp.set_editor_property("volumetric_fog_scattering_distribution", 0.4)

# Whole-map post process.
ppv = spawn(unreal.PostProcessVolume, LABEL_PPV)
ppv.set_editor_property("unbound", True)
ppv.set_editor_property("priority", 1.0)
settings = ppv.get_editor_property("settings")
for prop, value in (("override_auto_exposure_method", True), ("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL),
                    ("override_auto_exposure_bias", True), ("auto_exposure_bias", STREET_EV),
                    ("override_auto_exposure_apply_physical_camera_exposure", True), ("auto_exposure_apply_physical_camera_exposure", False),
                    ("override_bloom_intensity", True), ("bloom_intensity", 1.8),
                    ("override_vignette_intensity", True), ("vignette_intensity", 0.55),
                    ("override_film_grain_intensity", True), ("film_grain_intensity", 0.25)):
    settings.set_editor_property(prop, value)
ppv.set_editor_property("settings", settings)

# Villa interior: its generator sits far from the neighbourhood; a big box round it.
villa = None
for actor in actors:
    if "VillaLayoutGenerator" in actor.get_class().get_name():
        villa = actor
        break
if villa:
    inside = spawn(unreal.PostProcessVolume, LABEL_VILLA_PPV, villa.get_actor_location())
    inside.set_actor_location(villa.get_actor_location(), False, False)
    inside.set_actor_scale3d(unreal.Vector(150.0, 150.0, 60.0))  # brush is 200 cm: 300 x 300 x 120 m
    inside.set_editor_property("unbound", False)
    inside.set_editor_property("priority", 10.0)
    inside_settings = inside.get_editor_property("settings")
    for prop, value in (("override_auto_exposure_method", True), ("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL),
                        ("override_auto_exposure_bias", True), ("auto_exposure_bias", VILLA_EV),
                        ("override_color_gain", True), ("color_gain", unreal.Vector4(1.08, 1.0, 0.72, 1.0))):
        inside_settings.set_editor_property(prop, value)
    inside.set_editor_property("settings", inside_settings)
else:
    log("no villa generator in the map: interior grade skipped")

# Verify.
problems = []
if abs(sun.light_component.get_editor_property("intensity") - 0.02) > 1e-4:
    problems.append("sun")
if abs(fog.component.get_editor_property("fog_density") - 0.07) > 1e-4 or not fog.component.get_editor_property("enable_volumetric_fog"):
    problems.append("fog")
if abs(ppv.get_editor_property("settings").get_editor_property("auto_exposure_bias") - STREET_EV) > 1e-4 or not ppv.get_editor_property("unbound"):
    problems.append("ppv")
if problems:
    log("FAILED: {} not as set, not saved".format(problems))
else:
    level_subsystem.save_current_level()
    log("sun pitch {} sky {} fog {} villa interior {}".format(sun.get_actor_rotation().pitch, sky.light_component.get_editor_property("intensity"),
                                                              fog.component.get_editor_property("fog_density"), bool(villa)))
    log("SUCCESS")
