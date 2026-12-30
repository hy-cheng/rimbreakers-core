"""Verify the roster a match consumes. Pass a product's roster folder to check that instead of the sample."""
import json
from pathlib import Path
import re
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "Game/Source/T3Hoops"
ROSTER = Path(sys.argv.pop()).resolve() if len(sys.argv) > 1 else ROOT / "examples/roster"


def load(name):
    return json.loads((ROSTER / name).read_text(encoding="utf-8-sig"))


class RosterTests(unittest.TestCase):
    def test_lineups(self):
        teams = load("teams.json")
        self.assertGreaterEqual(len(teams), 2)
        self.assertEqual(len({t["name"] for t in teams}), len(teams))
        players = []
        for team in teams:
            self.assertEqual(len(team["players"]), 3, team["name"])
            players.extend(team["players"])
        for player in players:
            self.assertIn(player["stamina"], range(40, 100))
        for field in ("number", "id"):
            self.assertEqual(len({p[field] for p in players}), len(players), field)

    def test_hidden_ratings(self):
        header = (SOURCE / "HiddenRatings.h").read_text(encoding="utf-8")
        fields = set(re.findall(r"^    int (\w+)=50;", header, re.M))
        self.assertEqual(len(fields), 16)
        abilities = load("players.json")
        self.assertEqual(len({int(p["JerseyNumber"]) for p in abilities}), len(abilities))
        self.assertEqual(len({p["Id"] for p in abilities}), len(abilities))
        for visible in abilities:
            hidden = visible["Hidden"]
            with self.subTest(player=visible["Id"]):
                self.assertEqual(set(hidden), fields | {"CourtInches"})
                values = [hidden[k] for k in fields] + [visible["Finish"], visible["Range"]]
                self.assertTrue(all(type(v) is int and 0 <= v <= 100 for v in values))
                self.assertGreater(hidden["CourtInches"], 0)

    def test_styles(self):
        header = (SOURCE / "HeroStyle.h").read_text(encoding="utf-8")
        enums = {name: re.findall(r"\w+", values)
                 for name, values in re.findall(r"enum E(\w+) \{([^}]*)\}", header)}
        numbers = set(re.findall(r"^    float (\w+)=1;", header, re.M))
        styles = {p["Id"]: p["Style"] for p in load("players.json")}
        for name, style in styles.items():
            with self.subTest(player=name):
                optional = {"Dunk": 100, "OffensiveEffort": 70, "DefensiveEffort": 70}
                self.assertEqual(set(style) - set(enums) - set(optional), numbers)
                for key, default in optional.items():
                    rating = style.get(key, default)
                    self.assertTrue(type(rating) is int and 0 <= rating <= 100, key)
                self.assertTrue(all(style[k] > 0 for k in numbers))
                self.assertTrue({"Spot", "Defense"} <= set(style))
                for key in enums.keys() & style.keys():
                    self.assertIn(style[key], enums[key])

    def test_core_names_no_players(self):
        # Behavior belongs to the player's row and dealt cards.
        ids = {p["Id"] for p in load("players.json")} | {p["id"] for t in load("teams.json") for p in t["players"]}
        names = "|".join(ids)
        for path in [*SOURCE.glob("*.cpp"), *SOURCE.glob("*.h")]:
            if not path.name.endswith("Tests.cpp"):
                self.assertIsNone(re.search(f'"({names})"', path.read_text(encoding="utf-8")), path.name)


if __name__ == "__main__":
    unittest.main()
