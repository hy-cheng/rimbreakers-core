# 3v3 AI lab

From the [configured Core checkout](../README.md), run a seeded game, change one policy field for both teams, and find where the two games first differ.

```sh
python3 -m sim list
python3 -m sim run --seed 119 --trace --out build/base
python3 -m sim run --schedule build/base --set shot.minThreeP=0.60 --trace --out build/trial
python3 -m sim compare build/base build/trial --out build/deltas
python3 -m sim inspect build/base --poss 1 --against build/trial
```

Each output path must be new. Omit `--out` for a timestamped folder under `build/runs`. To read a result later, run `python3 -m sim report build/base`. None of these commands modify checked-in tuning or require Live, a renderer, Unreal Engine, a browser, npm packages or studio artwork.

## Court inspector

Run `python3 -m sim inspect build/base --game 1 --html build/replay.html` and open the file locally. It contains six players and every recorded frame. Space toggles playback, arrow keys step, Home and End jump, and the timeline scrubs. Click a jersey to track a player. Append `#614` to the file URL to jump to tick 614. Compare ball coordinates, shot clock, ownership and routes across a possession. For input or renderer QA use the playable client.

## Build and reproducibility

Use CMake as in the quick start. Linux can also build through GNU Make and GCC if CMake is absent. The first run compiles the native match translation units, and later runs rebuild affected objects. Use `--jobs 2` to reduce CPU load. Each worker launches a fresh process for each game, keeping static engine state isolated.

- **WebAssembly** Use `--engine wasm` for Live comparisons. On Linux with GNU Make, install Emscripten 7.0.5 and Node.js 22 or newer. The tool recognizes `em++` on PATH or a local emsdk installation in `~/.cache/rimbreakers/emsdk-7.0.5`. The executable reads Core files directly through Node. No Web checkout or prebuilt game module is needed.
- **Native** Use `--engine native` for a native CMake build. Native math can change trajectories and game outcomes relative to WebAssembly. Keep the same backend and toolchain throughout an experiment.
- **Auto** On a new schedule, the default uses WebAssembly when both tools are available and native otherwise. Replaying a saved schedule defaults to its recorded backend. Comparison rejects different engine types and different ordered schedules.

To install the optional SDK for one account, with Git, Python and Node already installed, use an empty destination.

```sh
sdk="$HOME/.cache/rimbreakers/emsdk-7.0.5"
git clone --depth 1 --branch 7.0.5 https://github.com/emscripten-core/emsdk.git "$sdk"
"$sdk/emsdk" install 7.0.5
"$sdk/emsdk" activate 7.0.5
```

Games are plain basketball. Add `--cards` to deal the roster's Ultimates, skills and passives. Players come from the sample in `examples/roster`. `--roster DIR` plays another folder with a `players.json` and `teams.json`, such as Live's `Web/roster`, and the run keeps a copy of its players. Games use the production `FMatch` and CPU players at 60 Hz. Default regulation is 300 seconds, with 60-second overtime periods until a winner. Live league settings apply the normal 0.60 s jumper, authored ultimate slow motion, starting stamina by player, the First Step Turbo boost and no Legendary presentation freeze. The shot clock and possession changes come from the game. The final shot can resolve after time expires. Runs predating the saved jersey map use current jersey numbers for display.

## Backtest a change

```sh
python3 -m sim run --league --mirror --seed 119 --seeds 2 --out build/control
# Edit Core AI source or pass an alternative tuning file on the next command.
python3 -m sim run --schedule build/control --out build/candidate
python3 -m sim compare build/control build/candidate --out build/comparison
```

Nine teams produce 36 distinct matchups. Mirroring exchanges sides for the same seed, giving 72 games per seed. Two seeds yield 144 games. For a narrow test use `--home Frost --away Rebels` or `--home val,mina,dani --away camille,amara,soraia`. Both short league IDs and native row IDs work. All six athletes must be distinct.

`--schedule` reuses the original fixtures and engine type with the current code and current policy. Use `--tuning build/control/tuning.json` to hold the baseline policy fixed across source changes. Use repeated `--set` options for existing numeric fields. [Policy validation](../Game/Source/T3Hoops/PolicyValidation.h) applies to every run. A global change affects both teams. Treat team deltas as matchup sensitivity, not a head-to-head win rate between builds. A single seed is useful for debugging. Confirm balance conclusions across multiple seeds and sides.

For historical fixtures, pass `--fixtures schedule.csv`. Supply simulation seeds, with optional regulation seconds. Use double quotes around trios with commas. You can also reuse an exported games.csv. Additional columns are ignored.

```csv
seed,home,away,seconds
119,Voltage,Riptide,300
120,"val,mina,dani","camille,amara,soraia",180
```

## Trace a decision

Use the game number in paired.csv for the exact seed and direction. Replay only that game with `--schedule build/control --game 3 --trace`. The new single-game run is numbered 1. A trace for an old binary must be captured before changing it, or reproduced at that revision with its recorded inputs.

- `python3 -m sim inspect build/base --game 1 --poss 3` prints a box score and possession events. Leave out `--poss` for the whole game.
- Add `--against build/trial` to compare the complete 60 Hz traces and print the first differing tick and fields. The possession filter only affects the printed log. An observed state difference is a starting point for investigating the cause.
- Trace rows start at tick 0. Player slots 0-2 and 3-5 correspond to each side in lineup order. The rows include ball coordinates, position, route, defensive assignment, plan target and fuel. A target may persist while a different action is being resolved. Enable traces for specific cases to limit storage.

## Saved data

| File | Contents |
| --- | --- |
| run.json, tuning.json | Ordered fixtures, game results, release and scoring events, effective policy, Git revision, changed paths, and fingerprints of the engine, tuning and other inputs |
| games.csv | Seed, side, points, possessions, opening team, overtime count and final tick |
| box.csv | One row per player per game with the engine's 12 box-score counters |
| players.csv, teams.csv | Totals and rates, including shot mix, effective field goal percentage, assists, turnovers and contested releases |
| events.csv | Native possession starts, graded shot releases with defender, gap, timing and make chance, plus scoring plays |
| trace-NNNN.csv | Optional full-rate court states for one fixture |
| paired.csv | Both scores, signed home margin change, winner flip and first differing recorded event tick |
| team_deltas.csv, player_deltas.csv | Candidate minus baseline, with percentage changes expressed in percentage points |

PPP divides total points by all recorded team possession starts. Effective FG% is 100 × (makes + 0.5 × made threes) / attempts. Three-point rate is 100 × three-point attempts / field-goal attempts. Empty denominators stay blank. The contested share uses graded releases. Direct dunks and other finishes can score without a graded shot event. Use the box score for official attempt totals. A scoring event belongs to the possession before the inbound reset.

Use a clean commit when publishing a benchmark. The recorded list of local changes does not archive uncommitted source. Inspect the actual CSV and input hashes when comparing results. The tool runs hypothetical matchups, and does not download historical game records.

## Maintaining the host

The compatibility headers, timing tables, loader and source manifest originate from Live revision `9e7dac940f6239ab5291c6f7667236bd167722d1`. The [timing manifest](../sim/timing_data/manifest.json) identifies reconstructed animation timings. The build generates the data reader from Core's own HoopsData.h. Update [the source list](../sim/sources.json) when adding match translation units. Check the six player boxes and scoring ticks against the equivalent Live build after a bridge or timing change. Run `python3 tests/simulation.py -v` for the headless integration suite and `python3 tests/roster.py` for league data checks.
