"""Drive the native Core match over a fixed 3v3 schedule."""
import argparse
import csv
from concurrent.futures import ThreadPoolExecutor
from datetime import datetime, timezone
import hashlib
from itertools import combinations
import json
import math
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from .analytics import compare, export, fixture, inspect, read_run, report

ROOT = Path(__file__).resolve().parents[1]
SDK = Path.home() / ".cache/rimbreakers/emsdk-7.0.5/upstream/emscripten"
DESIGN = ROOT / "design"
ROSTER = ROOT / "examples/roster"
JOBS = min(4, os.cpu_count() or 1)


def read(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def inputs():
    """Fingerprint the checked-out data, including uncommitted tuning inputs."""
    paths = [ROOT / "Game/Config/DefaultGame.ini",
             ROOT / "ArtSource/Animations/OffenseBasics_v2/Guard/clips.json",
             *(ROOT / "sim/timing_data").rglob("*.json"), *DESIGN.glob("*.json")]
    digest = hashlib.sha256()
    for path in sorted(paths):
        if path.name != "AI_TUNING.json":
            digest.update(path.relative_to(ROOT).as_posix().encode() + b"\0" + path.read_bytes())
    return digest.hexdigest()


def league(roster=ROSTER):
    by_number = {int(row["JerseyNumber"]): row["Name"] for row in read(roster / "players.json")}
    teams, ids, stamina, numbers = {}, {}, {}, {}
    for team in read(roster / "teams.json"):
        names = []
        for p in team["players"]:
            alias = p["id"]
            native = by_number[p["number"]]
            if alias in ids or native in ids.values():
                raise ValueError(f"Duplicate league player {alias}")
            ids[alias] = native
            numbers[alias] = p["number"]
            stamina[alias] = p.get("stamina", 80)
            names.append(alias)
        if len(names) != 3:
            raise ValueError("Each team needs three players")
        teams[team["name"]] = names
    return teams, ids, stamina, numbers


def resolve(name, teams, ids):
    for key in teams:
        if key.casefold() == name.casefold():
            return key, teams[key]
    reverse = {value: key for key, value in ids.items()}
    names = name.lower().replace("+", ",").split(",")
    names = [reverse.get(x.strip(), x.strip()) for x in names]
    if len(names) != 3 or any(n not in ids for n in names):
        raise ValueError(f"Unknown team or trio {name!r}. Use python3 -m sim list.")
    return "+".join(names), names


def schedule(args, teams, ids):
    if args.schedule and args.fixtures:
        raise ValueError("Choose a saved run or a CSV fixture list")
    if args.schedule or args.fixtures:
        if any((args.home, args.away, args.league, args.mirror, args.seed is not None,
                args.seconds is not None, args.seeds is not None)):
            raise ValueError("A saved schedule already fixes lineups, sides, seeds and length")
        if args.fixtures:
            games = []
            with args.fixtures.open(encoding="utf-8-sig", newline="") as f:
                for row in csv.DictReader(f):
                    home, left = resolve(row["home"], teams, ids)
                    away, right = resolve(row["away"], teams, ids)
                    games.append(dict(seed=int(row["seed"]), seconds=int(row.get("seconds") or 300),
                                      teams=[home, away], lineup=left+right))
            if not games:
                raise ValueError("Empty fixtures file")
        else:
            source = read_run(args.schedule)
            if args.engine == "auto":
                args.engine = source["engine"]
            games = source["games"]
            for g in games:
                if any(ids.get(x) != source["lineup_ids"][x] for x in g["lineup"]):
                    raise ValueError("Schedule contains a changed or missing player ID")
        if args.game is not None:
            if not 1 <= args.game <= len(games):
                raise ValueError("Game number outside schedule")
            games = [games[args.game - 1]]
        return list(map(fixture, games))
    if args.game is not None:
        raise ValueError("--game requires --schedule or --fixtures")
    if args.league and (args.home or args.away):
        raise ValueError("Use either --league or a single matchup")
    first = 119 if args.seed is None else args.seed
    count = 1 if args.seeds is None else args.seeds
    seconds = 300 if args.seconds is None else args.seconds
    if not (first >= 0 and count >= 1 and first + count - 1 <= 2147483647 and 1 <= seconds <= 3600):
        raise ValueError("Use seeds from 0 to 2147483647, a positive count and 1..3600 seconds")
    matchups = combinations(teams, 2) if args.league else [(args.home or "Voltage", args.away or "Riptide")]
    fixtures = []
    for a, b in matchups:
        home, away = resolve(a, teams, ids), resolve(b, teams, ids)
        for seed in range(first, first + count):
            sides = [(home, away), (away, home)] if args.mirror else [(home, away)]
            for (h, left), (v, right) in sides:
                fixtures.append(dict(seed=seed, seconds=seconds, teams=[h, v], lineup=left+right))
    return fixtures


def policy(args):
    data = read(args.tuning or DESIGN / "AI_TUNING.json")
    for change in args.set:
        path, eq, raw = change.partition("=")
        fields = path.split(".")
        node = data
        for part in fields[:-1]:
            node = node[part] if isinstance(node, dict) and part in node else None
        key = fields[-1]
        if (not eq or len(fields) < 2 or not isinstance(node, dict)
                or type(node.get(key)) not in (float, int)):
            raise ValueError(f"Expected an existing numeric policy field, got {change!r}")
        value = json.loads(raw)
        if type(value) not in (int, float) or not math.isfinite(value):
            raise ValueError(f"Expected a finite number for {path}")
        node[key] = value
    return json.dumps(data, allow_nan=False, indent=2) + "\n"


def build(engine, jobs):
    supplied = os.environ.get("RIMBREAKERS_SIM_BINARY")
    if supplied and engine != "wasm":
        binary = Path(supplied).resolve(strict=True)
        return "native", [binary], binary
    env = os.environ.copy()
    if (SDK / "em++").is_file():
        env["PATH"] = str(SDK) + os.pathsep + env.get("PATH", "")
    node = shutil.which("node")
    emcc = shutil.which("em++", path=env.get("PATH"))
    if engine == "auto":
        engine = "wasm" if node and emcc else "native"
    if engine == "wasm" and not (node and emcc):
        raise ValueError("The wasm engine requires em++ and Node. See docs/simulation.md.")
    print(f"Checking {engine} build...", file=sys.stderr, flush=True)
    if engine == "native" and shutil.which("cmake"):
        folder = ROOT / "build"
        if not (folder / "CMakeCache.txt").exists():
            subprocess.run(["cmake", "-S", ROOT, "-B", folder, "-DCMAKE_BUILD_TYPE=Release"], check=True)
        subprocess.run(["cmake", "--build", folder, "--target", "core_match", "--config", "Release",
                        "--parallel", str(jobs)], check=True)
        name = "core_match.exe" if os.name == "nt" else "core_match"
        binary = folder / "Release" / name
        if not binary.exists():
            binary = folder / name
        return engine, [binary], binary
    subprocess.run(["make", "-s", "-f", "sim/Makefile", f"-j{jobs}", f"ENGINE={engine}"],
                   env=env, cwd=ROOT, check=True)
    if engine == "wasm":
        binary = ROOT / "build/sim-wasm/match.wasm"
        return engine, [node, binary.with_suffix(".js")], binary
    binary = ROOT / "build/sim/match"
    return engine, [binary], binary


def simulate(job, folder, ids, stamina, cards, trace, runner):
    index, spec = job
    command = [*runner, str(spec["seed"]), str(spec["seconds"]), folder / "tuning.json",
               *(ids[p] for p in spec["lineup"]), *(str(stamina[p]) for p in spec["lineup"]),
               folder / "players.json", "cards" if cards else ""]
    if trace:
        command.append(folder / f"trace-{index:04}.csv")
    p = subprocess.run(command, cwd=ROOT, capture_output=True, text=True, timeout=300)
    if p.returncode:
        raise ValueError(f"Game {index}, seed {spec['seed']} failed ({p.returncode}): {p.stderr.strip()}")
    events = [json.loads(line) for line in p.stdout.splitlines()]
    if not events or events[-1].get("event") != "final":
        raise ValueError(f"Game {index} did not finish")
    result = events.pop()
    del result["event"]
    score, box = result["score"], result["box"]
    if len(box) != 6 or len(score) != 2 or score[0] == score[1]:
        raise ValueError(f"Invalid 3v3 final in game {index}")
    for side in range(2):
        if sum(row["pts"] for row in box[3*side:3*side+3]) != score[side]:
            raise ValueError(f"Box score mismatch in game {index}")
        if sum(e["points"] for e in events if e["event"] == "score" and e["side"] == side) != score[side]:
            raise ValueError(f"Scoring event mismatch in game {index}")
    return {**spec, **result, "events": events}


def git(*args):
    p = subprocess.run(["git", *args], cwd=ROOT, capture_output=True, text=True)
    return p.stdout.strip() if p.returncode == 0 else "unknown"


def run(args):
    teams, ids, stamina, numbers = league(args.roster)
    fixtures = schedule(args, teams, ids)
    for f in fixtures:
        if not (0 <= f["seed"] <= 2147483647 and 1 <= f["seconds"] <= 3600):
            raise ValueError("Invalid fixture seed or length")
        names = f["lineup"]
        if len(names) != 6 or len(set(names)) != 6 or any(x not in ids for x in names):
            raise ValueError("Every fixture needs six distinct league players")
    tuning = policy(args)
    if not 1 <= args.jobs <= 64:
        raise ValueError("Use 1..64 workers")
    now = datetime.now(timezone.utc)
    out = (args.out or ROOT / "build/runs" / now.strftime("%Y%m%d-%H%M%S-%f")).resolve()
    if out.exists():
        raise ValueError(f"Output already exists: {out}")
    engine, runner, binary = build(args.engine, min(4, args.jobs))
    out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=".sim-", dir=out.parent) as temporary:
        folder = Path(temporary)
        config = folder / "tuning.json"
        config.write_text(tuning, encoding="utf-8")
        players = folder / "players.json"
        players.write_bytes((args.roster / "players.json").read_bytes())
        meta = dict(schema=1, utc=now.isoformat(), revision=git("rev-parse", "HEAD"),
                    changes=git("status", "--porcelain", "--", "sim", "Game/Source/T3Hoops",
                                "Game/Config", "design", "examples", "ArtSource").splitlines(),
                    engine=engine, engine_sha256=sha(binary), inputs_sha256=inputs(), tuning_sha256=sha(config),
                    hz=60, overtime_seconds=60, first_step=False, realtime=True, authored_cinema=True,
                    players_sha256=sha(players), cards=args.cards,
                    lineup_ids=ids, stamina=stamina, numbers=numbers)
        print(f"Simulating {len(fixtures)} games on {min(args.jobs, len(fixtures))} workers...",
              file=sys.stderr, flush=True)
        games = []
        with ThreadPoolExecutor(max_workers=args.jobs) as pool:
            for game in pool.map(lambda job: simulate(job, folder, ids, stamina, args.cards, args.trace, runner), enumerate(fixtures, 1)):
                games.append(game)
                if len(games) % 20 == 0:
                    print(f"{len(games)}/{len(fixtures)} complete", file=sys.stderr, flush=True)
        if meta["engine_sha256"] != sha(binary) or meta["inputs_sha256"] != inputs():
            raise ValueError("Engine or input data changed during the run")
        export(folder, games)
        (folder / "run.json").write_text(json.dumps(dict(meta, games=games), allow_nan=False) + "\n",
                                         encoding="utf-8")
        if out.exists():
            raise ValueError(f"Output already exists: {out}")
        folder.rename(out)
    report(games)
    print(f"Saved {out}")


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    subs = cli.add_subparsers(dest="action", required=True)
    subs.add_parser("list", help="show all league trios and player IDs")
    start = subs.add_parser("run", help="play one game or backtest a schedule")
    start.add_argument("--engine", choices=["auto", "native", "wasm"], default="auto",
                       help="auto prefers Emscripten + Node if available, otherwise GCC")
    start.add_argument("--home", help="team name or comma-separated IDs (default Voltage)")
    start.add_argument("--away", help="team name or comma-separated IDs (default Riptide)")
    start.add_argument("--seed", type=int, help="first random seed (default 119)")
    start.add_argument("--seeds", type=int, help="number of sequential seeds per matchup")
    start.add_argument("--seconds", type=int, help="regulation seconds (default 300)")
    start.add_argument("--mirror", action="store_true", help="play each seed again with sides swapped")
    start.add_argument("--league", action="store_true", help="play all unordered pairs of league teams")
    start.add_argument("--schedule", type=Path, help="use exact matchups/seeds from a previous run directory")
    start.add_argument("--fixtures", type=Path, help="CSV with seed,home,away and optional seconds columns")
    start.add_argument("--game", type=int, help="only replay this 1-based game from --schedule or --fixtures")
    start.add_argument("--tuning", type=Path, help="alternative full AI_TUNING.json")
    start.add_argument("--set", action="append", default=[], metavar="PATH=NUMBER",
                       help="override a policy scalar for both sides, e.g. shot.minThreeP=0.5")
    start.add_argument("--roster", type=Path, default=ROSTER, metavar="DIR",
                       help="directory with players.json and teams.json (default examples/roster)")
    start.add_argument("--cards", action="store_true",
                       help="deal that roster's Ultimates, skills and passives (default is plain basketball)")
    start.add_argument("--trace", action="store_true", help="save 60 Hz ball and player coordinates per game")
    start.add_argument("--jobs", type=int, default=JOBS, help="parallel workers for builds and games")
    start.add_argument("--out", type=Path, help="new output directory (default build/runs/UTC timestamp)")
    show = subs.add_parser("report", help="summarize a saved run without building")
    show.add_argument("directory", type=Path)
    detail = subs.add_parser("inspect", help="read an event log or locate the first changed trace frame")
    detail.add_argument("directory", type=Path)
    detail.add_argument("--game", type=int, default=1)
    detail.add_argument("--poss", type=int, help="filter the event log by possession ID")
    detail.add_argument("--against", type=Path, help="compare the whole game against a second traced run")
    detail.add_argument("--html", type=Path, help="export a traced game as an offline court inspector")
    diff = subs.add_parser("compare", help="compare two identical schedules, trial minus baseline")
    diff.add_argument("baseline", type=Path)
    diff.add_argument("trial", type=Path)
    diff.add_argument("--out", type=Path, help="new directory for paired games and team/player deltas")
    args = cli.parse_args()
    try:
        if args.action == "list":
            for name, players in league()[0].items():
                print(f"{name:12} {','.join(players)}")
        elif args.action == "run":
            run(args)
        elif args.action == "inspect":
            if args.html:
                if args.against or args.poss is not None:
                    cli.error("--html exports one complete game")
                from .inspector import render
                render(args.directory, args.game, args.html)
                print(args.html.resolve())
            else:
                inspect(args.directory, args.game, args.poss, args.against)
        elif args.action == "report":
            report(read_run(args.directory)["games"])
        else:
            compare(read_run(args.baseline), read_run(args.trial), args.out)
    except (ValueError, OSError, KeyError, subprocess.SubprocessError) as e:
        cli.error(str(e))


if __name__ == "__main__":
    main()
