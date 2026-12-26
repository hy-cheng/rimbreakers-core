"""Generate the native and WASM hidden table from Core data only."""
import argparse
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
TABLE = ROOT / "Game/Source/T3Hoops/HiddenRatings.inl"
FIELDS = ("CatchShoot PullUp Contact Security Accuracy Vision Screening Navigation "
          "Rebounding RimHelp Transition Composure Close Mid Long Deep").split()


def unique(items):
    result = dict(items)
    if len(result) != len(items):
        raise ValueError("Duplicate JSON key in ratings inputs")
    return result


def read(name):
    return json.loads((ROOT / "design" / (name + ".json")).read_text(encoding="utf-8-sig"),
                      object_pairs_hook=unique)


def generate():
    ratings, heights = read("HIDDEN_RATINGS"), read("COURT_HEIGHTS")
    abilities = read("ABILITIES_V2")
    profiles = {p["Id"]: p for p in abilities}
    jerseys = {int(p["JerseyNumber"]): p for p in abilities}
    if len(profiles) != len(abilities) or len(jerseys) != len(abilities):
        raise ValueError("Duplicate ability ID or jersey")
    for team in read("LEAGUE_TEAMS"):
        for p in team["players"]:
            if p["number"] not in jerseys:
                if p["id"] in profiles or "ratings" not in p:
                    raise ValueError(f"Invalid guest or unmatched jersey for {p['id']}")
                profiles[p["id"]] = p["ratings"]
    if profiles.keys() != ratings.keys() or profiles.keys() != heights.keys():
        raise ValueError("Hidden ratings and court heights must cover exactly the roster and bosses")
    lines = ["// Generated from design/HIDDEN_RATINGS.json by sim/ratings.py.",
             "// " + " ".join(FIELDS) + " BaseFinish BaseRange CourtInches"]
    for name, row in ratings.items():
        if not re.fullmatch("[a-z_0-9]+", name) or set(row) != set(FIELDS):
            raise ValueError(f"Invalid player or attributes for {name}")
        base = profiles[name]
        values = [row[key] for key in FIELDS] + [base["Finish"], base["Range"]]
        if any(type(n) is not int or not 0 <= n <= 100 for n in values):
            raise ValueError(f"Invalid ratings for {name}")
        inches = heights[name]
        if type(inches) is not int or inches <= 0:
            raise ValueError(f"Invalid court height for {name}")
        lines.append('    {"' + name + '", {' + ", ".join(map(str, [*values, inches])) + '}},')
    return "\n".join(lines) + "\n"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write", action="store_true", help="replace HiddenRatings.inl after validation")
    args = parser.parse_args()
    try:
        content = generate()
        if args.write:
            TABLE.write_text(content, encoding="utf-8", newline="\n")
        elif TABLE.read_text(encoding="utf-8") != content:
            parser.error("Stale HiddenRatings.inl. Run python sim/ratings.py --write")
    except (ValueError, KeyError, OSError, TypeError) as error:
        parser.error(str(error))
