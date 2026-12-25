# Inside a possession

A host supplies a roster, tuning, seed and commands. The simulation advances the match. Live and Circuit consume the resulting state through the WebAssembly bridge and share the same on-court renderer.

```mermaid
flowchart LR
    data[League data and tuning] --> match
    input[Player input] --> match[Match step]
    match --> ai[AI reads the court]
    ai --> match
    match --> state[Possession and player state]
    state --> bridge[WebAssembly bridge]
    bridge --> court[On-court renderer]
    court --> live[Live]
    court --> circuit[Circuit]
```

## Trace one decision

1. Start in [FMatch](../Game/Source/T3Hoops/Match.h). Follow the play state, ball owner, team and clocks. A called set describes intent. A change of possession or a catch establishes what happened.
2. Follow [FMatch::Step](../Game/Source/T3Hoops/Match.cpp) for one tick. Reproduce the same commands and time step. The Web league host advances at 60 Hz. A rendered frame can span several simulation ticks.
3. For a handler holding the ball, inspect [offensive decisions](../Game/Source/T3Hoops/Offense.cpp) and [handler logic](../Game/Source/T3Hoops/AIHandle.cpp). Check the defender, available outlets and remaining time before attributing a pass to a broken play.
4. For a backdown, compare the [post timing constants](../Game/Source/T3Hoops/PostUp.h) with [post resolution](../Game/Source/T3Hoops/PostUp.cpp). Sample the positions before impact, at impact and after recovery. Compare a single defender with help arriving from the wing.
5. If possession and coordinates are continuous but the ball appears to jump, compare the host snapshot with the drawn position at the same tick. Keep a rendering correction in the renderer.

## Data ownership

[League lineups](../design/LEAGUE_TEAMS.json) identify players. [Abilities](../design/ABILITIES_V2.json) provide base attributes. [Hidden ratings](../design/HIDDEN_RATINGS.json) feed the [compiled lookup](../Game/Source/T3Hoops/HiddenRatings.inl). Regenerate the table through the Live workspace's `scripts/hidden-ratings.mjs` when its inputs change. Review the generated diff alongside the inputs.

The [workspace map](../REPOSITORIES.md) identifies the host, renderer and products. Preserve the Core, Live and renderer revisions together when recording a replay. Pair the JavaScript loader and WASM from the same build.
