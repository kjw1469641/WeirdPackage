"""
Writes the default delivery-world bands into DA_Round_Test (round-scaled neighbourhood and villa).

  R1-2 : small  - 1-2 houses, short road, no alleys, villa 12-16 modules on 1-2 floors, 0-1 hazards
  R3-5 : medium - 2-4 houses, side roads and some alleys, villa 18-26 modules, 1-3 hazards
  R6+  : cap    - 4-6 houses, long branching roads, villa 28-40 modules on 2-3 floors, 3-6 hazards

Run with the commandlet (needs the FDeliveryWorldBand C++ type, so build first).
"""
import unreal


ROUND_PATH = "/Game/DA/DA_Round_Test"
H = unreal.YardHazardType

BANDS = (
    dict(min_round=1, max_round=2, houses=(1, 2), road=(4, 6), alley=0.0, villa=(12, 16), floors=(1, 2),
         anomalies=(0, 1), hazards=(0, 1), per_house=1,
         weights={H.GUARD_DOG: 1.0, H.GARDEN_ORNAMENT: 1.0, H.MIMIC_PARCEL_BOX: 0.5, H.SHIFTING_HOUSE_NUMBER: 0.5}),
    dict(min_round=3, max_round=5, houses=(2, 4), road=(6, 10), alley=0.25, villa=(18, 26), floors=(2, 2),
         anomalies=(1, 2), hazards=(1, 3), per_house=1,
         weights={H.GUARD_DOG: 1.0, H.DOWNPOUR: 1.0, H.FAULTY_GATE: 1.0, H.MOTION_LIGHT: 0.75, H.GARDEN_ORNAMENT: 1.0,
                  H.HEDGE_MAZE: 0.5, H.MIMIC_PARCEL_BOX: 1.0, H.SHIFTING_HOUSE_NUMBER: 1.0}),
    dict(min_round=6, max_round=0, houses=(4, 6), road=(10, 16), alley=0.4, villa=(28, 40), floors=(2, 3),
         anomalies=(1, 3), hazards=(3, 6), per_house=2,
         weights={H.GUARD_DOG: 1.0, H.DOWNPOUR: 1.0, H.FAULTY_GATE: 1.0, H.MOTION_LIGHT: 1.0, H.GARDEN_ORNAMENT: 1.0,
                  H.HEDGE_MAZE: 1.0, H.MIMIC_PARCEL_BOX: 1.0, H.SHIFTING_HOUSE_NUMBER: 1.0}),
)


def log(message):
    print("[WorldBands] {}".format(message))


HAZARD_NAMES = {
    H.GUARD_DOG: "GuardDog", H.DOWNPOUR: "Downpour", H.FAULTY_GATE: "FaultyGate", H.MOTION_LIGHT: "MotionLight",
    H.GARDEN_ORNAMENT: "GardenOrnament", H.HEDGE_MAZE: "HedgeMaze", H.MIMIC_PARCEL_BOX: "MimicParcelBox",
    H.SHIFTING_HOUSE_NUMBER: "ShiftingHouseNumber",
}


def make_band(spec):
    # EditDefaultsOnly struct members cannot be set one by one from Python; import the whole struct as text.
    weights = ",".join("(Hazard={},Weight={:.3f})".format(HAZARD_NAMES[h], w) for h, w in spec["weights"].items())
    text = ("(MinimumRoundNumber={},MaximumRoundNumber={},MinimumHouseCount={},MaximumHouseCount={},"
            "MinimumRoadCells={},MaximumRoadCells={},AlleyChance={:.3f},MinimumVillaModules={},MaximumVillaModules={},"
            "MinimumVillaFloors={},MaximumVillaFloors={},MinimumVillaAnomalies={},MaximumVillaAnomalies={},"
            "MinimumYardHazards={},MaximumYardHazards={},MaximumHazardsPerHouse={},HazardWeights=({}))").format(
        spec["min_round"], spec["max_round"], spec["houses"][0], spec["houses"][1], spec["road"][0], spec["road"][1],
        spec["alley"], spec["villa"][0], spec["villa"][1], spec["floors"][0], spec["floors"][1],
        spec["anomalies"][0], spec["anomalies"][1], spec["hazards"][0], spec["hazards"][1], spec["per_house"], weights)
    band = unreal.DeliveryWorldBand()
    if not band.import_text(text):
        raise RuntimeError("Could not import world band: {}".format(text))
    return band


def main():
    round_definition = unreal.EditorAssetLibrary.load_asset(ROUND_PATH)
    if round_definition is None:
        raise RuntimeError("Missing {}".format(ROUND_PATH))
    round_definition.set_editor_property("world_bands", [make_band(spec) for spec in BANDS])

    saved = round_definition.get_editor_property("world_bands")
    if len(saved) != len(BANDS):
        raise RuntimeError("Expected {} world bands, found {}".format(len(BANDS), len(saved)))
    for band in saved:
        log("rounds {}-{} houses {}-{} villa {}-{} floors {}-{} hazards {}-{} weights={}".format(
            band.get_editor_property("minimum_round_number"), band.get_editor_property("maximum_round_number") or "end",
            band.get_editor_property("minimum_house_count"), band.get_editor_property("maximum_house_count"),
            band.get_editor_property("minimum_villa_modules"), band.get_editor_property("maximum_villa_modules"),
            band.get_editor_property("minimum_villa_floors"), band.get_editor_property("maximum_villa_floors"),
            band.get_editor_property("minimum_yard_hazards"), band.get_editor_property("maximum_yard_hazards"),
            len(band.get_editor_property("hazard_weights"))))
    if not unreal.EditorAssetLibrary.save_asset(ROUND_PATH, only_if_is_dirty=False):
        raise RuntimeError("Could not save {}".format(ROUND_PATH))
    log("SUCCESS")


if __name__ == "__main__":
    main()
