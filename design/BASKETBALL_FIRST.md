# RIMBREAKERS | Basketball first

**Approved pace pass • 17 December 2026 • Quick Match 2v2 • baseline 1a2e2d6**

## Owner decisions and release tracker

The studio director owns design decisions and documentation. B1 owns pace measurement and MeasureBasketball.py (studio reference `../Tools/MeasureBasketball.py`). [3v3 match production](3V3_PRODUCTION.md) proceeds alongside 2v2. Campaign work is out of scope.

* **G2 and AI.** Ordinary paid dunks and posters start at most 3.50 m from the attacking rim. Alley-oops must **catch** within 4.50 m in horizontal rim distance. Receiver position at throw and pass length do not establish catch distance. Check the projected catch and actual catch. No long poster or long catch exemption.
* **Dunk C and G only.** Preserve the authored long windows, C at 5.5–6.5 m and G at 5.5–7.5 m. As an initial design interpretation of “high”, require Finish ≥80 **or** Power ≥80, a legal turbo drive with full ordinary cost, and either a true breakaway or an uncontested lane. A breakaway requires both opponents behind the carrier relative to the attacking rim and a clear path. Use the existing Open test for the uncontested lane. Keep late defensive blocks legal. No long-range poster conversion, fallback to an unrelated long take, free gather or automatic score. Reserve G's outer band above 6.5 m. Initial rarity target ≤1 long C/G start per team per 180 s on average. Report both clips separately. Preserve earned Skywire's existing band. G2 owns a single eligibility query for live play and AI forecasts.
* **G3.** Start at 18 m/s². Tune within 18–30 after the feel test. First visible voluntary motion must occur within 0.10 s of a legal stick deflection (≤6 frames at 60 Hz), even on a change of direction. Measure input-to-first-rendered-response independently of time to reach cruise speed. Record the chosen acceleration and worst response on both rigs, with and without the ball. Keep one continuous 3:00 game, 14 s shot clock and 8 s offensive-board reset after rim contact.
* **G4, AI, HUD.** [CHARGE.json](CHARGE.json) is the sole authored definition for the new economy. See §3 for qualifying events. Both personal tracks earn the same amount independently. Spend 50 for a signature or 100 for an Ultimate. **Ultimates: every athlete should get one per game (studio head, 17 Dec).** It's AT LEAST one each: there's no per-athlete or team cap of 1. A player who keeps earning can fire another (about 20–35% of athletes should reach a second in a 3:00 game). Tune charge so that ≥85% of athletes fill their Ultimate by the final 0:45, with a median fill at about 1:30–2:15 of 3:00. Signatures stay capped at 3 per team. Keep all **16 comic Ultimate banners**, the Legendary splash and side skill banners. A depleted team cap overrides a full athlete meter.
* **G5, AI, 3v3 AI, M1 — No charges, ever (studio head, 17 Dec).** RIMBREAKERS has no charges, no offensive fouls, no illegal or moving screens and no flops. An offensive player who runs into a defender never loses the ball for contact. **The defender gets bowled out of the way.** Defense wins by position before contact (containment angle and slow, cut-offs, help, pokes in exposed windows, contests and blocks), never by planting in the path.
  * **Bowl-through contact.** A drive or cut into a defender resolves as a bowl-through:
    * **Defender:** knocked aside with a stumble lasting 0.35–0.90 s. The length scales with the attacker's speed at contact, the attacker's Power vs the defender's Power, and turbo, which adds about 25%.
    * **Attacker:** slowed, keeping about 60–85% of speed for 0.30 s, and keeps the ball.
    * **A slowed, contained handler** bowls weakly: the defender gets the short end of the stumble and the handler loses more speed. That keeps containment valuable without turning it into a wall.
    * All values go in one data block, G5's `Contact`.
    * Reuse existing stumble and knockdown reactions (DefenderReact, Trio_ScreenBump, light poster knockdowns). Ask for a new animation only if none reads as "bowled aside".
    * Contained-handler fumble and poke penalties still apply to dribble moves, not to the bowl-through itself.
  * **Screens** are always legal, and the screened defender gets bumped as authored.
  * **The AI** never plants to draw contact. Defenders contest, cut off or help instead.
  * **Wording.** The earned-charge economy is unrelated; call it "charge" only in that sense.
* **Integration.** G4 owns importing the charge file into shared rules and validating the bake. AI and HUD read the resulting match rules and spendability API. Legacy ability.meter data in AI_TUNING is for the legacy path only. Do not copy new award literals into AI tuning, kit rows or HUD code. G4 added CHARGE.json to the committed export in c132a4c. Verify the baked DT_Rules asset against it. Never rely on a loose JSON next to Shipping.

| Ticket | Owner | Current evidence | Outstanding proof |
|---|---|---|---|
| BF-01 | G3 | Assigned | First-step video, final motor setting, one regulation horn, 14/8 and shot grades |
| BF-02 | G2 | Range and catch logic committed in 31ab62c | Boundaries, C/G eligibility and rarity, denied long posters, actual lob catch XY |
| BF-03 | G1 | Assigned | Pass timing, lane and input checks |
| BF-04 | G4 | Rules, APIs and tests in c132a4c, powered lob tagging in 23f1818 | Import parity, duplicate-credit and team-cap tests across regulation and OT |
| BF-05 | G5 | Base containment published in f8cae47 | Contest/board credit, help recovery and mirrored drives |
| BF-06 | AI | Assigned | Shared eligibility, ordinary choices, passing and six-seed targets |
| BF-07 | HUD | Assigned | Capped bars and cues, all banner families, final horn capture |
| BF-08 | G6 | Broadcast and Behind the Play naming in c520024 | Verify current build, twenty transitions and both camera views |

**Publication gate.** Published revisions f8cae47 and 06f703e predate the earned-rules commit. Neither qualifies for the pace comparison. Re-measure only a published integrated revision, pinning the full SHA in Demo/latest/BUILD_INFO.txt. Preserve the six baseline seed/lineup pairs, run each once at 180 s, and disclose the baseline's shorter lengths. No release from Design.

**B1 comparison.** Run `python -B Tools/MeasureBasketball.py --check-baseline` locally without starting a game. After publication verify that the release contains the motor, clocks, passes, dunk gates, baked awards and AI. Run `python -B Tools/MeasureBasketball.py --run-latest` once. Re-read the same output via `--compare LOG --revision FULL_SHA` if the reader needs adjustments. The six **2v2** rosters come from the original archives. AI's six **3v3** rosters have some of the same seed numbers and different assignments. Never combine them.

**Current comparison status.** Publication pending. Baseline 6.45 s per completion, 0.28 pass attempts, 6.00 m per paid power start including C/G, 21.0% direct special points and 43.8% on trips with any special. Report ordinary maximum and catch maximum separately. A capped track can emit no earn row for a valid assist. Unless an independent assist tag is present, report new assisted points inferred from earn rows as a lower bound.

### Owner Q&A

**BF-04 · G4 charge path and schema.** Use `design/CHARGE.json` at the repo root, schema 1, UTF-8. Top-level `start`, `assistWindowS`, `signature` and `ultimate` objects with integer `cost`, `maxPerAthletePerGame` and `maxPerTeamPerGame`. Signature also has `turboCost` and `maxPerAthletePerPossession`. The `awards` object uses make, assist, stop, defensiveBoard, offensiveBoard, contest, shared, perfect, forcedStumble and idlePerS. Read the top-level policy booleans as written. The FMatch accessors proposed in R6_SPLIT are the interface for AI/HUD. Enable earned rules for Quick Match and Scout, preserve legacy Circuit. At a cap, return zero remaining legal uses even if charge is full.

**BF-01/BF-04/BF-06 · Scout handoff.** Removing shared income can remove the old timestamp signal. Preserve a zero-value change event or emit `PACE CHANGE id=<outgoing ID> live=<regulation seconds>` on each real change. Identify the final horn and any interrupted possession. Use the same clock as AI SHOTMIX. A scoring tag `PACE SCORE id=<ID> source=plain|signature|ultimate` from the committed action will distinguish transient modifiers from ordinary finishes after a setup. Do not count a missed lob as a made dunk.

Make the first read a basketball read. If the defender stays home, turn the corner. If help steps up, hit the cutter. If both defenders go under the screen, stop and shoot. Save the spectacle for a play the team earned.

**Start by shortening ordinary dunk range, slowing the first two steps and making the pass competitive.** The current game lets a handler end a possession from the arc without moving the defense. Longer clocks alone will do little. Then test earned specials on the same court. Keep separate matched samples for both formats. See [3v3 production](3V3_PRODUCTION.md).

## 1. What the published game does

Six CPU vs CPU Scout games at 60 Hz on **1a2e2d6**, 510 regulation seconds, 34 athlete-minutes, 105 points. These are the published RB-053 fixtures, including deliberately strong lob pairings. Five games ran 90 s, one ran 60 s. Pool counts and seconds, count each game once. This is a diagnostic sample, not a human skill distribution or a balance certification.

| Measure | Result | Reading |
|---|---:|---|
| Completed possession | **6.45 s mean, 5.99 s median** | 26/76 lasted ≤5 s. Only 10 reached 10 s. |
| Both teams combined | **8.94 completed/min** | 76 completed. Counting all 81 starts gives 9.53/min and 6.30 s of regulation per start. |
| Ended on jumper or layup | 34/76 · 44.7% | Includes the last released shot at the horn. |
| Ended on dunk | 31/76 · 40.8% | Includes blocked finishes recovered by opponents. |
| Ended on turnover | 11/76 · 14.5% | 4 strips during Ultimate tells, 3 fumbles, 3 lob rips, 1 interception. |
| Ended on shot clock | 0/76 · 0% | No evidence of routine clock pressure. |
| Live pass attempts | **21/76 · 0.28 per completed possession** | 13 chest, 1 skip, 2 ordinary lobs, 5 alley-oops. 58/76 had none. Excluding oops gives 0.21. |
| Screen actions | 15 plants, 10 rolls | The AI does set picks. These counts say nothing about contact or whether the pass came. |
| Signatures | **30/34 = 0.88 per athlete/min** | 30/32 reachable athlete-possession opportunities used (93.8%). 3.53 uses/min across the floor. |
| Ultimates | **9/6 = 1.50 per game** | 8/5 = 1.60 in 90 s games. Nine more charges saw no safe window. Five releases scored, four tells were stripped. |
| Power dunk start | **6.00 m mean, 7.50 m max** | 10/24 ordinary, non-oop power launches began ≥6 m out. Skywire excluded even when logged as power. |

### What produced the points

Credit the scoring action at commitment/release. An assisted basket contributes its points once. Assist means Gameplay issued award 2, including caught alley-oops and partner Ultimate finishes. A normal shot after an expired movement effect counts as ordinary. Passives, Rail and standard dribble moves are part of ordinary play for this split.

| Scoring play | Assisted points | Unassisted points | Total | Share |
|---|---:|---:|---:|---:|
| Ordinary jumper | 3 | 52 | 55 | 52.4% |
| Ordinary layup / putback | 0 | 2 | 2 | 1.9% |
| Ordinary dunk | 10 | 16 | 26 | 24.8% |
| **Ordinary subtotal** | **13** | **70** | **83** | **79.0%** |
| Signature finish or active shot modifier | 2 | 9 | 11 | 10.5% |
| Ultimate | 4 | 7 | 11 | 10.5% |
| **All points** | **19** | **86** | **105** | **100%** |

Skywire scored eight and the Left Margin timing window produced three. **22/105 (21.0%)** came directly from a special or its shot window. As a wider check, **46/105 (43.8%)** came on possessions featuring any signature or Ultimate. The extra 24 were ordinary points, 19 following an offensive signature and five with only an earlier defensive cast. That leaves **59/105 (56.2%)** on entirely special-free possessions. The wider measure captures setup and visual frequency. It cannot prove those skills created the opening. Scout does not dump every status timer, so the active split uses the kits and event sequences, not a frame-by-frame buff mask.

### How often did readiness drive an AI shot?

* **Direct evidence** — Of 70 AI SHOTMIX launches, three were lob rips before a catch. Of the 67 remaining non-Ultimate attempts, five were Skywire and one a Left Margin jumper, **6/67 (9.0%)**. Include the five released Ultimates and the direct special share is **11/72 (15.3%)**. A tell stripped before release is a turnover. Repeated attempts after offensive rebounds count here.
* **Setup evidence** — 23 of the 70 launches followed an attacking signature in the same possession. Removing the two such ripped lobs gives **21/67 (31.3%)**. This includes direct attempts. AI used 93.8% of reachable windows, including defensive and movement skills. That rate is not the fraction of shots dictated by readiness.
* **Why it feels prescribed** — In the published build, `Moves.cpp::Signature` and `Match.h::Ready` check **30 turbo and once per possession ID**. There is no universal 10 s signature cooldown. All four become eligible on a new ID if funded. On seed 73 Ji-Yeon used False Exit at 7.77 and 16.67, only **8.90 s apart**. The 10 s repeat window in [AlleyOop] is a separate lob penalty. At 15 turbo/s after 0.75 s idle, replacing 30 costs only 2.75 s without other spending.
* **Policy evidence** — `Offense.cpp` gives a safe skill up to 0.45 expected points of latitude, values creating a skill by 0.22 on both drive and pass, and has explicit setup and priority branches. `Behavior.cpp` gates at ≥70% reachable use. [AI_SCORING](../Game/AI_SCORING.md) documents seed 119 changing from ordinary long dunks to a 6.95 m Skywire, improving the skill gate from 3/5 to 5/5 with the score still 6–5. This is a concrete choice change. The logs contain no paired alternative for every decision.
* **Measure causality next** — At each unique committed shot decision, replay that decision on the same delayed snapshot, plan memory and RNG copy with signature availability masked. Log changes in action, target and shot class, separately counting setup changes in the prior two seconds. Never advance live RNG. Report changed choices / eligible decisions and / all shot decisions. Exclude held ticks, fakes, automatic catches and illegal actions. Keep Ultimate availability fixed for this test.

### Movement and ball travel

Scout logs movement checks and errors, without continuous XY or velocity samples. **A whole-match player mean and absolute peak cannot be recovered from these logs.** To compare like inputs, the script runs the published straight-line Motor equation for one second from rest at 60 Hz, weighting the 24 athlete appearances by regulation time. Mean includes acceleration. Peak is the quickest sampled athlete at full input, without passives, contact, animation or specials. The studio's comparison bands are 3–4 m/s jogging and 7–8 m/s sprinting.

| Controlled run | Current mean / peak, m/s | Proposed mean / peak, m/s |
|---|---:|---:|
| Handler, normal | 5.20 / 5.83 | 3.62 / 4.82 |
| Handler, turbo | 6.71 / 7.57 | 4.18 / 5.79 |
| Off ball, normal | 5.50 / 6.16 | 3.92 / 5.23 |
| Off ball, turbo | 7.10 / 8.01 | 4.53 / 6.27 |

The peak sprint is near the supplied sprint band. The bigger issue is how often a player can reach it. The fastest ordinary athlete reaches 90% of turbo speed in **seven frames**, inside one 150 ms AI perception delay. Normal movement already exceeds the jog band. Across 18 observed linear dunk launches the simulation requests **6.35 m/s mean, 8.33 peak** (launch distance / 0.90 s, before interruptions and time dilation). Authored tracks use their own roots. Special moves also bypass the normal motor. Afterburn requests 3.5/0.42 = 8.33 m/s and Needle Rush 1.4/0.15 = 9.33 m/s. Leave their bursts intact in the first test and reduce frequency through earning.

Chest/bounce/lob target 16/13/10 m/s, with a 0.12 s floor. The one BOUNCE label was Ish's 15 m/s skip. Nour can spiral at 12. Powered chest is 23, Ish's powered lob 13 and the alley solver has a separate 17 m/s ceiling. The 33 observed non-Ultimate jumpers average **7.30 m/s** horizontally with a **9.15** peak using origin distance / 0.82 s. This is a range proxy, excluding hand offset, arc height and deflections. The one 0.60 m putback implies 1.20 m/s over 0.50 s. No single constant describes the ball in 3D.

## 2. Pace experiment

Target a mean of **about 10 s** (studio head, 17 Dec: "10 seconds is honestly fine"; gate band 9.5–14 s), about 5 combined completions/min, with 1.0–1.6 live passes per completed possession. Keep instant steals, fast breaks and open looks. Do not impose a minimum hold or pass count. Retain 24 × 14 m, fixed ends, 6 m arc, 2s/3s, 60 Hz simulation and 20 Hz decisions.

| Lever | 1a2e2d6 | First test | Implementation |
|---|---|---|---|
| On/off-ball scales on 4 + 0.03 × Pace | 0.86956522 / 0.92 | **0.72 / 0.78** | INI, OrdinaryMovement |
| Accelerate / ease off / brake, m/s² before scale | 110 / 105 / 120 | **18 / 23 / 30** | G3 may settle at 18–30 acceleration with ≤0.10 s first response. INI, RunAccelMps2 / SlowMps2 / BrakeMps2 |
| Damping per second | 32 | **10** | INI. Pace 90 normal/turbo time to 90% goes 0.100/0.117 → 0.417/0.467 s |
| Sprint multiplier / spend / recovery | 1.30× / 20/s / 15/s after 0.75 s | **1.20×** / 20/s / 15/s after 0.75 s | Shared rules. Cap ordinary Pace at 100 including boosts, giving 6.55 m/s off-ball sprint max |
| Chest / bounce / lob speed | 16 / 13 / 10 m/s | **14 / 11.5 / 9.5** | Shared rules. Keep 0.12 s minimum and 0.20 s lead capped at 1 m. Six-metre chest takes 0.375 → 0.429 s |
| Skip / spiral / powered chest / powered lob / oop cap | 15 / 12 / 23 / 13 / 17 m/s | **13 / 11 / 19 / 13 / 15** | Kit rows, chest constant and AlleyOop INI. Validate catch apex against authored tracks |
| Jumper / lay / floater flight | 0.82 / 0.50 / 0.75 s | **0.92 / 0.58 / 0.80 s** | Rules and floater constant. Six-metre jumper proxy 7.32 → 6.52 m/s. Keep hand release sync |
| Free dunk radii, large/small | 3.20 / 1.85 m | **2.20 / 1.45 m** | Separate layup reach at 3.20 m before changing BigRadius |
| Paid power / poster start and lob catch | 7.50 m effective / 2–7.50 m receiver start | **3.50 m ordinary / 4.50 m catch** | C/G exception above. Keep 20/25 turbo and Skywire's earned 7 m |
| Shot clock / offensive board after iron | 12 / 6 s | **18 / 8 s** | Shared rules. Preserve a released ball, no reset on tips or loose balls |
| Quick Match / regulation | 90 s / one period | **180 s / one period** | One continuous 3:00. Preserve explicit 60/90 s smoke overrides as single periods |

**Why these values.** An opening receiver starts about 17.12 m from the far rim. At Pace 90 the minimum straight run to power range rises from roughly (17.12 − 7.5)/7.57 = 1.27 s to (17.12 − 3.5)/5.79 = 2.35 s before acceleration. That alone cannot buy six more seconds. The remaining time must come from forcing a second read, getting feet set, making help rotate and pursuing the board. Preserve an uncontested transition finish. If slow passes create more interceptions, restore chest to 16 before relaxing lane defense.

**Clock contract.** One continuous 3:00 period, including restarts and spectacle. Play, music, possession, turbo and earned balances continue through 1:30 without a reset. Count a valid pre-horn release once. Played ties keep sudden death and existing match caps.

**Data boundaries.** `DefaultGame.ini` overrides the old 90/18 acceleration/damping reference. `AI_TUNING.json` policy weights and meter award values import into DT_Rules. Its sharedReference values for speed, sprint, clocks and passes are checked against `FCourtRules` by `AIImport.inl`. Change both sides and rebuild tables through the queue. Editing JSON alone can fail import. Keep `Offense.cpp` and `Basics.cpp` in sync for the powered chest constant. `PowerDunks::PowerRadius` expands the 5.5 m default to the longest weighted track. Clamp after expansion and before eligibility, including AI forecasts. Keep longer takes available to the special and lob paths where legal. Test a valid short fallback on every rig. Never shrink the authored trajectory to fit.

## 3. Earn the highlights

**Economy.** Change awards first. Of 3,214 meter points recorded, **1,500 (46.7%)** were the automatic +5 to all four on 75 changes. A player can gain almost half a charge by watching nine possessions. Today each athlete starts at zero, spends 100 and banks overflow. The existing event ledger already deduplicates by category and possession. Reuse it.

**Approved charge ledger.** Numbers below document [CHARGE.json](CHARGE.json). Every unlisted action pays zero. Apply each qualifying award once per athlete per category per outgoing possession ID, to both personal tracks before clearing that ID. A player at a cap cannot spend or accumulate further on that track.

| Award per athlete, once per outgoing ID | Baseline Ultimate | Approved gain to each personal track |
|---|---:|---:|
| Change of control / idle time | 5 / 0 | **0 / 0** |
| Made ordinary basket | 16 | 16 |
| Assist within 3 s, no intervening pass | 12 | 18 |
| Perfect timing alone / forced stumble alone | 6 / 8 | 0 / 0 |
| Stop (strip, interception or recovered block) | 18 | 20 |
| Defensive / offensive rebound | 12 / 0 | 12 / 10 |
| Effective contest on a miss secured by defense | 0 | 8 |

1. **Signature** starts at 0, costs 50 personal charge and zero turbo. Hold one ready token, discard overflow and stop gaining while ready. Two uses per athlete, three per team per game. Keep once per ID as an anti-chain guard. The threshold requires work, e.g. assist + make + defensive rebound + contest = 54. No passive recharge, automatic refill or Rail exemption.
2. **Ultimate** starts at 0 and costs 100 on a separate track. One use per athlete and **one per team** for the entire game including OT. Spend only the chosen track on an accepted start. Both tracks gain from the same eligible play, so using a signature never delays an Ultimate. No refunds on interruption. Invalid presses lose nothing. A shared last use belongs to the human in solo play unless they delegate it. In all-AI play use the highest safe gain, then stable slot order. Retire teammates' blocked charges from eligibility immediately.
3. **Credit the advantage once.** Ordinary baskets, passes and defense only. Suppress self-funding on special finishes, powered assists and special stops. Defer block and contest credit until possession is secured. Pick the strongest valid contest at release. On the same miss award each defender only their highest stop, board or contest value. Retain independent offensive rebound credit on a later score. No award from a fake, air jump, repeated tip, inbound, pass loop, teammate switching or a second call to the same event.
4. **Keep all 16 kits, counters, tells, interrupts, animation, Legendary splash and skill banners.** Aim for 3–6 signatures and 0–2 Ultimates combined per 180 s, with at least 85% ordinary points and ≥30% of those assisted. At 15 completed trips, 6 team-combined signature uses require 300 player-award points. The old non-shared supply was only 1,714/76 × 15 ≈ 338 before removing special and timing income. Treat six as a ceiling to test. Track earnings by role and unused windows. If guards fill while bigs starve, adjust board/contest awards before costs.
5. **Remove pressure to spend.** Set skillLossToleranceEV 0.45 → 0 and both createSkill weights 0.22 → 0. Require a safe attacking signature to beat the best ordinary continuation by 0.10 expected points, with an exception for the last viable release. Compare drive, shot and pass on identical delayed information. Remove kit-specific forced preferences that evade this comparison. Replace the 70% minimum-use gate for the experiment with zero illegal spends, cap checks, and the paired decision audit. Preserve RB-049's zero skipped safe Ultimate windows and ≤4 s median response on actionable charges. Report no-window and never-filled separately. Do not modify release gates for the baseline.

The 30-cost import guard in `HoopsData.cpp`, human and AI readiness, Val's `CanDunk` cost test, turbo reserves, HUD cues and meter overflow validation all need a common spend API. Introduce the experiment behind a Quick Match flag. Keep existing tables valid in the legacy path. Campaign behavior stays unchanged.

## 4. Fundamentals ranked by impact per effort

| Rank | Existing in this build | First change and why | Impact / effort |
|---|---|---|---|
| 1 | `Basics::Choose`, power gathers, lob rips, posters | Enforce the launch limits above and require the paid dunk to meet the ordinary drive test (≥1.5 m/s inward, dot ≥0.60). A stationary turbo press should leave a jumper or close finish. | High / S–M |
| 2 | `Forecast::Grade` uses range, timing, fade, facing, contest and containment. Camille has a plant benefit. | Keep −12 percentage points/m beyond 6 m, ±0.06 s perfect and −35 smother. Replace binary −20 with 0/−10/−20 by valid facing reach (outside 1.85 m, hand up to 1.85 m, inside 1.40 m). Add +5 for ≤0.5 m/s for 0.25 s before gather and −8 for lateral drift >2 m/s, sampled before velocity zeroes. No stacking with fade, step-back or special grades. | High / M |
| 3 | `TeamPlay` spaces at 4 m and cuts. `Basics::PassFlight` and AI project interception windows. | Space to 4.5 m, keep 1.5 m clear of drives, raise the open pass value 0.20 → 0.35 and cut value 0.18 → 0.30. Prefer a safe pass creating ≥0.15 more expected points. Price interceptions on the revised arrival time. | High / S–M |
| 4 | G5 containment/lockdown already has hooks and is in active development. Help, deny and recovery routes exist. | Finish G5's work. Commit help only after a beaten hip or paint threat. Release on kick-out. Keep the weak target visible and punish early doubles. Avoid a second containment system. | High / M |
| 5 | `Glass` pairs rivals, rewards distance at 50 rank/m, gives +20 after a 0.12 s seal and supports jumps/putbacks. | Expose the seal visually. Show that inside position beats equal Power. Test late jumps and offensive rebounds before changing weights. | Medium / S |
| 6 | AI approaches, sets for 0.20 s, holds up to 0.75 s, slips, pops or rolls. Contact checks the screen. | Add an optional call on an available input after G1 checks mappings. Give the handler one readable roll/pop choice. A third player later adds weak-side spacing and a second rotation. | Medium / M |

## 5. Work orders and acceptance

These tickets are approved. Shared Match, Forecast, Contact, import and INI changes go through the owning integrator in [R6_SPLIT](../Game/R6_SPLIT.md). Each owner keeps changes scoped to their hooks.

| Ticket / owner | Deliverable | Acceptance |
|---|---|---|
| BF-01 · G3 | Movement, clock, ordinary shot grade and flight | First visible response ≤0.10 s. At 18 m/s² the Pace 90 reference ramps are 0.417/0.467 s. Record revised ramps if tuned. One 3:00 period, 14/8 clocks. A pre-horn release counts exactly once. Fixed-range open planted shot grades 20 points above identical close contest away from clamps. |
| BF-02 · G2 | Power, free dunk, poster and alley gates | Zero ordinary power/poster starts beyond 3.50 m and zero catches beyond 4.50 m. Test C/G with and without turbo, ratings, lane and breakaway eligibility. Legal 3.49 m drive, 7 m earned Skywire, block, rip and both poster rigs pass. One catch and one assist at most per lob. |
| BF-03 · G1 | Directional passing, drive exposure and screen request | Six-metre unmodified chest/bounce/lob reach in 0.429/0.522/0.632 s ±1 tick. A defender in the open chest window can pick it. Zero input loss on 20 catch-to-drive and 20 call-to-pass trials. |
| BF-04 · G4 | Awards, shared budgets and all kit execution | Replay a make, assist, contested miss, strip and double-tip twice. No duplicate credit. Zero income after 30 idle seconds and zero self-funding. No more than 3 signatures per side even across OT. Ultimates are uncapped and repeatable, earned by charge (studio head, 17 Dec). All 16 Ultimate tell/counter cases still pass. |
| BF-05 · G5 | Finish containment, help recovery, contest and board attribution | On ten mirrored full-speed drives straight into a set square defender, 10/10 resolve as bowl-throughs (defender knocked aside, attacker slowed, ball kept, no foul). A contained, slowed handler's bowl-through produces a stumble ≤0.45 s and a speed loss of ≥30%. ≥8 clean wins when the defender overplays. Equal-Power inside seal wins ≥8/10 controlled boards. One highest-value defensive award per player per miss. |
| BF-06 · AI | Rescore ordinary continuations, tune spacing, shadow readiness | Across the same six lineups at 180 s, mean 9.5–14 s (target about 10 s), 1.0–1.6 passes/trip, ≤5% clock losses, ≥85% ordinary points, ≥30% assisted ordinary points, ≤10% changed shot choices in the shadow audit. Preserve legal open breaks. |
| BF-07 · HUD | Earned bars, cap pips, current award reason, final horn, shot feedback and seal cue | Show exact spendability on all four strips within one frame. No obsolete 30-turbo marker in this mode. Zero duplicated splashes/banners or obstructed control rings in 720p and 1080p captures. |
| BF-08 · G6 | Broadcast and Behind the Play | Broadcast stays the 2v2 default. In Behind the Play, rotate 180° once per confirmed change of possession. No flip on passes, tips, retained boards or same-side recoveries. Across 20 transitions, zero held-stick reversals, offscreen controlled catches or double flips. |

**Broadcast** is the left-to-right sideline camera and the 2v2 default. **Behind the Play** (`BehindPlay`) is the end-on camera and the 3v3 default. Behind the Play runs on a rail along the court’s lengthwise centreline. It stays a fixed distance behind the ball handler’s position along that axis. The camera faces straight downcourt toward the attacking basket, with no sideways tracking or yaw during possession. It swings 180° once per confirmed change of possession. The camera does not widen to keep every player in frame. The HUD shows edge indicators for off-screen teammates and opponents.

On wide cuts, verify that Behind the Play holds its centreline position, fixed setback and downcourt heading. Report handler-or-ball visibility and frontcourt rim coverage. Keep the samples separate. In Behind the Play at today's rate a viewer could see about nine reversals a minute. At target pace expect about five. A/B the two views on identical possessions, keep held input in its previous world direction until neutral, and log lost-ball frames separately from basketball pace. No camera or simulation slowdown to hide a bad handoff.

**Test order.** Use the archived control and one integrated batch. Check movement and ball travel, finish limits and ordinary AI, earned resources, then the continuous game clock. Hold seed/lineup pairs fixed. Report per-seed tails and recheck human play in both views. Multiple rules change together, so this comparison cannot isolate each effect. If attempts remain early, inspect lane and pass decisions before slowing feet further. Reject a slower result bought by idle dribbling, dead time or extra violations.

### Reproduction and limits

Run MeasureBasketball.py (studio reference `../Tools/MeasureBasketball.py`) with `python -B Tools/MeasureBasketball.py` from the repository root. It calls the existing Round 6 Balance reader (studio reference `../Game/Build/Round6/Balance.py`) on the two archived committed Scout logs in `Game/Build/R6Runs`, then reconciles possession events, field goals, meter income, scores and signature totals. Logs are local build products. The script accepts their paths as arguments. No new game run, table refresh, packaging or Demo changes were needed. The repository's [GDD](GDD.md) describes an earlier 180 s format. The INI, Scout timestamps and `FMatch::Step` take precedence for this snapshot.

| Seed | Seconds | Score | IDs / completed | Passes | Signatures used / reachable | Ultimates |
|---|---:|---|---:|---:|---:|---:|
| 13 | 90 | 8–8 | 13 / 12 | 5 | 4 / 5 | 0 |
| 42 | 90 | 6–8 | 15 / 14 | 5 | 6 / 6 | 3 |
| 73 | 90 | 13–15 | 15 / 14 | 2 | 5 / 6 | 2 |
| 404 | 90 | 5–10 | 14 / 14 | 1 | 7 / 7 | 1 |
| 119 | 60 | 6–5 | 9 / 8 | 5 | 5 / 5 | 1 |
| 97 | 90 | 9–12 | 15 / 14 | 3 | 3 / 3 | 2 |

Use `20261217-161931-892_oopFinal_sim.log` for the first four and `20261217-161630-083_oopStride_latest.log` for the last two. The AI FIXTURE rows preserve the exact IDs. The three passer/finisher lineups differ from today's standard batch. Do not count the duplicate Shipping 119 or unit-test events. Scout stops tied games at regulation.

Start ID 1 at the 1.00 s opening catch. Each outgoing ID's shared award timestamps the next award of possession, including its protected restart. Keep same-side boards, blocks to loose and second shots together. Use the last resolving action. Exclude five unfinished horn tails totaling 13.433 s from the completed mean. Thus (510 − 6 − 13.433)/76 = 6.455 s. The rate uses all regulation minutes. The audit also recorded 103,768 athlete live steps, roughly 432.4 s of four-player update frames or 5.34 per started ID. That is an activity proxy, not an exact shot-clock integral. For the next instrumented build, sum per-athlete XY travel and sample maxima by possession, phase and dt, excluding restarts and tagging authored moves. Also log ball XY/Z, active effect IDs and the shadow decision. Use those traces for true match speeds and causal attribution.

## Future items

Two 90 s halves are a future option to align each half with a music track. Testing keeps one continuous 3:00 game with no halftime, a 14 s shot clock and an 8 s offensive-rebound reset.

## Measurement handoff to B1

B1 owns the next run and `Tools/MeasureBasketball.py`. Check `Demo/latest/BUILD_INFO.txt` for the integrated pace revision. Reuse an existing six-game pair log or run `--run-latest` once after publication. Reuse AI’s `20261217-174918-540_trioAI_sim.log` (queued against `8c2fe2a`) via `--trio` once complete. The earlier `173801-574` request played zero games. Do not queue duplicate triples.

Compare against `1a2e2d6` and report seconds, pass attempts and planted screens per completed possession, ordinary and C/G dunk starts, direct special points and points on any-special possessions. Include clocks, lineup differences, failed gates and owners. The optional `--standard-pairs` control uses both `pressureFix60` and `pressureFix90` logs at `2a3ad62`. Those games are shorter and seed 119 has a different lineup.

## Blocks (18 Dec, studio head)

A block is **decided when the ball leaves the shooter's hands**, not by simulating an interception in flight. On a successful block, the ball's flight is guided straight into the blocker's palm, and it deflects on the animation's contact frame. **Reaction window:** the decision window **opens when the shooter starts the shooting motion (gather/rise) and closes 0.30 s after release** (data), always closing before the ball could pass the blocker's reach. Human reactions to release are about 0.2–0.3 s, so a window measured only from release would be unreachable. A block or jump pressed inside the window re-evaluates with that jump's timing and reach, which rewards fast reactions. The AI uses the same window with its normal reaction time. After the window, the decision is locked, and a late jump can't change it. On a failed block, the ball flies normally and the hand clearly misses. The animation sells a decision the game has already made.

**Ability rejections:** some heroes' skills and Ultimates grant a **late, super-high rejection**. Through per-ability data overrides on the same block function (no second path), the window extends up to the moment the ball starts descending toward the rim, along with a jump and reach multiplier and a closing burst. The blocker leaps, meets the ball mid-flight, and the ball's path bends into the palm on the contact frame. Without the ability, the normal window applies.

## Transition defense (18 Dec, studio head)

In transition the defense **sometimes** scrambles instead of chasing man-to-man. This is a situational choice: more likely when the ball is pushed fast, the offense has numbers or the rim protector is behind the ball, and less likely after made baskets. The base chance is about 40–50% in real transition threats (data). Otherwise defenders sprint back to their own man.
* **Rim protector:** the team's best shot blocker (highest Block/rim-protection rating on court, as data) sprints straight back to the rim and protects the paint.
* **The other two:** the nearest defender stops the ball, and the third sprints back to the middle or weak side.
* **Pick-up:** once the offense is set or the ball is stopped (about 2–4 s), defenders take whoever is nearest and settle back into man defense. Mismatches from the pick-up are fine.
* **Speed:** retreating defenders sprint, using turbo if they have it.
* **Applies to:** every AI defender. The human-controlled player does what the human does.

## Transition defense priority: paint, then the 3 (18 Dec, studio head, r13 playtest)

**Replaces the "sometimes scramble" rule above.** A player turboing in transition was always getting past everyone for a dunk. On every change of possession, **every** AI defender retreats in this priority, every time:
1. **Protect the paint first.** The first defender who can get back sprints, using turbo, to the rim and **gets ahead of the ball** below the free-throw line. Stopping the ball before the rim beats matching up.
2. **Then stop the ball and take the 3.** Once the paint is secured, the next defender who can get in front **picks up the handler** above the paint (from the free-throw-line extended to the arc). They square up with normal containment, slow the handler and force a decision. Blow-bys stay common but don't happen every time, and a sprinting pickup counts as a recovering defender. If the paint defender is the only one back, they hold the paint. The remaining defenders take the most dangerous shooters at the arc, corners first, then wings.
3. **Then match up:** once the ball is stopped or the offense sets, pick up the nearest man and settle into normal defense.
* Retreating defenders always sprint and use turbo when they have it. A lone turbo runner must not outrun a defender who started level or ahead.
* A runner meeting a set rim protector **isn't a breakaway**: it resolves as a contested finish or poster check. Real breakaways only happen when nobody can get back (a steal with every defender caught upcourt).
