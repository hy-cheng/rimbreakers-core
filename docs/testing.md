# Verification guide

Run the [quick start](../README.md#run-a-rule-in-isolation) from a clean checkout. CI repeats it on Windows and Linux. The C++ executable includes the production headers directly. Checks remain active in Release mode.

| CTest case | Contract |
| --- | --- |
| rules.launch | Rearm and speed boundaries, launch curve and integrated fuel cost |
| rules.aim | Carry direction selection and stability near a boundary |
| rules.height | Tier thresholds and representative height round trip |
| rules.layup | Base, reverse, hang, scoop and contact choices |
| data.roster | Three players per lineup, unique identities and agreement between ratings and the native table |

To isolate a failure, run `ctest --test-dir build -C Release -R rules.launch --output-on-failure --no-tests=error`. Rebuild after editing a header. The [roster test](../tests/roster.py) also runs directly with Python. It checks that court height is positive. Its exact value comes from the host.

## When the portable checks are insufficient

- **Match logic and AI** — Extend the relevant Unreal automation test beside the implementation in [T3Hoops](../Game/Source/T3Hoops/). Run the matching host tests and a deterministic 3v3 replay. CMake does not run Unreal automation.
- **Data or bridge** — Regenerate derived files in the [studio workspace](../REPOSITORIES.md), build the WASM pair, run replay checks and rebuild the consuming product. A passing source check cannot certify a stale binary.
- **Visual discrepancies** — Capture the same tick through the playable renderer. Compare input, owner, action and ball coordinates before evaluating the pixels. Follow the studio review rules in [AGENTS.md](../AGENTS.md).

## Regression evidence

Record revisions, seed, teams, starting state, input sequence and the first divergent tick. State the expected invariant before changing a fixture. Demonstrate the failure on the previous revision and a pass on the candidate. If a seed stops exercising the behavior, retain equivalent coverage and explain the replacement. A different final score alone tells very little about a possession.
