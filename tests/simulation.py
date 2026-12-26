"""Exercise the public Core-only interface, with no sibling repositories."""
import csv
import json
import math
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


def read(path):
    return json.loads(path.read_text(encoding="utf-8"))


def rows(path):
    with path.open(encoding="utf-8", newline="") as f:
        return list(csv.DictReader(f))


class Simulation(unittest.TestCase):
    def cli(self, *args, fail=False):
        result = subprocess.run([sys.executable, "-m", "sim", *map(str, args)], cwd=ROOT,
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 2 if fail else 0, result.stderr + result.stdout)
        return result.stderr if fail else result.stdout

    def test_mirrored_schedule(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            a, b, comp = root / "baseline", root / "candidate", root / "diff"
            self.cli("run", "--home", "val,mina,dani", "--away", "camille,amara,soraia",
                     "--seconds", 45, "--mirror", "--seed", 0, "--jobs", 2, "--trace", "--out", a)
            self.cli("run", "--schedule", a, "--tuning", a / "tuning.json",
                     "--jobs", 1, "--trace", "--out", b)
            games = read(a / "run.json")["games"]
            self.assertEqual(len(games), 2)
            self.assertEqual(games, read(b / "run.json")["games"])
            self.assertEqual(games[0]["teams"], games[1]["teams"][::-1])
            self.assertEqual(games[0]["lineup"][:3], games[1]["lineup"][3:])
            self.assertEqual(len(rows(a / "box.csv")), 12)
            self.assertEqual(len(rows(a / "players.csv")), 6)
            pass_frames = 0
            for i, game in enumerate(games, 1):
                self.assertEqual(game["seed"], 0)
                self.assertNotEqual(*game["score"])
                trace = rows(a / f"trace-{i:04}.csv")
                self.assertEqual(len(trace), game["ticks"] + 1)
                self.assertEqual(trace[-1]["phase"], "final")
                self.assertIn("target_x5", trace[-1])
                self.assertEqual([int(trace[-1][key]) for key in ("home", "away")], game["score"])
                self.assertEqual(sum(game["possessions"]),
                                 sum(e["event"] == "possession" for e in game["events"]))
                for prev, cur in zip(trace, trace[1:]):
                    if prev["phase"] == cur["phase"] == "pass" and prev["poss"] == cur["poss"]:
                        pass_frames += 1
                        distance = math.dist([float(prev["ball_" + k]) for k in "xyz"],
                                             [float(cur["ball_" + k]) for k in "xyz"])
                        self.assertLess(distance, 1.5, cur["tick"])
            self.assertGreater(pass_frames, 0)
            html = root / "court.html"
            saved = read(a / "run.json")
            self.assertEqual(set(saved["numbers"]), set(saved["lineup_ids"]))
            saved["numbers"]["val"] = 65432
            (a / "run.json").write_text(json.dumps(saved), encoding="utf-8")
            self.cli("inspect", a, "--html", html)
            self.assertIn("65432", html.read_text(encoding="utf-8"))
            self.assertIn("val", html.read_text(encoding="utf-8"))
            self.cli("inspect", a, "--html", html, fail=True)
            for team in rows(a / "teams.csv"):
                boxes = [x for x in rows(a / "box.csv") if x["team"] == team["team"]]
                self.assertEqual(int(team["pts"]), sum(int(x["pts"]) for x in boxes))
                fga = sum(int(x["fga"]) for x in boxes)
                if fga:
                    efg = sum(int(x["fgm"]) + .5 * int(x["tpm"]) for x in boxes) / fga
                    self.assertAlmostEqual(float(team["efg_pct"]), 100 * efg, delta=.0001)
            self.assertIn("Traces identical", self.cli("inspect", a, "--against", b))
            self.assertIn("0 winners changed", self.cli("compare", a, b, "--out", comp))
            self.assertEqual([int(p["margin_delta"]) for p in rows(comp / "paired.csv")], [0, 0])
            self.assertIn("already exists", self.cli("run", "--out", a, fail=True))

    def test_policy_and_schedule(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            original = (ROOT / "design/AI_TUNING.json").read_bytes()
            fixtures = root / "sample.csv"
            fixtures.write_text("seed,home,away,seconds\n119,Rebels,Apex,30\n120,Voltage,Frost,30\n")
            a, b = root / "base", root / "trial"
            self.cli("run", "--fixtures", fixtures, "--out", a)
            self.cli("run", "--schedule", a, "--game", 2, "--set", "shot.minThreeP=0.6", "--out", b)
            self.assertEqual(read(b / "run.json")["games"][0]["seed"], 120)
            self.assertEqual(read(b / "tuning.json")["shot"]["minThreeP"], .6)
            for name, flags in (("plain", ()), ("powered", ("--roster",))):
                self.cli("run", "--seconds", 180, *flags, "--out", root / name)
                used = sum(p["ults"] for g in read(root / name / "run.json")["games"] for p in g["box"])
                self.assertEqual(used > 0, bool(flags), name)
            self.assertEqual((ROOT / "design/AI_TUNING.json").read_bytes(), original)
            self.assertIn("Schedules differ", self.cli("compare", a, b, fail=True))
            self.assertIn("Invalid AI tuning", self.cli("run", "--set", "decision.perceptionS=0.25",
                                                        "--out", root / "invalid", fail=True))
            self.assertFalse((root / "invalid").exists())

    def test_invalid_inputs(self):
        for args in (["--home", "Frost", "--away", "Frost"], ["--away", "ghost"],
                     ["--seed", "-1"], ["--seeds", "0"], ["--set", "shot.typo=0.5"],
                     ["--home", "val,mina"], ["--league", "--home", "Apex"]):
            self.cli("run", *args, fail=True)


if __name__ == "__main__":
    unittest.main()
