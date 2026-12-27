# Match plugins

Core plays clean 3v3 basketball. Team gimmicks, odd player habits, court conditions and Ultimates are plugins. Core owns the [interface](../Game/Source/T3Hoops/MatchPlugin.h) and one [example](../examples/roster/roster.h). Each product keeps its own in its own repository, so campaign content cannot reach another mode.

```cpp
#include "host.h"

// Shoots from anywhere, and never throws the ball away.
struct Gunner : FMatchPlugin {
    void Read(FMatch& view, int i) override { view.T.Shot.MinThreeP = .20f; }
    void Plan(const FMatch& view, int i, FIntent& plan) override { plan.Edge.Pass = false; }
};
struct Mud : FMatchPlugin {
    void Begin(FMatch& m) override { m.T.SprintCost *= 1.2f; }
};

match.Start(...);                                              // clears the previous match's plugins
match.Attach(std::make_unique<Mud>());                         // the court, all six
match.Attach(std::make_unique<Gunner>(), match.TeamMask(1));   // a team
match.Attach(std::make_unique<Gunner>(), 1 << 4);              // one player
```

| Hook | Runs | Use it for |
| --- | --- | --- |
| Begin | Once, on attach | Ratings, court rules, dealing cards |
| Tick | Each live step, before anyone acts | Court conditions, streaks, anything on a timer |
| Read | Before a CPU seat decides, on a private copy of the delayed court | How a player or team thinks. Edit tuning or beliefs and the normal AI plays from them |
| Plan | After a CPU seat decides | Overriding the choice itself |
| Ultimate | When a custom Ultimate tries to fire | What it does |

Prefer Read to Plan. The regular AI still weighs its options, so the result looks like basketball. Plan output still goes through the usual movement and legality checks.

Tick skips inbounds, pauses and dead balls. Read and Plan run for the seats in the mask, up to 20 times a second, and never for a player under human control. Several plugins on one seat run in the order they were attached. The team's set play and defensive matchups are chosen once for both sides before Read, so steer those through Begin, Tick or Plan.

## Cards and the example roster

A card is a player's Ultimate plus their regular skill and passive. Core knows how each mechanic works but deals nobody one. A player without a card simply plays basketball, and the AI never aims, passes, positions or defends around an Ultimate that was not dealt.

[examples/roster](../examples/roster/roster.h) deals the cards. The `players.json` and `teams.json` beside it are a frozen sample that Core tests with. They do not ship. Live and Circuit each own a `roster/` folder with the same two files and balance their players there.

```cpp
#include "roster/roster.h"

RimBridge::InitDataTables("design/AI_TUNING.json", "roster/players.json"); // ratings, styles, bodies
RimRoster::Load("roster/players.json");                                    // cards

match.Start(...);
RimRoster::Deal(match);                               // everyone gets their own card
RimRoster::Deal(match, 1 << 3);                       // or only one player does
RimRoster::GrantUltimate(match, 0, "tala_dizon");     // or hand someone else's Ultimate to a slot
RimRoster::Equip(match, 0, &card, setup);              // assembled card and optional shot track
RimRoster::Equip(match, 0, nullptr);                   // lock the slot and clear the track
```

| To change | Edit |
| --- | --- |
| How good a player is, including ratings the UI never shows | `Finish` and the rest, and `Hidden`, on their row in `players.json` |
| How a player likes to play | `Style` on the same row |
| Their body, strong hand and LT moves | `ForwardRig`, `LeftHanded`, `SigX`, `SigA`, `SigB` and `SigY` on the same row |
| An Ultimate's numbers, or who owns it | The `Ultimate` fields on the same row |
| Who can start an Ultimate and from where | `UltimateActivation` on the card |
| Which skill and passive a player has | `SignatureClip` on the same row |
| Who plays when Start gets no lineup | The first six rows |
| Teams and starting stamina | `teams.json` |

In the simulator, `python3 -m sim run --roster DIR` plays any folder with those two files, for example `--roster Web/roster` for Live. Add `--cards` to deal its cards too. To try a change without touching a roster, copy the folder and pass the copy.

### Ultimate activation

Author one `UltimateActivation` object per built-in card. For example, this shot requires the ball on offense, inside the arc and between 2.5 and 8 metres from the attacking hoop.

```json
{
  "UltimateActivation": {
    "Possession": "Offense",
    "Role": "Ballhandler",
    "Zone": "InsideArc",
    "MinM": 2.5,
    "MaxM": 8
  }
}
```

| Field | Values and defaults |
| --- | --- |
| `Possession` | Required. `Offense`, `Defense` or `Either`. |
| `Role` | `Any` by default, `Ballhandler` during a carry, or `OffBall`. |
| `Basket` | `Attacking` follows the team in possession. `Own` is the basket the actor defends. `Opponent` is the one they score on. |
| `Zone` | `Anywhere` by default. `Frontcourt` starts past half court toward the selected basket. `Paint` uses the same key as help defense. `InsideArc` includes the line, `StrictInsideArc` excludes it, and `OutsideArc` starts beyond it. Both the circle and the straight corners count. |
| `MinM`, `MaxM` | Inclusive distances from the selected hoop in metres. Both default to zero. A zero maximum is unbounded. |
| `ArcMarginM`, `MaxBeyondM` | For `OutsideArc` only. The first permits that many metres inside the line. The second caps the distance outside it. Zero means no inward margin or no outward cap respectively. |
| `ManualZone` | Defaults to `Inherit`. A different zone on a human scoring press replaces the zone and omits the distance and arc limits. Possession and role still apply. |

For a defensive card limited to the player's own paint, use `{"Possession":"Defense","Basket":"Own","Zone":"Paint"}`. For a scoring card that can start anywhere in the offensive half, use `{"Possession":"Offense","Role":"Ballhandler","Zone":"Frontcourt"}`.

Live and Circuit choose their own donors. Assemble the donor's complete card, apply any variant overrides, and call `RimRoster::Equip` once. It copies the card and borrows its immutable setup track for the match. Ordinary grants and locks clear previous tracks. Unknown donors and malformed rules fail without changing the slot. Migrate older stock rosters by adding explicit rules before loading them. Unassigned seats need no rule.

`UltimateLocationBlock` checks a proposed spot. `UltimateStartBlock` also checks possession and role. Both human and AI commits use `CanFireUltimate`, which checks charge, timing and move feasibility too. A legal start can still need a defender, a receiver, space for a fade or a counter window. A shot setup can start inside the line, step back and score three at release.

For a new plugin effect, set `UltimatePrimary = FMatchPlugin::Custom` on a fresh card, optionally add an activation rule, and equip it in `Begin`. Core offers `Ultimate` on eligible CPU steps or a human press. Return false to wait and keep the charge.

## Rules

- Call Attach after Start, on the live match. Forecast copies carry no plugins, so a prediction never fires a gimmick. Change shared state such as `T` or ratings and the AI forecasts with it automatically.
- Keep replays deterministic. For chance use an `FRandomStream` seeded from `match.Audit.Seed`. Drawing from the match's own streams shifts every later shot.
- Put a plugin's state in its own members, not in globals.
- Keep names, crews and card text in the product. A hook that Core lacks is a Core change. A gimmick is not.
