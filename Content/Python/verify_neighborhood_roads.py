"""
Read-only check of ANeighborhoodGenerator road plans over many seeds (2026-11-05).
Opens L_Neighborhood, regenerates with seeds 1..N, checks connection symmetry, reachability and
spacing, prints ASCII maps of a few seeds. Does not save. Run with run_verify_neighborhood_roads_editor.py.
"""
import unreal

MAP_PATH = "/Game/Maps/L_Neighborhood"
SEED_COUNT = 40
ASCII_SEEDS = (1, 2, 3, 7)
OFFS = {0: (1, 0), 1: (0, 1), 2: (-1, 0), 3: (0, -1)}


def log(message):
    print("[NeighborhoodVerify] {}".format(message))


def check(generator, seed):
    if not generator.generate_neighborhood(seed):
        return None, ["generate returned false"]
    cells = {}
    for rc in generator.get_editor_property("road_cells"):
        c = rc.get_editor_property("cell")
        cells[(c.x, c.y)] = (rc.get_editor_property("connections"), rc.get_editor_property("alley"))
    lots = generator.get_editor_property("lot_slots")
    errors = []
    for (x, y), (conn, _) in cells.items():
        for d, (dx, dy) in OFFS.items():
            n = (x + dx, y + dy)
            linked = bool(conn & (1 << d))
            if linked:
                if n not in cells or not (cells[n][0] & (1 << ((d + 2) % 4))):
                    errors.append("one-way link {} d{}".format((x, y), d))
    # reachability from plaza
    seen, stack = {(0, 0)}, [(0, 0)]
    while stack:
        x, y = stack.pop()
        for d, (dx, dy) in OFFS.items():
            n = (x + dx, y + dy)
            if cells.get((x, y), (0,))[0] & (1 << d) and n not in seen:
                seen.add(n)
                stack.append(n)
    if len(seen) != len(cells):
        errors.append("unreachable cells {}".format(len(cells) - len(seen)))
    lot_cells = set()
    for lot in lots:
        c = lot.get_editor_property("cell")
        if (c.x, c.y) in cells:
            errors.append("lot on road {}".format((c.x, c.y)))
        lot_cells.add((c.x, c.y))
    houses = generator.get_editor_property("houses")
    house_cells = set()
    numbers = set()
    hazard_total = [0]
    for h in houses:
        c = h.get_editor_property("cell")
        key = (c.x, c.y)
        if key in cells or key in house_cells or key not in lot_cells:
            errors.append("bad house cell {}".format(key))
        f = OFFS[h.get_editor_property("facing_direction")]
        if (key[0] + f[0], key[1] + f[1]) not in cells:
            errors.append("house {} does not face a road".format(key))
        n = h.get_editor_property("house_number")
        if n in numbers or n <= 0:
            errors.append("bad house number {}".format(n))
        numbers.add(n)
        house_cells.add(key)
        hazards = list(h.get_editor_property("hazards"))
        hazard_total[0] += len(hazards)
        if len(hazards) > generator.get_editor_property("fallback_max_hazards_per_house") or len(set(hazards)) != len(hazards):
            errors.append("bad hazards at {}: {}".format(key, hazards))
        maze = unreal.YardHazardType.HEDGE_MAZE
        if maze in hazards and (unreal.YardHazardType.GARDEN_ORNAMENT in hazards or unreal.YardHazardType.GUARD_DOG in hazards):
            errors.append("hedge maze shares a yard with gnomes or the dog at {}: {}".format(key, hazards))
        if hazards and str(h.get_editor_property("delivery_address_id")) == "None" and any(
                str(x.get_editor_property("delivery_address_id")) != "None" and not x.get_editor_property("hazards") for x in houses):
            errors.append("decoy {} got a hazard before an addressed house".format(key))
    villa_cells = set()
    if generator.get_editor_property("has_villa_lot"):
        lot = generator.get_editor_property("villa_lot")
        c = lot.get_editor_property("cell")
        key = (c.x, c.y)
        if key in cells or key in house_cells or key not in lot_cells:
            errors.append("bad villa cell {}".format(key))
        f = OFFS[lot.get_editor_property("facing_direction")]
        if (key[0] + f[0], key[1] + f[1]) not in cells:
            errors.append("villa {} does not face a road".format(key))
        villa_cells.add(key)
    else:
        errors.append("no villa lot")
    stats = {
        "cells": len(cells),
        "alleys": sum(1 for v in cells.values() if v[1]),
        "junctions": sum(1 for v in cells.values() if bin(v[0]).count("1") >= 3),
        "deadends": sum(1 for k, v in cells.items() if k != (0, 0) and bin(v[0]).count("1") == 1),
        "lots": len(lots),
        "alley_lots": sum(1 for l in lots if l.get_editor_property("on_alley")),
        "end_lots": sum(1 for l in lots if l.get_editor_property("at_dead_end")),
        "houses": len(houses),
        "alley_houses": sum(1 for h in houses if h.get_editor_property("on_alley")),
        "hazards": hazard_total[0],
        "villa_on_alley": 1 if villa_cells and generator.get_editor_property("villa_lot").get_editor_property("on_alley") else 0,
        "map": (cells, lot_cells, house_cells, villa_cells),
    }
    return stats, errors


def ascii_map(cells, lots, houses, villas):
    xs = [k[0] for k in list(cells) + list(lots)]
    ys = [k[1] for k in list(cells) + list(lots)]
    rows = []
    for y in range(max(ys), min(ys) - 1, -1):
        row = ""
        for x in range(min(xs), max(xs) + 1):
            if (x, y) == (0, 0):
                row += "S"
            elif (x, y) in cells:
                row += "a" if cells[(x, y)][1] else "#"
            elif (x, y) in villas:
                row += "V"
            elif (x, y) in houses:
                row += "H"
            elif (x, y) in lots:
                row += "h"
            else:
                row += "."
        rows.append(row)
    return rows


def main():
    if not unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(MAP_PATH):
        raise RuntimeError("Could not load " + MAP_PATH)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    generator = next(a for a in actors if isinstance(a, unreal.NeighborhoodGenerator))
    total_errors = 0
    sums = {"cells": 0, "alleys": 0, "junctions": 0, "deadends": 0, "lots": 0, "alley_lots": 0, "end_lots": 0, "houses": 0, "alley_houses": 0, "villa_on_alley": 0, "hazards": 0}
    with_alley = 0
    for seed in range(1, SEED_COUNT + 1):
        stats, errors = check(generator, seed)
        if stats is None or errors:
            total_errors += 1
            log("seed {} ERRORS {}".format(seed, errors[:5]))
            continue
        for k in sums:
            sums[k] += stats[k]
        with_alley += 1 if stats["alleys"] else 0
        if seed in ASCII_SEEDS:
            log("seed {}: {}".format(seed, {k: v for k, v in stats.items() if k != "map"}))
            for row in ascii_map(*stats["map"]):
                log("  " + row)
    log("avg over {}: {}".format(SEED_COUNT, {k: round(v / float(SEED_COUNT), 2) for k, v in sums.items()}))
    log("seeds with alleys: {}/{}".format(with_alley, SEED_COUNT))
    log("seeds with errors: {}".format(total_errors))
    if total_errors == 0:
        log("SUCCESS")


if __name__ == "__main__":
    try:
        main()
    finally:
        unreal.SystemLibrary.quit_editor()
