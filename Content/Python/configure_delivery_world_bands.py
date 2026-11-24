"""
Writes the default delivery-world bands into DA_Round_Test (round-scaled neighbourhood and villa).

  Six bands (R1-2, 3-4, 5-6, 7-8, 9-10, 11+) that grow houses, roads, villa and hazards, with hazard
  strength level 1 -> 2 -> 3. Past R11 the DA's EndlessGrowth keeps growing everything up to its caps.

Run with the commandlet (needs the FDeliveryWorldBand C++ type, so build first).
"""
import unreal


ROUND_PATH = "/Game/DA/DA_Round_Test"
H = unreal.YardHazardType

# Hazards unlock gradually: easy four first, gate, light and hidden traps from R3; downpour, maze, robot mower
# and the electric fence from R5.
EASY = {H.GUARD_DOG: 1.0, H.GARDEN_ORNAMENT: 1.0, H.MIMIC_PARCEL_BOX: 0.5, H.SHIFTING_HOUSE_NUMBER: 0.5}
MID = {**EASY, H.MIMIC_PARCEL_BOX: 1.0, H.SHIFTING_HOUSE_NUMBER: 1.0, H.FAULTY_GATE: 1.0, H.MOTION_LIGHT: 1.0,
       H.HIDDEN_TRAP: 0.75}
ALL_NEW = {**MID, H.DOWNPOUR: 0.75, H.HEDGE_MAZE: 0.5, H.ROBOT_MOWER: 0.75, H.ELECTRIC_FENCE: 0.75}
ALL = {**MID, H.HIDDEN_TRAP: 1.0, H.DOWNPOUR: 1.0, H.HEDGE_MAZE: 1.0, H.ROBOT_MOWER: 1.0, H.ELECTRIC_FENCE: 1.0}

# Villa corridor hazards: from R3 one per corridor (blackout, wet floor, cracked floor); the collapsed floor and
# stacking in one corridor from R5 (2), R9 (3), R11 (4).
V = unreal.VillaHazardType
NONE = {}
V_EARLY = {V.BLACKOUT: 1.0, V.SLIPPERY_FLOOR: 1.0, V.FLOOR_TRAP: 0.75}
V_MID = {**V_EARLY, V.FLOOR_TRAP: 1.0, V.COLLAPSED_FLOOR: 0.5}
V_ALL = {**V_MID, V.COLLAPSED_FLOOR: 1.0}
VILLA_HAZARD_NAMES = {V.BLACKOUT: "Blackout", V.SLIPPERY_FLOOR: "SlipperyFloor", V.FLOOR_TRAP: "FloorTrap",
                      V.COLLAPSED_FLOOR: "CollapsedFloor"}

# Same round ranges as the contract bands in configure_round_definition.py.
# Decoys outnumber deliveries: houses get at most (houses - 1) / 2 addresses, the villa at most villa_addresses
# with a decoy door more than that (fewest unit doors per villa size, verify_villa_door_capacity.py:
# 12-16 modules 11, 16-22 14, 22-30 20, 28-40 20-22). Houses are sized so the addresses fit:
# villa_addresses + (fewest houses - 1) / 2 >= orders (R7+ shares up to 2 packages per address).
BANDS = (
    dict(min_round=1, misplaced=0.0, villa_hazards=(0, 0), villa_per_corridor=1, villa_weights=NONE, max_round=2, houses=(3, 4), road=(6, 8), alley=0.0, villa=(12, 16), floors=(1, 2),
         villa_addresses=3, anomalies=(0, 1), hazards=(0, 1), per_house=1, level=1, weights=EASY),
    dict(min_round=3, misplaced=0.15, villa_hazards=(1, 2), villa_per_corridor=1, villa_weights=V_EARLY, max_round=4, houses=(5, 6), road=(10, 13), alley=0.2, villa=(16, 22), floors=(2, 2),
         villa_addresses=6, anomalies=(1, 1), hazards=(1, 2), per_house=1, level=1, weights=MID),
    dict(min_round=5, misplaced=0.3, villa_hazards=(2, 3), villa_per_corridor=2, villa_weights=V_MID, max_round=6, houses=(7, 8), road=(14, 17), alley=0.3, villa=(22, 30), floors=(2, 3),
         villa_addresses=9, anomalies=(1, 2), hazards=(2, 3), per_house=1, level=2, weights=ALL_NEW),
    dict(min_round=7, misplaced=0.3, villa_hazards=(3, 4), villa_per_corridor=2, villa_weights=V_ALL, max_round=8, houses=(7, 8), road=(14, 17), alley=0.35, villa=(28, 36), floors=(3, 4),
         villa_addresses=9, anomalies=(1, 2), hazards=(3, 4), per_house=2, level=2, weights=ALL),
    dict(min_round=9, misplaced=0.3, villa_hazards=(4, 5), villa_per_corridor=3, villa_weights=V_ALL, max_round=10, houses=(8, 9), road=(16, 20), alley=0.4, villa=(32, 40), floors=(3, 4),
         villa_addresses=10, anomalies=(2, 3), hazards=(4, 5), per_house=2, level=2, weights=ALL),
    dict(min_round=11, misplaced=0.3, villa_hazards=(5, 6), villa_per_corridor=4, villa_weights=V_ALL, max_round=0, houses=(8, 9), road=(16, 20), alley=0.4, villa=(32, 40), floors=(3, 4),
         villa_addresses=10, anomalies=(2, 3), hazards=(5, 6), per_house=2, level=3, weights=ALL),
)

# Past the last band (R11+): keeps growing until these caps. Failure is the only end.
ENDLESS_GROWTH = ("(MandatorySharePerRound=0.05,MaximumMandatoryShare=1.0,RoundsPerExtraHouse=2,MaximumHouseCount=12,"
                  "RoadCellsPerExtraHouse=2,MaximumRoadCells=30,RoundsPerExtraHazard=2,MaximumYardHazards=12,"
                  "MaximumHazardsPerHouse=3,VillaModulesPerRound=2,MaximumVillaModules=40,RoundsPerExtraVillaFloor=3,"
                  "MaximumVillaFloors=5,RoundsPerExtraVillaHazard=2,MaximumVillaHazards=12)")
# Villa caps: with decoy doors outnumbering 10 order doors, verify_villa_door_capacity.py passes 40/40 at
# 40 modules on 5 floors; 44 fails 4/40 and 48 fails 10/40 (layouts stop early with the current 18 modules). Raise these when the villa gets more modules (and lifts).


def log(message):
    print("[WorldBands] {}".format(message))


HAZARD_NAMES = {
    H.GUARD_DOG: "GuardDog", H.DOWNPOUR: "Downpour", H.FAULTY_GATE: "FaultyGate", H.MOTION_LIGHT: "MotionLight",
    H.GARDEN_ORNAMENT: "GardenOrnament", H.HEDGE_MAZE: "HedgeMaze", H.MIMIC_PARCEL_BOX: "MimicParcelBox",
    H.SHIFTING_HOUSE_NUMBER: "ShiftingHouseNumber", H.HIDDEN_TRAP: "HiddenTrap", H.ROBOT_MOWER: "RobotMower",
    H.ELECTRIC_FENCE: "ElectricFence",
}


def make_band(spec):
    # EditDefaultsOnly struct members cannot be set one by one from Python; import the whole struct as text.
    weights = ",".join("(Hazard={},Weight={:.3f})".format(HAZARD_NAMES[h], w) for h, w in spec["weights"].items())
    text = ("(MinimumRoundNumber={},MaximumRoundNumber={},MinimumHouseCount={},MaximumHouseCount={},"
            "MinimumRoadCells={},MaximumRoadCells={},AlleyChance={:.3f},MinimumVillaModules={},MaximumVillaModules={},"
            "MinimumVillaFloors={},MaximumVillaFloors={},MaximumVillaAddresses={},MisplacedUnitChance={:.3f},MinimumVillaAnomalies={},MaximumVillaAnomalies={},"
            "MinimumYardHazards={},MaximumYardHazards={},MaximumHazardsPerHouse={},HazardLevel={},HazardWeights=({}),"
            "MinimumVillaHazards={},MaximumVillaHazards={},MaximumVillaHazardsPerCorridor={},VillaHazardWeights=({}))").format(
        spec["min_round"], spec["max_round"], spec["houses"][0], spec["houses"][1], spec["road"][0], spec["road"][1],
        spec["alley"], spec["villa"][0], spec["villa"][1], spec["floors"][0], spec["floors"][1], spec["villa_addresses"], spec["misplaced"],
        spec["anomalies"][0], spec["anomalies"][1], spec["hazards"][0], spec["hazards"][1], spec["per_house"], spec["level"], weights,
        spec["villa_hazards"][0], spec["villa_hazards"][1], spec["villa_per_corridor"],
        ",".join("(Hazard={},Weight={:.3f})".format(VILLA_HAZARD_NAMES[h], w) for h, w in spec["villa_weights"].items()))
    band = unreal.DeliveryWorldBand()
    if not band.import_text(text):
        raise RuntimeError("Could not import world band: {}".format(text))
    return band


def main():
    round_definition = unreal.EditorAssetLibrary.load_asset(ROUND_PATH)
    if round_definition is None:
        raise RuntimeError("Missing {}".format(ROUND_PATH))
    round_definition.set_editor_property("world_bands", [make_band(spec) for spec in BANDS])
    growth = unreal.DeliveryEndlessGrowth()
    if not growth.import_text(ENDLESS_GROWTH):
        raise RuntimeError("Could not import endless growth: {}".format(ENDLESS_GROWTH))
    round_definition.set_editor_property("endless_growth", growth)

    saved = round_definition.get_editor_property("world_bands")
    if len(saved) != len(BANDS):
        raise RuntimeError("Expected {} world bands, found {}".format(len(BANDS), len(saved)))
    for band, spec in zip(saved, BANDS):
        if band.get_editor_property("maximum_villa_hazards") != spec["villa_hazards"][1]                 or len(band.get_editor_property("villa_hazard_weights")) != len(spec["villa_weights"]):
            raise RuntimeError("Villa hazards did not save for round {}".format(spec["min_round"]))
        if band.get_editor_property("maximum_villa_addresses") != spec["villa_addresses"]:
            raise RuntimeError("Villa address cap did not save for round {}".format(spec["min_round"]))
        log("rounds {}-{} houses {}-{} villa {}-{} floors {}-{} hazards {}-{} level {} weights={}".format(
            band.get_editor_property("minimum_round_number"), band.get_editor_property("maximum_round_number") or "end",
            band.get_editor_property("minimum_house_count"), band.get_editor_property("maximum_house_count"),
            band.get_editor_property("minimum_villa_modules"), band.get_editor_property("maximum_villa_modules"),
            band.get_editor_property("minimum_villa_floors"), band.get_editor_property("maximum_villa_floors"),
            band.get_editor_property("minimum_yard_hazards"), band.get_editor_property("maximum_yard_hazards"),
            band.get_editor_property("hazard_level"), len(band.get_editor_property("hazard_weights"))))
    saved_growth = round_definition.get_editor_property("endless_growth")
    if abs(saved_growth.get_editor_property("mandatory_share_per_round") - 0.05) > 1e-4 \
            or saved_growth.get_editor_property("maximum_house_count") != 12:
        raise RuntimeError("Endless growth did not save as expected")
    log("endless growth: {}".format(ENDLESS_GROWTH))
    if not unreal.EditorAssetLibrary.save_asset(ROUND_PATH, only_if_is_dirty=False):
        raise RuntimeError("Could not save {}".format(ROUND_PATH))
    log("SUCCESS")


if __name__ == "__main__":
    main()
