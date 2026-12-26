# P2-02 · 3v3 spacing audit

**Keep open for a specific called-screen pop defect.** The seed 119 midcourt group dispersed in 0.53 s with a wing already wide. No sustained general pathfinding failure surfaced. A separate, reproducible fallback sends a shooter into the drive lane when a teammate occupies the requested wing.

## What the captures establish

- **Boardwalk, 2:56.** In AI seed 119, ticks 255–286 had four players within 2 m of the carrier near midcourt (|carrier x| ≤ 2 m). At tick 260 the carrier was at (−0.15, −1.28), the approaching screener at (−0.74, −1.44), two defenders at (−1.84, −0.41) and (−1.55, −0.44), and the other outlet at (−4.16, 5.51). The ball was in flight by tick 290. Neither scripted human run reproduced that four-player group at 2:56.
- **Retro Gym, 2:50.** The capture shows a fresh 18-second clock. At tick 610 the scripted runs were in loose-ball play after a dunk attempt, while AI had a controlled carry. The QA board (studio reference `../Web/QA_BOARD.md`) predates this binary and supplies no exact input trace. Neither image establishes a stuck route.

## Frontcourt measurements

Each row pools 119, 404 and 777. Frequencies use every tenth tick. Durations use all 60 Hz ticks, breaking on a change of carrier, trip, phase or freeze. A close run counts any offensive pair below 2 m. “Off-ball” counts only the two receivers. Empty means neither receiver is in the attacking half at |y| ≥ 3.5 m, including corners, using the tuned leak width as a proxy.

| Offense | Samples | Minimum | Close | Off-ball <2 m | Empty wings | Close runs ≥2 s / total | Longest close / excluding picks |
|---|---:|---:|---:|---:|---:|---:|---:|
| AI, both sides | 1,530 | 0.16 m | 458 (29.9%) | 86 | 485 (31.7%) | 3/96 | 2.93 / 1.97 s |
| Human drive | 478 | 0.26 m | 118 (24.7%) | 36 | 235 (49.2%) | 2/24 | 3.20 / 0.95 s |
| Human calls screen | 633 | 0.02 m | 237 (37.4%) | 6 | 238 (37.6%) | 7/34 | 2.75 / 1.05 s |

All 12 long runs included `Approach` or `Set`. Removing those ticks splits the runs. The two off-ball players alone never stayed close longer than 1.42 s. Positions are ground-plane centers, so a small minimum alone doesn't prove a collision. Empty wings can also be deliberate. AI 777 ticks 7832–7987 matched the two cuts in `SetBook.h:90–95` (scissors), with both receivers targeting opposite blocks while the handler waited for a feed.

## Did the lane clear?

A player occupies the lane when projected strictly between the carrier and rim and within 1.5 m laterally. At +1 s, count only uninterrupted live carries with the same handler. A pass, shot or loss before then ends observation. The first two columns test both receivers. The last tests the departing screener after `Set` ends.

| Offense | Clear after team change | Clear after first frontcourt entry, excluding opener | Screener clear after release |
|---|---:|---:|---:|
| AI | 10/16 | 33/38 | 15/20 |
| Human drive | 21/25 | 20/23 | 5/8 |
| Human calls screen | 21/27 | 12/27 | 13/18 |

The called run intentionally waits at entry. Of 22 explicit same-touch releases, 14 remained observable for a second. **7/7 wing pops cleared, 1/4 top pops cleared and 1/3 rolls cleared.** All seven top targets, including short observations, lay 0.34–1.47 m off the drive line at release. The opposite wing offered 3.94–5.70 m lateral clearance in all seven. These are endpoint checks, not proof of an unobstructed route.

**Repro.** Seed 404, tick 961, home carrier (0.90, 0.51), other outlet (4.46, −4.47). Slot 2 released toward (4.10, 0), just 0.34 m off the line. It remained in the lane through tick 1099, including a subsequent automatic pick. Seed 119 tick 7250 and 777 tick 3865 also stayed in-lane for the next second.

## Recommended change

Paths below are under `Game/Source/T3Hoops`. `TrioPlay.cpp:382–426` assigns distinct roles. `Strategy.cpp:576–585` resets stale plans and `Steering.cpp:102–158` cancels invalid picks. However, `Strategy.cpp:615` returns through `FollowCalledPick` before `TeamPlay.cpp:70,342–346` can correct the lane. `AIScreens.cpp:239–244` substitutes the top spot (y = 0 on either side) without checking clearance. Lines 320–326 commit the pop and 215–220 retain its destination for the 1.10 s cut.

Replace only the assignment at **`AIScreens.cpp:243`** inside the occupied-wing condition. Keep the original top fallback if no candidate clears. This mirrors the spacing tests in `AIDriveKick.cpp:133–141` and leaves rolls, screen timing and transition logic unchanged.

```cpp
        {
            Pop = Spot(M, B.SpotsMTop, -Wing);
            const V2 Ball = M.A[M.Owner].P;
            auto Clear = & (studio reference `V2 At`) {
                return Gap(At, Ball) >= B.SpaceM && Gap(At, M.A[J].P) >= B.SpaceM &&
                       LineGap(At, Ball, R.Hoop) >= B.LaneClearM;
            };
            if (!Clear(Pop))
                for (V2 At : {Spot(M, B.SpotsMCorner, Wing), Spot(M, B.SpotsMWing, -Wing),
                              Spot(M, B.SpotsMCorner, -Wing)})
                    if (Clear(At)) { Pop = At; break; }
        }
```

The proposed substitution passed wasm32 Clang syntax checking in memory. No source edit or patched build was made. Extend `AIScreensTests.cpp:78–81` with the occupied-wing case on both ends. Assert a pop clears the lane by ≥1.5 m and both teammates by ≥4.5 m when feasible. Replay the three release cases and check travel across the lane as well as the endpoint.

## Replay recipe

Node 24.11.1, WASM (studio reference `../Web/public/sim/rimbreakers_sim.mjs`) SHA-256 prefix `3e22bb4b4f20f377` for the binary. Nine regulation games via `_sim_start(0, seed, 180, forceAI, 3)` and 1/60 s steps. Logged all six (x, y) in memory, checking WASM route and target fields using wasm32 structure offsets against snapshot positions, team, owner and live time. Frontcourt means advancing, unfrozen `Carry` time with the carrier across center. Human rows use home offense only. Defense was idle. Hold turbo + right, shoot at x ≥ 7.5 m, trip age >6.5 s or shot clock <2 s, release after 24 ticks. In the called variant tap B once at x ≥ 0 per carry and stand for 96 ticks before resuming. No arena parameter exists in the bridge.
