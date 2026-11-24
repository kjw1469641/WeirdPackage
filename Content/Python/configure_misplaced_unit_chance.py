"""Sets FDeliveryWorldBand::MisplacedUnitChance on DA_Round_Test's existing world bands, leaving every other field as
it is (each band is exported to text, only this field changed, imported back, and compared).

진우 2026-11-24: villa unit numbers match their floor by default, "가끔 어긋남" on any other floor:
rounds 1-2 never, 3-4 15 %, 5 and later 30 % per villa order. Needs the C++ field (build first). Ends with
[MisplacedUnits] SUCCESS."""
import re
import unreal

ROUND_PATH = "/Game/DA/DA_Round_Test"


def chance_for(min_round):
    if min_round >= 5:
        return 0.30
    if min_round >= 3:
        return 0.15
    return 0.0


def log(message):
    print("[MisplacedUnits] {}".format(message))


def without_field(text):
    return re.sub(r"MisplacedUnitChance=[-0-9.eE+]+,?", "", text)


def main():
    round_definition = unreal.EditorAssetLibrary.load_asset(ROUND_PATH)
    bands = list(round_definition.get_editor_property("world_bands"))
    if not bands:
        raise RuntimeError("No world bands in {}".format(ROUND_PATH))
    new_bands, wanted = [], []
    for band in bands:
        text = band.export_text()
        if "MisplacedUnitChance=" not in text:
            raise RuntimeError("Band text has no MisplacedUnitChance (not built yet?): {}".format(text[:120]))
        chance = chance_for(band.get_editor_property("minimum_round_number"))
        changed = re.sub(r"MisplacedUnitChance=[-0-9.eE+]+", "MisplacedUnitChance={:.6f}".format(chance), text)
        fresh = unreal.DeliveryWorldBand()
        if not fresh.import_text(changed):
            raise RuntimeError("Could not import band text")
        if without_field(fresh.export_text()) != without_field(text):
            raise RuntimeError("Other fields changed for round {}".format(band.get_editor_property("minimum_round_number")))
        new_bands.append(fresh)
        wanted.append(chance)
    round_definition.set_editor_property("world_bands", new_bands)
    for band, chance in zip(round_definition.get_editor_property("world_bands"), wanted):
        got = band.get_editor_property("misplaced_unit_chance")
        log("rounds {}-{} misplaced_unit_chance={:.2f}".format(band.get_editor_property("minimum_round_number"),
                                                            band.get_editor_property("maximum_round_number") or "end", got))
        if abs(got - chance) > 1e-4:
            raise RuntimeError("Chance did not stick")
    if not unreal.EditorAssetLibrary.save_asset(ROUND_PATH, only_if_is_dirty=False):
        raise RuntimeError("Could not save {}".format(ROUND_PATH))
    log("SUCCESS")


if __name__ == "__main__":
    main()
