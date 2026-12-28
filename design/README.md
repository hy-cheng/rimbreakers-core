# Design and gameplay inputs

The [3v3 engine](../docs/architecture.md) consumes these versioned inputs. Source and regression fixtures define current behavior when earlier documents disagree.

| Change | Authoritative files |
| --- | --- |
| Decision cadence, help, spacing, passing, shooting | [AI tuning](AI_TUNING.json), [validation](../Game/Source/T3Hoops/PolicyValidation.h) |
| Sample league slots, stamina, ratings, bodies and playing styles | [Teams](../examples/roster/teams.json) and [players](../examples/roster/players.json), joined by jersey. Live and Circuit own their rosters. |
| Attribute curves and physical mismatches | `Hidden` on each [player](../examples/roster/players.json), [rating notes](HIDDEN_RATINGS.md) |
| Timing and abilities | [Movement](ROUND3_TUNING.json), [charge](CHARGE.json), [spin](SPIN_GESTURE.json), [risk](HANDLE_RISK.json), [reactions](DEFENDER_REACT.json), [step-back](STEP_BACK.json), [timing manifest](../sim/timing_data/manifest.json) |

After editing ratings, run `python tests/roster.py`. For timing changes follow [data validation](../docs/testing.md). Team colors, fonts, portraits and other product presentation remain with the consuming clients.

## Design history

[Early duo design](GDD.md), [3v3 feasibility](3V3_FEASIBILITY.md), [screens](SCREENS.md), [AI feature inventory](AI_FEATURE_INVENTORY.md) and [spacing audit](AI_SPACING_AUDIT.md) explain earlier goals and tradeoffs. The art bible (`private-docs/ART_BIBLE.md`) and character inventory (`private-docs/CHARACTER_ART_INVENTORY.md`) are private studio references. Treat other design proposals, historical benchmarks, asset locations and operations here as context. Start new work from the [Core quick start](../README.md).
