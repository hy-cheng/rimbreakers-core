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

    def test_native_ratings(self):
        abilities = load("ABILITIES_V2.json")
        by_number = {int(p["JerseyNumber"]): p for p in abilities}
        self.assertEqual(len(by_number), len(abilities))
        profiles = {p["Id"]: p for p in abilities}
        self.assertEqual(len(profiles), len(abilities))
        for team in load("LEAGUE_TEAMS.json"):
            for player in team["players"]:
                # The league can supply a standalone profile for a guest.
                if player["number"] not in by_number:
                    profiles[player["id"]] = player["ratings"]

        heights = load("COURT_HEIGHTS.json")
        ratings = load("HIDDEN_RATINGS.json")
        self.assertEqual(set(profiles), set(ratings))
        lines = (SOURCE / "HiddenRatings.inl").read_text(encoding="utf-8").splitlines()
        keys = lines[1].removeprefix("// ").split()[:-3]
        self.assertEqual(len(keys), 16)
        native = {}
        for line in lines[2:]:
            if not line.strip():
                continue
            row = re.fullmatch(r'\s*\{"(\w+)",\s*\{([\d, ]+)\}\},?', line)
            self.assertIsNotNone(row, line)
            self.assertNotIn(row[1], native)
            native[row[1]] = list(map(int, row[2].split(",")))
        self.assertEqual(set(native), set(ratings))
        for name, values in ratings.items():
            with self.subTest(player=name):
                self.assertEqual(set(values), set(keys))
                self.assertTrue(all(type(v) is int and 0 <= v <= 100 for v in values.values()))
                base = profiles[name]
                expected = [values[k] for k in keys] + [base["Finish"], base["Range"]]
                self.assertEqual(native[name][:-1], expected)
                # Court height is supplied by the host, independently of the ability record.
                self.assertEqual(native[name][-1], heights[name])


if __name__ == "__main__":
    unittest.main()
