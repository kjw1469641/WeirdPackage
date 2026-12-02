"""Builds the warehouse interior in /Game/Maps/DeliveryTestMap (dreamcore 3a, 진우 picked "B 바랜 사무 창고" 2026-11-25).

Room x -1500..1100, y -2500..700, ceiling 5 m: pale blue-white walls over a mint tile wainscot with a dark-green stripe,
mint/white checker floor, white drop ceiling with square troffers (every other one of a 360 cm grid, cold white tube
lights, no shadows) and a manual exposure post process.

2026-11-26 (진우 요청):
- Departure: a bigger grey shutter on the +x wall in front of the truck, a wall button panel beside it. The existing
  dispatch terminal (its interaction box) is moved onto the button, so pressing it departs as before; its floor
  plane is hidden.
- Entrance: a closed person door on the -x wall, opposite the shutter (the way the couriers came in), with a green
  sign and a mat; the PlayerStart stands in front of it facing in.
- Package areas: two conveyors come out of the +y wall through strip curtains, each ending over a painted floor
  area: red = required packages (Warehouse_01..12), blue = optional (Warehouse_13..24). The 18 existing spawn points
  (the round data needs Warehouse_01..18) are moved; 19..24 are added. Their SpawnArea is set once the C++ property
  exists (build), otherwise the packages still spawn by slot ID, only mixed between the two areas.
- Tutorial board: a TV (AWarehouseInfoBoard) on the shutter wall facing the entrance with the game rules and the
  first-delivery steps (text and look from C++).
- Test leftovers removed: the three warehouse drop-off zones, the round end zone and the placed character.

2026-11-27: shop corner on the entrance wall (catalog terminal, items from configure_shop_items.py).
2026-12-01: six station signs (AWarehouseSign, STORY.md section 5); the TV is AWarehouseTv (VHS training tape on day 1, morning briefing later; art from configure_tv_tutorial_assets.py).

Material instances go to /Game/Warehouse/Materials. Placed actors are labelled WH_* in the "Warehouse" outliner
folder; re-running deletes and rebuilds them. The existing Floor actor gets the checker floor material. The sun and sky
light are switched off (enclosed). Commandlet (editor closed). Verifies before saving; ends with [WarehouseInterior] SUCCESS.
"""
import math
import os
import unreal

MAP = "/Game/Maps/DeliveryTestMap"
MAT_DIR = "/Game/Warehouse/Materials"
TILE = "/Game/Warehouse/Materials/M_WarehouseTile"
EMISSIVE = "/Game/Neighborhood/Materials/M_NeighborhoodEmissive"
SPAWN_POINT_CLASS = "/Game/testBP/BP_PackageSpawnPoint"
X0, X1, Y0, Y1 = -1500.0, 1100.0, -2500.0, 700.0
HEIGHT = 500.0
WALL_T = 40.0
WAINSCOT_H = 140.0
TROFFER_STEP = 360.0
TROFFER_CANDELA = 300.0  # half as many troffers as the first pass (220 cd each), a bit stronger each
TROFFER_RADIUS = 1000.0
EXPOSURE_BIAS = -4.0  # the game renders ~3 stops brighter than the preview scene capture (2026-11-26 in-game shots)
SHUTTER_Y, SHUTTER_W, SHUTTER_H = -1660.0, 640.0, 460.0
BUTTON_Y, BUTTON_Z = -2130.0, 130.0
DOOR_Y = -300.0
BOARD_LOCATION = (X1 - 6, -400.0, 290.0)  # TV on the shutter wall, facing the entrance (진우 2026-11-26)
CONVEYOR_LEN, CONVEYOR_W, BELT_Z = 420.0, 110.0, 75.0
AREA_HALF_W, AREA_DEPTH = 300.0, 560.0
SPAWN_COLUMNS = (-225.0, -75.0, 75.0, 225.0)
SPAWN_ROW_STEP = 170.0
# (name, conveyor x, frame material, lamp material, spawn ids)
AREAS = (
    ("Required", -700.0, "MI_WarehouseRed", "MI_WarehouseLampRed", ["Warehouse_{:02d}".format(i) for i in range(1, 13)]),
    ("Optional", 400.0, "MI_WarehouseBlue", "MI_WarehouseLampBlue", ["Warehouse_{:02d}".format(i) for i in range(13, 25)]),
)
SIGN_BRIGHTNESS = 2.4
SIGN_TEXT_SCALE = 1.0
SIGN_SIZE_SCALE = 1.0
SIGN_LINE_SCALE = 1.0
SHOP_Y = -1000.0  # shop corner on the entrance (-x) wall, 7 m from the door toward the shutter side
SHOP_ITEMS = ("DA_Shop_HealthUpgrade", "DA_Shop_StaminaUpgrade", "DA_Shop_SpeedUpgrade", "DA_Shop_BrightFlashlight",
              "DA_Shop_HealKit", "DA_Shop_Cushion", "DA_Shop_Tape", "DA_Shop_HandCart", "DA_Shop_UniformColor")
TEST_CLASSES = ("BP_DeliveryDropoffZone_C", "BP_DeliveryRoundEndZone_C", "BP_DeliveryCharacter_C")
LIGHT_COLOR = unreal.Color(r=214, g=237, b=255, a=255)  # cold white


def flat(color, roughness=0.5, specular=0.5):
    return (TILE, {"TileColor": color, "GroutWidth": 0.0, "TileSize": 1000.0, "TileRoughness": roughness, "Specular": specular})


def glow(color, intensity):
    return (EMISSIVE, {"Color": color, "Intensity": intensity})


# name: (parent, {param: value})
MATERIALS = {
    "MI_WarehouseFloor": (TILE, {"TileColor": (0.84, 0.86, 0.82), "TileColor2": (0.5, 0.64, 0.57), "CheckerAmount": 1.0,
                                 "GroutColor": (0.55, 0.58, 0.56), "TileSize": 45.0, "GroutWidth": 0.012,
                                 "TileRoughness": 0.3}),
    "MI_WarehouseWall": (TILE, {"TileColor": (0.74, 0.81, 0.86), "GroutColor": (0.74, 0.81, 0.86), "TileSize": 1000.0,
                                "GroutWidth": 0.0, "TileRoughness": 0.6, "Specular": 0.3}),
    "MI_WarehouseWainscot": (TILE, {"TileColor": (0.56, 0.74, 0.64), "GroutColor": (0.4, 0.5, 0.46), "TileSize": 15.0,
                                    "GroutWidth": 0.05, "TileRoughness": 0.2}),
    "MI_WarehouseStripe": flat((0.35, 0.47, 0.42), 0.3),
    "MI_WarehouseCeiling": (TILE, {"TileColor": (0.8, 0.82, 0.82), "GroutColor": (0.62, 0.65, 0.66), "TileSize": 60.0,
                                   "GroutWidth": 0.012, "TileRoughness": 0.7, "GroutRoughness": 0.8, "Specular": 0.2}),
    "MI_WarehouseShutter": flat((0.42, 0.45, 0.47), 0.45, 0.6),
    "MI_WarehouseFrame": flat((0.2, 0.22, 0.24)),
    "MI_WarehouseTroffer": glow((0.86, 0.94, 1.0), 18.0),
    "MI_WarehouseYellow": flat((0.85, 0.62, 0.08), 0.4),
    "MI_WarehouseRed": flat((0.62, 0.12, 0.1), 0.4),
    "MI_WarehouseBlue": flat((0.15, 0.32, 0.62), 0.4),
    "MI_WarehouseHole": flat((0.015, 0.015, 0.018), 0.9, 0.1),
    "MI_WarehouseRubber": flat((0.06, 0.065, 0.07), 0.85, 0.2),
    "MI_WarehouseDoor": flat((0.62, 0.67, 0.7), 0.4),
    "MI_WarehouseGlass": flat((0.05, 0.07, 0.09), 0.05, 0.8),
    "MI_WarehouseButton": glow((1.0, 0.08, 0.05), 6.0),
    "MI_WarehouseLampGreen": glow((0.2, 1.0, 0.35), 8.0),
    "MI_WarehouseLampRed": glow((1.0, 0.15, 0.1), 8.0),
    "MI_WarehouseLampBlue": glow((0.2, 0.45, 1.0), 8.0),
}

mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary
actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
CUBE = unreal.load_object(None, "/Engine/BasicShapes/Cube.Cube")
CYLINDER = unreal.load_object(None, "/Engine/BasicShapes/Cylinder.Cylinder")
counter = {"n": 0}
mats = {}


def log(message):
    unreal.log("[WarehouseInterior] {}".format(message))


def make_materials():
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    for name, (parent_path, params) in MATERIALS.items():
        full = MAT_DIR + "/" + name
        if eal.does_asset_exist(full):
            mi = eal.load_asset(full)
        else:
            mi = tools.create_asset(name, MAT_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        mel.set_material_instance_parent(mi, eal.load_asset(parent_path))
        for key, value in params.items():
            if isinstance(value, tuple):
                mel.set_material_instance_vector_parameter_value(mi, key, unreal.LinearColor(value[0], value[1], value[2], 1.0))
            else:
                mel.set_material_instance_scalar_parameter_value(mi, key, float(value))
        mel.update_material_instance(mi)
        eal.save_asset(full)
        mats[name] = mi


def box(label, folder, center, size, material, shadow=True, collide=True, rotation=None, mesh=None):
    actor = actor_subsystem.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*center),
                                                   rotation or unreal.Rotator(roll=0, pitch=0, yaw=0))
    counter["n"] += 1
    actor.set_actor_label("WH_{}_{:03d}".format(label, counter["n"]))
    actor.set_folder_path("Warehouse/" + folder)
    comp = actor.static_mesh_component
    comp.set_static_mesh(mesh or CUBE)
    comp.set_material(0, mats[material])
    comp.set_cast_shadow(shadow)
    if not collide:
        comp.set_collision_profile_name("NoCollision")
    actor.set_actor_scale3d(unreal.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
    return actor


def paint(label, folder, x, y, sx, sy, material):
    """Floor paint: 6 mm proud of the floor, no collision, no shadow."""
    return box(label, folder, (x, y, 0.3), (sx, sy, 0.6), material, shadow=False, collide=False)


def tube_light(index, location):
    """Point light stretched along x like a tube: lights the ceiling around the troffer too."""
    light = actor_subsystem.spawn_actor_from_class(unreal.PointLight, location)
    light.set_actor_label("WH_Light_{:03d}".format(index))
    light.set_folder_path("Warehouse/Lights")
    comp = light.point_light_component
    comp.set_mobility(unreal.ComponentMobility.MOVABLE)
    comp.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
    comp.set_editor_property("intensity", TROFFER_CANDELA)
    comp.set_editor_property("light_color", LIGHT_COLOR)
    comp.set_editor_property("source_length", 120.0)
    comp.set_editor_property("source_radius", 4.0)
    comp.set_editor_property("attenuation_radius", TROFFER_RADIUS)
    comp.set_editor_property("cast_shadows", False)
    return light


def build_shell():
    cx, cy = (X0 + X1) / 2.0, (Y0 + Y1) / 2.0
    sx, sy = X1 - X0, Y1 - Y0
    t = WALL_T
    box("Ceiling", "Shell", (cx, cy, HEIGHT + t / 2), (sx + 2 * t, sy + 2 * t, t), "MI_WarehouseCeiling")
    walls = [((cx, Y0 - t / 2), (sx + 2 * t, t)), ((cx, Y1 + t / 2), (sx + 2 * t, t)),
             ((X0 - t / 2, cy), (t, sy)), ((X1 + t / 2, cy), (t, sy))]
    for (wx, wy), (wsx, wsy) in walls:
        box("Wall", "Shell", (wx, wy, HEIGHT / 2.0), (wsx, wsy, HEIGHT), "MI_WarehouseWall")
        # Wainscot and stripe: skins 2 and 4 cm in front of the wall.
        dx = 0 if wsx > wsy else (1 if wx < cx else -1)
        dy = 0 if wsy > wsx else (1 if wy < cy else -1)
        box("Wainscot", "Shell", (wx + 2 * dx, wy + 2 * dy, WAINSCOT_H / 2.0), (wsx, wsy, WAINSCOT_H), "MI_WarehouseWainscot")
        box("Stripe", "Shell", (wx + 4 * dx, wy + 4 * dy, WAINSCOT_H + 4), (wsx, wsy, 8), "MI_WarehouseStripe")


def build_departure():
    """Shutter in front of the truck, painted bay on the floor, button panel beside it."""
    for z in range(0, int(SHUTTER_H), 12):
        box("Shutter", "Departure", (X1 - 8, SHUTTER_Y, z + 6), (6, SHUTTER_W, 10), "MI_WarehouseShutter")
    for side in (-1, 1):
        box("ShutterFrame", "Departure", (X1 - 10, SHUTTER_Y + side * (SHUTTER_W / 2 + 14), SHUTTER_H / 2 + 12),
            (14, 28, SHUTTER_H + 24), "MI_WarehouseFrame")
    box("ShutterFrame", "Departure", (X1 - 10, SHUTTER_Y, SHUTTER_H + 18), (14, SHUTTER_W + 56, 32), "MI_WarehouseFrame")
    # Yellow bay lines in front of the shutter.
    bay_x0, bay_x1 = X1 - 260, X1 - 20
    for side in (-1, 1):
        paint("Bay", "Departure", (bay_x0 + bay_x1) / 2, SHUTTER_Y + side * (SHUTTER_W / 2 + 10), bay_x1 - bay_x0, 10, "MI_WarehouseYellow")
    paint("Bay", "Departure", bay_x0, SHUTTER_Y, 10, SHUTTER_W + 30, "MI_WarehouseYellow")
    # Button panel: yellow backing, dark box, a big red button pointing into the room, a green lamp above.
    box("Button", "Departure", (X1 - 3, BUTTON_Y, BUTTON_Z), (6, 64, 84), "MI_WarehouseYellow", collide=False)
    box("Button", "Departure", (X1 - 10, BUTTON_Y, BUTTON_Z), (12, 48, 66), "MI_WarehouseFrame", collide=False)
    box("Button", "Departure", (X1 - 20, BUTTON_Y, BUTTON_Z - 4), (8, 24, 24), "MI_WarehouseButton", shadow=False,
        collide=False, rotation=unreal.Rotator(roll=0, pitch=90, yaw=0), mesh=CYLINDER)
    box("Button", "Departure", (X1 - 12, BUTTON_Y, BUTTON_Z + 50), (8, 14, 14), "MI_WarehouseLampGreen", shadow=False,
        collide=False, rotation=unreal.Rotator(roll=0, pitch=90, yaw=0), mesh=CYLINDER)


def build_info_board():
    """Warehouse TV, readable side (+X) turned to face the entrance. Since 2026-12-01 the VHS training tape / morning
    briefing (AWarehouseTv, STORY.md); before the build it falls back to the text board (AWarehouseInfoBoard)."""
    tv_class = getattr(unreal, "WarehouseTv", None)
    board = actor_subsystem.spawn_actor_from_class(tv_class or unreal.WarehouseInfoBoard, unreal.Vector(*BOARD_LOCATION),
                                                   unreal.Rotator(roll=0, pitch=0, yaw=180))
    board.set_actor_label("WH_Board_TV")
    board.set_folder_path("Warehouse/Departure")
    if tv_class is None:
        board.set_editor_property("style", unreal.WarehouseBoardStyle.TV)
        log("WarehouseTv class missing: build first (text board placed)")
    return board


def build_shop():
    """Shop corner on the entrance wall (2026-11-27): catalog terminal (AShopCatalogTerminal) facing into the room,
    a yellow wall panel with a lamp bar behind it and a painted pickup square where the ordered boxes drop."""
    if not hasattr(unreal, "ShopCatalogTerminal"):
        log("shop terminal class missing: build first (shop corner skipped)")
        return None
    folder = "Shop"
    x, y = X0, SHOP_Y
    box("Shop", folder, (x + 3, y, 150), (6, 260, 300), "MI_WarehouseYellow", collide=False)
    box("Shop", folder, (x + 8, y, 312), (10, 200, 14), "MI_WarehouseLampGreen", shadow=False, collide=False)
    paint("Shop", folder, x + 175, y, 200, 220, "MI_WarehouseRubber")
    for side in (-1, 1):
        paint("Shop", folder, x + 175, y + side * 110, 200, 8, "MI_WarehouseYellow")
        paint("Shop", folder, x + 75 + (side + 1) * 100, y, 8, 228, "MI_WarehouseYellow")
    terminal = actor_subsystem.spawn_actor_from_class(unreal.ShopCatalogTerminal, unreal.Vector(x + 45, y + 0, 70),
                                                      unreal.Rotator(roll=0, pitch=0, yaw=0))
    terminal.set_actor_label("WH_Shop_Terminal")
    terminal.set_folder_path("Warehouse/" + folder)
    items = [eal.load_asset("/Game/Shop/" + name) for name in SHOP_ITEMS if eal.does_asset_exist("/Game/Shop/" + name)]
    terminal.set_editor_property("catalog_items", items)
    for comp in terminal.get_components_by_class(unreal.StaticMeshComponent):
        comp.set_material(0, mats["MI_WarehouseFrame"])
    # Screen on the terminal's front face (it is 70 deep, 140 high around its origin).
    box("Shop", folder, (x + 45 + 36, y, 112), (2, 70, 44), "MI_WarehouseLampGreen", shadow=False, collide=False)
    return terminal


def build_signs():
    """Station signs (STORY.md section 5, 2026-12-01): a short line where it is needed. AWarehouseSign, readable side
    (+X) towards where the players stand; keys in brackets follow the player's settings."""
    sign_class = getattr(unreal, "WarehouseSign", None)
    if sign_class is None:
        log("WarehouseSign class missing: build first (signs skipped)")
        return 0
    red, blue, yellow, green = (0.78, 0.21, 0.17), (0.18, 0.35, 0.66), (0.9, 0.72, 0.12), (0.24, 0.48, 0.23)
    # 진우 2026-12-02: one plain word per sign (no small line), the truck sign big on the wall behind the truck, and
    # only the important ones (required/optional conveyors, the dispatch button) still shown from day 2 on.
    # (title, line, band, location, yaw, size, on a pole, text scale, first day only)
    signs = (
        ("필수 택배", "", red, (-700, Y1 - 6, 290), -90, (150, 48), False, 1.3, False),
        ("선택 택배", "", blue, (400, Y1 - 6, 290), -90, (150, 48), False, 1.3, False),
        ("트럭 선반", "", red, (X0 + 10, SHUTTER_Y, 270), 0, (300, 96), False, 2.6, True),
        ("출발 버튼", "", red, (X1 - 6, BUTTON_Y, 265), 180, (150, 48), False, 1.3, False),
        ("매점", "", yellow, (X0 + 10, SHOP_Y, 235), 0, (100, 48), False, 1.3, True),
        ("출입문", "", green, (X0 + 10, DOOR_Y + 160, 175), 0, (120, 48), False, 1.3, True),
    )
    # Sign size trials (2026-12-02): WP_SIGN_TEXT_SCALE prints everything bigger, WP_SIGN_SIZE_SCALE grows the paper
    # with it, WP_SIGN_LINE_SCALE grows only the small line.
    text_scale = float(os.environ.get("WP_SIGN_TEXT_SCALE", SIGN_TEXT_SCALE))
    size_scale = float(os.environ.get("WP_SIGN_SIZE_SCALE", SIGN_SIZE_SCALE))
    line_scale = float(os.environ.get("WP_SIGN_LINE_SCALE", SIGN_LINE_SCALE))
    log("sign scales text {} size {} line {}".format(text_scale, size_scale, line_scale))
    for title, line, band, location, yaw, size, stand, sign_text_scale, first_day_only in signs:
        size = (size[0] * size_scale, size[1] * size_scale)
        sign = actor_subsystem.spawn_actor_from_class(sign_class, unreal.Vector(*location), unreal.Rotator(roll=0, pitch=0, yaw=yaw))
        counter["n"] += 1
        sign.set_actor_label("WH_Sign_{:03d}".format(counter["n"]))
        sign.set_folder_path("Warehouse/Signs")
        sign.set_editor_property("title", title)
        sign.set_editor_property("line", line)
        sign.set_editor_property("band_color", unreal.LinearColor(band[0], band[1], band[2], 1.0))
        sign.set_editor_property("size", unreal.Vector2D(size[0], size[1]))
        sign.set_editor_property("stand", stand)
        # 0.55 (the C++ default) looked grey-brown under the warehouse exposure (2026-12-01 shots); paper should read white.
        sign.set_editor_property("brightness", SIGN_BRIGHTNESS)
        sign.set_editor_property("text_scale", sign_text_scale * text_scale)
        sign.set_editor_property("line_scale", line_scale)
        sign.set_editor_property("first_day_only", first_day_only)
    return len(signs)


def build_entrance():
    """The door the couriers came in by: closed, on the -x wall, opposite the shutter."""
    x = X0
    for side in (-1, 1):
        box("Door", "Entrance", (x + 7, DOOR_Y + side * 62, 115), (14, 14, 230), "MI_WarehouseFrame")
    box("Door", "Entrance", (x + 7, DOOR_Y, 237), (14, 138, 14), "MI_WarehouseFrame")
    box("Door", "Entrance", (x + 4, DOOR_Y, 112), (6, 110, 224), "MI_WarehouseDoor")
    box("Door", "Entrance", (x + 8, DOOR_Y, 165), (2, 34, 54), "MI_WarehouseGlass", collide=False)
    box("Door", "Entrance", (x + 13, DOOR_Y + 38, 105), (6, 18, 4), "MI_WarehouseFrame", collide=False)
    box("Door", "Entrance", (x + 5, DOOR_Y, 268), (6, 48, 18), "MI_WarehouseLampGreen", shadow=False, collide=False)
    paint("Door", "Entrance", x + 55, DOOR_Y, 90, 130, "MI_WarehouseRubber")


def build_package_area(name, cx, frame_mat, lamp_mat):
    """A conveyor out of the +y wall through a strip curtain, ending over a painted floor area."""
    folder = "Packages/" + name
    wall = Y1
    # Opening in the wall, coloured frame, lamp bar above.
    box("Chute", folder, (cx, wall - 2, 105), (150, 4, 130), "MI_WarehouseHole", collide=False)
    box("Chute", folder, (cx, wall - 4, 177), (174, 6, 14), frame_mat)
    for side in (-1, 1):
        box("Chute", folder, (cx + side * 81, wall - 4, 105), (12, 6, 158), frame_mat)
    box("Chute", folder, (cx, wall - 6, 205), (70, 8, 12), lamp_mat, shadow=False, collide=False)
    # Strip curtain hanging in the opening.
    for k in range(6):
        box("Chute", folder, (cx - 62.5 + k * 25, wall - 9, 112), (22, 2, 116), "MI_WarehouseRubber", shadow=False, collide=False)
    # Conveyor: frame, belt, coloured rails, legs.
    y_mid = wall - CONVEYOR_LEN / 2
    box("Conveyor", folder, (cx, y_mid, BELT_Z - 12), (CONVEYOR_W + 16, CONVEYOR_LEN, 20), "MI_WarehouseShutter")
    box("Conveyor", folder, (cx, y_mid, BELT_Z - 1), (CONVEYOR_W, CONVEYOR_LEN, 2), "MI_WarehouseRubber")
    for side in (-1, 1):
        box("Conveyor", folder, (cx + side * (CONVEYOR_W / 2 + 6), y_mid, BELT_Z + 5), (4, CONVEYOR_LEN, 10), frame_mat)
        for ly in (wall - 40, wall - CONVEYOR_LEN + 20):
            box("Conveyor", folder, (cx + side * (CONVEYOR_W / 2 + 2), ly, (BELT_Z - 22) / 2), (8, 8, BELT_Z - 22), "MI_WarehouseFrame")
    # Slide from the belt end down to the floor (34 degrees).
    end_y = wall - CONVEYOR_LEN
    drop, run = BELT_Z - 6, 100.0
    slide_len = math.hypot(drop, run)
    slide_angle = math.degrees(math.atan2(drop, run))
    box("Conveyor", folder, (cx, end_y - run / 2, drop / 2 + 3), (CONVEYOR_W, slide_len, 3), "MI_WarehouseShutter",
        rotation=unreal.Rotator(roll=-slide_angle, pitch=0, yaw=0))
    # Painted area.
    top = end_y - run - 10
    bottom = top - AREA_DEPTH
    for side in (-1, 1):
        paint("Area", folder, cx + side * AREA_HALF_W, (top + bottom) / 2, 10, AREA_DEPTH, frame_mat)
    paint("Area", folder, cx, bottom, AREA_HALF_W * 2 + 10, 10, frame_mat)
    paint("Area", folder, cx, top, AREA_HALF_W * 2 + 10, 10, frame_mat)
    return top


def place_spawn_points(spawn_by_id, name, cx, top, ids):
    area_enum = getattr(unreal, "PackageSpawnArea", None)
    spawn_class = eal.load_blueprint_class(SPAWN_POINT_CLASS)
    placed = []
    for index, spawn_id in enumerate(ids):
        row, column = divmod(index, len(SPAWN_COLUMNS))
        location = unreal.Vector(cx + SPAWN_COLUMNS[column], top - 90 - row * SPAWN_ROW_STEP, 30.0)
        actor = spawn_by_id.get(spawn_id)
        if actor is None:
            actor = actor_subsystem.spawn_actor_from_class(spawn_class, location)
            actor.set_editor_property("spawn_point_id", spawn_id)
            actor.set_actor_label("WH_Spawn_{}".format(spawn_id))
        actor.set_actor_location(location, False, False)
        actor.set_folder_path("Warehouse/Packages/" + name)
        if area_enum is not None:
            actor.set_editor_property("spawn_area", getattr(area_enum, name.upper()))
        placed.append(actor)
    return placed, area_enum is not None


def main():
    if not level_subsystem.load_level(MAP):
        log("FAILED: could not load {}".format(MAP))
        return
    make_materials()
    all_actors = actor_subsystem.get_all_level_actors()
    old = [a for a in all_actors if a.get_actor_label().startswith("WH_")]
    tests = [a for a in all_actors if a.get_class().get_name() in TEST_CLASSES]
    for actor in old + tests:
        actor_subsystem.destroy_actor(actor)
    log("materials ready ({}), removed {} old WH_ actors and {} test actors ({})".format(
        len(mats), len(old), len(tests), sorted({a.get_class().get_name() for a in tests}) if tests else "none"))

    build_shell()
    build_departure()
    build_entrance()
    build_info_board()
    shop = build_shop()
    sign_count = build_signs()

    spawn_by_id = {}
    for actor in actor_subsystem.get_all_level_actors():
        if actor.get_class().get_name() == "BP_PackageSpawnPoint_C":
            spawn_by_id[str(actor.get_editor_property("spawn_point_id"))] = actor
    spawn_total, areas_set = 0, False
    for name, cx, frame_mat, lamp_mat, ids in AREAS:
        top = build_package_area(name, cx, frame_mat, lamp_mat)
        placed, areas_set = place_spawn_points(spawn_by_id, name, cx, top, ids)
        spawn_total += len(placed)
    log("spawn points placed {} (area property {})".format(spawn_total, "set" if areas_set else "missing: build first"))

    # Troffers: every other one of the 360 cm grid (checker pattern).
    lights = 0
    i = 0
    x = X0 + TROFFER_STEP / 2.0
    while x < X1:
        j = 0
        y = Y0 + TROFFER_STEP / 2.0
        while y < Y1:
            if (i + j) % 2 == 0:
                box("Troffer", "Troffers", (x, y, HEIGHT - 2), (120, 60, 4), "MI_WarehouseTroffer", shadow=False, collide=False)
                tube_light(lights, unreal.Vector(x, y, HEIGHT - 40))
                lights += 1
            y += TROFFER_STEP
            j += 1
        x += TROFFER_STEP
        i += 1

    # Dispatch terminal onto the button; hide its floor plane.
    terminals = [a for a in actor_subsystem.get_all_level_actors() if "DispatchTerminal" in a.get_class().get_name()]
    for terminal in terminals:
        terminal.set_actor_location(unreal.Vector(X1 - 40, BUTTON_Y, BUTTON_Z), False, False)
        terminal.set_actor_rotation(unreal.Rotator(roll=0, pitch=0, yaw=0), False)
        for comp in terminal.get_components_by_class(unreal.StaticMeshComponent):
            comp.set_visibility(False, False)
            comp.set_editor_property("hidden_in_game", True)
    # PlayerStart in front of the entrance, facing into the room.
    starts = [a for a in actor_subsystem.get_all_level_actors() if isinstance(a, unreal.PlayerStart)]
    for start in starts:
        start.set_actor_location(unreal.Vector(X0 + 250, DOOR_Y, 100), False, False)
        start.set_actor_rotation(unreal.Rotator(roll=0, pitch=0, yaw=0), False)

    floors = [a for a in actor_subsystem.get_all_level_actors() if a.get_actor_label() == "Floor"]
    for floor in floors:
        floor.static_mesh_component.set_material(0, mats["MI_WarehouseFloor"])
    for actor in actor_subsystem.get_all_level_actors():
        if isinstance(actor, (unreal.DirectionalLight, unreal.SkyLight)):
            actor.light_component.set_intensity(0.0)

    ppv = actor_subsystem.spawn_actor_from_class(unreal.PostProcessVolume, unreal.Vector(0, 0, HEIGHT / 2))
    ppv.set_actor_label("WH_PostProcess")
    ppv.set_folder_path("Warehouse")
    ppv.set_editor_property("unbound", True)
    settings = ppv.get_editor_property("settings")
    for key, value in (("auto_exposure_method", unreal.AutoExposureMethod.AEM_MANUAL),
                       ("auto_exposure_apply_physical_camera_exposure", False), ("auto_exposure_bias", EXPOSURE_BIAS),
                       ("bloom_intensity", 0.9), ("vignette_intensity", 0.3), ("film_grain_intensity", 0.15),
                       ("color_gain", unreal.Vector4(0.96, 1.0, 1.04, 1.0)),
                       ("color_saturation", unreal.Vector4(0.9, 0.9, 0.9, 1.0))):
        settings.set_editor_property("override_" + key, True)
        settings.set_editor_property(key, value)
    ppv.set_editor_property("settings", settings)

    # Verify before saving.
    now = actor_subsystem.get_all_level_actors()
    kinds = {}
    for actor in now:
        label = actor.get_actor_label()
        if label.startswith("WH_"):
            kind = label.split("_")[1]
            kinds[kind] = kinds.get(kind, 0) + 1
    log("placed: {}".format(kinds))
    left_tests = [a.get_actor_label() for a in now if a.get_class().get_name() in TEST_CLASSES]
    spawn_ids = sorted(str(a.get_editor_property("spawn_point_id")) for a in now if a.get_class().get_name() == "BP_PackageSpawnPoint_C")
    needed = ["Warehouse_{:02d}".format(i) for i in range(1, 25)]
    terminal_ok = len(terminals) == 1 and (terminals[0].get_actor_location() - unreal.Vector(X1 - 40, BUTTON_Y, BUTTON_Z)).length() < 1
    floor_ok = bool(floors) and all(f.static_mesh_component.get_material(0).get_name() == "MI_WarehouseFloor" for f in floors)
    log("lights {}, spawn ids {} (missing {}), terminal ok {}, player starts {}, tests left {}, floor ok {}".format(
        lights, len(spawn_ids), sorted(set(needed) - set(spawn_ids)), terminal_ok, len(starts), left_tests, floor_ok))
    ok = (kinds.get("Wall") == 4 and kinds.get("Light") == lights and 25 <= lights <= 40 and kinds.get("Troffer") == lights
          and set(needed) <= set(spawn_ids) and terminal_ok and len(starts) >= 1 and not left_tests and floor_ok
          and kinds.get("Conveyor", 0) > 0 and kinds.get("Door", 0) > 0 and kinds.get("Button", 0) == 4
          and kinds.get("Board") == 1)
    log("signs placed {}".format(kinds.get("Sign", 0)))
    ok = ok and kinds.get("Sign", 0) == sign_count
    if shop is not None:
        shop_items = len(shop.get_editor_property("catalog_items"))
        log("shop terminal at {}, catalog items {}".format(shop.get_actor_location(), shop_items))
        ok = ok and shop_items == len(SHOP_ITEMS)
    if not ok:
        log("FAILED: verification failed, map not saved")
        return
    if level_subsystem.save_current_level():
        log("SUCCESS")
    else:
        log("FAILED: save_current_level returned False")


if __name__ == "__main__":
    main()
