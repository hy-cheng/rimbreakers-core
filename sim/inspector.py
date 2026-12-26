"""Turn one recorded simulation into a self-contained offline court inspector."""
import csv
import json
from pathlib import Path

from .analytics import read_run


def frames(trace, game):
    with trace.open(encoding="utf-8", newline="") as source:
        count = 0
        for row in csv.DictReader(source):
            if int(row["tick"]) != count:
                raise ValueError(f"Missing or out-of-order frame at tick {count}")
            # Preserve the trace's actual samples. Only duplicate column names are omitted.
            players = [[float(row[f"x{i}"]), float(row[f"y{i}"]), row[f"route{i}"],
                        float(row[f"fuel{i}"])] for i in range(6)]
            state = [int(row["ot"]), float(row["clock"]), float(row["shot_clock"]),
                     int(row["poss"]), int(row["side"]), int(row["owner"]), row["phase"],
                     int(row["home"]), int(row["away"]),
                     *[float(row[f"ball_{axis}"]) for axis in "xyz"], players]
            if state[4] not in (0, 1) or state[5] not in range(-1, 6):
                raise ValueError(f"Invalid side or owner at tick {count}")
            yield state
            count += 1
    if count != game["ticks"] + 1 or state[6] != "final" or state[7:9] != game["score"]:
        raise ValueError("Trace length, final phase or score does not match this game")


def encode(value):
    return json.dumps(value, separators=(",", ":"), allow_nan=False).replace("<", r"\u003c")


def render(directory: Path, game_number: int, output: Path):
    run = read_run(directory)
    if not 1 <= game_number <= len(run["games"]):
        raise ValueError("Game number outside schedule")
    game = run["games"][game_number - 1]
    trace = directory / f"trace-{game_number:04}.csv"
    if not trace.is_file():
        raise ValueError(f"Missing {trace.name}. Replay this game with run --trace.")
    numbers = run.get("numbers")
    if numbers is None:  # Runs predating the saved jersey map.
        league = Path(__file__).resolve().parents[1] / "examples/roster/teams.json"
        numbers = {p["id"]: p["number"] for team in json.loads(league.read_text(encoding="utf-8"))
                   for p in team["players"]}
    meta = dict(teams=game["teams"], lineup=game["lineup"], seed=game["seed"],
                numbers=[numbers.get(p, f"S{i}") for i, p in enumerate(game["lineup"])],
                game=game_number, hz=run["hz"], engine=run["engine"],
                scores=[e["tick"] for e in game["events"] if e["event"] == "score"])
    template = Path(__file__).with_suffix(".html").read_text(encoding="utf-8")
    head, tail = template.split("/*FRAMES*/")
    output.parent.mkdir(parents=True, exist_ok=True)
    with output.open("x", encoding="utf-8") as out:
        try:
            out.write(head.replace("/*META*/", encode(meta)))
            for index, frame in enumerate(frames(trace, game)):
                if index:
                    out.write(",\n")
                out.write(encode(frame))
            out.write(tail)
            out.flush()
        except BaseException:
            out.close()
            output.unlink(missing_ok=True)
            raise
