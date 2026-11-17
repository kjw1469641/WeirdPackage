"""
Box sizes per round (2026-11-16): writes each contract band's MediumPackageShare / LargePackageShare into
DA_Round_Test, keeping every other band value. Shares live in configure_round_definition.PACKAGE_SIZE_SHARES.
Run with the editor closed. Read back before saving; SUCCESS at the end.
"""
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from configure_round_definition import PACKAGE_SIZE_SHARES, ROUND_DEFINITION_PATH  # noqa: E402

BAND_FIELDS = ("minimum_round_number", "maximum_round_number", "minimum_orders", "maximum_orders",
               "mandatory_share", "maximum_packages_per_address")


def log(message):
    print("[PackageSizes] {}".format(message))


def main():
    definition = unreal.EditorAssetLibrary.load_asset(ROUND_DEFINITION_PATH)
    bands = list(definition.get_editor_property("contract_bands"))
    if len(bands) != len(PACKAGE_SIZE_SHARES):
        raise RuntimeError("{} bands, {} share rows".format(len(bands), len(PACKAGE_SIZE_SHARES)))
    rebuilt = []
    for band, (medium, large) in zip(bands, PACKAGE_SIZE_SHARES):
        values = {field: band.get_editor_property(field) for field in BAND_FIELDS}
        rebuilt.append(unreal.DeliveryContractBand(medium_package_share=medium, large_package_share=large, **values))
    definition.set_editor_property("contract_bands", rebuilt)

    saved = list(definition.get_editor_property("contract_bands"))
    for old, new, (medium, large) in zip(bands, saved, PACKAGE_SIZE_SHARES):
        for field in BAND_FIELDS:
            if old.get_editor_property(field) != new.get_editor_property(field):
                raise RuntimeError("Band field {} changed".format(field))
        if abs(new.get_editor_property("medium_package_share") - medium) > 1e-4 \
                or abs(new.get_editor_property("large_package_share") - large) > 1e-4:
            raise RuntimeError("Shares did not apply")
        log("R{}-{}: orders {}-{}, medium {:.0%}, large {:.0%}".format(
            new.get_editor_property("minimum_round_number"), new.get_editor_property("maximum_round_number") or "",
            new.get_editor_property("minimum_orders"), new.get_editor_property("maximum_orders"), medium, large))
    if not unreal.EditorAssetLibrary.save_asset(ROUND_DEFINITION_PATH, only_if_is_dirty=False):
        raise RuntimeError("Could not save {}".format(ROUND_DEFINITION_PATH))
    log("SUCCESS")


if __name__ == "__main__":
    main()
