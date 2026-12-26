"""Validate portable TimingV2 sources. Default action stages only data/TimingV2."""
import argparse
import hashlib
import json
import math
import shutil
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "sim/timing_data"
MANIFEST = SOURCE / "manifest.json"
CLIPS = ROOT / "ArtSource/Animations/OffenseBasics_v2/Guard/clips.json"
RIGS = ("Guard", "Forward")
FILES = ("DefenderReact/profiles.json", "StepBack/profiles.json", "Trio/profiles.json",
         *(f"{rig}/branches.json" for rig in RIGS), *(f"StepBack/{rig}/shots.json" for rig in RIGS))
# Game/R6_SPLIT.md, 3v3 animation handoff. Contact, hold, release, recover.
TRIO = {
    "ScreenSet": (6, 8, 18, 21), "ScreenRoll": (3, 5, 7, 27), "ScreenPop": (3, 5, 7, 28),
    "FightOver": (7, 10, 14, 28), "GoUnder": (6, 10, 16, 29), "ScreenBump": (6, 9, 15, 26),
    "BoxOut": (8, 11, 23, 31), "BoxPinned": (8, 11, 23, 31), "BoxSpinOff": (8, 11, 13, 35),
    "HelpStunt": (6, 8, 10, 22), "RotateSlide": (5, 10, 21, 30), "Closeout": (12, 17, 23, 29),
    "VCut": (10, 13, 15, 32), "Backdoor": (9, 12, 14, 32), "RelocateJog": (0, 3, 6, 16),
}


def require(ok, message):
    if not ok:
        raise ValueError(message)


def unique(items):
    result = dict(items)
    require(len({key.lower() for key, _ in items}) == len(items), "duplicate key or FName collision")
    return result


def read(path):
    try:
        return json.loads(path.read_bytes(), object_pairs_hook=unique)
    except ValueError as exc:
        raise ValueError(f"{path}: {exc}") from exc


def number(x):
    require(type(x) in (int, float) and math.isfinite(x), f"expected finite number, got {x!r}")
    return x


def frame(x):
    require(type(x) is int and x >= 0, f"invalid frame {x!r}")
    return x


def vector(v, size=3):
    require(isinstance(v, list) and len(v) == size, f"expected {size} coordinates")
    return [number(x) for x in v]


def root(points, end):
    require(isinstance(points, list) and len(points) == end + 1 and end > 0, "wrong sample count")
    for p in points:
        vector(p)
    require(points[0] == [0, 0, 0], "nonzero root origin")


def seconds(t):
    i = round(number(t) * 30)
    require(abs(i / 30 - t) <= 1e-6, f"off-frame time {t}")
    return frame(i)


def defenders(doc):
    tune = read(ROOT / "design/DEFENDER_REACT.json")
    names = {f"DefReach_Miss_{side}" for side in "LR"}
    for group in ("Beaten", "TotallyBit", "Euro"):
        pair = tune[group]
        require(len(pair) == 2 and all(k.endswith("_" + s) for k, s in zip(pair, "LR")), group)
        names.update(pair)
    require(doc["FPS"] == 30 and len(names) == 8 and set(doc["Clips"]) == names, "reaction coverage")
    for name, d in doc["Clips"].items():
        plant = frame(d["Markers"]["wrong_plant"])
        start, end = seconds(d["RecoverStart"]), seconds(d["RecoverEnd"])
        require(0 < plant < start < end, name)
        require(frame(d["Markers"]["recover_start"]) == start and frame(d["Markers"]["recover_end"]) == end, name)
        root(d["RootM"], end)
        require(d["RootM"][plant][0] * (-1 if name.endswith("_L") else 1) > 0, name)
    visual = doc["Visual"]
    require(len(visual) == 3, "visual coverage")
    for key in ("SwipeMiss_L", "SwipeMiss_R", "ChaseContest"):
        row = visual[key]
        marks = (dict(trail=0, extend=6, contact=10, retract=17) if key == "ChaseContest"
                 else dict(wrong_plant=9, recover_start=12, recover_end=21))
        require(row["Clip"] == "A21_" + key and row["Markers"] == marks, key)


def steps(data):
    meta = data["StepBack/profiles.json"]
    rows = meta["Clips"]
    require(meta["FPS"] == 30 and len(rows) == 4, "step-back coverage")
    mask = 0
    for name, d in rows.items():
        require(d["Landing"] in ("one_two", "two_foot") and d["PushFoot"] in ("l", "r"), name)
        mask |= 1 << (2 * (d["Landing"] == "one_two") + (d["PushFoot"] == "l"))
        hop, land, release, end = (seconds(d[k]) for k in ("HopStartS", "LandS", "ShotReleaseS", "DurationS"))
        dx, dy = vector(d["HopDisplacementM"], 2)
        require(dy < 0 and abs(math.hypot(dx, dy) - number(d["HopDistanceM"])) < 1e-5, name)
        contact = None
        for rig in RIGS:
            shots = data[f"StepBack/{rig}/shots.json"]
            require(shots.keys() == rows.keys(), f"{rig} step-back names")
            shot = shots[name]
            at = frame(shot["markers"]["contact"])
            require(frame(shot["markers"]["release"]) == release and
                    frame(shot["markers"]["ready"]) == end, f"{rig}/{name} markers")
            require((contact is None or contact == at) and hop < land < release < at <= end, f"{rig}/{name}")
            contact = at
            require(vector(shot["release_cm"])[2] > 0, f"{rig}/{name} socket")
            track = shot["root_cm"]
            root(track, end)
            for i in (land, release):
                require(math.dist(track[i][:2], (-100*dx, -100*dy)) < .01, f"{rig}/{name} displacement")
    require(mask == 15, f"step-back mask {mask}")


def branches(data):
    clips = read(CLIPS)
    tuning = read(ROOT / "design/ROUND3_TUNING.json")["MoveTiming"]
    sources = {f"OB_{k}_{s}" for k in ("Spin", "Quick", "Hesitation") for s in "LR"} | {"OB_Euro_Step"}
    guard, forward = (data[f"{rig}/branches.json"] for rig in RIGS)
    require(guard.keys() == forward.keys(), "branch names differ between rigs")
    links, losses = set(), set()
    for key, g in guard.items():
        f = forward[key]
        src, group, end = g["source"], g["group"], frame(g["end"])
        require(src in sources and f["source"] == src and f["group"] == group and frame(f["end"]) == end, key)
        for row in (g, f):
            root(row["root_cm"], end)
        if group == "Fumble":
            require(src not in losses and end == 21, key)
            losses.add(src)
            move = "Euro_Step" if src == "OB_Euro_Step" else src[3:-2]
            vx, vy, vz = tuning[move]["FumbleExit"]["VelocityMps"]
            sign = 1 if clips[src]["hands"].endswith("l") else -1
            for row in (g, f):
                require(vector(row["spawn_cm"])[2] >= 12 and
                        vector(row["velocity_mps"]) == [sign * vx, -vy, vz], key)
        else:
            dest, resume = g["destination"], frame(g["destination_frame"])
            require(group == "Chain" and dest in sources and dest == f["destination"] and
                    resume == frame(f["destination_frame"]) and 0 < resume < clips[dest]["markers"]["ready"]
                    and (src, dest) not in links, key)
            links.add((src, dest))
    require(losses == sources and len(links) >= 12 and {s for s, _ in links} == sources and
            {d for _, d in links} == sources, "incomplete fumble/chain coverage")
    return len(links), len(losses)


def trio(doc):
    rows = doc["Clips"]
    require(doc["FPS"] == 30 and frame(doc["FirstFrame"]) == 0 and
            doc["Axes"] == ["right", "forward", "up"] and doc["Path"] == "/Game/Hoops/{bind}/TimingV2/{clip}"
            and set(rows) == {"Trio_" + k for k in TRIO}, "Trio header or clip set")
    for key, expected in TRIO.items():
        name = "Trio_" + key
        d = rows[name]
        contact, hold, release, end = expected
        for cue, i in zip(("contact", "hold", "release", "recover"), expected):
            require(frame(d["Markers"][cue]) == i == seconds(d[cue.title()+"S"]), name + " " + cue)
        require(frame(d["EndFrame"]) == seconds(d["DurationS"]) == end and d["Loop"] is (key == "RelocateJog")
                and number(d["BlendInS"]) > 0 and number(d["BlendOutS"]) > 0
                and d["BlendInS"] + d["BlendOutS"] <= end/30, name)
        pair = d.get("Pair")
        if pair is not None:
            require(pair != name and rows[pair]["Pair"] == name and rows[pair]["Markers"]["contact"] == contact == 6, name)
        for foot in "lr":
            last = -1
            planted = set()
            for a, b in d["Plants"][foot]:
                require(last < frame(a) <= frame(b) <= end, name + " plants")
                planted.update(range(a, b+1))
                last = b
            require(planted, name + " missing foot")
            if key in ("ScreenSet", "BoxOut", "BoxPinned"):
                require(planted.issuperset(range(hold, release+1)), name + " hold")
            if key in ("ScreenRoll", "ScreenPop", "ScreenSet"):
                require((contact if key == "ScreenSet" else 0) in planted, name + " seam")
        path = d["RootM"]
        root(path, end)
        require(all(p[2] == 0 for p in path), name + " nonplanar root")
        speeds = [[30*(y-x) for x, y in zip(a, b)] for a, b in zip(path, path[1:])]
        require(all(math.dist(a, b)*30 <= 30.002 for a, b in zip(speeds, speeds[1:])), name + " acceleration")
        if key == "RotateSlide":
            require(path[-1] == [-2.3, 0, 0]
                    and all(math.hypot(*v) <= 3.0001 for v in speeds), name)
        if key == "RelocateJog":
            require(abs(math.hypot(*path[-1])-1.6) < 1e-6, name)
        if key in ("ScreenSet", "HelpStunt"):
            require(path[-1] == [0, 0, 0], name)
    require(rows["Trio_BoxPinned"]["RootM"][8] == rows["Trio_BoxSpinOff"]["RootM"][8], "spin seam")


def validate():
    data = {p: read(SOURCE / p) for p in FILES}
    for label, check, doc in (("DefenderReact", defenders, data["DefenderReact/profiles.json"]),
                              ("StepBack", steps, data), ("Trio", trio, data["Trio/profiles.json"]),
                              ("branches", branches, data)):
        try:
            result = check(doc)
            if check is branches:
                chains, fumbles = result
        except (ValueError, TypeError, KeyError, IndexError, OverflowError, AttributeError) as e:
            raise ValueError(f"{label}: {e}") from e
    print(f"7 files, 8 reactions, 3 visuals, step-back mask 15, {chains} chains, "
          f"{fumbles} fumbles per rig, 15 Trio clips")


def manifest():
    def digest(path):
        return hashlib.sha256(path.read_bytes()).hexdigest()

    return {
        "schema": 1, "provenance": "reconstructed-from-cpp-contracts", "assetParityVerified": False,
        "notes": {
            "Trio": "Game/R6_SPLIT.md supplies all 15 cue sets, slide and jog distances. Other roots, plant spans and blends are estimates. Additional ScreenContact impact variants are outside this set.",
            "DefenderReact": "Visual markers from Game/R6_SPLIT.md and DefenderReactTests.cpp. Both DefReach_Miss roots and end frames from UltimateTracks.inl, using peak as plant. Other reaction curves and recovery markers are estimates.",
            "StepBack": "Reconstructed hop and timing, followed by OB_Three lift and release offsets from JumpShotTracks.inl. Hop distance informed by Game/TICKETS.md RB-042.",
            "branches": "Guard socket from ball_attach_cm minus root_cm at fumble. Forward reach estimated from OB_Three socket ratio. Both use Guard motion, eased fumble tails, spliced chain roots, five-frame resume and ROUND3_TUNING velocities.",
            "assets": "UE bind skeletons, root locks and Swipe notifies unavailable. No verified asset bake."
        },
        "inputs": {str(p.relative_to(ROOT).as_posix()): digest(p) for p in (
            CLIPS, ROOT / "design/DEFENDER_REACT.json", ROOT / "design/ROUND3_TUNING.json",
            ROOT / "design/HANDLE_RISK.json", ROOT / "design/STEP_BACK.json",
            ROOT / "Game/Source/T3Hoops/JumpShotTracks.inl", ROOT / "Game/Source/T3Hoops/UltimateTracks.inl")},
        "files": {p: {"sha256": digest(SOURCE / p), "provenance": "reconstructed-from-cpp-contracts"} for p in FILES}
    }


def stage(parent, expected):
    target = parent / "TimingV2"
    parent.mkdir(parents=True, exist_ok=True)
    require(target.resolve() == parent.resolve() / "TimingV2" and
            not SOURCE.resolve().is_relative_to(target.resolve()) and
            not target.resolve().is_relative_to((ROOT / "ArtSource").resolve()), f"unsafe destination {target}")
    with tempfile.TemporaryDirectory(dir=parent) as temp:
        pending = Path(temp) / "new"
        for rel in (*FILES, "manifest.json"):
            out = pending / rel
            out.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(SOURCE / rel, out)
            if rel in FILES:
                require(hashlib.sha256(out.read_bytes()).hexdigest() == expected["files"][rel]["sha256"], rel)
        require(read(pending / "manifest.json") == expected, "manifest changed during staging")
        old = Path(temp) / "previous"
        if target.exists():
            target.rename(old)
        try:
            pending.rename(target)
        except OSError:
            if old.exists():
                old.rename(target)
            raise
    print(f"Staged reconstructed timing at {target}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    actions = parser.add_mutually_exclusive_group()
    actions.add_argument("--check", action="store_true", help="check schemas and hashes without writing")
    actions.add_argument("--write-manifest", action="store_true", help="refresh source hashes after reviewed edits")
    actions.add_argument("--stage-dir", type=Path, default=ROOT / "build/data",
                         help="data directory whose TimingV2 subtree will be replaced")
    args = parser.parse_args()
    try:
        validate()
        expected = manifest()
        if args.write_manifest:
            MANIFEST.write_bytes((json.dumps(expected, indent=2) + "\n").encode())
        else:
            saved = read(MANIFEST)
            for group in ("files", "inputs"):
                for name, entry in expected[group].items():
                    require(saved.get(group, {}).get(name) == entry,
                            f"{name} differs from {MANIFEST}, review changes before --write-manifest")
            require(saved == expected, f"{MANIFEST} stale or modified, review changes before --write-manifest")
            if not args.check:
                stage(args.stage_dir, expected)
        print("Verified reconstructed timing hashes. UE asset parity unverified.")
    except (OSError, ValueError, AttributeError) as e:
        parser.exit(1, f"TimingV2: {e}\n")


if __name__ == "__main__":
    main()
