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

For a single C++ case, run `build/gameplay_tests Core.Downcourt` from the repository root. On Visual Studio builds use `build\Release\gameplay_tests.exe Core.Downcourt`. Passing no names runs all compiled diagnostic cases. The CI selection is explicit in [CMake](../CMakeLists.txt) and a missing name fails.

To compile the larger historical gameplay collection, configure with `-DEXTENDED_FIXTURES=ON` and rebuild. Invoke individual case names from the corresponding `*Tests.cpp`. These are diagnostic scenarios outside the default CI selection. Reconfigure with `-DEXTENDED_FIXTURES=OFF` to return to the small build.

## Known diagnostic differences

The broader diagnostic run reports historical expectations that fail against the current host. These cover help possessions and visible runs, screen pressure, contacts and human calls, pass tips and errors, strip, block, collision and rebound scenarios. Reproduce with `build/gameplay_tests` and inspect each failing label. Resolve whether the fixture, host or gameplay is wrong before promoting those expectations. No gameplay changes were made to force them green.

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
