import unreal


ROUND_DEFINITION_PATH = "/Game/DA/DA_Round_Test"
GAME_MODE_BP_PATH = "/Game/Game/BP_DeliveryGameMode"
VILLA_DEFINITION_PATH = "/Game/DA/DA_VillaGeneration_Default"
TEST_MAP_PATH = "/Game/Maps/DeliveryTestMap"
ROW_SPACING = 140.0

RECIPIENT_NAMES = [
    "김민수",
    "이서연",
    "박준호",
    "최유진",
    "정하늘",
    "윤지우",
    "한도윤",
    "오수빈",
    "강현우",
    "임채원",
    "조성민",
    "백예린",
    "송우진",
    "문가영",
    "신태훈",
    "배나연",
    "유하준",
    "서지아",
    "장민재",
    "권소율",
    "황도현",
    "안예은",
    "전시우",
    "홍다인",
    "고은찬",
    "남궁별",
    "류세아",
    "차준서",
    "노하린",
    "구민결",
]

# Truck cargo shelf slots: the most orders one round can have.
ORDER_SLOT_COUNT = 18

PACKAGE_BLUEPRINT_PATHS = {
    "carbonated": "/Game/testBP/BP_Package_Carbonated",
    "fragile_glass": "/Game/testBP/BP_Package_FragileGlass",
    "flowers": "/Game/testBP/BP_Package_Flowers",
    "vintage_mirror": "/Game/testBP/BP_Package_VintageMirror",
    "recipient_name_toy": "/Game/testBP/BP_Package_RecipientNameToy",
    "documents": "/Game/testBP/BP_Package_Documents",
}


def require_asset(path):
    asset = unreal.EditorAssetLibrary.load_asset(path)
    if asset is None:
        raise RuntimeError("Required asset was not found: {}".format(path))
    return asset


def save_asset(path):
    if not unreal.EditorAssetLibrary.save_asset(path, only_if_is_dirty=False):
        raise RuntimeError("Failed to save asset: {}".format(path))


def require_blueprint_class(path):
    blueprint_class = unreal.EditorAssetLibrary.load_blueprint_class(path)
    if blueprint_class is None:
        raise RuntimeError("Required Blueprint class was not found: {}".format(path))
    return blueprint_class


def make_package_candidate(
    package_class,
    mandatory_weight,
    optional_weight,
    difficulty_tier,
    minimum_round_number,
    maximum_selections_per_round,
    rating_reward_multiplier,
):
    return unreal.PackageSelectionCandidate(
        package_class=package_class,
        mandatory_weight=mandatory_weight,
        optional_weight=optional_weight,
        difficulty_tier=difficulty_tier,
        minimum_round_number=minimum_round_number,
        maximum_round_number=0,
        maximum_selections_per_round=maximum_selections_per_round,
        rating_reward_multiplier=rating_reward_multiplier,
    )


def build_package_selection_pool():
    classes = {
        key: require_blueprint_class(path)
        for key, path in PACKAGE_BLUEPRINT_PATHS.items()
    }
    return [
        # Repeats are fine (18 orders); only the rarest types keep a per-round cap. 0 = no cap.
        make_package_candidate(classes["carbonated"], 4.0, 2.0, 1, 1, 0, 1.0),
        make_package_candidate(classes["fragile_glass"], 3.0, 2.5, 1, 1, 0, 1.1),
        make_package_candidate(classes["flowers"], 2.0, 3.0, 2, 2, 4, 1.4),
        make_package_candidate(classes["vintage_mirror"], 0.75, 2.0, 3, 2, 3, 1.8),
        make_package_candidate(classes["recipient_name_toy"], 0.5, 1.5, 3, 3, 2, 2.0),
        make_package_candidate(classes["documents"], 2.5, 2.5, 1, 1, 0, 1.1),
    ]


def build_order_slots():
    fallback_class = require_blueprint_class(PACKAGE_BLUEPRINT_PATHS["carbonated"])
    return [
        unreal.DeliveryOrderDefinition(
            order_id="Order_{:02d}".format(index),
            package_class=fallback_class,
            spawn_point_id="Warehouse_{:02d}".format(index),
            delivery_address_id="Delivery_{:02d}".format(index),
            recipient_name="",
            display_address="",
            required_for_round=False,
            delivery_rating_reward=0.5,
        )
        for index in range(1, ORDER_SLOT_COUNT + 1)
    ]


# (first round, last round or 0, orders min, orders max, mandatory share, packages per address). Same ranges
# as the world bands in configure_delivery_world_bands.py. Orders reach the 18-slot cap mid-game with few
# mandatory ones; after that only the mandatory share rises (DA EndlessGrowth adds to it every round past the
# last band). Until R6 every order has its own address; from R7 up to 2 packages may share one, only as far
# as needed to keep decoy doors and houses outnumbering delivery ones.
CONTRACT_BANDS = (
    (1, 2, 3, 4, 0.5, 1),
    (3, 4, 6, 8, 0.4, 1),
    (5, 6, 10, 12, 0.3, 1),
    (7, 8, 14, 16, 0.25, 2),
    (9, 10, 18, 18, 0.25, 2),
    (11, 0, 18, 18, 0.3, 2),
)

# (medium share, large share) per contract band, same order. Later rounds bring more big boxes (R.E.P.O.).
# Applied on its own by configure_package_sizes.py.
PACKAGE_SIZE_SHARES = (
    (0.0, 0.0),
    (0.2, 0.0),
    (0.3, 0.1),
    (0.35, 0.2),
    (0.35, 0.3),
    (0.3, 0.4),
)


def build_contract_bands():
    return [
        unreal.DeliveryContractBand(
            minimum_round_number=first,
            maximum_round_number=last,
            minimum_orders=low,
            maximum_orders=high,
            mandatory_share=share,
            maximum_packages_per_address=per_address,
            medium_package_share=medium,
            large_package_share=large,
        )
        for (first, last, low, high, share, per_address), (medium, large) in zip(CONTRACT_BANDS, PACKAGE_SIZE_SHARES)
    ]


def configure_round_definition():
    definition = require_asset(ROUND_DEFINITION_PATH)
    if definition.get_class().get_name() != "DeliveryRoundDefinition":
        raise RuntimeError(
            "{} is {}, not DeliveryRoundDefinition.".format(
                ROUND_DEFINITION_PATH, definition.get_class().get_name()
            )
        )

    definition.set_editor_property("randomize_display_addresses", True)
    definition.set_editor_property("min_display_address_floor", 1)
    # The round's villa height caps this further (world band MaximumVillaFloors).
    definition.set_editor_property("max_display_address_floor", 10)
    definition.set_editor_property("min_display_room_number", 1)
    definition.set_editor_property("max_display_room_number", 8)
    definition.set_editor_property("randomize_recipient_names", True)
    definition.set_editor_property("recipient_name_pool", RECIPIENT_NAMES)
    definition.set_editor_property("package_selection_pool", build_package_selection_pool())
    definition.set_editor_property("order_slots", build_order_slots())
    definition.set_editor_property("contract_bands", build_contract_bands())
    definition.set_editor_property("maximum_orders_per_round", ORDER_SLOT_COUNT)

    # The legacy arrays are retained in C++ as a compatibility fallback, but
    # this migrated asset uses only the generated six-slot contract system.
    definition.set_editor_property("mandatory_order_candidates", [])
    definition.set_editor_property("optional_order_candidates", [])
    save_asset(ROUND_DEFINITION_PATH)
    return definition


def configure_villa_delivery_addresses():
    definition = require_asset(VILLA_DEFINITION_PATH)
    definition.set_editor_property(
        "delivery_addresses",
        [
            unreal.GeneratedVillaAddress(
                address_id="Delivery_{:02d}".format(index),
                display_address="{}호".format(100 + index),
            )
            for index in range(1, ORDER_SLOT_COUNT + 1)
        ],
    )
    save_asset(VILLA_DEFINITION_PATH)


def configure_warehouse_spawn_points():
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    if not level_subsystem.load_level(TEST_MAP_PATH):
        raise RuntimeError("Failed to load {}.".format(TEST_MAP_PATH))

    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    spawn_points = []
    for actor in actor_subsystem.get_all_level_actors():
        try:
            spawn_id = str(actor.get_editor_property("spawn_point_id"))
        except Exception:
            continue
        spawn_points.append((spawn_id, actor))

    legacy_id_map = {
        "Warehouse_A": "Warehouse_01",
        "Warehouse_B": "Warehouse_02",
        "Warehouse_C": "Warehouse_03",
    }
    for spawn_id, actor in spawn_points:
        if spawn_id in legacy_id_map:
            actor.set_editor_property("spawn_point_id", legacy_id_map[spawn_id])

    spawn_points_by_id = {
        str(actor.get_editor_property("spawn_point_id")): actor
        for _, actor in spawn_points
    }
    first_three = [spawn_points_by_id.get("Warehouse_{:02d}".format(index)) for index in range(1, 4)]
    if any(actor is None for actor in first_three):
        raise RuntimeError("DeliveryTestMap must contain Warehouse_A/B/C or Warehouse_01/02/03 spawn points.")

    second_location = first_three[1].get_actor_location()
    third_location = first_three[2].get_actor_location()
    step = third_location - second_location
    horizontal_step_squared = (step.x * step.x) + (step.y * step.y)
    if horizontal_step_squared < 10000.0 or horizontal_step_squared > 1000000.0:
        step = unreal.Vector(0.0, 180.0, 0.0)
    else:
        step.z = 0.0

    template_class = first_three[0].get_class()
    template_rotation = first_three[2].get_actor_rotation()
    for index in range(4, 7):
        spawn_id = "Warehouse_{:02d}".format(index)
        if spawn_id in spawn_points_by_id:
            continue
        location = third_location + (step * float(index - 3))
        actor = actor_subsystem.spawn_actor_from_class(template_class, location, template_rotation)
        if actor is None:
            raise RuntimeError("Failed to create {}.".format(spawn_id))
        actor.set_editor_property("spawn_point_id", spawn_id)
        actor.set_actor_label("Package Spawn {}".format(index))
        spawn_points_by_id[spawn_id] = actor

    # Slots 7-18: two more rows behind 1-6, toward the truck (-Y). Move them in the editor if they clip anything.
    for index in range(7, ORDER_SLOT_COUNT + 1):
        spawn_id = "Warehouse_{:02d}".format(index)
        if spawn_id in spawn_points_by_id:
            continue
        row, column = divmod(index - 7, 6)
        source = spawn_points_by_id["Warehouse_{:02d}".format(column + 1)].get_actor_location()
        location = unreal.Vector(source.x, source.y - ROW_SPACING * (row + 1), 0.0)
        actor = actor_subsystem.spawn_actor_from_class(template_class, location, template_rotation)
        if actor is None:
            raise RuntimeError("Failed to create {}.".format(spawn_id))
        actor.set_editor_property("spawn_point_id", spawn_id)
        actor.set_actor_label("Package Spawn {}".format(index))
        spawn_points_by_id[spawn_id] = actor
        print("[CodexRoundSetup] added {} at ({:.0f}, {:.0f})".format(spawn_id, location.x, location.y))

    if not level_subsystem.save_current_level():
        raise RuntimeError("Failed to save {}.".format(TEST_MAP_PATH))


def assign_round_to_game_mode(definition):
    game_mode_class = unreal.EditorAssetLibrary.load_blueprint_class(GAME_MODE_BP_PATH)
    if game_mode_class is None:
        raise RuntimeError("Failed to load BP_DeliveryGameMode generated class.")
    game_mode_defaults = unreal.get_default_object(game_mode_class)
    game_mode_defaults.set_editor_property("round_definition", definition)
    save_asset(GAME_MODE_BP_PATH)


def verify_configuration():
    definition = require_asset(ROUND_DEFINITION_PATH)
    if not definition.get_editor_property("randomize_display_addresses"):
        raise RuntimeError("Random display addresses are disabled.")
    if not definition.get_editor_property("randomize_recipient_names"):
        raise RuntimeError("Random recipient names are disabled.")

    names = list(definition.get_editor_property("recipient_name_pool"))
    if len(names) != len(RECIPIENT_NAMES):
        raise RuntimeError("Unexpected recipient-name count: {}".format(len(names)))

    package_pool = list(definition.get_editor_property("package_selection_pool"))
    if len(package_pool) != len(PACKAGE_BLUEPRINT_PATHS):
        raise RuntimeError("Unexpected package-selection candidate count: {}".format(len(package_pool)))

    order_slots = list(definition.get_editor_property("order_slots"))
    contract_bands = list(definition.get_editor_property("contract_bands"))
    if len(order_slots) != ORDER_SLOT_COUNT or len(contract_bands) != len(CONTRACT_BANDS):
        raise RuntimeError(
            "Unexpected generated contract data: slots={} bands={}".format(
                len(order_slots), len(contract_bands)
            )
        )

    actual_ids = [
        str(slot.get_editor_property("delivery_address_id"))
        for slot in order_slots
    ]
    expected_ids = ["Delivery_{:02d}".format(index) for index in range(1, ORDER_SLOT_COUNT + 1)]
    if actual_ids != expected_ids:
        raise RuntimeError("Unexpected delivery address IDs: {}".format(actual_ids))

    villa_definition = require_asset(VILLA_DEFINITION_PATH)
    villa_addresses = list(villa_definition.get_editor_property("delivery_addresses"))
    villa_ids = [str(address.get_editor_property("address_id")) for address in villa_addresses]
    if villa_ids != expected_ids:
        raise RuntimeError("Unexpected villa delivery address IDs: {}".format(villa_ids))

    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    warehouse_ids = set()
    for actor in actor_subsystem.get_all_level_actors():
        try:
            warehouse_ids.add(str(actor.get_editor_property("spawn_point_id")))
        except Exception:
            continue
    expected_warehouse_ids = {"Warehouse_{:02d}".format(index) for index in range(1, ORDER_SLOT_COUNT + 1)}
    if not expected_warehouse_ids.issubset(warehouse_ids):
        raise RuntimeError(
            "Missing warehouse spawn IDs: {}".format(
                sorted(expected_warehouse_ids - warehouse_ids)
            )
        )

    game_mode_class = unreal.EditorAssetLibrary.load_blueprint_class(GAME_MODE_BP_PATH)
    game_mode_defaults = unreal.get_default_object(game_mode_class)
    if game_mode_defaults.get_editor_property("round_definition") != definition:
        raise RuntimeError("BP_DeliveryGameMode does not reference DA_Round_Test.")

    for band, spec in zip(contract_bands, CONTRACT_BANDS):
        if band.get_editor_property("maximum_packages_per_address") != spec[5]:
            raise RuntimeError("Packages per address did not save for round {}".format(spec[0]))
        print("[CodexRoundSetup] contract R{}-{}: orders {}-{} mandatory share {:.2f}, up to {} per address".format(
            band.get_editor_property("minimum_round_number"), band.get_editor_property("maximum_round_number") or "end",
            band.get_editor_property("minimum_orders"), band.get_editor_property("maximum_orders"),
            band.get_editor_property("mandatory_share"), band.get_editor_property("maximum_packages_per_address")))
    if definition.get_editor_property("maximum_orders_per_round") != ORDER_SLOT_COUNT:
        raise RuntimeError("maximum_orders_per_round is not {}".format(ORDER_SLOT_COUNT))
    print("[CodexRoundSetup] VERIFIED: /Game/DA/DA_Round_Test is configured.")
    print("[CodexRoundSetup] VERIFIED: {} generated order/address slots are available.".format(ORDER_SLOT_COUNT))
    print("[CodexRoundSetup] VERIFIED: {} unique recipient names are available.".format(len(names)))
    print("[CodexRoundSetup] VERIFIED: {} weighted package candidates are available.".format(len(package_pool)))
    print("[CodexRoundSetup] VERIFIED: villa and warehouse both expose {} matching slots.".format(ORDER_SLOT_COUNT))
    print("[CodexRoundSetup] VERIFIED: BP_DeliveryGameMode references DA_Round_Test.")


def main():
    print("[CodexRoundSetup] Configuring delivery round data...")
    definition = configure_round_definition()
    assign_round_to_game_mode(definition)
    configure_villa_delivery_addresses()
    configure_warehouse_spawn_points()
    verify_configuration()
    print("[CodexRoundSetup] SUCCESS")


if __name__ == "__main__":
    main()
