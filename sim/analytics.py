"""Aggregate raw counts before dividing. Empty denominators stay undefined."""
from collections import Counter, defaultdict
import csv
import json
from pathlib import Path

BOX = "pts fgm fga tpm tpa reb ast stl blk tov dunks ults".split()


def ratio(a, b, scale=1):
    return round(scale * a / b, 4) if b else None


def line(c):
    games = c["games"]
    return dict(games=games, wins=c["wins"], losses=games - c["wins"],
                win_pct=ratio(c["wins"], games, 100),
                margin=ratio(c["pts"] - c["against"], games),
                pts_per_game=ratio(c["pts"], games),
                ppp=ratio(c["pts"], c["poss"]),
                fg_pct=ratio(c["fgm"], c["fga"], 100),
                efg_pct=ratio(c["fgm"] + .5*c["tpm"], c["fga"], 100),
                three_pct=ratio(c["tpm"], c["tpa"], 100),
                three_rate=ratio(c["tpa"], c["fga"], 100),
                ast_per_game=ratio(c["ast"], games),
                tov_per_game=ratio(c["tov"], games),
                contested_pct=ratio(c["contested"], c["releases"], 100),
                **{key: c[key] for key in BOX + ["releases", "contested", "open_ish", "wide_open"]})


def summarize(games):
    teams = defaultdict(Counter)
    players = defaultdict(Counter)
    for g in games:
        for side, team in enumerate(g["teams"]):
            pts, opp = g["score"][side], g["score"][1-side]
            teams[team].update(games=1, wins=int(pts > opp), against=opp, poss=g["possessions"][side])
        for slot, (player, box) in enumerate(zip(g["lineup"], g["box"], strict=True)):
            side = slot // 3
            team = g["teams"][side]
            players[player].update(games=1, wins=int(g["score"][side] > g["score"][1-side]))
            players[player].update(box)
            teams[team].update(box)
        for e in g["events"]:
            if e["event"] != "release":
                continue
            slot = e["slot"]
            for c in (players[g["lineup"][slot]], teams[g["teams"][slot//3]]):
                c["releases"] += 1
                c[e["space"]] += 1
    team_rows = {k: dict(line(v), poss=v["poss"], against=v["against"]) for k, v in sorted(teams.items())}
    player_rows = {}
    for k, v in sorted(players.items()):
        row = line(v)
        # Possessions and opponent points are team-level denominators.
        del row["ppp"], row["margin"]
        player_rows[k] = row
    return team_rows, player_rows


def write_csv(path, rows, columns=None):
    with path.open("w", newline="", encoding="utf-8") as out:
        writer = csv.DictWriter(out, fieldnames=columns or list(rows[0]))
        writer.writeheader()
        writer.writerows(rows)


def export(folder, games):
    teams, players = summarize(games)
    for table, key, records in [("teams", "team", teams), ("players", "player", players)]:
        write_csv(folder / (table + ".csv"), [{key: name, **row} for name, row in records.items()])
    results, boxes, events = [], [], []
    for number, g in enumerate(games, 1):
        ref = dict(game=number, seed=g["seed"])
        results.append(dict(**ref, home=g["teams"][0], away=g["teams"][1],
                            home_pts=g["score"][0], away_pts=g["score"][1],
                            home_poss=g["possessions"][0], away_poss=g["possessions"][1],
                            opening=g["teams"][g["opening"]], ot=g["ot"], seconds=g["seconds"],
                            ticks=g["ticks"]))
        for i, box in enumerate(g["box"]):
            boxes.append(dict(**ref, team=g["teams"][i//3], slot=i, player=g["lineup"][i], **box))
        for e in g["events"]:
            event = dict(**ref, **e)
            if "slot" in e:
                event["player"] = g["lineup"][e["slot"]]
                event["side"] = e["slot"]//3
            if e.get("defender", -1) >= 0:
                event["marked_by"] = g["lineup"][e["defender"]]
            event["team"] = g["teams"][event["side"]]
            events.append(event)
    write_csv(folder / "games.csv", results)
    write_csv(folder / "box.csv", boxes)
    write_csv(folder / "events.csv", events,
              "game seed event tick ot clock poss side team slot player points home away x y defender "
              "marked_by gap_m contest space timing chance_pct".split())


def fmt(value):
    return "-" if value is None else f"{value:.2f}"


def report(games):
    teams, players = summarize(games)
    if len(games) == 1:
        g = games[0]
        print(f"{g['teams'][0]} {g['score'][0]} - {g['score'][1]} {g['teams'][1]}  "
              f"seed {g['seed']}  {g['ticks']} ticks  OT {g['ot']}")
    print(f"{len(games)} game(s) | {sum(g['ot'] > 0 for g in games)} went to overtime")
    print(f"{'Team':24} {'W-L':>8} {'PPG':>7} {'Diff':>7} {'PPP':>6} {'eFG%':>7} {'3PA%':>7} {'TO/G':>6}")
    for name, row in sorted(teams.items(), key=lambda pair: -pair[1]["win_pct"]):
        record = f"{row['wins']}-{row['losses']}"
        print(f"{name:24} {record:>8} {fmt(row['pts_per_game']):>7} {fmt(row['margin']):>7} "
              f"{fmt(row['ppp']):>6} {fmt(row['efg_pct']):>7} {fmt(row['three_rate']):>7} "
              f"{fmt(row['tov_per_game']):>6}")
    print(f"{'Player':17} {'G':>4} {'PPG':>7} {'FG':>10} {'3PT':>10} {'REB':>5} {'AST':>5} {'STL':>5} {'BLK':>5} {'TOV':>5}")
    for name in (games[0]["lineup"] if len(games) == 1 else sorted(players, key=lambda p: -players[p]["pts_per_game"])):
        p = players[name]
        fg, threes = f"{p['fgm']}/{p['fga']}", f"{p['tpm']}/{p['tpa']}"
        print(f"{name:17} {p['games']:4} {fmt(p['pts_per_game']):>7} {fg:>10} {threes:>10} "
              + " ".join(f"{p[k]:5}" for k in ("reb", "ast", "stl", "blk", "tov")))


def read_run(directory):
    data = json.loads((Path(directory) / "run.json").read_text(encoding="utf-8"))
    if data.get("schema") != 1 or not data.get("games"):
        raise ValueError("Unsupported or empty run")
    return data


def fixture(g):
    return {k: g[k] for k in ("seed", "seconds", "teams", "lineup")}


def difference(old, new):
    from itertools import zip_longest
    for a, b in zip_longest(old["events"], new["events"]):
        if a != b:
            return min(e["tick"] for e in (a, b) if e is not None)
    return None


def compare(base, trial, output=None):
    if base["engine"] != trial["engine"]:
        raise ValueError("Engine types differ. Replay both schedules with the same --engine.")
    before, after = base["games"], trial["games"]
    if any(base.get(k) != trial.get(k) for k in ("hz", "overtime_seconds", "first_step", "realtime", "lineup_ids")):
        raise ValueError("Match settings or roster IDs differ")
    if list(map(fixture, before)) != list(map(fixture, after)):
        raise ValueError("Schedules differ. Use run --schedule BASE to replay the same ordered fixtures.")
    pairs = []
    for i, (a, b) in enumerate(zip(before, after), 1):
        ah, aa = a["score"]
        bh, ba = b["score"]
        pairs.append(dict(game=i, seed=a["seed"], home=a["teams"][0], away=a["teams"][1],
                          base_home=ah, base_away=aa, trial_home=bh, trial_away=ba,
                          margin_delta=(bh-ba)-(ah-aa), winner_changed=(ah > aa) != (bh > ba),
                          first_event_change_tick=difference(a, b)))
    print(f"{len(pairs)} matched games | {sum(p['winner_changed'] for p in pairs)} winners changed | "
          f"{sum(a != b for a, b in zip(before, after))} recorded games changed")
    for label, run in [("Base", base), ("Trial", trial)]:
        print(f"{label}: {run['revision'][:10]}  engine {run['engine_sha256'][:12]}  "
              f"tuning {run['tuning_sha256'][:12]}  inputs {run['inputs_sha256'][:12]}")
    if output:
        output.mkdir(parents=True, exist_ok=False)
        write_csv(output / "paired.csv", pairs)
    for kind, old, new in zip(("team", "player"), summarize(before), summarize(after)):
        rows = []
        for name in old:
            delta = {k: round(new[name][k]-v, 4) if v is not None and new[name][k] is not None else None
                     for k, v in old[name].items()}
            rows.append({kind: name, **delta})
            if kind == "team":
                print(f"{name:24} win pp {fmt(delta['win_pct']):>7}  margin {fmt(delta['margin']):>7}"
                      f"  PPP {fmt(delta['ppp']):>7}  eFG pp {fmt(delta['efg_pct']):>7}"
                      f"  TO/G {fmt(delta['tov_per_game']):>7}")
        if output:
            write_csv(output / f"{kind}_deltas.csv", rows)
    for p in sorted((p for p in pairs if p["first_event_change_tick"] is not None),
                    key=lambda p: -abs(p["margin_delta"]))[:5]:
        print(f"Game {p['game']} seed {p['seed']} {p['home']} vs {p['away']} "
              f"margin {p['margin_delta']:+d}, first changed event tick {p['first_event_change_tick']}")


def inspect(directory, number, possession=None, against=None):
    """Read one recorded game, optionally diffing the two sampled court states."""
    games = read_run(directory)["games"]
    if not 1 <= number <= len(games):
        raise ValueError("Game number outside schedule")
    game = games[number - 1]
    report([game])
    events = [e for e in game["events"] if possession is None or e["poss"] == possession]
    if not events:
        raise ValueError("No events for this possession")
    for event in events:
        kind = event["event"]
        if kind == "possession":
            details = "Possession " + game["teams"][event["side"]]
        elif kind == "release":
            details = (f"{game['lineup'][event['slot']]} releases for {event['points']}  "
                       f"{event['space']}  {event['timing']}  chance {event['chance_pct']:.1f}%")
        else:
            details = (f"{game['lineup'][event['slot']]} +{event['points']}  "
                       f"{event['home']}-{event['away']}")
        print(f"Tick {event['tick']:6}  P{event['poss']:<3} OT{event['ot']}  "
              f"{event['clock']:6.2f}s  {details}")
    if against:
        other = read_run(against)["games"]
        if len(other) < number or fixture(game) != fixture(other[number-1]):
            raise ValueError("Cannot diff different game inputs")
        name = f"trace-{number:04}.csv"
        if not all((d / name).is_file() for d in (directory, against)):
            raise ValueError("Both games need --trace to locate the first changed frame")
        from itertools import zip_longest
        with (directory / name).open() as a, (against / name).open() as b:
            for left, right in zip_longest(csv.DictReader(a), csv.DictReader(b)):
                if left == right:
                    continue
                if not left or not right:
                    print(f"One trace ends before tick {(left or right)['tick']}")
                    return
                print(f"First differing frame in game {number}, tick {left['tick']}")
                for k in left:
                    if left[k] != right[k]:
                        print(f"  {k}: {left[k]} -> {right[k]}")
                return
        print("Traces identical")
