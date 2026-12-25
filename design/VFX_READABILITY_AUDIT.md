# RIMBREAKERS VFX readability audit

21 December 2026 · Web court renderer · 3v3

**The shout was the hand-up contest drawing. The most frequent player lightning was the stumble halo.** In the playtest build, at least one defender emitted sound waves on 2,179 of 10,800 frames. Player bolts appeared on 2,141 frames. Neither graphic appeared in the matched replay after the change. A separate yellow ribbon around the ball occupied 79.8% of frames before and 2.6% after.

## What the player saw

Line numbers in this inventory refer to the **pre-edit** files under `Web/src/render`. The routine drawing paths have been removed. The ranking considers frequency, contrast, location near faces or the ball, and whether multiple players could show the effect together. Counts here are raw totals over three minutes.

| Rank | Source and trigger | Visual cost and change |
| --- | --- | --- |
| 1 | `2d/moves/basketballMoves.ts` 35–68, 147, 326, 340–353. A defending palm passed the carrier, live pass or passing-lane proximity tests. | **Shout** — the wedge and paired arcs at local (32, −107) pointed toward the shooter and pulsed beside the face. 134 runs, 3,683 player-frames. Removed the cone and waves. The actual defensive hand still rises. |
| 2 | Same file 113–116, 156–157, 434–448. A stun, knockdown, recent seated reaction, locked fumble, beaten defender or matching clip selected stumble. | **Lightning** — paired white bolts at line 437 plus a ring and three rotating stars. 2,588 player-frames, including 2,516 with a stun timer and 72 locked fumble frames. Ordinary caught screens also set stun (`ScreenContact.cpp` 150–161). Removed the whole halo. A confirmed ankle break can still earn one impact caption. |
| 3 | `vfx.ts` 30–88, 115–171, 359–379. Almost any moving ball accumulated 245 ms of history. | Yellow-white crescent on 6,691 ordinary dribble frames. The halo, jagged lightning-like tips at 167–170 and taper also followed shots, passes and loose balls. Only a live non-special dunk now gets up to 120 ms of history. Clear it immediately at the phase boundary. |
| 4 | `basketballMoves.ts` 148–149, 191, 221–226. Planted or stationary defenders, some shot stances and stationary hand-ups. | Shield and chevrons under 3,147 box-out and 762 additional hand-up player-frames. Removed both paths, including the double cue under the shout. |
| 5 | Same file 21–22, 88–105, 158, 210–220, 265–276. A nearby stationary teammate could qualify after 180 ms and carry an arrow for up to 1.1 s on exit. Roll clips also qualified. | 21 inferred runs with no explicit brace. The angled **SCREEN!** plate appeared for 699 player-frames and the roll arrow for 526. Replaced both with a short, faint floor bracket for a confirmed brace only. |
| 6 | `vfx.ts` 222–225, 313–356 and `drawOverlays`. Any score, new banner or hot transition could trigger a caption and edge lines. A generic blocked flag could represent a failed plant or missed catch. | A 1.25 s starburst, 30 edge streaks and occasional impact flash competed with the play. Ordinary twos, heat and raw banners no longer qualify. One 650 ms caption slot remains for outcomes. |
| 7 | `basketballMoves.ts` 120–137, 153–157, 227–254, 355–419. Cross age, cut during a layup, back-to-rim stance, release, jump pass, pump or matching clip. | The zigzag at 370–372 fired for 90 crossover frames. Eurostep added a small bolt at 393 for three frames. The back-facing post bolt at 397–398 did not fire in this sample. Removed these, spin arrows, skid clouds, retreat streaks, layup sweeps, pump arcs and jump-pass swooshes. |
| 8 | Same file 145–146, 420–433. Reach or swipe and defensive air time were enough. | Three poke trails on 24 frames and a block arc on 114 frames across 11 jumps. Only one credited block. Removed attempt graphics. |
| 9 | `vfx.ts` 243–248, 382–383, 394–456. Rim contact, dribble contact and foot plants. | Removed missed-shot stars, retained spin and squash. Bounce marks now peak at 20% opacity. Strong plants only, smaller dust at 24% maximum opacity for 150 ms instead of 340 ms. |

**Other layers checked.** `cartoonRig.ts` 213–226 sets dizzy during a stun and roar during a dunk. `2d/cast.ts` 66–85 forwards the expression to the head art. The open mouth in `triggerHifiHome.ts` 169, `triggerHifiAway.ts` 204 and `valHead.ts` 266 is part of the face. There is no call-for-pass speaker in these paths. The tiny bolt at `triggerHifiAway.ts` 196 is a character marking. `2d/body.ts` 200 and 250 use the bolt style for kit selection. Val's wrist streak and small release glint at `cartoonRig.ts` 708–730, shadows and role decals at 655–660, the local turbo arc at `archetypeDisc.ts` 57–95 and the separate human HUD notice at `hud.ts` 63–85 remain unchanged. The ball shadow, occlusion outline, rim response and net motion still help track possession.

## Matched replay

Node 24.11.1 loaded the compiled `rimbreakers_sim.mjs` and `rimbreakers_sim.wasm` through the actual WASM client. Force AI, side 0, team size 3, 60 seconds, seeds **17, 42 and 2026**, 3,600 fixed 1/60 s ticks each. Both passes used the same frozen sim pair and input. The original WASM SHA-256 was `9293B3872E04F4A24FE641113B0F9C72D8F5B284AB192BCE489441688C4FDE50`. Scores at 60 seconds matched at 2–3, 2–5 and 4–4.

The harness ran the real camera, pose preparation, classifier, both move and special layers, VfxManager updates and ball ribbon callback. A recording canvas counted nonzero-alpha paint calls. Bursts and speed lines used the manager's live queue and draw threshold. This measures paint eligibility, without testing occlusion or browser pixels. One trigger means entry into a continuous run for that player or effect. Multiple passes on a frame count once. An effect disappearing and returning during one play can start another run.

**Each cell gives starts / frames per minute.** Player rows count player-frames, so simultaneous players add up. The classifier also drives the rig. The paint column counts the union of the move floor and front passes. A zero means no observed run in this replay.

| Move | Classified before → after | Painted before → after |
| --- | ---: | ---: |
| crossover | 0.67 / 30 → 0.67 / 30 | 0.67 / 30 → 0 / 0 |
| spin | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 |
| stepback | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 |
| fadeaway | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 |
| eurostep | 0.33 / 1 → 0.33 / 1 | 0.33 / 1 → 0 / 0 |
| layup | 2 / 134.67 → 2 / 134.67 | 2 / 134.67 → 0 / 0 |
| dunk | 1.67 / 103 → 1.67 / 103 | 1.67 / 103 → 1.67 / 49.67 |
| alleyoop | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 |
| postup | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 |
| screen | 7 / 408.33 → 0 / 0 | 7 / 408.33 → 0 / 0 |
| boxout | 36.67 / 1049 → 36.67 / 1049 | 36.67 / 1049 → 0 / 0 |
| handup | 44.67 / 1227.67 → 44.67 / 1227.67 | 44.67 / 1227.67 → 0 / 0 |
| block | 3.67 / 38 → 3.67 / 38 | 3.67 / 38 → 0 / 0 |
| poke | 1 / 8 → 1 / 8 | 1 / 8 → 0 / 0 |
| jumppass | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 |
| pumpfake | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 |
| stumble | 21.33 / 862.67 → 21.33 / 862.67 | 21.33 / 862.67 → 0 / 0 |

The rotating floor diamonds on dunks and alley-oops (old lines 255–263) were removed. The lob guide and rim contact crown (280–318) still follow the active owner. All five dunk approaches retained their rim hit drawings. The resulting four made dunks and one block are counted separately below.

| Effect | Before | After |
| --- | ---: | ---: |
| Player bolts | 22 / 893.67 | 0 / 0 |
| Any player bolt on court | 13.67 / 713.67 | 0 / 0 |
| Any hand-up cone on court | 23.67 / 726.33 | 0 / 0 |
| Hand-up with added shield | 5.67 / 254 | 0 / 0 |
| SCREEN! plate | 5.33 / 233 | 0 / 0 |
| Roll arrow | 4 / 175.33 | 0 / 0 |
| Screen without a set pose | 7 / 408.33 | 0 / 0 |
| Yellow ball ribbon, all phases | 32 / 2874.33 | 2.33 / 95.33 |
| Dribble crescent | 28.67 / 2230.33 | 0 / 0 |
| Pass ribbon | 12.33 / 238 | 0 / 0 |
| Shot ribbon | 2.67 / 111.67 | 0 / 0 |
| Loose ball ribbon | 2.67 / 45.33 | 0 / 0 |
| Dunk ribbon | 1.67 / 103 | 2.33 / 95.33 |
| Comic burst | 3.33 / 246.67 | 2.67 / 101.33 |
| Speed lines | 3.33 / 83.33 | 2.33 / 53.33 |
| Impact flash | 1.67 / 11.67 | 1.67 / 11.67 |
| Rim miss sparks | 1 / 14 | 0 / 0 |
| Bounce contact mark | 53.33 / 586.67 | 53.33 / 586.67 |
| Dust particles | 538.67 / 11290.67 | 29 / 261 |
| Home behind | 0 / 0 | 0 / 0 |
| Home front | 0 / 0 | 0 / 0 |
| Away behind | 0 / 0 | 0 / 0 |
| Away front | 0 / 0 | 0 / 0 |

The any-player rows count unique court frames. Dust counts individual emissions and particle-frames. Total ribbon runs can span phase changes. The shorter ribbon now breaks when the dunk ball barely moves. Across 10,800 frames, **any move drawing, yellow ribbon, comic burst or speed lines** appeared on 9,820 → 604 frames (90.9% → 5.6%). This union excludes ordinary ball contact, role decals and dust.

The original ten captions were four POSTERIZED!, two SPLASH!, one REJECTED! and three BUCKET! calls. The new eight were four SLAM!, two SPLASH!, one REJECTED! and one STEAL! for an interception. The bridge does not expose a poster flag. A dunk alone no longer claims a poster. Speed lines now accompany made dunks, made threes, regulation buzzer makes and credited blocks. Flash is limited to dunks and blocks. A new exact ANKLE BREAK or a credited steal in Carry can get one caption without edge lines. `Match.cpp` 359–369 lists STEAL, RUSH STEAL, SWIPE and INTERCEPT. A tip, ordinary fumble, BEATEN or blocked flag alone does not qualify.

## Special execution and stale state

There were no banners or active special layers in the three short matches. To check execution, the same seeds also ran **three full 180-second 3v3 matches** against a second frozen build (`4C56C57F0DAFFE5EC4FFD22B629B4DFC26CFD7BD4AF3C0E352870E9E244A6154`). All six ultimates appeared. The banner string survived its pop timer for 13,930 of 32,400 frames. Special pose strings occupied 6,034 player-frames. The snapshot can keep either after the execution ends.

| Layer or effect | Starts / frames per minute before → after |
| --- | ---: |
| Home behind | 0.78 / 109.11 → 0.78 / 107.33 |
| Home front | 0.56 / 30.78 → 0.22 / 20 |
| Away behind | 0.78 / 84.44 → 0.78 / 84.44 |
| Away front | 0.78 / 84.44 → 0.78 / 84.44 |
| Return to Sender | 0.33 / 68.67 → 0.33 / 68.67 |
| OVERLOAD! after the finish | 0.33 / 9 → 0 / 0 |
| Hijack / SNATCHED! | 0.11 / 7.11 → 0.11 / 5.33 |
| Double Take | 0.22 / 40.33 → 0.22 / 40.33 |
| Orbital Three | 0.33 / 56.78 → 0.33 / 56.78 |
| No Fly Zone | 0.11 / 6.33 → 0.11 / 6.33 |
| The Heist | 0.33 / 21.33 → 0.33 / 21.33 |
| All comic captions | 4.56 / 335.33 → 2 / 76 |
| Speed lines | 4.44 / 95.11 → 1.78 / 36.44 |

- **Home** — `homeSpecials.ts` 22–54 and 94–116 previously accepted stale poses or notices and scheduled a second impact. Val's electric wrist wires, target ring and windmill (144–215) now require the live tell or verified finish. Removed OVERLOAD! (217–232, 406–407), which persisted for 81 inbound frames. Mina's warning line, ghost and slash (234–259) require the active rush. Her gold spark and SNATCHED! caption (261–285) were present for 64 frames on a 48-frame counter, including five frames in a chest-pass pose. Now they end at 48. Dani's bank target and flame (287–330) carry only from a confirmed gather into her uninterrupted shot. The double, scoop trail and pivot arrow (332–375) need her own tell or ultimate dunk.
- **Away** — `awaySpecials.ts` 30–79 previously accepted a matching notice or a named pose alone. A pop increase restarted the animation. Now the recoil ghosts and foot arc (116–141) require the carrying shooter, Roofline lightning wings (179–200, bolts at 194–197) require defensive air time, and Cut Thread slash and glint (259–277) require an opposing pass. Orbital Three's orbit, sparkles and rainbow trail (143–177) require Camille's tell or ultimate shot. The honeycomb, hands and ball echoes (202–256) and The Heist's lightning arrow and chevrons (279–297) require a live defensive stop. The Heist may use an outlet receiver. No away overrun was measured in the full runs.
- **Timing contract** — `Match.cpp` 223 disables RB signatures for 3v3. `Moves.cpp` 66–78 sets the activation pose, title and timer. A 2v2 signature needs its matching skill state and action window. Skywire has its own sky flag. A defensive counter already has possession and holds pop at 1.17 until play resumes (`Moves.cpp` 588–604 and `Match.cpp` 1462–1497). The bridge lacks StopLeft and PoseTime. These timing checks depend on the current sim constants. Offensive flight can legitimately outlast pop. The last banner never triggers a standalone burst.

## Cross-checks and implementation

The shared WASM was rebuilt during the audit. The two additional 60-second comparisons below used the same seeds and isolated before/after pairs. Each number is a **raw frame count across three games**. The new bridge directly exports Screen_Set from `ScreenUse::Planted` (`Web/wasm/bridge.cpp` 503–509 and `Contact.cpp` 19–27).

| Frozen WASM prefix | Hand-up waves | Player bolts | Screen frames without brace | Confirmed screen bracket after | Comic captions, starts |
| --- | ---: | ---: | ---: | ---: | ---: |
| 4C56C57F0DAF | 2,908 → 0 | 674 → 0 | 262 → 0 | 355 | 10 → 5 |
| E01BB4046D98 | 1,585 → 0 | 499 → 0 | 341 → 0 | 298 | 10 → 4 |

The last pair retained all 927 confirmed screen pose frames across 16 sets. Only the first 300 ms can show a bracket, fading from 28% opacity. No proximity guess, roll, plain standing pose or shooting passive can trigger it. On the older bridge a missing pose leaves the indicator off.

Current gates live in `basketballMoves.ts` 33–43, 98–102, 155–156, 181–195 and 239–248, `homeSpecials.ts` 22–40 and 73–91, `awaySpecials.ts` 29–69 and `vfx.ts` 259–321. The 84 controlled snapshot checks covered active and stale states, shot interruption, ordinary moves, planted screens, invalid screen poses, outcome captions and repeat updates. A separate 180-second 2v2 seed 17 smoke test exercised Return to Sender and No Fly Zone. The 2v2 signature cases used controlled inputs. `npx tsc --noEmit` passed in Web with zero errors. No test harness was added to the repository.
