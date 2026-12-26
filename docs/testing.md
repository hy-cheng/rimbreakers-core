# Gameplay verification

Start with the [Release build](../README.md). The Windows and Linux jobs run CMake and CTest with an empty-suite failure. Rebuild after C++ changes. Use `ctest --test-dir build -C Release -N` to list checks and `-R match.gameplay -V` to see individual scenarios.

| Check | Failure it should catch |
| --- | --- |
| match.seeded | Replay drift, incorrect slot order or score accounting, pass discontinuities, bad schedules and invalid tuning, missing inspector output |
| match.gameplay | Pass interception, help rotations, screens and early entries, jump fuel debit, shot resolution, restart, overtime and completion |
| rules.launch | Wrong boost at 525 ms, wrong cumulative area or cost during taper, update-rate drift |
| rules.aim, rules.height, rules.layup | Input and height boundaries, contested finish selection |
| data.roster, data.ratings, data.timing | Duplicate slots, invalid fields, changed table values, stale timing dependencies |
| repository | Broken local documentation paths, trailing spaces and incorrect source endings |

## Standard gameplay tests

Run `build/gameplay_tests` from the repository root, or `build\Release\gameplay_tests.exe` with Visual Studio. Append a name such as `T3.Trio.PassPressure.Touch` to run one case. With the default configuration, all 32 cases run under `match.gameplay`. The list in [CMake](../CMakeLists.txt) rejects missing names.

For a new fixture, set the six slots, both current and previous positions, and who controls the ball. A manual receiver can collect a pass during flight. An automatic catch uses a different placement check. Stage a planted screen with enough stationary time, and measure defensive reaction from the read that starts it. A late closeout alone does not establish a slow decision.

## Optional diagnostics

Configure with `-DEXTENDED_FIXTURES=ON` and rebuild to investigate additional 3v3 scenarios. The same executable now includes the extra cases. Running without names reports all failures and returns nonzero if any fail. CTest keeps the standard selection. Configure with `-DEXTENDED_FIXTURES=OFF` and rebuild to return to the smaller binary.

The optional collection still contains unresolved expectations about AI decisions, roster composition, motion data and Ultimate timing. Reproduce a case by name and verify its setup against the active rule before treating a failure as a gameplay bug. Retired four-player setups and shared POWER spending scenarios are available in Git history at `f12be0f`.

## Evidence for a change

Keep the seed, six slots, revision, binary and input hashes. Capture the first divergent tick, expected invariant and a failing baseline. The launch check was challenged with a quadratic taper and a shifted cumulative area that preserves both endpoints. The old total-only check accepted both. The midpoint and numerical integral now distinguish them.

Use `python sim/ratings.py` to check the hidden table and `python sim/ratings.py --write` to regenerate it. Run `python sim/stage_timing.py --check` for timing data. Only use `--write-manifest` after reviewing source changes and timing semantics. Keep the [reconstruction limits](../sim/timing_data/manifest.json) visible. For bridge changes, compare the six boxes and scoring ticks with a matching Live build, then verify the separate Circuit link.

## Build options

`cmake -S . -B build/runtime -DBUILD_TESTING=OFF -DCMAKE_BUILD_TYPE=Release` builds the full runtime when followed by `cmake --build build/runtime --config Release --parallel 4`. It still needs Python for the data reader. Add `-DBUILD_SIMULATION=OFF` at configure time for only the C++ example with no Python requirement. For a custom build directory, set `RIMBREAKERS_SIM_BINARY` to the full path of the built `core_match` executable before invoking the CLI. Rebuild manually after changes when using this override.

## Crowded replay labels

Use the Linux native Voltage vs Riptide trace from seed 119 (Core 36a7976).
Step through ticks 7805-7813 and 16840-16940 at desktop and phone widths.
Jersey 21 previously jumped 96 SVG units at tick 7807 while its anchor was
stationary. Watch jersey 12 at tick 16849 on mobile. Check that numbers stay
legible, the ball follows the trace, and seeking directly to either tick puts
all six labels in the same spots as playing through it. Regenerate the HTML
after template changes because each export embeds its own viewer.
