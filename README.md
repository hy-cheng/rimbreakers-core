# RIMBREAKERS Core

A standalone C++20 engine for seeded 3v3 basketball. Simulate a game with six CPU players, inspect a possession at 60 Hz, or backtest an AI change over the same schedule. Live and Circuit use the same match and AI code.

[Architecture](docs/architecture.md) | [AI lab](docs/simulation.md) | [Plugins](docs/plugins.md) | [Tests](docs/testing.md) | [Gameplay data](design/README.md) | [Contribute](CONTRIBUTING.md)

![Offline court inspector showing six players, score, possession, coordinates and timeline](docs/inspector.png)

*Frost vs Phantoms, seed 119, tick 13049. The offline developer view plays recorded coordinates. The production 3D client lives in a separate repository.*

## Quick start

Clone the `staging` branch of `hy-cheng/rimbreakers-core` and work from its root. Only this repository is required. Use Git, CMake 3.20+, Python 3.10+ with its standard library and a C++20 compiler. No Unreal installation, private artwork, renderer or Python packages are required.

**Linux** with GCC and GNU Make. The shell commands below use `python3`.

**Windows** with Visual Studio 2022 or Build Tools. Install **Desktop development with C++**, MSVC v143, the Windows SDK and C++ CMake tools for Windows. Open Developer PowerShell or the x64 Native Tools Command Prompt. Verify `cmake --version` and `python --version` there. If CMake is missing, add the VS installation's `Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin` to the current PATH or install standalone CMake. Use `python` or `py -3` in place of `python3` below.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure --no-tests=error
python3 -m sim run --engine native --home Voltage --away Riptide --seed 119 --trace --out build/game
python3 -m sim inspect build/game --html build/court.html
```

Open `build/court.html` directly. Press Space to play or pause, step with the arrow keys, change speed or scrub to a tick. Click a player to follow their movements. See `build/game/games.csv` for results and `box.csv` for player lines. Use new output paths on subsequent runs.

Example from Linux with GCC 15, native Release, seed 119. Results can differ by compiler or backend.

```csv
game,seed,home,away,home_pts,away_pts,home_poss,away_poss,opening,ot,seconds,ticks
1,119,Voltage,Riptide,19,16,16,17,Riptide,0,300,18051
```

## Change one decision

A small difference in pass selection can change every subsequent possession. Reuse the lineup and seed, compare events, then locate the first differing frame. A single game demonstrates the workflow. Use mirrored fixtures across seeds before drawing balance conclusions.

```sh
python3 -m sim run --schedule build/game --set shot.minThreeP=0.60 --trace --out build/trial
python3 -m sim inspect build/game --against build/trial
python3 -m sim compare build/game build/trial --out build/deltas
```

```mermaid
flowchart LR
  D[Core configuration and roster] --> H[Data host]
  H --> M[FMatch at 60 Hz]
  M <--> A[Offense, defense and set plays]
  M --> R[Events, box score and trace]
  R --> I[Offline court inspector]
  R --> B[Paired backtests]
  M --> W[WASM bridge]
  W --> L[Live]
  W --> C[Circuit]
```

## Where to start

- Follow [a possession through the engine](docs/architecture.md) or [run a league schedule](docs/simulation.md).
- Run a focused check with `ctest --test-dir build -C Release -R rules.launch --output-on-failure --no-tests=error`. See [testing](docs/testing.md) for the test-free build and diagnostic cases.
- `first_step` is a small example using production movement rules. `core_match` runs the full simulation through the Python CLI.
- Run `python3 check-repos.py` to verify the checkout. Workspace setup (local `private-docs/REPOSITORIES.md`) applies to optional products.

This repository is private. No open-source license has been selected. See third-party records (local `private-docs/THIRD_PARTY.md`) and publication review (local `private-docs/publication.md`).
