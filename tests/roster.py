"""Verify the data consumed by the native match without loading the Web host."""
import json
from pathlib import Path
import re
import unittest

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "Game/Source/T3Hoops"


def load(name):
    return json.loads((ROOT / "design" / name).read_text(encoding="utf-8-sig"))


class RosterTests(unittest.TestCase):
    def test_lineups(self):
        teams = load("LEAGUE_TEAMS.json")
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
        abilities = load("ABILITIES_V2.json")
        self.assertEqual(len({int(p["JerseyNumber"]) for p in abilities}), len(abilities))
        players = {p["Id"]: (p, p["Hidden"]) for p in abilities}
        self.assertEqual(len(players), len(abilities))
        for team in load("LEAGUE_TEAMS.json"):
            for p in team["players"]:
                if "ratings" in p:
                    self.assertNotIn(p["id"], players)
                    players[p["id"]] = (p["ratings"], p["hidden"])
        for name, (visible, hidden) in players.items():
            with self.subTest(player=name):
                self.assertEqual(set(hidden), fields | {"CourtInches"})
                values = [hidden[k] for k in fields] + [visible["Finish"], visible["Range"]]
                self.assertTrue(all(type(v) is int and 0 <= v <= 100 for v in values))
                self.assertGreater(hidden["CourtInches"], 0)

    def test_styles(self):
        header = (SOURCE / "HeroStyle.h").read_text(encoding="utf-8")
        enums = {name: re.findall(r"\w+", values)
                 for name, values in re.findall(r"enum E(\w+) \{([^}]*)\}", header)}
        numbers = set(re.findall(r"^    float (\w+)=1;", header, re.M))
        styles = {p["Id"]: p.get("Style") for p in load("ABILITIES_V2.json")}
        styles |= {p["id"]: p["style"] for t in load("LEAGUE_TEAMS.json") for p in t["players"] if "ratings" in p}
        for name, style in styles.items():
            with self.subTest(player=name):
                self.assertEqual({k for k in style if k not in enums}, numbers)
                self.assertTrue(all(style[k] > 0 for k in numbers))
                self.assertTrue({"Spot", "Defense"} <= set(style))
                for key in enums.keys() & style.keys():
                    self.assertIn(style[key], enums[key])

    def test_core_names_no_players(self):
        # Behavior belongs to the player's row and dealt cards.
        ids = {p["Id"] for p in load("ABILITIES_V2.json")} | {p["id"] for t in load("LEAGUE_TEAMS.json") for p in t["players"]}
        names = "|".join(ids)
        for path in [*SOURCE.glob("*.cpp"), *SOURCE.glob("*.h")]:
            if not path.name.endswith("Tests.cpp"):
                self.assertIsNone(re.search(f'"({names})"', path.read_text(encoding="utf-8")), path.name)


if __name__ == "__main__":
    unittest.main()
