# RIMBREAKERS | 3v3 match production

**Staff the match only.** Keep 2v2 playable. Ship a full-court 3v3 choice from Quick Play and Watch, with six distinct heroes, two live outlets, local controls, CPU fill, rematch and all normal Quick Play courts. The plain court and `-RB3v3Test` remain useful for development. A player must be able to enter and finish the mode in Shipping without flags.

**Broadcast** is the left-to-right sideline camera and the 2v2 default. **Behind the Play** (`BehindPlay`) is the end-on camera and the 3v3 default. Save the preference separately for each format. Behind the Play runs on a rail along the court’s lengthwise centreline. It stays a fixed distance behind the ball handler’s position along that axis. The camera faces straight downcourt toward the attacking basket, with no sideways tracking or yaw during possession. It swings 180° once per confirmed change of possession. The camera does not widen to keep every player in frame. The HUD shows edge indicators for off-screen teammates and opponents.

This supersedes the match scope and camera recommendation in [the feasibility audit](3V3_FEASIBILITY.md). Follow [R6 ownership](../Game/R6_SPLIT.md), [the build queue](../Game/PIPELINE.md) and [approved basketball rules](BASKETBALL_FIRST.md). The sizes, target thresholds and tie-breaks below are initial design decisions for verification. None is a claim that a build passed.

## 1. Who to start

**Nine new seats.** Start seven programmers now. Animator 12 already owns all 15 fundamentals takes. Add one motion programmer at the pose handoff and one independent critic on a playable candidate. One row is one assignment. Give each agent its row, numbered contract and the common acceptance rules. All module names in this table expand to exact paths below. “Now” means the agent can commit and test its own module before the playable build lands.

| ID and workstream | Owns | Needs to integrate | Start |
|---|---|---|---|
| U1 · Mode and menus | Quick Play and Watch entry, lineup chooser, travel, rematch | Lead start/travel, U2 seat map, G6 preference | Now |
| U2 · Local controls | Seat map, device routing, directional switching | Lead frozen receiver and switch queries, G6 basis | Now · 448aa88 |
| U3 · Match feedback | Receiver preview, matchup cues, results | Lead strip anchors, U2 selection, HUD cues | Now with synthetic layouts |
| K1 · Skills and passives | Target rules and 32 ability checks | Lead active slots, G4 dispatch, G2 catch | Now |
| K2 · Ultimates | Target binding, relay, counter and area-effect checks | Lead target loops, G4 commit/release | Now |
| M1 · Motion integration | Timing adapter, contact sync, exit blends | Lead pose hook, Animator 12, AI routes | Wait for Lead pose hook, use proxy clips first |
| B1 · Balance and AI gates | Six-game fixture audit, independent scoring, gate report | Lead Scout and AI telemetry | Now against mock logs |
| T1 · Match QA | Cross-module regressions, packaged journeys and release evidence | Lead six-slot start and Scout, then U/K/M/B | Now · 448aa88, packaged checks later |
| R1 · Critic | Independent playtest, scorecard and retest | T1 playable candidate and recordings | Wait for candidate |

### Already staffed. Do not create agents for these rows

These are existing assignments, including their integration points. The entries below are module boundaries for **3v3 changes**. Existing pace-pass edits keep their owners. Hand off a hook to the writer named here. The existing writer adds each call site as the module lands.

| Owner | Existing scope and API | Must demonstrate |
|---|---|---|
| 3v3 Lead | `Match.h/.cpp`, `Roster.cpp`, `InboundMotion.cpp`, `Glass.cpp`, `ThreeTests.cpp`, `HoopsData.cpp` Scout parsing. Owns the six-slot conversion in `Basics.cpp`, `Contact.cpp`, `Defense.cpp`, `AlleyOop.cpp`, `Forecast.cpp` and existing finish loops. Owns `Hoops.h/.cpp` mode plumbing, third strip, rig iteration and performance. | 0–2 vs 3–5, six distinct active turns, two legal inbound outlets. Steal or defensive board changes ID once, retained board never does. No duplicated actors, points, horns or stale marks. Meet §6 frame budget. |
| 3v3 AI | `TrioPlay.h/.cpp`, `TrioPlayTests.cpp`, `Policy.h`, `Strategy.cpp`, `Scouting.h`, `Steering.cpp`, `Offense.cpp`, `ShotSelection.cpp`, `OopPolicy.cpp`, `TeamPlay.cpp`, `Dribble.cpp`, `Behavior.cpp`, [shared AI tuning](AI_TUNING.json), `Game/AI_SCORING.md`. Owns both sides, decisions from delayed views, route publication and six-player telemetry. | See §2 and B1. One screener, one independent spacer, three unique marks, one low helper. Retain one AI writer so defensive tests use the same delayed assignment and switch state as attack. |
| G6 | `CourtCamera.h/.cpp`, `CourtCameraTests.cpp`, camera methods and `CourtView.Load(M.TeamSize)` in the HUD. Lead selects the format. G6 resolves its default via `FCourtCamera::DefaultMode(M.TeamSize)`. | Verify separate preferences for Broadcast and Behind the Play. In Behind the Play, turn 180° once per confirmed change of possession and never on tips, passes or retained boards. Publish handler-or-ball and frontcourt rim visibility against §6. |
| Animator 12 | `ArtSource/Animations/OffenseBasics_v2/TimingV2/Trio/` and its UE clip imports. Publishes the Guard and Forward `Trio_*` clips and `profiles.json`. | Verify the 15 takes on both binds with the foot-lock test and pose evidence in §5. No second author or import pass. |
| G1–G5, pace AI, HUD | Keep BF-01…08. G1 owns timing and inputs, G2 finish eligibility and catches, G3 motor, shots and clocks, G4 `Moves.cpp` action hooks, `SpecialEconomy.cpp` and special dispatch, G5 containment and contact, pace AI the pair policy and HUD the existing bars, banners, clocks and offscreen player indicators. | Pair regressions green. Apply the same public match rules to six. No parallel movement, time, special availability, banner or AI rules in a new module. |

**Single writer rule.** Paths below are relative to `Game/Source/T3Hoops/` unless rooted at `Game/`, `ArtSource/`, `Reviews/` or `design/`. `X.h/.cpp` means both files. Unfamiliar `Trio*` names are proposed new files, not assumed APIs. New owners can write only their listed files. Existing `SeatLobby`, `HeroDraft`, `Watch` and `Results` changes stay in their original owners' hands until explicitly handed over. For this plan the new writers use sidecar modules and the incumbent performs the small call-site edit. No competing changes to those files, common headers, INI, build runners, generated tracks or shared packages. If a shared file needs several calls, the Lead queues them as one integration patch after any open BF edits land. Record the handoff and SHA in the ownership log. Work on local main, commit only assigned paths, use `Game/Build/Run.ps1` for UE jobs. Only the release owner publishes.

## 2. The Lead's interface and the basketball test

The participant helpers landed in `b3d11b5`. Six-slot start, pass, switch and Ultimate selectors landed in `448aa88`. `3f55ffe` includes the floor and six-player presentation state. `2f8e5e5` adds `ValidTriplets`, initial special bindings and versioned Scout input. Use the corrected camera API in `c520024`. `01504a1` supplies the test menu and rematch. `818e996` supplies the initial offensive and defensive assignments, fixtures and Scout events. Other interfaces below are handoff contracts from R6, to be verified on the integrated SHA. New modules should take plain inputs or a const view until their host is ready.

1. **Players.** Use `FMatch::TeamSize`, `MaxPlayers`, `Players()`, `PlayerCount()`, `First(side)`, `TeamOf(i)`, `TeamPlayers(side)`, `TeamMask(side)`, `IsPlayer(i)`, `IsTeammate(i,j)`, `Teammates(i)` and `Opponents(i)`. Slots are stable for one match. Iterate active slots only. Two teams, two baskets and two rigs stay two. Pair mode preserves its ordering and RNG draws.
2. **Start and control.** Lead supplies `Start(...,ArenaName,3)`, `FCommands::PassTarget=-1` for auto, `PassChoice(i,aim,requested)`, `BeginPass(i,lob,aim,requested)`, `PassReceiver`, `SolveAlleyOop` and `StartAlleyOop` with requested receiver. Use one identity from preview to release to catch. After release an interception changes possession, never the original target. Read `SwitchChoice(i,aim)`, `UltimatePartner(i,aim)`, `RelayReceiver` and the current `Mark`. Reject a downed fallback if neither outlet is legal. U2 maps hardware, not ball physics.
3. **Rules.** Play one continuous 3:00, no halftime, 14/8 s clocks, 2s and 3s, sudden death in played ties. At 90 s verify uninterrupted music, control and play. Test the final horn with a release immediately before and after zero. Preserve the ordinary power/poster 3.5 m limit, C/G open-break exception and actual 4.5 m lob catch limit. G4's shared `Ready`, `CanUltimate`, `RemainingUses` and `TeamUsesLeft` decide spendability. Three players share the same 3-signature team limit for the entire game. Ultimates are uncapped per athlete and per team: every athlete should get at least one, and the meter restarts after each (studio head, 17 Dec).
4. **Offense.** On Q / gamepad Y on ball, respect the existing `P.Call` hook. In a high pick, the weak-side player holds a corner. If the low defender tags the roller, pass to the corner. If help stays home, hit the roll. If the defender goes under, take an open planted shot. On a switch, attack the mismatch or slip. Use ≥4.5 m off-ball spacing outside cuts/screens and leave a 1.5 m drive lane. In 20 alternating tag/stay trials require ≥16 correct reads, no double screen and no paired runners occupying the same target.
5. **Defense.** Use three distinct primary assignments, a contain defender, one helper and a recoverable weak-side rotation. Pass through a screen, switch, then recover on the kick-out. Against 20 mirrored actions require ≥16 correct tags/recoveries, zero unassigned players after the next settled decision and zero second helpers on an ordinary drive. On a miss, establish inside position, contest the board and protect the outlet. Test the third athlete as handler, screener, corner, helper and rebounder on each side.

## 3. Player-facing streams

### U1 · Mode and menus

**Files** — `TrioFront.h/.cpp`, `TrioFrontTests.cpp`. Expose `FTrioFront::ChooseFormat`, `ValidateLineup`, `BuildTravel` and `DecodeTravel`. Consume six roster IDs, U2's seat map and G6's per-format setting. Lead connects `ACourtHUD::OpenFront`, `TickFront`, `TravelToCourt` and `BeginPlay`. Lead retains the Exhibition view in `HeroDraft.cpp`. HUD connects the Watch path in `Watch.cpp`.

**Deliver** — Extend the existing Exhibition entry in `01504a1` to normal venue selection and Watch. Reuse its six-player chooser, validation and rematch. Quick Play and Watch offer explicit 2v2 / 3v3 selection. Keep 2v2 initially selected. Let players choose or shuffle six distinct heroes with at least one of each archetype per side and a third of either archetype. Wrap `FMatch::ValidTriplets` for the legal result. Use roster data for error text. Leave exact developer fixtures usable. Preserve format, court, devices and lineup through travel, restart and rematch. A new matchup changes heroes, not format.

**Pass** — Complete both formats through Home → play → pause → resume → results → rematch → Home by keyboard and pad. Verify Watch auto-advance. Test duplicates, invalid IDs, wrong counts, both legal third choices, invalid archetype mix, return to edit and two consecutive format changes. Zero silent fallbacks or leftover slots in pairs.

### U2 · Local controls

**Files** — `TrioSeats.h/.cpp`, `TrioSeatsTests.cpp`. Expose `FTrioSeats::Encode/Decode`, `Route` and `SelectedFor(device)` to U1 and U3. Take the existing `FSeatLobby::FDevice` samples, `FCourtSticks::Move` and Lead selectors. HUD owner routes `SeatLobby.cpp` to this module in triples. Leave the four-slot codec readable. Support existing local hardware limits, CPU fill, a single controller, same-side co-op, opponents and Watch. No six-device requirement.

**Pass** — Test 0–4 active local devices including keyboard, hot removal, reconnect, safe pause and CPU handover. In 20 attempts per alternative per action, ≥18 intended passes and ≥18 intended defensive switches, including slot 5. No teammate seat theft, conflict with the on-ball screen call, ghost press after pause or held-direction reversal in 20 Behind the Play turns. A non-selected teammate can catch. An ordinary rival pass cannot steal manual selection.

### U3 · Match feedback and results

**Files** — `TrioCues.h/.cpp`, `TrioCuesTests.cpp`. Expose `FTrioCues::Layout` and `DrawSummary` for Lead's HUD draw call and HUD owner's `Results.cpp`. Read active players, controlled slots, projected world points, available strip rectangles, `PassChoice`, `PassReceiver`, marks and G4 spendability. Reserve space for the existing score, banners, prompts and control rings. Lead retains all six strips. HUD retains bar drawing and banner assets.

**Pass** — Target preview matches the actual receiver on all unobstructed test passes. Keep the release marker attached to that slot. Give HUD the target slot and highlight state. HUD alone draws edge indicators for offscreen teammates and opponents. Test both outlets offscreen at once. At 720p and 1080p in both views, check six surnames, controlled-ring identity, shot clock, screen/roll cue and cap state. Zero clipped or overlapping primary cues, hidden ball at catch, duplicate banners or missing slot-5 results. Six results rows reconcile with the final score. Verify a legendary freeze, early exit and overtime.

## 4. Hero coverage

### K1 · Skills and passives

**Files** — `TrioSkills.h/.cpp`, `TrioSkillsTests.cpp`. Test the existing bindings first. Only for uncovered effects, expose `TrioSkills::ResolveTarget` and `OnBasketballEvent` with source, committed target, team, possession ID and event type. Use the Lead's selectors and actual receiver, passer, rebounder and defender. Return a single recipient or an explicit active mask. G4 invokes the signature hook. Lead connects the existing gain, catch, board, shot and scoring events. Preserve per-athlete effect state and G4 spend checks. Compare live skill names and values with [the 16 ability rows](ABILITIES_V2.json).

**Pass** — Exercise all 16 signatures and 16 passives on both sides, with the hero in every slot. For each include one valid and one ineligible case. Test both teammates, all three opponents and simultaneous triggers wherever relevant. No duplicated buff, stale target, friendly fire, extra spend or change to an uninvolved player. Force a same-side recovery, overtime and new match to check duration resets.

### K2 · Ultimates

**Files** — `TrioUltimates.h/.cpp`, `TrioUltimatesTests.cpp`. Test the bindings in `2f8e5e5` first. For gaps only, expose `TrioUltimates::Bind`, `VictimMask` and `ResolveRelay`. Reuse `UltimatePartner` and `RelayReceiver`. G4 connects `CanUltimate`, `Commit`, `ResolveStop` and `ReleaseUltimate` in `Moves.cpp`. The Lead integrates active masks in the existing finish, knockdown and freeze code. AI consumes the same legal queries on its delayed copy. Bind one target at commit, refresh its position at release, keep the identity stable. Reject impossible relays before spend. Preserve the authored interruption path if play changes during the tell.

**Pass** — All 16 Ultimates must fire in each of six caster positions and reject invalid starts. Test either eligible relay, one down, both unavailable, three simultaneous defenders and a defender leaving range. A single-target move affects exactly one eligible rival. Area effects include every qualifying rival once. One activation, debit, tell where authored, banner, ball, resolving score or stop, and at most one possession change. No teleport to a stale feed spot. Keep all 16 comic banners, Legendary splash, side skill cues, counter windows and earned caps through the horn and overtime.

### Shared hero test matrix

Each row gives K1's skill and passive test and K2's decisive Ultimate test. Keep existing base effects, timing and geometry. A teammate benefit goes to one player unless explicitly team-wide or listed otherwise below. Team-triggered personal bonuses fire once even if two teammates qualify.

| Hero | K1 · signature and passive | K2 · Ultimate |
|---|---|---|
| Val | Skywire checks her own lane. Live Wire checks her clock. | Circuit Breaker selects one return lobber. Val finishes. |
| Camille | Left Margin projects all three contests. Set Square tracks her plant. | Orbital Three affects only defenders inside the rim radius. |
| Dani | Glass Comet credits her attempt. Second Laugh accepts either teammate's offensive board or her own. | Breakaway Swing flows from the last dribble into the windmill without forcing a defensive jump. |
| Ji-Yeon | False Exit locks the original mark. Curtain Call protects her chain. | Vanishing Act binds one pressure defender through the pivot. |
| Amara | Roofline checks the live attempt. Bedrock improves her seal alone. | No Fly Zone rejects an eligible rim attempt, never an outside jumper. |
| Mina | Needle Rush keeps the original carrier. Quick Fuse requires her own steal. | Short Circuit resolves one handler or one live release. |
| Soraia | Cut Thread sees either lane. First Read belongs to the interceptor. | Dead Angle sends one outlet to one free teammate after one steal. |
| Freya | Clear Deck sweeps legal contacts. Preserve the current Captain's Share trial of +15 turbo once to each teammate, capped. Report total restored against pairs. | Iron Gate targets the shooter. Freya gets the replacement ball. |
| Sina | Fault Line checks every contest. Low Tide requires continuous proximity to a rival, with one timer. | Landslide resolves one dunk and one legal area mask. |
| Ishani | Skyline Feed and Sightline follow only the actual catcher. | Spotlight binds one legal finisher. Credit one assist. |
| Luana | Afterburn sweeps all bodies. Head Start uses team control time. | Double Exposure locks the mark and legal fade origin. |
| Tala | Lantern Drop uses the real contest. Paper Wings triggers once on nearby empty landings. | Lights Out breaks the chosen defender before the finish. |
| Defne | Eclipse stops at contact. Mirror Step observes the actual carrier. | Total Eclipse pins one shot, then Defne owns the ball. |
| Nadège | Talon Swoop and Hunter's Mark key off the runner, independent of slot. | Raptor Dive pins the live finisher, including slot 5. |
| Saran | Hex Lock filters the opposing carrier. Heavy Hedge drains once per ID. | Six Walls strips and drops one handler. |
| Nour | Riptide Outlet buffs the actual receiver. Second Wave accepts either teammate's early make. | Pick Six chooses one leading runner. Additional reaching defenders never duplicate the catch. |

An assist in the box score and an earned charge are different events. Powered assists and special finishes cannot fund themselves. Test the UI, score attribution and award ledger independently.

## 5. Motion streams

**Animator 12 is already assigned.** Use the existing `Trio/profiles.json` under the directory in §1. It defines 30 Hz, first frame 0, axes, blend times, plants and contact/hold/release/recover markers for both binds. Check all 30 exports. The path is `/Game/Hoops/{bind}/TimingV2/{clip}`. At 60 Hz inspect the contact frames as well as the foot-lock test. Zero visible planted-foot sliding. Publish the measured drift and proof for each take.

| Animator 12 family | Clip suffixes after `Trio_` | Integrated acceptance |
|---|---|---|
| Screens | `ScreenSet`, `FightOver`, `GoUnder`, `ScreenBump` | All four bind pairings on both shoulders. Contact markers agree within one 60 Hz frame. No flinch on a clean bypass. |
| Boards | `BoxOut`, `BoxPinned`, `BoxSpinOff` | Holds of 0.25, 0.5 and 1 s. Exit on tip or secure within two frames. No loop pop or change of rebound winner. |
| Help | `HelpStunt`, `RotateSlide`, `Closeout` | Abort after one step and recover on both wings. Ten reversals per bind with no crossed planted feet or turn toward a stale handler. Respect the 3 m/s defensive slide. |
| Cuts and exits | `VCut`, `Backdoor`, `RelocateJog`, `ScreenRoll`, `ScreenPop` | Roll and pop branch from the same release. Ten catches per bind across both hands, wrist-to-ball error ≤5 cm at handoff and a clean no-pass return to stride. |

### M1 · Motion integration

**Files** — `TrioMotion.h/.cpp`, `TrioMotionTests.cpp`. Provide `FTrioMotion::ReadProfiles` for Lead's `HoopsData.cpp` importer and `FTrioMotion::Sample(slot,route,contact,age,bind)` returning clip, normalized time, plant mask and blend. Consume the existing `MoveTiming` contract. No second marker file or content import. Lead owns the shared data bake and the six-rig callback in `AthleteView.cpp`. AI owns `ERoute` choices. Existing stride owner connects playback in `RimStride.cpp`. M1 supplies timing and blend calculations only. Gameplay resolves contact, displacement, defender locks and possession. A real grip, fall, throw or live input interrupts off-ball playback.

**Pass** — Validate marker ranges, missing binds, duplicate clip IDs and paired offsets before playback. Inspect all four families in both views. Compare simulation event order, roots and score with the visual branch disabled. Zero changed outcomes, missing cooked takes, double root motion, contact without an event or persistent poses after turnover. Fall back to existing stride when cues end. Provide the Lead with the all-six-active stress scene.

## 6. Verification and release order

### B1 · Balance and AI gates

**Files** — `Game/Build/Round6/TrioBalance.py`, `Game/Build/Round6/TestTrioBalance.py`, `Reviews/3v3/Balance.md`. Consume `TRIO PICK`, `HELP`, `SWITCH`, `PASS`, `CONTROL` and `COVERAGE` from the shared `trioAI_sim` log. Use T3 CHEST/BOUNCE/LOB/OOP for attempts, `TRIO CONTROL` with a passer for completions and `AI SHOTMIX` for releases. Read the 3v3 AI owner's `Game/Build/TrioFixtures.txt` and Scout logs. Expose `result(log)` and a CLI that returns failure with seed, possession, reason and raw counts. Reuse the AI owner's single 180 s batch, seeds **119, 13, 404, 42, 73, 97**. Seed 119 is also the recorded smoke. Input is `v3,seed,id,id,id,id,id,id[,seconds]`. No extra random games per owner. Use scripted situations for coverage. Reject malformed, partial, duplicate, wrong-lineup or mixed-revision logs. Do not pool 2v2 into 3v3 or count duplicate smoke.

**Pass** — Publish numerators and denominators per game and pooled. Reconcile score, IDs, starts, completions, one regulation horn, six actor coverage and shot/pass receivers. Treat same-side boards as one trip and exclude interrupted horn tails. Require 10–14 s per completed trip, 1.0–1.6 passes per completion, ≤5% shot-clock losses, ≥85% ordinary points and ≥30% of ordinary points assisted. Count direct special points separately from points on trips with any special. Report ordinary dunk start mean and maximum, C/G frequency and actual catch radius separately. Both off-ball alternatives catch a live pass in ≥4/6 games per side. Report touches and shot attempts by player, help decisions, assist network, turnovers and margins. Flag a margin above six for review and report every engine gate unchanged.

Check zero illegal spends, zero skipped actionable Ultimate windows and ≤4 s pooled median response. A teammate exhausting the team cap retires the competing window at that tick. Keep never-filled, no-window and unobserved separate. Report an empty denominator as unavailable. Test a failing sample for each gate. Keep all native Scout failures visible. AI owns decisions and tuning. B1 owns measurement and sends each miss to the responsible module, with no release override.

### T1 · Match QA

**Files** — `TrioIntegrationTests.cpp`, `TrioFlowTests.cpp`, `Reviews/3v3/QA.md` and `Reviews/3v3/Proof/`. Consume Lead's start/Scout interfaces and the U/K/M test outputs. Cover interactions and packaged flows without cloning `ThreeTests.cpp`, camera or kit unit tests. Record build SHA, hardware, resolution, input, arena, logs, clips, steps, expected/observed and owner per failure. Use synthetic state or replayed inputs for mirrored cases.

**Pass** — Existing pair suites and all new suites green. Replay identical inputs twice and compare ordered gameplay events. Force a slot-5 inbound, pass, switch, steal, block, offensive board, counter, tip at zero, legal buzzer-beater, OT winner and rematch. Mirror teams. Verify that restarting, camera changes and returning to pairs clear all six-slot state. Smoke the menu path on every selectable venue and play one complete human match plus one Watch match in the packaged candidate. No crash, stuck inbound, lost player, duplicate debit or score. Submit unresolved problems to the relevant owner.

**Camera and HUD evidence, G6 + Lead + HUD.** At 720p and 1080p in both views report frames with the handler or live ball visible / active frames (target 100%) and frames with the attacking rim visible / settled frontcourt frames (initial target ≥95%). On both wings, verify that Behind the Play stays on the centreline at the fixed setback and holds its heading until possession changes. Zero offscreen controlled catches or lost dunk apices. Exercise 20 possession flips, both wings and a crowded paint. No double flips or reversed held input. Check HUD edge indicators for off-screen teammates and opponents on both sides.

**Performance evidence, Lead.** Compare warmed 2v2 and 3v3 on the same target hardware, 1080p settings and camera path. Profile the plain court and a dressed arena with all rigs, hair and effects. Record p95 game/render/GPU, p95/p99 total frame time, peak VRAM and allocation drift during a break, clustered board, screen and Ultimate. Target p95 total ≤16.67 ms, p99 ≤25 ms, no sustained growth over three rematches. Give T1 the trace and exact settings. Averages alone cannot close this gate.

### R1 · Independent critic

**Files** — `Reviews/3v3/REVIEW.md` and `Reviews/3v3/Critic/` only. Use the [Round 9 rubric](../Reviews/round9/REVIEW.md) on T1's exact SHA. Play from the menu, then watch the same actions in both views. Score fun/core loop, game feel, spectacle, readability, visual direction, camera, audio and stability/performance equally. Report AI separately using B1. Include a human drive and kick, screen read, failed switch, weak-side recovery, contested rebound, interrupted special and late-clock sequence. Describe whether the third player created a better choice.

**Pass** — Eight scores with timestamps, mean ≥7/10, no category below 5, no blocking defect. Include a top-three issue list with owner, reproduction and retest status. Do not award a pass based on a highlight reel. A failed assessment is a valid deliverable. Retest fixes on the final SHA and label stale evidence.

### Release sequence

1. **Contracts** — Lead posts compiled API revision, routes one hook per consumer and keeps the existing flag working. U/K/T can already exercise the active-slot API. Start M1 when the pose callback is available.
2. **Playable** — Lead and AI demonstrate the two-sided high pick, kick-out, box-out and outlet on the plain court. U1–U3 prove entry and control. K1/K2 close all 48 hero cases. M1 verifies cooked playback. Preserve pair compatibility at each merge.
3. **Candidate** — Release owner pins one SHA. B1 consumes the shared batch. T1 attaches gates, G6 camera evidence and Lead traces. R1 reviews that playable build. A red rule, native gate, performance or critic result stays open with the responsible owner. Publish only through the existing release process.

## Later

Roguelike runs, draft, shop, upgrades, economy, progression, saves and Circuit mode are outside this staffing plan. No work or dependencies on those systems for match delivery. Half court, networking and additional hardware support are separate decisions.
