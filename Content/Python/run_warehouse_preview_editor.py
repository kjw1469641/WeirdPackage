"""Warehouse interior preview (dreamcore 3a: cold white fluorescent, white tiles). Editor-run (offscreen):
opens DeliveryTestMap, builds one candidate shell (walls, ceiling, fluorescent strips, shutter) in the editor world,
simulates and shoots it from fixed spots. Saves nothing (the map is never saved; the editor quits).

Env: WP_WH_VARIANT="A" (one per run), WP_WH_EVS="2" (manual exposure bias list), WP_WH_SHOTS (optional filter),
WP_WH_TAG. Output: E:/unreal/.wp-claude/scratch/look/<tag>_<variant>_ev<ev>_<shot>.png
"""
import os
import unreal

OUT_DIR = "E:/unreal/.wp-claude/scratch/look"
MAP = "/Game/Maps/DeliveryTestMap"
TAG = os.environ.get("WP_WH_TAG", "wh")
VARIANT = os.environ.get("WP_WH_VARIANT", "A")
EVS = [float(e) for e in os.environ.get("WP_WH_EVS", "2").split(",") if e]
ONLY = [s for s in os.environ.get("WP_WH_SHOTS", "").split(",") if s]
SHOT_W, SHOT_H = 1280, 720
SETTLE_TICKS = 50
COLD = unreal.LinearColor(0.84, 0.93, 1.0, 1.0)

os.makedirs(OUT_DIR, exist_ok=True)
level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
editor_subsystem = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
level_subsystem.load_level(MAP)
CUBE = unreal.load_object(None, "/Engine/BasicShapes/Cube.Cube")
TILE = unreal.load_object(None, "/Game/Warehouse/Materials/M_WarehouseTile.M_WarehouseTile")
EMISSIVE = unreal.load_object(None, "/Game/Neighborhood/Materials/M_NeighborhoodEmissive.M_NeighborhoodEmissive")


def log(message):
    unreal.log("[WarehousePreview] {}".format(message))


# ---------------------------------------------------------------------------------------------------------------
# Candidates. Room bounds (x0, x1, y0, y1), ceiling height, surfaces (material parameters), light layout.
# The warehouse content sits in x -900..500, y -1900..0 (truck at (-370,-1660), terminal (-660,-1900)).
TILE_WHITE = {"TileColor": (0.86, 0.89, 0.89), "GroutColor": (0.58, 0.63, 0.64), "TileSize": 20.0, "GroutWidth": 0.05,
              "TileRoughness": 0.18, "GroutRoughness": 0.8}
CEIL_WHITE = {"TileColor": (0.8, 0.82, 0.82), "GroutColor": (0.62, 0.65, 0.66), "TileSize": 60.0, "GroutWidth": 0.012,
              "TileRoughness": 0.7, "GroutRoughness": 0.8, "Specular": 0.2}
VARIANT_SPECS = {
    # A: white tile hall (POOLS): every surface small white tile, long strip rows, 6 m ceiling.
    "A": {"room": (-1500, 1100, -2500, 700), "height": 600,
          "floor": dict(TILE_WHITE, TileSize=30.0), "wall": TILE_WHITE, "wall_low": None, "ceiling": CEIL_WHITE,
          "strips": {"rows_step": 400, "seg": 140, "gap": 40, "hang": 0, "light_step": 800}},
    # B: pale office warehouse: mint tile wainscot, pale blue-white paint above, mint/white checker floor,
    #    drop ceiling with square troffers, 5 m ceiling.
    "B": {"room": (-1500, 1100, -2500, 700), "height": 500,
          "floor": {"TileColor": (0.84, 0.86, 0.82), "TileColor2": (0.5, 0.64, 0.57), "CheckerAmount": 1.0,
                    "GroutColor": (0.55, 0.58, 0.56), "TileSize": 45.0, "GroutWidth": 0.012, "TileRoughness": 0.3},
          "wall": {"TileColor": (0.74, 0.81, 0.86), "GroutColor": (0.74, 0.81, 0.86), "TileSize": 1000.0,
                   "GroutWidth": 0.0, "TileRoughness": 0.6, "Specular": 0.3},
          "wall_low": ({"TileColor": (0.56, 0.74, 0.64), "GroutColor": (0.4, 0.5, 0.46), "TileSize": 15.0,
                        "GroutWidth": 0.05, "TileRoughness": 0.2}, 140),
          "ceiling": dict(CEIL_WHITE, TileSize=60.0),
          "troffers": {"step_x": 360, "step_y": 360}},
    # C: endless warehouse: far walls, 14 m ceiling, strips hanging at 9 m in long sparse rows.
    "C": {"room": (-4500, 4000, -6500, 3500), "height": 1400,
          "floor": dict(TILE_WHITE, TileSize=50.0, GroutWidth=0.02), "wall": TILE_WHITE, "wall_low": None,
          "ceiling": CEIL_WHITE,
          "strips": {"rows_step": 700, "seg": 240, "gap": 160, "hang": 500, "light_step": 1600}},
}

state = {"phase": "start", "wait": 0, "shot": 0, "handle": None}
sim = {}
counts = {"boxes": 0, "lights": 0}


def v3(t):
    return unreal.LinearColor(t[0], t[1], t[2], 1.0)


def spawn(cls, location, label, rotation=None):
    actor = actor_subsystem.spawn_actor_from_class(cls, location, rotation or unreal.Rotator(roll=0, pitch=0, yaw=0))
    actor.set_actor_label(label)
    return actor


def box(center, size, params, parent=None, shadow=True):
    """A scaled engine cube with its own dynamic material (outered to the component, so simulate copies it)."""
    actor = spawn(unreal.StaticMeshActor, center, "WHBox{:04d}".format(counts["boxes"]))
    counts["boxes"] += 1
    comp = actor.static_mesh_component
    comp.set_static_mesh(CUBE)
    comp.set_cast_shadow(shadow)
    actor.set_actor_scale3d(unreal.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
    mid = comp.create_dynamic_material_instance(0, parent or TILE)
    for key, value in params.items():
        if isinstance(value, tuple):
            mid.set_vector_parameter_value(key, v3(value))
        else:
            mid.set_scalar_parameter_value(key, float(value))
    return actor


TUBE_SCALE = float(os.environ.get("WP_WH_LIGHT", "1.0"))


def rect_light(location, width, height, candela, radius):
    """A tube light: a point light stretched along x (source length), lighting all round so the ceiling gets some
    too (a downward rect light left the ceiling black)."""
    light = spawn(unreal.PointLight, location, "WHLight{:03d}".format(counts["lights"]))
    counts["lights"] += 1
    comp = light.point_light_component
    comp.set_mobility(unreal.ComponentMobility.MOVABLE)
    comp.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
    comp.set_editor_property("intensity", candela * TUBE_SCALE)
    comp.set_editor_property("light_color", unreal.Color(r=214, g=237, b=255, a=255))  # cold white (COLD in sRGB)
    comp.set_editor_property("source_length", width)
    comp.set_editor_property("source_radius", 4.0)
    comp.set_editor_property("attenuation_radius", radius)
    comp.set_editor_property("cast_shadows", False)
    return light


def build(name):
    spec = VARIANT_SPECS[name]
    x0, x1, y0, y1 = spec["room"]
    h = spec["height"]
    t = 40.0
    cx, cy = (x0 + x1) / 2.0, (y0 + y1) / 2.0
    sx, sy = x1 - x0, y1 - y0
    # Floor skin on top of the existing floor (top at z=0) so the tiles show; 2 cm thick.
    box(unreal.Vector(cx, cy, 1.0), (sx, sy, 2.0), spec["floor"])
    box(unreal.Vector(cx, cy, h + t / 2), (sx + 2 * t, sy + 2 * t, t), spec["ceiling"])
    walls = [((cx, y0 - t / 2), (sx + 2 * t, t)), ((cx, y1 + t / 2), (sx + 2 * t, t)),
             ((x0 - t / 2, cy), (t, sy)), ((x1 + t / 2, cy), (t, sy))]
    for (wx, wy), (wsx, wsy) in walls:
        box(unreal.Vector(wx, wy, h / 2.0), (wsx, wsy, h), spec["wall"])
    if spec["wall_low"]:
        low_params, low_h = spec["wall_low"]
        stripe = {"TileColor": (0.35, 0.47, 0.42), "GroutWidth": 0.0, "TileSize": 1000.0, "TileRoughness": 0.3}
        for (wx, wy), (wsx, wsy) in walls:
            # Skins 2 and 4 cm in front of each wall.
            dx = 0 if wsx > wsy else (1 if wx < cx else -1)
            dy = 0 if wsy > wsx else (1 if wy < cy else -1)
            box(unreal.Vector(wx + 2 * dx, wy + 2 * dy, low_h / 2.0), (wsx, wsy, low_h), low_params)
            box(unreal.Vector(wx + 4 * dx, wy + 4 * dy, low_h + 4), (wsx, wsy, 8), stripe)
    # Loading shutter on the +x wall in line with the truck: grey slats in a dark frame.
    slat = {"TileColor": (0.42, 0.45, 0.47), "GroutWidth": 0.0, "TileSize": 1000.0, "TileRoughness": 0.45, "Specular": 0.6}
    frame = {"TileColor": (0.2, 0.22, 0.24), "GroutWidth": 0.0, "TileSize": 1000.0, "TileRoughness": 0.5}
    door_y, door_w, door_h = -1660.0, 420.0, 400.0
    for z in range(0, int(door_h), 12):
        box(unreal.Vector(x1 - 3, door_y, z + 6), (6, door_w, 10), slat)
    box(unreal.Vector(x1 - 6, door_y - door_w / 2 - 12, door_h / 2 + 10), (12, 24, door_h + 20), frame)
    box(unreal.Vector(x1 - 6, door_y + door_w / 2 + 12, door_h / 2 + 10), (12, 24, door_h + 20), frame)
    box(unreal.Vector(x1 - 6, door_y, door_h + 15), (12, door_w + 48, 30), frame)
    lamp = {"Color": (0.86, 0.94, 1.0), "Intensity": 18.0}
    if "strips" in spec:
        s = spec["strips"]
        z = h - 4 - s["hang"]
        y = y0 + s["rows_step"] / 2.0
        while y < y1:
            x = x0 + 100
            while x + s["seg"] < x1 - 100:
                box(unreal.Vector(x + s["seg"] / 2.0, y, z), (s["seg"], 16, 6), lamp, EMISSIVE, shadow=False)
                if s["hang"]:
                    box(unreal.Vector(x + s["seg"] / 2.0, y, z + s["hang"] / 2.0), (2, 2, s["hang"]), frame, shadow=False)
                x += s["seg"] + s["gap"]
            lx = x0 + s["light_step"] / 2.0
            while lx < x1:
                rect_light(unreal.Vector(lx, y, z - 40), s["light_step"] * 0.9, 20, 900.0 if s["hang"] else 500.0,
                           2600 if s["hang"] else 1100)
                lx += s["light_step"]
            y += s["rows_step"]
    if "troffers" in spec:
        s = spec["troffers"]
        x = x0 + s["step_x"] / 2.0
        while x < x1:
            y = y0 + s["step_y"] / 2.0
            while y < y1:
                box(unreal.Vector(x, y, h - 2), (120, 60, 4), lamp, EMISSIVE, shadow=False)
                rect_light(unreal.Vector(x, y, h - 40), 120, 60, 260.0, 900)
                y += s["step_y"]
            x += s["step_x"]
    log("built {}: room {}x{}x{} cm, {} boxes, {} rect lights".format(name, sx, sy, h, counts["boxes"], counts["lights"]))


log("materials: tile={} emissive={}".format(TILE, EMISSIVE))
# VARIANT "map": shoot the saved map as it is (configure_warehouse_interior.py result, its own post process).
MAP_ONLY = VARIANT == "map"
if not MAP_ONLY:
    build(VARIANT)
# Info board candidates (map mode): WP_WH_BOARD_STYLE=TV|LED_SIGN|NOTICE_BOARD puts one board on the +x wall facing
# the entrance (A) and one hanging in the room nearer the door (B), both facing the entrance (-x).
BOARD_STYLE = os.environ.get("WP_WH_BOARD_STYLE", "")
# Bigger screen and type than the C++ defaults (the first TV shot was hard to read): the style colours copied here
# with bCustomLook, so no rebuild is needed to compare.
BOARD_COLORS = {  # background, title, heading, body
    "TV": ((0.01, 0.03, 0.08), (1.0, 0.85, 0.3), (0.45, 0.85, 1.0), (0.92, 0.95, 1.0)),
    "LED_SIGN": ((0.0, 0.0, 0.0), (1.0, 0.18, 0.08), (1.0, 0.55, 0.06), (1.0, 0.74, 0.25)),
    "NOTICE_BOARD": ((0.78, 0.76, 0.68), (0.62, 0.06, 0.05), (0.06, 0.16, 0.4), (0.08, 0.08, 0.1)),
}
# Same text as the (not yet built) C++ defaults in WarehouseInfoBoard.cpp.
BOARD_SECTIONS = (
    ("튜토리얼: 첫 배송", "1. 컨베이어 앞 상자를 [E]로 든다\n    빨강 = 필수, 파랑 = 선택\n2. 든 채로 아래를 보면 라벨이 보인다\n"
                      "3. 트럭 선반을 보고 [E]로 꽂는다\n    필수 상자를 다 실어야 출발\n4. 셔터 옆 빨간 버튼 [E] = 출발\n"
                      "5. 동네에서 라벨 주소에 상자를 둔다\n6. 종료 지점에서 라운드 끝\n    결과 화면 [Enter] = 창고 복귀"),
    ("게임 방식", "팀 평점 3.0 시작, 1.0 이하면 실패\n필수를 못 배달하면 개당 -2\n선택 상자도 배달하면 평점 +"),
    ("이상한 택배 주의", "탄산: 충격이 쌓이면 터짐\n유리: 바닥에 오래 두면 깨짐\n꽃: 어둡고 막힌 곳에서 웃자람\n"
                     "거울: 비치면 가짜 상자가 생김\n인형: 이름을 들으면 깨어남"),
    ("조작", "WASD 이동 · Shift 달리기 · Space 점프\n[E] 들기·놓기 · 좌클릭 던지기\nF 손전등 · J 일지"),
)
if BOARD_STYLE:
    colors =[unreal.LinearColor(c[0], c[1], c[2], 1.0) for c in BOARD_COLORS[BOARD_STYLE]]
    for label, location in (("WHBoardA", unreal.Vector(1094, -400, 270)), ("WHBoardB", unreal.Vector(-300, -300, 340))):
        board = spawn(unreal.WarehouseInfoBoard, location, label, unreal.Rotator(roll=0, pitch=0, yaw=180))
        look = unreal.WarehouseBoardLook(background=colors[0], title_color=colors[1], heading_color=colors[2],
                                         body_color=colors[3], title_size=70, heading_size=44, body_size=34)
        board.set_editor_property("screen_size", unreal.Vector2D(480, 270))
        board.set_editor_property("sections", [unreal.WarehouseBoardSection(heading=unreal.Text(h), body=unreal.Text(b))
                                               for h, b in BOARD_SECTIONS])
        board.set_editor_property("pages", [])  # the old single-page text (the board pages since 2026-12-01)
        board.set_editor_property("look", look)
        board.set_editor_property("custom_look", True)
        board.set_editor_property("style", getattr(unreal.WarehouseBoardStyle, BOARD_STYLE))
    log("boards: {}".format(BOARD_STYLE))
spawn(unreal.SceneCapture2D, unreal.Vector(0, 0, -50000), "WHCapture")
ppv = spawn(unreal.PostProcessVolume, unreal.Vector(0, 0, 0), "WHPPV" if not MAP_ONLY else "WHPPVUnused")
ppv.set_editor_property("unbound", not MAP_ONLY)
ppv_settings = ppv.get_editor_property("settings")
for key, value in (("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL),
                   ("auto_exposure_apply_physical_camera_exposure", False), ("bloom_intensity", 0.9),
                   ("vignette_intensity", 0.3), ("film_grain_intensity", 0.15),
                   ("color_gain", unreal.Vector4(0.96, 1.0, 1.04, 1.0)),
                   ("color_saturation", unreal.Vector4(0.9, 0.9, 0.9, 1.0))):
    ppv_settings.set_editor_property("override_" + key, True)
    ppv_settings.set_editor_property(key, value)
ppv.set_editor_property("settings", ppv_settings)


def all_actors(world, cls=unreal.Actor):
    return unreal.GameplayStatics.get_all_actors_of_class(world, cls)


def by_label(world, label):
    for actor in all_actors(world):
        if actor.get_actor_label() == label:
            return actor
    return None


def shots():
    look = unreal.MathLibrary.find_look_at_rotation
    spots = [
        ("entry", unreal.Vector(800, 450, 165), unreal.Vector(-600, -1500, 120)),
        ("truck", unreal.Vector(250, -1050, 165), unreal.Vector(-550, -1750, 130)),
        ("spawn", unreal.Vector(-1250, -250, 165), unreal.Vector(-200, -1150, 100)),
        ("ceiling", unreal.Vector(-1300, -600, 140), unreal.Vector(900, -600, 520)),
        ("back", unreal.Vector(-1350, -2350, 165), unreal.Vector(900, 400, 150)),
    ]
    if VARIANT == "C":
        spots.append(("far", unreal.Vector(0, 0, 165), unreal.Vector(-500, -6000, 300)))
    if MAP_ONLY:
        # A walk round the finished room (x -1500..1100, y -2500..700, ceiling 5 m) at eye height, for checking by photo.
        V = unreal.Vector
        spots += [
            ("t01_start_front", V(-1250, -300, 160), V(1100, -500, 120)),
            ("t02_entrance_door", V(-850, -300, 160), V(-1500, -300, 140)),
            ("t03_required_area", V(-700, -950, 190), V(-700, 500, 40)),
            ("t04_optional_area", V(400, -950, 190), V(400, 500, 40)),
            ("t05_conveyor_close", V(-420, 120, 150), V(-700, 640, 90)),
            ("t06_departure", V(50, -1250, 170), V(1100, -1850, 150)),
            ("t07_button_close", V(860, -2030, 160), V(1100, -2130, 130)),
            ("t08_high_overview", V(1050, 650, 470), V(-700, -1500, 0)),
            ("t09_corner_sw", V(-1450, -2450, 170), V(1000, 600, 60)),
            ("t10_truck_side", V(-370, -2350, 170), V(-370, -1660, 120)),
            ("t11_truck_front", V(650, -1300, 170), V(-370, -1660, 120)),
            ("t12_back_wall", V(-200, -2300, 170), V(-200, 700, 150)),
            ("t13_conveyor_side", V(-150, 120, 110), V(-700, 220, 50)),
            ("b1_from_spawn", V(-1250, -300, 165), V(1100, -380, 230)),
            ("b2_board_a_read", V(450, -400, 175), V(1100, -400, 255)),
            ("b3_board_b_read", V(-1000, -300, 175), V(-300, -300, 320)),
            # Shop corner on the entrance wall (2026-11-27).
            ("s1_shop_corner", V(-900, -700, 170), V(-1460, -1000, 110)),
            ("s2_shop_front", V(-1080, -1000, 165), V(-1460, -1000, 100)),
        ]
    return [(n, p, look(p, t)) for n, p, t in spots if not ONLY or n in ONLY]


def setup_view(world):
    for actor in all_actors(world, unreal.DirectionalLight):
        actor.light_component.set_intensity(0.0)
    for actor in all_actors(world, unreal.SkyLight):
        actor.light_component.set_intensity(0.0)
    for actor in all_actors(world, unreal.ExponentialHeightFog):
        actor.component.set_fog_density(0.002)
    sim["ppv"] = by_label(world, "WHPPV")
    capture = by_label(world, "WHCapture")
    target = unreal.RenderingLibrary.create_render_target2d(world, SHOT_W, SHOT_H, unreal.TextureRenderTargetFormat.RTF_RGBA8)
    comp = capture.capture_component2d
    comp.set_editor_property("texture_target", target)
    comp.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
    comp.set_editor_property("capture_every_frame", False)
    comp.set_editor_property("always_persist_rendering_state", True)
    comp.set_editor_property("fov_angle", 80.0)
    sim["capture"], sim["target"] = capture, target
    set_flags("none")


# Lumen GI and reflections are off in scene captures unless switched on (the ceiling came out black).
BASE_FLAGS = ("Bloom", "EyeAdaptation", "GlobalIllumination", "LumenGlobalIllumination", "LumenReflections",
              "AmbientOcclusion")
# WP_WH_FLAGSETS="none;AmbientOcclusion;LumenGlobalIllumination": every shot once per set of show flags turned off.
FLAGSETS = [f for f in os.environ.get("WP_WH_FLAGSETS", "none").split(";") if f]


def set_flags(flagset):
    off = set() if flagset == "none" else set(flagset.split("+"))
    flags = []
    for flag in list(BASE_FLAGS) + [f for f in off if f not in BASE_FLAGS]:
        setting = unreal.EngineShowFlagsSetting()
        setting.set_editor_property("show_flag_name", flag)
        setting.set_editor_property("enabled", flag not in off)
        flags.append(setting)
    sim["capture"].capture_component2d.set_editor_property("show_flag_settings", flags)


def set_ev(ev):
    settings = sim["ppv"].get_editor_property("settings")
    settings.set_editor_property("override_auto_exposure_bias", True)
    settings.set_editor_property("auto_exposure_bias", ev)
    sim["ppv"].set_editor_property("settings", settings)


def finish():
    unreal.unregister_slate_post_tick_callback(state["handle"])
    level_subsystem.editor_request_end_play()
    log("DONE")
    unreal.SystemLibrary.quit_editor()


def tick(delta_seconds):
    try:
        if state["phase"] == "start":
            level_subsystem.editor_play_simulate()
            state["phase"] = "wait_sim"
            return
        if state["phase"] == "wait_sim":
            world = editor_subsystem.get_game_world()
            state["wait"] += 1
            if not world or state["wait"] < 60:
                return
            sim["world"] = world
            setup_view(world)
            for package in all_actors(world, unreal.DeliveryPackage):
                loc = package.get_actor_location()
                log("package {} required={} at ({:.0f}, {:.0f}, {:.0f})".format(
                    package.get_name(), package.get_editor_property("required_for_round"), loc.x, loc.y, loc.z))
            sim["queue"] = [(fs, ev, shot) for fs in FLAGSETS for ev in EVS for shot in shots()]
            log("queue: {} shots".format(len(sim["queue"])))
            state["phase"] = "shots"
            state["wait"] = 0
            return
        if state["shot"] >= len(sim["queue"]):
            finish()
            return
        flagset, ev, (shot, location, rotation) = sim["queue"][state["shot"]]
        if state["wait"] == 0:
            set_flags(flagset)
            if not MAP_ONLY:
                set_ev(ev)
            sim["capture"].set_actor_location(location, False, False)
            sim["capture"].set_actor_rotation(rotation, False)
        state["wait"] += 1
        sim["capture"].capture_component2d.capture_scene()
        if state["wait"] < SETTLE_TICKS:
            return
        file_name = "{}_{}_ev{:g}_{}{}.png".format(TAG, VARIANT, ev, shot, "" if flagset == "none" else "_no-" + flagset)
        unreal.RenderingLibrary.export_render_target(sim["world"], sim["target"], OUT_DIR, file_name)
        log("saved {}".format(file_name))
        state["shot"] += 1
        state["wait"] = 0
    except Exception as error:  # noqa: BLE001
        log("ERROR {}".format(error))
        finish()


state["handle"] = unreal.register_slate_post_tick_callback(tick)
