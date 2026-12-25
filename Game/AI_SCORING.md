# B1 release checks for 3v3

### R11 compact HUD test build, 17 December 2026

The studio head extended the R10 two-check decision to R11 on 17 December 2026. The compact HUD test build uses the same six 180-second 3v3 fixtures. Only the pooled set-contact rate (at most 0.25 per completed possession) and native shot choice (six passes out of six) block AI acceptance. Missing or inconsistent evidence cannot qualify. Margins, pace and other AI targets remain informational. The full unit suite, package integrity and 3v3 Shipping smoke remain mandatory. Pair fixtures run separately for information.

Use `Game\Build\Run.ps1 latest -Revision release/r11` for publication. Watch.ps1 pins the local R11 tip by SHA. Only latest with an explicit test branch or its pinned tip uses this decision. Main, other releases and direct sims retain the full B1 diagnostics even when main points to the same commit.

Replay the scoped release log with `python -B Game/Build/Round6/TrioBalance.py $log --test-train release/r11`. Substitute `release/r10` for the previous build. Omitting `--test-train` gives the strict B1 grade. The legacy checks below remain recorded for review.

### R10 test build decision, 17 December 2026

The studio head directed the release owner on 17 December 2026 to use only two blocking AI checks for this 3v3 test build. Require at most 0.25 resolved ball-handler impacts with set defenders per completed possession across the six B1 fixtures, and passing 3v3 shot choice in all six games. Use the existing G5 stance or low-speed definition for each impact and the existing native shot checks. Keep the full unit suite and packaged 3v3 Shipping smoke mandatory. The two 2v2 fixtures remain informational.

Report score margins and pace (9.5 to 14 seconds), plus other AI diagnostics, without vetoing R10. Revisit margins and pace after this test build. This exception supersedes the general B1 release requirements below for R10 only. Preserve the full diagnostic reports and thresholds.

The published build at `2bdf91296cac51d8a304c3798c2a9c1abd79ea15` passed the full original audit before the decision. No waiver or rebuild was needed. See the [release record](../Demo/latest/BUILD_INFO.txt) and the recorded Scout log `20261217-234407-342_r10ShipTrio_latest.log`.

| Check | Observed | R10 status |
|---|---|---|
| Set-defender contacts | 18/99 = 0.182 | PASS |
| 3v3 shot choice | 6/6 | PASS |
| Units | 280/280 | PASS |
| Shipping 3v3 Solstice 119 | 4-4, six active slots | PASS |
| Mean margin | 2.67 points | Informational |
| Mean pace | 10.20 seconds | Informational |
| 2v2 smoke | Both passed | Informational |


**Release decision, 17 December 2026.** A candidate must pass the full unit suite, all six native 3v3 Scout games, the pooled B1 audit and the 3v3 Shipping smoke on the same revision. Keep the existing 2v2 simulation thresholds and failure reasons for diagnostics. Pair simulation results cannot block release or satisfy a required 3v3 check. Unit failures still block release in either format.

Grade the single [committed batch](PIPELINE.md#3v3-candidate-gate) against the six lineups in its revision of `Build/TrioFixtures.txt`. Each plays one continuous 180 s game with 18/8 clocks, earned charges, six active slots and one final horn. Reject missing, repeated or mixed fixtures, unexplained identity or score changes and incomplete evidence. The export SHA must match the requested candidate. Flag margins above six for review.

**3v3 pace decision, 17 December 2026.** The [studio head](../design/BASKETBALL_FIRST.md) accepted a pooled mean of about 10 s per completed possession. The inclusive band changes from 10–14 s to 9.5–14 s for 3v3 only. A mean of 8.9 s still fails.

| Pooled check | Required result |
|---|---|
| Pace | 9.5–14 live seconds and 1.0–1.6 pass attempts per completed possession. Shot-clock losses at most 5%. |
| Scoring | At least 85% ordinary points. At least 30% of ordinary points assisted. |
| Receivers | On each side in at least four of six games, one passer completes live passes to both teammates. |
| Finishes | Ordinary starts and posters within 3.5 m except eligible long C/G launches. Actual alley catches within 4.5 m. Gameplay tests verify breakaway eligibility. |
| Spending | Zero ledger or cap violations. Every actionable Ultimate served, zero skips and pooled median first-safe-to-fire delay at most 4 s when observed. |

Pool counts before dividing. Start at the opening catch at 1 s. Use the outgoing ID's change time, keep retained boards in the same trip and include a released shot resolved at the horn. Exclude interrupted tails from pace, pass and screen rates. T3 CHEST, BOUNCE, LOB and OOP count attempts. Match TRIO PASS to CONTROL with a passer for completed passes. A lob that goes straight to a dunk has a separate catch measurement. Count PICK plants, HELP rotations, SWITCH decisions and SHOTMIX releases separately. These counts cannot establish correct reads in the mirrored tests.

Use PACE SCORE for direct points and its any flag for points on a trip with a special by either team. TRIO ASSIST preserves credit even when both meters are capped. Check accepted spends against the revision's charge ledger. Match each personal Ultimate to the same athlete's next accepted spend and timestamp. A zero use limit allows repeated earned charges. Only historical capped games retire competing charges on a team spend with `left=0`. Preserve evidence of earlier skips. Report never-filled athletes, no-window charges, retired charges and unobserved fires separately. Empty timing samples are NA and earn no response credit. Missing pace or scoring denominators block release.

# RB-050 scoring review

The six 90-second lineups are from Build/Round6/Fixtures.txt. The baseline is 20261217-140842-223_opportunityScout_sim.log. The rerun is 20261217-141658-961_scoring_sim.log on 8c68a71. Both are local under Build/R6Runs. The first used a live checkout and the second a committed export with intervening Gameplay fixes. The scores describe two samples and cannot isolate a causal effect from one change.

| Seed | Before | After | Blocks before / after | Handle losses before / after |
| --- | --- | --- | --- | --- |
| 119 | 5-13 | 11-19 | 6 / 1 | 1 / 1 |
| 13 | 4-12 | 12-8 | 5 / 1 | 4 / 3 |
| 404 | 11-8 | 11-9 | 4 / 0 | 0 / 0 |
| 42 | 9-12 | 13-6 | 4 / 0 | 0 / 0 |
| 73 | 8-8 | 7-7 | 5 / 6 | 2 / 2 |
| 97 | 11-13 | 7-13 | 4 / 1 | 0 / 0 |

Combined points per game rose from 19.0 to 20.5, or 114/86 to 123/89 points per possession using AI HANDLES. Mean absolute margin rose from 4.0 to 4.5. Four games passed the six-point limit in each sample. No shot clock violations occurred. Posters went from eight to seven. The new sample has only 24 ordinary dunk launches versus 50 before, so the improvement in efficiency comes with a substantial shift toward jumpers. Keep tracking the mix.

## Why possessions failed

* On 119 and 13 the trailing teams each made one of four recorded rim attempts. In the baseline 23 of 42 ordinary takeoffs and four of eight Skywires were blocked across the suite. One other block came at a perfect release. The jumper timing was accurate on 33 of 34 graded releases. The other was at 89.95 on 13.
* On 13 Ji-Yeon blocked Sina's launches at 25.10, 35.62 and 63.90. Two hits were 1.90 seconds after launch. The planner previously ended its forecast at 0.90 seconds. Dunk_C has a 2.067 second contact marker. The AI now checks plausible authored ball paths and returning help at the normal perception delay, including a defender recovering from a lock. It excludes the previous take and uses base weights for legacy clips, without reading future animation rolls. Those weights approximate the pool because Gameplay can also discount legacy clips for approach speed and angle.
* On 13 the losing side fumbled three of seven moves. All three were behind-the-back moves by Handle 60 and 72 athletes. Ji-Yeon's three-spin chain ended in a shot, then a recovery and score. On 119 Val's spin fumbled at 48.82. Before the change low, middle and elite handlers lost 2/2, 5/30 and 0/23 moves respectively. Afterward the low group made no attempts, the middle lost 4/25 and the elite lost 2/40. The decision now charges the lost lane value and extra move time when there is a viable drive. No RNG, Handle bands or turnover rules changed.
* Seed 13 had no Ultimate activations in the baseline. On 119 Val's first tell started at 71.77 and Amara stole at 73.32. Camille's began at 78.18 and Mina countered at 79.40. Neither game shows a long Ultimate animation consuming multiple possessions.

## Gameplay review for the lead

On the rerun Camille scored four ordinary threes and Orbital Three on 119. Val's team scored 11 but lost by eight. Amara filled at 80.950. The AI ULT row shows 135 trigger checks and zero legal activations. AI UNUSED records her last on-role distance as 0.419 m. Val never committed an attempt on the last possession. Moves.cpp CanUltimate accepts RimCatch when the defender is free inside UltimateRadiusM and the shot or tell qualifies. ABILITIES_V2.json sets 3 m and explicitly includes distant shots. The handler cannot beat that coverage simply by stepping outside the arc. This rule can create a standoff. The log does not establish uninterrupted coverage on every tick. Review whether distant jumpers should remain covered when Amara stays at the rim. No counter was weakened and the AI does not deliberately sacrifice a shot.

On 42 the losing side made two of six threes with no fumbles or blocks. Saran forced Six Walls at 67.08 and Dani stole during Nour's tell at 86.48. These were genuine possession losses. The small sample does not justify changing shot odds or the margin gate.

## Follow-up with revised dunk selection and scoring setups

Run 20261217-144948-938_scoringBands_sim.log used the rebuilt shared modules and the new Defender and FadeFits requirements, before the paint-only rule change in a83adc8. The final six 90 s games all passed. The mean absolute margin was 2.17, combined points per game 20.83 and points per possession 125/86 (1.45). No gate threshold changed.

| Seed | Score | Served / eligible | Fills without a safe window |
| --- | --- | --- | --- |
| 119 | 11-11 | 3/3 | 0 |
| 13 | 8-9 | 2/2 | 2 |
| 404 | 15-10 | 1/1 | 2 |
| 42 | 13-11 | 0/0 | 3 |
| 73 | 10-6 | 4/4 | 1 |
| 97 | 10-11 | 1/1 | 4 |

Dunk launches went from 50 originally to 24 in the first revision and 41 in the follow-up (34 power, seven other). Blocks went from 28 to nine to 19, and posters from eight to seven to seven. The AI now scores a short-flight stop only against the weight of the matching clips. It checks a returning helper on longer takes after the launch is visible. A handler can move farther inside over a clear path if a shorter launch beats the current shot. The scoring mix still reflects all concurrent gameplay changes.

### Activations per athlete

Each seed column gives activations in that appearance. A dash means the athlete did not play. Fills and eligible charges are totals. All 11 eligible charges fired at the first safe decision. There were 12 additional charges without a safe decision.

| Athlete | 119 | 13 | 404 | 42 | 73 | 97 | Fills | Eligible | Fired |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| amara_okafor | 0 | - | - | - | - | - | 0 | 0 | 0 |
| camille_laurent | 1 | - | - | - | - | - | 1 | 1 | 1 |
| dani_reyes | - | - | - | 0 | - | - | 1 | 0 | 0 |
| defne_aksoy | - | - | 0 | - | - | - | 1 | 0 | 0 |
| freya_lindqvist | - | 0 | - | - | 0 | - | 1 | 0 | 0 |
| ishani_menon | - | - | - | - | - | 1 | 1 | 1 | 1 |
| ji_yeon_park | - | 1 | - | 0 | - | - | 3 | 1 | 1 |
| luana_ferraz | - | - | 0 | - | - | 0 | 3 | 0 | 0 |
| mina_takahashi | 1 | - | - | - | 2 | - | 3 | 3 | 3 |
| nadege_pierre_louis | - | - | 0 | - | - | - | 0 | 0 | 0 |
| nour_el_sayed | - | 1 | - | 0 | - | 0 | 2 | 1 | 1 |
| saran_batbayar | - | - | - | 0 | - | - | 1 | 0 | 0 |
| sina_taufa | - | 0 | - | - | 1 | - | 2 | 1 | 1 |
| soraia_vance | - | - | - | - | - | 0 | 1 | 0 | 0 |
| tala_dizon | - | - | 1 | - | - | - | 1 | 1 | 1 |
| val_kovacs | 1 | - | - | - | 1 | - | 2 | 2 | 2 |

ScoringSetup checks each of the four scorers starting outside her live band, requesting a legal catch, approaching on the ball and issuing the Ultimate when safe. The test isolates basic poke timing with a reach cooldown. In real games Ji-Yeon and Tala fired once apiece. On 42 Dani had three legal reads and Ji-Yeon one, all unsafe. On 97 Luana had three legal reads and no safe decision, then banked another charge. On 404 she filled on defense with 4.63 s left. These are repeated decision samples, not separate possessions. Actual safety remains an obstacle, particularly for close-range triggers. The setup test verifies reachability under controlled conditions, not a minimum frequency in play.

## RB-052 release recheck

The committed release samples compare eefa284 (20261217-151222-023_gp2MarkerShip_latest.log) and 7020481 (20261217-151733-978_arcRead_latest.log) in Build/R6Runs. Both use Build/Smoke.txt and the same Gameplay revision. The new candidate passed 111 tests, including Policy.PullUp. No gate or Gameplay changes.

| Seed | Seconds | Before | After |
| --- | ---: | ---: | ---: |
| 97 | 90 | 9?16 | 12?18 |
| 119 | 60 | 4?5 | 6?8 |

On 97 the first side took six threes. Ishani missed three consecutive perfect releases from 6.65, 6.47 and 7.28 m. All four misses from jumpers across both teams were contested. Luana took all three rebounds off Ishani's misses. The next possessions paid three points, three from Double Exposure and two from a dunk. The score went from 3?6 to 3?14. There were zero move losses. The only block was against Soraia. Perfect timing still leaves distance and pressure in Gameplay's Grade calculation.

The planner had been accepting the first good pull-up even when one more step had positive value. It now checks the next decision interval with Motor and Speed, rejects contact, preserves the three and the release buffer, and asks Grade again through Look. The delayed view now carries the arena scoring dimensions. Poke prediction uses HandleDelta for the full spin trajectory. The other handle forecasts already read MoveTiming, and the authored dunk forecast walks PowerDunks::Timing without a fixed clip list. No Fly Zone still goes through CanUltimate.

On the rerun, Ishani's corresponding three attempts came from 6.36, 6.43 and 6.28 m, with actual chances of 62%, 61% and 63%. She missed the first two and made the third. Her next two threes were open. The last two release games alone cannot establish overall balance. Seed 97 still reached the six-point margin limit. Three charges on 97 went without a safe window, including 34 legal but unsafe reads for Ishani. Seed 119 had no fills. Neither rerun fired an Ultimate.

## RB-053 alley-oop decisions

The first four games (oopReads2) produced eight attempts, four rips and one basket. Seed 73 failed the skill gate. The release policy now prices a rotating defender between Gameplay's open and screened odds using travel time, and declines throws that a defender can rip in place. The AI plans an ordinary jump on a copy through BeginJump and AlleyBlock. The live defender waits for the visible lob and normal perception delay, then jumps or runs into the receiver's path. A conventional lob is priced separately only when it would stay a conventional pass.

AI_TUNING.json pass.oopAppetite is 1.12 and pass.oopSoftCap is three attempts per team per 180 seconds. The soft cap raises the expected value required above the time-scaled budget. Gameplay owns the separate recent-repeat penalty. No gate changed.

### Published build 1a2e2d6

All six fixtures passed on this commit. The first four rows use 20261217-161931-892_oopFinal_sim.log. The last two use 20261217-161630-083_oopStride_latest.log. The Shipping check repeats seed 119 and is counted once. Counts are attempts / made baskets / ripped passes, charged to the throwing team. Only an ALLEY miss with a defender ID is a rip. A catch alone does not count as a made basket.

| Seed | Seconds | Home | Away | Home oops | Away oops | Score | Margin |
| --- | ---: | --- | --- | --- | --- | --- | ---: |
| 13 | 90 | Ji-Yeon, Sina | Ish, Luana | 1/0/1 | 1/1/0 | 8?8 | 0 |
| 42 | 90 | Ish, Val | Ji-Yeon, Luana | 0/0/0 | 1/0/1 | 6?8 | 2 |
| 73 | 90 | Ji-Yeon, Val | Ish, Sina | 1/0/0 | 0/0/0 | 13?15 | 2 |
| 404 | 90 | Luana, Defne | Tala, Nadege | 0/0/0 | 0/0/0 | 5?10 | 5 |
| 119 | 60 | Val, Mina | Camille, Amara | 0/0/0 | 1/0/1 | 6?5 | 1 |
| 97 | 90 | Ish, Nour | Luana, Soraia | 0/0/0 | 0/0/0 | 9?12 | 3 |

The first three games deliberately paired strong passers with finishers. Those six teams attempted 1.33 per team per three minutes. Across all games, five attempts in 1,020 team-seconds give 0.88 per team per three minutes, slightly below target. One scored, three were ripped and Ish blocked Val after the catch on 73. No team attempted twice in a game. Mean margin was 2.17. Five attempts are too few to establish a stable conversion rate.

Seed 119 on 7323c35 (ult4Paint) failed skills at 3/5. Val took ordinary power dunks from 7.43 and 7.47 m before reaching the 7 m signature band. The audit had already marked both approaches as reachable. The AI now checks whether the avoided gather buys enough time for a safe approach with the same or better expected points. The planner checks speed, motor, fuel, defender motion and the launch rules. On 1a2e2d6 she launched Skywire at 6.95 m and scored. The team skill audit reached 5/5 with the same 6?5 score. All 124 units passed and the Shipping check reproduced the score and skill use. The threshold is unchanged.

The live editorcapture on 13 (20261217-155257-058_aiAlleyLive_editorcapture.log) recorded the original pass before the rotation adjustment. The final rerun reproduced the same Ish-to-Luana lob at 2.92 s, catch at 1.30 s into Dunk G and basket at 4.60 s. The full games diverge later. Demo/Recordings/AI_AlleyOop_Ish_Luana_13.mp4 contains five seconds at 1080p30 with the offline stereo mix.


## RB-055 | Round 9 Ultimate tells and entries

An attempt starts at a paid offensive PLAY stage=tell. A completion requires launch and score, including a teammate's finish. A strip is a poke that cancels the tell. Defensive activations do not enter the denominator. No defensive counter cancelled a paid tell in these three runs.

The critic recorded two launches and seven strips in nine attempts. The six Scout fixtures below used the five review lineups plus 97. They do not reproduce the review venues. All checks used the same six seeds through Run.ps1. The logs in Build/R6Runs carry the prefixes tellBase, tellParent and tellEntry. Each table cell gives the score followed by completions/strips.

| Seed | Seconds | Round start 2506c12 | Before final setup f8cae47 | Final 00975aa |
| --- | ---: | --- | --- | --- |
| 404 | 90 | 5-2 (0/0) | 6-9 (0/0) | 6-9 (0/0) |
| 42 | 90 | 6-0 (0/0) | 10-8 (0/0) | 8-8 (0/0) |
| 119 | 90 | 6-9 (1/0) | 12-3 (1/0) | 12-3 (1/0) |
| 97 | 90 | 2-10 (0/0) | 6-6 (0/0) | 6-6 (0/0) |
| 117 | 120 | 6-4 (0/1) | 12-10 (0/0) | 14-13 (1/0) |
| 73 | 150 | 11-12 (2/1) | 11-19 (0/0) | 14-15 (1/0) |

Round start had 3/5 completions (60%), with strips of Dani at 0.533 s and Tala at 0.483 s. Final had 3/3 (100%) with no strips. The absolute number of baskets held steady. Defense, passing and lob rules changed during development. Only the last two columns isolate the final setup adjustment. Both include the new safety check. The adjustment added two completed attacks, both by Tala. Three attempts cannot establish the underlying success rate.

The forecast checks both defenders and the scorer's tell path, including reach already in flight, immunity at contact, recovery, team cooldown and defensive counters. A crossing defender can brake within hand range instead of coasting out of reach. The AI uses delayed positions and a separate preview stream. Receivers preview legal pockets before full. Handlers compare both screen shoulders, prefer another side on comparable entries, require a viable cut for a setup pass and resume regular shot, move and pass decisions when contained.

Both scorers fired all three attempts on their first safe read. Val waited 11.983 s after filling on 119. Tala waited 39.183 s on 117 and 48.300 s on 73. Median fill-to-fire for offensive attempts rose from 20.150 to 39.183 s. Eighteen charges across both roles ended without a safe window, including late fills. Earlier movement did not reliably produce earlier safe opportunities. No timing or score gate changed.

00975aa passed 134/134 units and five of six fixtures. The 90 s 119 score gate failed at 12-3 on both f8cae47 and 00975aa. This differs from the 60 s release smoke. No publication was attempted for RB-055.

## Full-court 3v3 policy and proposed gates

While carrying the ball, tap **B** on the gamepad or **F** on the keyboard to call a pick. The normal perception delay and screen cooldown apply. The nearest available CPU teammate sets a requested pick. The rated big sets an automatic pick. The screener rolls or pops while the other teammate stays wide. **Y/Q** near the paint is reserved for post-up and **RT + A** requests an alley-oop. On a human drive the help read and the weak corner use the same routes as CPU play. A legal kick-out can target either receiver. The pass locks to that slot through the throwing motion.

The ball determines the handler. Among the other two athletes, the higher `Finish + Power - Range - Handle` takes the inside role. Ties go to the lower slot. Each read prices the two catches against all three defenders. A tag favors the weak shooter and a defender staying home favors the pocket. The shared forecast must give a lob to the roller at least 0.60 before its value competes with a shot. Defense prices six assignments using arrival time, rating mismatch and switch cost. One helper trades marks with a beaten guard, stunts at the near shoulder and raises a hand. Contact never earns an offensive foul. Gameplay owns the bowl-through and keeps the ball with the driver. Shared lockdown, contest, seal and shot forecasts remain authoritative. Quick Match uses Gameplay's earned charge, Signature limits and repeatable personal Ultimates. The [shared tuning table](../design/AI_TUNING.json) supplies spacing and route timing in `partner`, pacing in `drive`, catch safety and lob thresholds in `pass`, and mark costs in `defense`. Import changes into `DT_Rules` before running Scout.

The [B1 checks](#b1-release-checks-for-3v3) cover the six seeded games. The following proposals supplement those checks. Keep all native failure reasons visible.

| Check | Proposed 3v3 acceptance |
| --- | --- |
| Reads | At least 16/20 correct pocket or corner choices and 16/20 single-helper rotations with recovery on mirrored setups. Three reciprocal marks, no second helper or second screener. |
| Spacing | Outside cuts and screens, target 4.5 m spacing and keep a 1.5 m drive lane. Count planted picks separately from collisions. |
| Contact | Target at most 0.25 resolved drives into set defenders per completed possession. Also report all carrier impacts, including moving defenders. |
| Balance | Both sides score in each game. Review any absolute margin over six. Target a six-game mean absolute margin of six points or less. |

When the ball is still in the backcourt the wing offers a diagonal outlet. After the initial probe, the wing comes level with the ball at 4.5 m spacing and then releases up the same sideline. On either clock, a handler outside ordinary shooting range can use a safe open advance if there is time for the receiver to finish. The same delivery and flight checks apply to both teammates.

The Scout `AI IMPACT` trace records a resolved G5 bowl before the defender loses stance or velocity. A set defender is in stance or moving at or below G5's `SetSpeedMps`. Count each impact once, including repeated contacts and contacts with a second defender. Exclude probes, off-ball cuts, post play, throws and committed finishes. `setImpacts` and `allImpacts` in the B1 report use the pace audit's completed trips, excluding unfinished tails. The old `AI DRIVE intoSet` prediction cannot measure these impacts. An older log with no impact instrumentation cannot establish a zero rate.

### Drive and kick

Run `python -B Game/Build/Round6/DriveKick.py <Scout-log>` on the same six fixtures as B1. Use `--misses` for each missed opportunity and `--examples` for drive kicks linked to a named helper, the open perimeter player, the catch and a follow-up. This report leaves the native and B1 checks unchanged.

* Sample physical positions at each decision during a carry inside `partner.setRangeM` at or above the downhill drive speed. Count a sample once if any teammate is within `defense.helpInM` of the basket, excluding timed rolls and backdoor cuts. This uses a 3 m circle as the paint proxy. The target is near zero. The weak side drifts to the corner and the strong side lifts. Both aim beyond the arc with the boundary buffer and braking tolerance.
* A help window starts with the shared Advantage receiver. Require a legal receiver outside that circle with at least `pass.openM` separation and no open finish. Include locked handlers. Score a non-lob pass to that player within 0.4 s of the first qualifying read. Keep the full sample and show subsets for perimeter shooters and active drives at that first read. Target at least 60% to an open shooter. A pass attempt and a completed catch are separate events.
* Join each pass to the next matching control in the same possession. Count a rim attack within 0.5 s or a midrange or three-point release within 0.8 s. A release takes priority over a generic attack marker on the same or preceding frame because commitment to a jumper can produce both events. Count at most one response per catch. Read passes per completed possession, contact and shot checks from the matching B1 report.

### Drive spacing on the six fixed games, 18 December 2026

Each run used the same six 180-second 3v3 fixtures. The control `3add821a` restored the earlier offense on `6bf087e1` with the same reporting, defense, ratings and rules. The gather comparison `d50ff50c` adds the AI and tests from `5834865a` to that same base. The corresponding Scout logs in `Game/Build/R6Runs` are `044408-930_spacingMainBefore`, `044315-481_spacingMainGate` and `051557-081_spacingGather` on 20261218.

Main `4ab571eb` also clears a middle runner on a wide drive before the handler turns toward the rim. The main run `20261218-055713-703_spacingR12Final_sim.log` reproduced the gather column with the updated shot reach check. All 311 unit tests, six native fixtures and strict B1 passed. The new wide-drive case is covered by `T3.Policy.DriveKick.Space` on both ends with human and AI handlers.

| Measure | Earlier offense | Third candidate AI | Gather and baseline spacing |
|---|---:|---:|---:|
| Drive samples with a non-exempt teammate in the paint | 199/1820 (10.9%) | 84/1915 (4.4%) | 47/1754 (2.7%) |
| Timely kick on open drive read | 1/25 | 26/33 | 20/30 |
| Timely kick on open drive read beyond the arc | 0/14 | 20/26 | 19/29 |
| Catches on those perimeter kicks | No attempts | 13/20 | 12/19 |
| All drive kicks caught | 1/1 | 18/26 | 12/20 |
| Immediate jumpers / attacks on those catches | 0 / 1 | 10 / 7 | 6 / 6 |
| Timely kicks including stationary and locked reads | 1/48 | 37/66 | 31/61 |
| Completed possessions | 103 | 109 | 108 |
| Seconds / passes / screens per possession | 9.908 / 1.369 / 1.524 | 9.652 / 1.633 / 1.330 | 9.520 / 1.593 / 1.278 |
| Help rotations / turnovers | 107 / 5 | 107 / 17 | 106 / 16 |
| Mean absolute score margin | 7.50 | 8.83 | 4.83 |
| Set contacts per possession | 0.233 | 0.174 | 0.185 |
| Shot checks / clock losses | 6/6 / 0 | 6/6 / 0 | 6/6 / 0 |

The gather run passed 309 unit tests, six native games and strict B1. Both receivers caught passes in five games for A and six for B. Seed 97 was the exception. On drives the offense passed to 65.5% of open perimeter targets within the window. Including stationary and locked reads, the perimeter figure was 28/56. Twelve of 29 open perimeter drive reads produced a catch. Interceptions and non-driving reads remain important when reviewing the footage.

To find a completed help read in the gather Scout log, use `--examples`. Seed 404, possession 5 has helper 2, open shooter 5 at 48.850 s, release from 4 at 48.933, catch at 49.200 and three at 49.367. Seed 73, possession 3 has a catch at 29.817 and an attack at 29.983.

The separate live controller review of `ce81e87b` found both teammates outside the rectangular key for at least 90% of drive time in 43 of 58 groups across seeds 119, 404 and 73. That review includes cutters and rollers and predates the gather change. Recheck the pause at the block in 73 trip 15 and the turn toward the baseline in 404 trip 21 in a new package. The Scout sample cannot certify either live sequence.

### Breakaway integration, 18 December 2026

The fourth package at `8372910e` included the new breakaway and catch rules. The breakaway planner overrode mandatory backcourt outlets on seeds 404 and 97. On 404 it also forced a zero-EV dunk against Raptor Dive. The planner now keeps the verified advance to the runner ahead. A certain stop at the rim with time left allows a kick or a step to clear the passing lane. In 404 trip 16 the pass left slot 0 at 163.833 s, reached slot 2 at 164.367 and led to an uncontested three at 165.733.

| Measure | Fourth package AI | Integration fix `a8a00455` |
|---|---:|---:|
| Native games / shot checks | 4/6 / 5/6 | 6/6 / 6/6 |
| Set contacts / completed possessions | 19/118 | 18/122 |
| Clock violations | 0 | 0 |
| Non-exempt paint samples | 33/1486 | 34/1508 |
| Open perimeter kicks during drives | 18/27 | 18/28 |
| Completed drive kicks / attempts | 14/19 | 14/19 |
| Jumpers / attacks after those catches | 9 / 5 | 9 / 5 |
| Seconds / passes / screens per possession | 8.634 / 1.415 / 1.169 | 8.515 / 1.402 / 1.148 |
| Help rotations / turnovers | 98 / 21 | 101 / 22 |
| Mean absolute score margin | 10.33 | 11.00 |

The `061503-877_spacingCounterLane` batch tested `b7ec55b2`, which differs from `a8a00455` only in coordination notes. All 317 unit tests passed and both receivers caught a pass for each team on all six seeds. Replaying the R12 release audit on the saved batch passed. The strict audit still failed on pace below 9.5 seconds. The open perimeter rate including stationary and locked handlers was 32/54 (59.3%). The new code requires a fresh packaged replay.

### R13 contact during a probe, 18 December 2026

The steering check now follows the handler's next motor step through a decision tick and braking distance. It can brake even when the stick already points away from a defender. It uses the last perceived guard, the existing hip clearance and G5 closing speed. The new check skips transition, opening outlets, fresh catches, urgent plays and earned advantages. After the first swing, the planner favors an available dribbling lane over another unforced exchange during setup. It keeps pressure releases, cuts, scoring feeds and necessary advances.

P1 QA inbox `092209-316` tested `bb236f09` on the same six 180-second 3v3 fixtures as `169a9ef2`. Reproduce with the strict B1 audit, DriveKick, ScreenMetrics and AdvantageMetrics on `Game/Saved/Proof/spacing/r13ProbeFinal/spacing-e43adbf793a944eda50a773466270203/sim.log`. Both team sizes share steering and the offense planner. The full suite passed 322/322, including ProbeBrake and Reversal. All six native checks and the strict pooled audit passed with unchanged thresholds.

| Measure | Before | After |
|---|---:|---:|
| Set contacts / completed possessions | 24/108 (0.222) | 18/107 (0.168) |
| Seconds / possession | 9.514 | 9.681 |
| Passes / possession | 1.565 | 1.542 |
| Screens / possession | 1.324 | 1.355 |
| Help rotations | 84 | 84 |
| Turnovers / clock losses | 15 / 0 | 12 / 0 |
| On-drive perimeter kick within 0.4 s | 20/33 (60.6%) | 20/27 (74.1%) |
| Immediate shot or attack on a caught drive kick | 17/17 | 18/18 |
| Non-exempt paint occupancy during drives | 19/1643 (1.2%) | 36/1746 (2.1%) |
| Mean absolute score margin | 3.50 | 6.83 |

The contact target applies to the pool. In seed order 119, 13, 404, 42, 73, 97 the new counts were 1/18, 1/19, 4/15, 2/17, 5/18 and 5/20. The six fewer contacts came from 13 and 42. Seeds 404 and 73 remained above 0.25 individually. Both teams still used both outlets in every game. The ordinary point share of 81.8% was informational.

### Post-r12 half-court pace, 18 December 2026

The handler brings the ball across a square guard under control and can see an approaching screen through the delayed court sample. A live lateral dribble draws the guard to the pick. A stalled, sealed pick can trigger a swing to the other outlet. After the entry and swing, a pause alone no longer triggers another pass during the initial probe. Low teammates clear the lane early. A clean advancing pass to a runner can survive crossing half court, while the handler still owns the finish inside the rim attack range. The same planner serves both team sizes.

The P1 QA inbox ran six 180-second 3v3 fixtures in order 119, 13, 404, 42, 73, 97. Compare `spacing/r12ContactProof/spacing-1410c4446745437ba297de9f58515b1e` with `spacing/postR12PaceFinal/spacing-920521f800d5457c920bbbdfba936fd6` under `Game/Saved/Proof`. Use the strict B1 audit and run DriveKick, ScreenMetrics and AdvantageMetrics on each sim.log.

| Measure | R12 baseline `112ba5b7` | `169a9ef2` |
|---|---:|---:|
| Completed possessions | 122 | 108 |
| Seconds per possession | 8.515 | 9.514 |
| Passes per possession | 1.402 | 1.565 |
| Planted screens per possession | 1.148 | 1.324 |
| Contested screens | 40 | 55 |
| Help rotations | 101 | 84 |
| Turnovers / clock losses | 22 / 0 | 15 / 0 |
| Mean absolute score margin | 11.00 | 3.50 |
| Contacts with set defenders per possession | 18/122 (0.148) | 24/108 (0.222) |
| Drives with a non-exempt teammate in the paint, by sample | 34/1508 (2.3%) | 19/1643 (1.2%) |
| Open perimeter kick within 0.4 s on drives with no free finish | 18/28 (64.3%) | 20/33 (60.6%) |
| Shot or attack after a caught drive kick | 14/14 (9 shots, 5 attacks) | 17/17 (7 shots, 10 attacks) |
| Attack or rim attempt after beating a defender | 216/267 (80.9%) | 213/249 (85.5%) |

The new run passed 321/321 tests, all six native checks and strict B1. Both teams used both receivers in every game. The pace and perimeter kick rate are close to their lower bounds, and contact increased within the limit. The broader perimeter rate including stationary handlers was 28/49 (57.1%). The ordinary point share of 75.9% remains informational. No changes to help speed, clock rules or audit thresholds.

### R12 contact regression, 18 December 2026

The six 180-second games crossed the 0.25 set-contact limit more than once. Use the exact revision in each log. A normal QA inbox request treats its SHA as a minimum ancestor and tests main at admission. The historical checks used the inbox reader and executor with the indicated committed snapshots in the P1 queue. Their logs are in `Game/Saved/Proof/spacing/round8Contact/bisect-<SHA>/sim.log`. Other rows use archived Scout or candidate logs.

| Revision | Change or comparison | Set contacts / trips | Rate | Shot checks |
|---|---|---:|---:|---:|
| `0c8341d6` | Real-speed help with timing tests, before spacing | 22/105 | 0.210 | 4/6 |
| `9b6dbce2` | First package, including both help commits | 21/108 | 0.194 | 5/6 |
| `a28d0a94` | Parent of the live kick read | 25/106 | 0.236 | 5/6 |
| `559f26fa` | Live kick, earlier spacing and clock decisions | 34/118 | 0.288 | 6/6 |
| `d7f4d8b6` | Animator 15 yaw check | 24/108 | 0.222 | 6/6 |
| `dbe3f132` | First buildable commit after the carry-beat change | 29/108 | 0.269 | 6/6 |
| `236731ec` | Parent of the near-side exit | 29/108 | 0.269 | 6/6 |
| `313aadae` | Near-side exit | 32/110 | 0.291 | 6/6 |
| `d11f495e` | Animator 15 blend check | 41/110 | 0.373 | 6/6 |
| `c286f3a6` | Second package | 32/115 | 0.278 | 6/6 |
| `fb4433d7` | Second package with only the braking fix and its tests | 19/108 | 0.176 | 6/6 |
| `112ba5b7` | Current offense with BF3's rim and wide-catch rules | 18/122 | 0.148 | 6/6 |

The first adjacent regression above was in offense. Seed 97 went from zero contacts in 20 trips to nine in 25. After the rate had recovered, the next increase came with `7fef8ed7`. This revision failed compilation with C4456 in `AthleteView.cpp`. The local comparison `63f1f678` applied only the variable rename from `dbe3f132` to it and produced the same 29/108. The extra contacts were on 119 (+2) and 13 (+3). The first differing Scout records were a different redirect on 119 and a different behind-the-back hand on 13. This comparison does not establish a change to player speed. The historical builds from `dbe3f132` through `313aadae` also failed the separate HandleRhythm unit.

The matched second-package experiment isolates the offense fix in `2e97b1af`. The handler forecasts a moving defender across the next read and leaves braking distance before the defender plants. A defender clearing the lane leaves the full exit speed available. Both help changes stayed in place. BF3's new rim rule came after the second package. The R12 release check uses the pooled rate, native shot and outlet checks, and clock losses. The strict report still flags 8.515 seconds per possession.

### Shared planner verification, 17 December 2026

These main builds used the same six 180-second fixtures. Seconds, passes, planted screens and set impacts are per completed possession. Help counts are totals. The help reader changed between the first two runs, so their rotation counts are not comparable. These are integrated snapshots with concurrent gameplay changes.

| Revision and Scout batch | Trips | Seconds | Passes | Screens | Help | Set impacts | Mean absolute margin | Both receivers A / B | Clock losses |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Before merge `03fbf97e` ? `211834-478_trioPickCheck` | 111 | 9.470 | 1.523 | 1.117 | 470 | 0.108 | 4.33 | 6/6 ? 6/6 | 0 |
| Shared planner `1ec46bf2` ? `213503-415_aiUnifiedTrio` | 122 | 8.597 | 0.615 | 1.451 | 171 | 0.197 | 8.50 | 5/6 ? 4/6 | 0 |
| Shared outlets and late releases `8fb1a038` ? `224108-644_trioLaunch` | 118 | 8.942 | 1.051 | 1.407 | 237 | 0.347 | 7.67 | 6/6 ? 6/6 | 0 |

**B1 failed on all three builds.** On `8fb1a038` all 282 unit tests passed, including the covered roller forecast and the post-block launch against a two-second clock. There were no lob attempts in these six games. Scout recorded 41 set contacts among 89 carrier impacts, 27 switches, 125 catches from 126 targeted passes, 10 Signatures and 22 Ultimates. All 22 actionable Ultimate windows were served. Ordinary points were 154/170, with 54/154 assisted. This run predates the pooled POWER change in `81a7f589`.

The last batch missed pooled pace. Native score checks failed on 119 (20?7), 42 (23?10) and 73 (15?6). Shot checks failed on 13 (14?13) and 404 (18?14). Seed 97 passed (12?18). The proposed contact and mean margin targets also missed. No threshold changed.

### Accepted 3v3 AI candidate

`5b63e4e2facad50c2cdd4d557e19db9fde697e13` passed 246/246 tests, all six native Scout games and the B1 audit. Recheck with `python -B Game/Build/Round6/TrioBalance.py Game/Build/R6Runs/20261217-195338-425_trioAI_sim.log`. These six lineups were also used for tuning. The results describe that fixed sample. No extra seeds, altered shot odds or score-dependent rating changes were used.

| Seed | Score | Margin | Trips | Seconds/trip | Throws/trip | Plants/trip | Helps | Switches | Both A/B |
|---|---|---:|---:|---:|---:|---:|---:|---:|---|
| 119 | 13-15 | 2 | 16 | 11.05 | 1.00 | 0.81 | 6 | 8 | yes/yes |
| 13 | 7-8 | 1 | 16 | 10.38 | 0.94 | 0.69 | 3 | 9 | no/no |
| 404 | 13-12 | 1 | 16 | 11.10 | 0.88 | 0.81 | 9 | 9 | yes/yes |
| 42 | 10-10 | 0 | 18 | 9.90 | 1.33 | 0.67 | 8 | 7 | yes/yes |
| 73 | 12-8 | 4 | 17 | 10.27 | 0.88 | 0.82 | 3 | 8 | yes/no |
| 97 | 14-15 | 1 | 16 | 10.89 | 1.50 | 0.69 | 12 | 8 | yes/yes |
| Pool | 137 points | 1.50 mean | 99 | 10.58 | 1.09 | 0.75 | 41 | 49 | 5/6 and 4/6 |

Six incomplete tails were excluded from the 1047.45 seconds, 108 throws and 74 plants. No clock violations, missing targets or missing shot records. Defne caught two passes from Luana on 404. Ordinary baskets accounted for 129/137 points, including 56 assisted points. Teams spent 15 signatures and all four actionable Ultimates within the caps. No alley-oop occurred in the games. RollerForecast verified the clear cut and defended apex. This revision predates G2's open-lane burst in `4cedd4bb`.

After an outlet, allow time for a screen and read the roll before taking a guarded jumper. The trigger radius is 7.2 m and the 1.2 s swing interval matches the return lock. A defender switches within 1.65 m and shows a 1.4 m cushion to a shooter. A single helper trades marks per penetration until the ball moves or the handler retreats. On the last trip, a runner can finish a forward pass without reserving a full jumper windup.

### First 3v3 measurements and 2v2 parity

The [six-game audit](../Reviews/3v3/Balance.md#triple-fixtures) covers `691123a1` only. Run `20261217-182834-051_trioAI_sim.log` passed 226/226 tests. The 93 completed possessions averaged 10.96 seconds, 1.02 passes and 0.31 planted screens. The six games had 12 help rotations, 17 switches, no clock violations and an eight-point mean absolute margin. Six signatures and one Ultimate spent earned charge within the limits. No lob was attempted.

The score check failed on 404, 42, 73 and 97. The 42 skill check failed at 1/3. One passer found both teammates on side A in 3/6 games and side B in 2/6, below four each. The missing shot on 119 and intercepted throw on 42 remain audit gaps in that batch. `c97b10a4` records both at release. The next candidate also has G2's roller query, M1's motion requests and `6d3b2e6c`. That change gives a clean earned shot an early window and reverses the previous completed feed when two open, risk-free perimeter catches are within `pass.value.open`. Mandatory feeds, cuts, Ultimate setups and pocket reads retain priority. The six games do not measure those changes.

The `182842-438_trioPairsA_units` and `trioPairsB_units` runs held gameplay and data at `8c2fe2ac`. The control used the earlier pair policy from `c132a4c` and passed 152/152 tests. Enabling the shared policy passed 155/155. Across Strategy, OneMinute and Attract, all 75, 99 and 167 gameplay and AI event payloads matched in order. The same 341 rows also matched the measured `691123a1` run. This checks the 3v3 integration in isolation. The separate BF-06 pair retune postdates the comparison.

## RB-057 | On-ball pressure in pairs

The point defender closes on the delayed catch position and uses the normal stance and turbo inputs. Gameplay owns the approach, plant, shuffle speed, contact, fatigue and turn to pursue. The AI never writes a defender's transform. At the center line the defender shows the weak hand. On a wing the defender guards the inside shoulder and uses the shared boundary direction. The shade is shallower when that direction favors the handler's strong hand. The shared animation takes priority over an idle raised palm. Shot contests and attempts to block still have their own priority.

Tune defense.closeoutDistanceM (2.5 m), cushionM (1.30 m), minCushionM (0.95 m), paceExtraM, handleExtraM, shooterTrimM (up to 0.35 m at shooterRange 75) and angleStrength (0.90) in design/AI_TUNING.json. Gameplay bounds the usable stick and engagement radius. The verification uses the shared profile, including the 3 m/s lateral limit and normal 150 ms perception at 20 decisions/s.

Run.ps1 pressureFix60 and pressureFix90 on 2a3ad62 with Build/Round6/Fixtures.txt passed 149/149 tests and six Scout fixtures. Only 119 runs for 60 seconds. The other five run for 90 seconds. PPP is total points divided by controlled possessions.

| Seed | Score | Possessions | Near sideline after pressure | Stops | PPP | Margin |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| 119 | 8-6 | 14 | 1 | 2 | 1.00 | 2 |
| 13 | 6-8 | 14 | 2 | 7 | 1.00 | 2 |
| 404 | 13-9 | 15 | 0 | 7 | 1.47 | 4 |
| 42 | 11-8 | 14 | 1 | 1 | 1.36 | 3 |
| 73 | 4-8 | 14 | 0 | 2 | 0.86 | 4 |
| 97 | 6-11 | 15 | 0 | 4 | 1.13 | 5 |
| Total or mean | 98 points | 86 | 4 | 23 | 1.14 | 3.33 |

AI PRESSURE counted zero confirmed sideline forces. That strict count requires a continuous lock, a goal-side defender between the handler and the middle, at least 0.8 m of outward travel and entry within hand range of the sideline. The wider observational count in the table uses AI PRESS clip changes. On four possessions the same defender and handler were observed under pressure inside and then outside 5.15 m from center, at least 0.8 m farther out. These were 119 possession 7, 13 possessions 2 and 4, and 42 possession 3. The defender may have lost and recovered position, so these are not confirmed forces.

A drive stop requires a rimward speed of at least DriveSpeed against a goal-side mark, followed within MinHoldS by containment by that defender and rimward speed at or below MotionMps without a shot hold or layup. A fresh acceleration can start another drive in the same possession. The metrics are observational and never affect decisions.

## BF-06 - 2v2 pace release - 17 December 2026

Published 292cbdd25893fd6b05dd6d1be5788d9a9624b20d. The committed release job 20261217-202451-491_bfShip_latest passed 247 tests, Solstice Scout 119 at 60 s (4-7), Scout 97 at 90 s (9-6) and Shipping 119 at 60 s (4-2). No qualifying outlet on either short 119 run. Scores differ across targets. Neither short run establishes an outlet completion rate.

The six full games below are the live pre-publish 20261217-202304-078_bfEarn_sim diagnostic using Build/Round6/Fixtures.txt. The B1 archive uses different lineups on 13, 42 and 73. This is not a matched comparison with that archive. No gate thresholds changed.

| Seed | Score | Margin | Skill use | Outlets made / chances | Gate |
|---|---|---:|---:|---:|---|
| 119 | 17-17 | 0 | 75% | 0/0 | Pass |
| 13 | 13-12 | 1 | 100% | 0/0 | Pass |
| 404 | 15-16 | 1 | 100% | 1/1 | Pass |
| 42 | 22-19 | 3 | 100% | 0/0 | Pass |
| 73 | 16-14 | 2 | 100% | 0/0 | Pass |
| 97 | 21-17 | 4 | 100% | 0/0 | Pass |

MeasureBasketball.aggregate against the published data counted 121 completions in 1055.133 live seconds, 109 passes, 199 points and one shot clock violation. Mean margin was 1.83. The 8.72 s and 0.90 passes per completion trail the 10-14 s and 1-1.6 targets. One violation per 121 trips meets the clock target. No ordinary launch exceeded 3.5 m, no catch exceeded 4.5 m and zero charge ledger discrepancies were found. The shot mix was 57 threes, 7 midrange, 11 layups, 4 dunks and 30 power attempts. Four drive stops and zero strict sideline forces were recorded.

Oop attempts use Gameplay's live decision and forecast at most 10 times per second per team, with a 0.60 floor. Team B scored its one attempt on 13. Team A missed both catches on 404 at a forecast of 0.61 each. No rips or slam blocks. Conversion of 1/3 trails 55-70% with too few trials to infer calibration.

The AI uses the same launch limits and pass facing as Gameplay, checks for pursuit during exposed moves, and plays the defender's hip instead of parking under the rim. The handler preserves turbo against a set defense, seeks a diagonal first pass, pushes a three-possession comeback and uses safe earned finishes before additional setup moves.

### Included changes verified by ancestry

- G1 passing and post play - be66b68a, 5aea95e3, e9c2a925.
- G2 dunk limits and lobs - 31ab62c6, 5c013d36, 27352c20, 4cedd4bb.
- G3 pace, shot clocks and horn - c323d2f7, 5340cd17, 518b57ee, 031df121, 9abc297e, 5694076e, c542c8d1, 1159d0e1.
- G4 charge and finish rules - c132a4c7, 23f1818f, 2e7bd10d, 7e13416a. Later format scaling 63a6234f came after the release pin.
- G5 contact - f8cae475, 6612ea84, 30b2b7fd, 180b77f1, 35f57048, ff61a4c4.
- Shared bakes - 1b84422e, 1a883684, 7e13416a.
- AI - 8809483d, 5481f88b, cb3072ba, 292cbdd2.

### Match recording

The editor capture from an isolated export of the published revision used seed 13, the Round6 lineup, Solstice, Broadcast and the deterministic stereo mix. It matched the 13-12 Scout score. All 10935 frames decoded at 60 fps, including 2.25 seconds of final score hold. The local 1080p master and 720p H.264 CRF 26 slow, AAC 128k faststart copy are in Demo/Recordings. Taildrop to e13thinkpad returned exit 0 for RIMBREAKERS_Broadcast_2v2_13_292cbdd2_720p.mp4. SHA-256 e46765df3e43394ba3ab77498b3a4810f2706fdc40938ab0dffc14f5356cd615.

## Playing the advantage, 18 December 2026

The handler and off-ball support use `HoopsAI::Advantage` on the perceived court. After losing the guard, the handler takes a finish or the fastest safe shoulder. A real rotation identifies the teammate the helper left before marks changed. She cuts on her side of the lane. The handler checks G2 through `OopValue` and the ordinary delivery forecast before feeding her. The matching catch carries the advantage forward. A second rotation can send the next pass to the third player. A show alone leaves the original assignment intact.

For a six-game batch, run `python -B Game/Build/Round6/AdvantageMetrics.py <log> --seeds 119 13 404 42 73 97`. Within 0.5 s, `drive-or-rim` credits a rimward command at gameplay drive speed or a measured attack. The stricter `rim` column requires half a metre of progress outside a dribble animation or a finish, excluding jumper gathers. A blocked or interrupted command can satisfy only the first measure. A kick must match a real throw to the vacated teammate. The kick attack column counts progress, a gather, a shot or a direct alley-oop. A turnover stays in the denominator.

| Six 180 s games | Drive or rim | Half metre or finish | Kick attacks | Set contacts per completed trip | Shot checks |
|---|---:|---:|---:|---:|---:|
| Before cuts, `95f5abb2` / `235712-469_pickSustainSix` | 271/321 | 219/321 | 13/19 | 15/111 | 6/6 |
| Shared cuts, `77e911aa` / `235816-456_spacingRelay` | 255/304 | 206/304 | 7/9 | 17/110 | 6/6 |
| R11, `53c0bb84` / `000537-888_r11Compact` | 293/334 (87.7%) | 222/334 (66.5%) | 14/17 (82.4%) | 15/115 (0.130) | 6/6 |

R11 includes the shorter shoulder forecast in `024c454a` and concurrent screen changes. The 80% target is met for attack starts. Measured progress alone remains below 80%. The 60% kick target is met even with the stricter measure. The graded sample has only 17 kick-outs. All 291 units passed, including the mirrored rotation, shoulder, and G2 finish tests.

## Help defense after an advantage, 18 December 2026

### Visible rotations after R11

The first read reserves one defender. That guard stays on the original assignment until the reaction time expires. The roster's Guard rating supplies defensive IQ. Ratings of 50 or lower take 300 ms and a rating of 100 takes 200 ms, with linear interpolation between them. The time already spent perceiving the play counts toward the delay. The next decision can add up to 50 ms at 20 Hz. A visible pass cancels pending help. A guard already showing against a pick continues through contact without waiting twice.

The helper turns at the ordinary body yaw rate and brakes while facing more than 60 degrees away from a distant target. Steering requests an ordinary paid sprint and the shared motor accelerates and brakes. A bowl ends the run immediately. G5 then owns the forced stumble.

`T3.Policy.Help.VisibleRun` checks both rating endpoints, with and without sprint fuel, on both courts. `T3.Policy.Help.Possessions` measures actual centre displacement each frame. It times the first help order and the first approach within 0.50 m of the moving shoulder target separately. Report the count of arrivals with the mean because early shots, passes and changes of control may end the run before the helper reaches the target. The earlier 300 ms results below measured only the order.

For controller review add `-HelpTrace` to a `-PadTrace=<path>` run. Join `<path>.help.tsv` to the pad recording by case and frame. Track XY by slot across changes of mark, including a switch or a pass. `pending` is still on the original mark. `helper` identifies the decision, while `help_run` marks its free athlete executing the route. The switch flag persists and the screen, bowl, stun and air fields show when other actions control movement. Never connect the last position of one staged case to the first position of another.

### Visible run measurements

The before run used `6468c50a`, a measurement-only change to `5dda4dfc`. The after run used `0c8341d6`, which differs from `c24a5174` only in test fixtures. Each court had 24 blind-screen starts across seeds 119, 13 and 404. The first order includes perception. Arrival is measured from contact and averaged over arrivals only.

| Court | First order, ms | Arrivals | Mean arrival, s | Peak running speed, m/s | Points allowed |
|---|---:|---:|---:|---:|---:|
| 2v2 before | 167 | 13/24 | 0.767 | 6.016 | 38 |
| 2v2 after | 267 | 16/24 | 0.797 | 6.002 | 44 |
| 3v3 before | 167 | 16/24 | 0.992 | 5.855 | 20 |
| 3v3 after | 267–317 | 12/24 | 1.113 | 5.740 | 28 |

In the original route-only measurement, 13 pair frames and six trio frames exceeded sprint speed, peaking at 7.522 m/s. All 19 were forced bowl stumbles. They accounted for two apparent pair arrivals. The holdover route made the first lateral shove look like part of the closeout. No controlled baseline step exceeded sprint speed. The after run had zero over-cap frames across 980 pair and 919 trio steps, including the paid-sprint and coasting checks. Compare runner logs `012515-499`, `020005-844` and `020005-812`. The [six-game audit](../Reviews/3v3/Balance.md#visible-help-after-r11-18-december-2026) counts all advantage possessions separately.

### Earlier matched trials

`HelpRead` uses the delayed court and the shared `Advantage` read. A helper comes level with the shoulder of a handler whose Range exceeds both Finish and Power. Against a driver the helper drops to rim depth. Both targets stay to the side of the drive. On an approaching screen the screener's defender shows or drops by that same rating comparison. The point defender can go over against a shooter or under against a driver only with sight or a legal teammate call.

When the screen wins, the showing defender takes the handler if available. The third defender takes the vacated shooter and the beaten guard fills the remaining assignment. On a visible kick-out the rotating guard keeps the closeout through the flight. The other defenders recover inside their marks with hands up. A new catch clears the previous closeout.

`T3.Policy.Help.Possessions` starts from a blind G5 screen on both sides of both rims, for two handler profiles and three seeds. Timing runs from the clip until a teammate takes the help route with a hand up. Points include second chances until control changes. Each profile has 12 trials.

| 3v3 revision | Within 300 ms | Slowest | Shooter points | Attacker points | Opponent points / advantage trip |
|---|---:|---:|---:|---:|---:|
| R11 `53c0bb84`, 000537-888 | 24/24 | 167 ms | 16 | 9 | 25/24 (1.042) |
| Shared recovery `9082eab4`, 001947-336 | 24/24 | 167 ms | 12 | 9 | 21/24 (0.875) |
| Revised outlet selection `520da338`, 002126-401 | 24/24 | 167 ms | 12 | 9 | 21/24 (0.875) |

For live games, `AdvantageMetrics.py` reports `opponent-PPP-after-beat`. It counts a completed possession once if any guard was beaten. Multiple rotations or offensive boards do not create extra trips. Six-game results were 131/101 (1.297) on R11, 120/88 (1.364) on `9082eab4` and 130/88 (1.477) on `520da338`. The matched starts improved. The live samples did not show a scoring reduction. Shared setup, passing, and rebounding also changed between these builds.

## Shared screens, 17 December 2026

Both formats use WantsScreen and PlayScreen. An accepted B call immediately dispatches the nearest available CPU. A pending or planted screen keeps priority over a charged catch setup. An attached defender (Over or Under) sends the screener back wide. A beaten guard (Caught or LaidOut) allows the shared advantage read to attack the gap. Defender navigation uses visible approaches and eligible help calls. The automatic screen decision preserves the emergency outlet and the cut against two defenders.

Local editor automation 193336-660 hudFinalReads passed 280/280, including PressureAndCall, ContactExits, PairPickPriority, SwitchAndRecover and TellRelay. Scout 215259-442 advCloseout used the shared editor modules on the same three seeds per format as 212013-463 advAfter. These are integration samples with concurrent changes. They cannot isolate the effect of a single commit.

| Format | First pressure covered within 1.5 s, earlier | Later | Within 2 s, later | Points / completed screen trips | Laid out / contested |
|---|---:|---:|---:|---:|---:|
| 2v2 | 10/74 | 53/80 | 56/80 | 78/50 | 2/18 |
| 3v3 | 42/92 | 35/74 | 38/74 | 66/45 | 0/19 |

ScreenMetrics counts the first pressure on each carry in a completed possession, including short touches which end before a pick arrives. One trip can include several carries. Results include all 180 seconds.

| Seed | 2v2 | Failed checks | 3v3 | Failed checks |
|---|---:|---|---:|---|
| 119 | 15-13 | skills | 18-10 | score |
| 13 | 8-16 | score | 17-10 | score |
| 404 | 16-14 | shot | 13-10 | outlet |

The 2v2 seed 119 skill event at 154.633 s (Val, possession 16) counted an approach to signature range. It does not establish that a safe dunk was available. Help rotated at 155.283, contact redirected Val at 155.633 and her contested jumper scored at 160.950. Projecting help and sprint cost for the signature in 6607d42f left the result unchanged. All release thresholds remain in force.
