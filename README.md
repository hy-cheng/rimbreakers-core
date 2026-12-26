# RIMBREAKERS Core

[![Core checks](https://github.com/hy-cheng/rimbreakers-core/actions/workflows/core.yml/badge.svg)](https://github.com/hy-cheng/rimbreakers-core/actions/workflows/core.yml)

The C++ basketball simulation behind **Live** and **Circuit**. Six players share a court, read defensive pressure and decide when to drive, screen, pass or finish. Core owns those decisions and their consequences. Each product controls how the game is presented.

[Watch Live](https://rimbreakers.com/live) ? [Architecture](docs/architecture.md) ? [Testing](docs/testing.md) ? [Contributing](CONTRIBUTING.md)

## Simulate and backtest 3v3 AI

On Linux, run these commands from a Core checkout with Python 3.10+, GNU Make and a C++20 compiler. The first run builds the game. The [simulation guide](docs/simulation.md) explains how to match Live with Emscripten, use custom lineups and trace a changed decision.

```sh
python3 -m sim list
python3 -m sim run --seed 119 --out build/example
python3 -m sim run --schedule build/example --set shot.minThreeP=0.60 --out build/experiment
python3 -m sim compare build/example build/experiment
```

## Run a rule in isolation

How much Turbo should a player spend in the first second of a sprint? The [example](examples/first_step.cpp) uses the same [launch curve](Game/Source/T3Hoops/FirstStep.h) as gameplay. Build it with CMake 3.20+, a C++20 compiler and Python 3.10+.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure --no-tests=error
```

Run `./build/first_step` with a single-configuration generator or `.\build\Release\first_step.exe` with Visual Studio. The boost stays at full strength for 350 ms and fades over the next 350 ms. The first second costs **1.13125 seconds** of steady sprint fuel. Splitting the same second into shorter updates should give the same result.

For a data-only check, run `python tests/roster.py`. It uses the standard library.

## Explore the simulation

| Question | Start here |
| --- | --- |
| How does possession change? | [Match state](Game/Source/T3Hoops/Match.h) and [step loop](Game/Source/T3Hoops/Match.cpp) |
| How does a ball handler decide? | [Offense](Game/Source/T3Hoops/Offense.cpp) and [AI handle](Game/Source/T3Hoops/AIHandle.cpp) |
| What happens on contact? | [Contact](Game/Source/T3Hoops/Contact.cpp) and [post play](Game/Source/T3Hoops/PostUp.cpp) |
| Where do player differences come from? | [Abilities](design/ABILITIES_V2.json), [ratings](design/HIDDEN_RATINGS.json) and [hero style](Game/Source/T3Hoops/HeroStyle.cpp) |

## Build scope

This checkout runs portable rules and roster checks without game assets, a browser or Unreal Engine. The included headless host runs full 3v3 games from Core alone. The [studio workspace guide](REPOSITORIES.md) covers the WebAssembly bridge, renderer and product builds. Live and Circuit share the 3v3 simulation and on-court animation. Fastbreak has its own 2v2 codebase.

See [agent assignments](docs/agents.md) for parallel work and [security reporting](SECURITY.md) for private concerns. No open-source license has been granted.
