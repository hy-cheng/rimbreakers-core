> **Historical reference.** These notes describe earlier studio builds. Commands, branches and asset locations are archival. Use the [3v3 build guide](../README.md) and [current contribution policy](../CONTRIBUTING.md).

﻿# RIMBREAKERS continuous builds

From the repository root in Windows PowerShell, use `$run = '.\Game\Build\Run.ps1'`. The runner needs Python 3.12 on PATH, Git with the local LFS objects and UE 5.9 at `the former engine installation`. The old `R6Run.ps1` entry point forwards the same arguments. Keep using the queue for Unreal and UBT.

## Continuous publish checklist

1. Owners send QA Batcher the exact revision and affected units. Land tested changes on local main once compilation and targeted checks pass. Keep main playable and describe each landing in plain English in the commit subject. No freezes or release trains.
2. The Windows task **T3 Continuous Publish** watches local main while signed in. It batches nearby commits until the tip is stable for 15 seconds and all runner lanes are free. It skips unchanged game inputs and ignores uncommitted files. There is no timed build. See `Game/Build/R6Runs/continuous.status`.
3. The Build lane exports the pinned game, compiles it, validates maps and assets, packages Shipping, runs Shipping smoke and both packaged Xbox sweeps. Success writes a build number, SHA and `CHANGES.txt` from game commit subjects, rotates `Demo/latest` to `Demo/latest_prev`, installs the new package and queues prune. Keep both playable builds.
4. On failure keep the previous build live. Check `& $run status` and `Game/Build/R6Runs/continuous-failure.txt` for the log and landing owners. Owners fix or revert promptly. The watcher skips the failed SHA. For a transient failure use `& $run latest -Revision main -Agent retry` after resolving the cause.
5. Run AI and performance measurements only for owner work or on request. Only run a critic review at the studio head's request. None are publish gates.

Use `Game/Build/Watch.ps1` to install and start the watcher or `-Stop` to disable it after the current build. It starts again at sign-in when enabled. Use `Run.ps1 runner-tests` for offline checks.

Numbered release policies below are historical and superseded by this checklist.

## Committed QA inbox (paused for r13)

The anim15 preset or `"armAudit":true` checks all 16 athletes in three full 3v3 games. Shipping repeats this on cooked meshes. Both upper arms within 5 degrees of bind for over 150 ms fail in any state. Free arms also fail if both extend within 40 degrees of the shoulder line with at most 32 degrees of elbow bend for over 150 ms. Use `"armReplay":true` for the seed 73 Behind Play switches, inbound resets and help recovery. The replay saves arm logs and controller traces in the request folder.

Add `"blockTiming":true` to a custom QA inbox request to run the r13 human-speed Y profile, timed contest distances and ability controls. The output folder includes the generated pad scripts, results and frame-level block traces. Run on its own with `"units":[]` or alongside the trio audit.

Add `"farColour":true` (or a shot object) to check far-player texture streaming. It captures Solstice Behind the Play, seed 119, frame 540 at 1920x1080 twice, offscreen: once with `r.Streaming.FullyLoadUsedTextures=1` as the fully resident reference and once as configured. It fails when more than 150 pixels (HUD rows excluded) differ by a summed RGB delta above 144. Regressed streaming measured about 430 pixels; capture noise stays under 40. `"farColourCVars":["-dpcvars=r.Streaming.FullyLoadUsedTextures=0"]` tests the streamer without the r13 safety CVar. Both stills land in the output folder.

For committed main checks use `python Game\Build\RequestQA.py anim15 stride` from the repo root (presets `anim12`, `anim14`, `anim15`, `anim16`, `hud`, then a destination label). For custom checks write a unique temporary file and rename to `Game\Build\QA\requests\<id>.json`, for example `{"requester":"anim16","commit":"9e10ae98","destination":"carry","units":["T3.Policy."],"seeds":[119,97],"length":90,"shots":[{"camera":"DribbleFollow","scenario":"trio","arena":"Solstice","seed":119,"frame":360,"frames":60,"resolution":[1280,720]}]}`. Use your local main SHA as a minimum ancestor. The watcher (`python Game\Build\QAInbox.py --watch`, start once per desktop session, omit the flag to drain once) polls every five seconds and takes all waiting requests at P1 admission on exported main HEAD. The full suite is cached per SHA, filters select verdicts (default `T3.`, empty skips the gate). Seeds use pair starters by default. Use `"sim":"trio"` for committed 180-second TrioFixtures, with optional seed selection (all six by default for anim12 and anim15). Shots use Broadcast, BehindPlay, DribbleClose or DribbleFollow with pair, trio, DribblePractice, InputProof or ReticleProof. Use a zero-based frame or time in seconds at 60 Hz, one frame for PNG or 2 to 300 for MP4, even 16:9 up to 1920x1080. Look under `Game\Saved\Proof\<requester>\<destination>\<id>` for result.json and media before normal pruning. Keep uncommitted feature builds sparse, release packaging and staged critic playtests separate, and long renders such as ValPoly at P2.

## Separate queue operations

| Who | Job |
|---|---|
| Everyone | `& $run status` shows running batches, priorities and wait times. |
| Lead, gameplay, HUD | `& $run units -Agent hud` builds the editor and runs T3 tests. For compile only use `build`. |
| AI, balance | `& $run sim -Batch -Agent ai -MatchLength 90` adds the six Round6 fixtures after units. Add `-Tables` when updating data tables. |
| HUD, animator | `& $run editorcapture -Agent hud -Seeds 119 -StillRoot Game\Saved\HudCheck` captures a full game with the current code. |
| Environment, hair, kit, animator, audio | `& $run content-check -Agent audio -Arena Solstice -Assets /Game/Hoops/Audio/MUS_Match_Gemini_B` checks live content and saves a quick PNG. |
| Studio | Launch `Demo/latest/Play90.cmd` and read `Demo/latest/CHANGES.txt`. |
| Release | The main watcher submits the fast gates on the Build lane. |

## Queue and gates

Use P1 for targeted checks and continuous publishing. Keep measurement jobs separate.

Each caller gets a log and PASS or FAIL line under `Game\Build\R6Runs`. TIME lines exclude queueing. Use `python Game\Build\Round6\Balance.py <sim-log>` for CSV. Explicit `-Seeds 119,97` uses starters. Add `-Fixtures Game\Build\Round6\Fixtures.txt` to select mixed lineups. Scout uses real FMatch steps at 60 Hz without rendering or audio. `-Speed 0` is unpaced, `-Speed 20` caps at 20×. Run `& $run determinism -Seeds 119 -Speed 20` after building to compare all AI audit records at 1× and 20× on copied modules. This checks repeatability only. Check balance separately with sim.

For a quick pass on the most recently built C++ with current data, use `& $run sim -Cached -Agent ai -MatchLength 90`. This bypasses UBT on the content lane. Leave off `-Cached` for C++ verification, table refreshes or units. For build, units or sim against a clean export of local main, add `-Committed`. Jobs share builds only for the same input version. Explicit fixture files are read from the live checkout.

### Baked table parity gate

`T3.Rules.BakedTableParity` runs in every units job and blocks release like any other unit test. It rebuilds DT_Rules (QuickMatch) and DT_AbilitiesV2 from the authored sources through the same code as `-Tables` (`BakeCourtRules` and `BakeRoster` in `Source/T3Hoops/RulesBake.h`). It then compares every reflected field, including nested structs, arrays and map entries, with the shipped tables. A new UPROPERTY is covered automatically. A failure names the field, for example `DT_Rules field QuickMatch.Pass.OopReadHz is stale: baked 0.000000, authored source 10.000000. Re-bake DT_Rules`. To fix it, run units with `-Tables` and commit `Game/Content/Hoops/DT_Rules.uasset` and DT_AbilitiesV2 together with the JSON or code change. Committed lanes export every bake source listed in `BAKE_SOURCES` in `Build/Release.py`. When the bake starts reading a new file, add that file there too. Otherwise committed units fail with "Rebuild DT_Rules from authored sources".

### Game windows stay off the studio head's screen (studio rule, 18 Dec)

* Agent game and editor launches use `-RenderOffscreen` wherever possible: stills, `-frames` captures, autotests and Scout. Otherwise launch minimized and unfocused (`Start-Process -WindowStyle Minimized`, or Python `STARTUPINFO` with `SW_SHOWMINNOACTIVE`). A visible window must never take focus.
* Captures that need a real window go through the runner, and the job closes the game when it ends. A failed or aborted job kills its game process before it returns.
* No game window may be left running after a job. Before you report, check that none of your `T3Hoops*.exe` or `UnrealEditor*` processes are still alive.
* 18 Dec 11:03-11:07: BF2's Shipping LOD capture (`bf2lod_shiplod`, `-frames` on a visible 1920x1080 window) ran a fixed 60 Hz simulation at about 3 fps because it saved a PNG every frame. On screen it looked like extreme slow motion. That capture now runs with `-RenderOffscreen`.

### CPU cap: one heavy Unreal job at a time (studio rule, 18 Dec)

On 18 Dec the desktop sat at 100% CPU. Three Shipping games and three ffmpeg window captures were running outside the queue at the same time as a Build-lane sim. The runner now enforces these caps:

* **One heavy job.** Build, Content and Render jobs share the `Global\T3HoopsHeavy` mutex and also check the other lanes' `.active` files. Only one of them runs at a time, so cached sims on the Content lane now wait for the build lane. Units runs -nullrhi on its own copy and is the one light lane allowed beside a heavy job, and only while machine CPU is below 60%. A waiting job logs `Waiting for the heavy-job slot`.
* **Priority across lanes.** Each lane's ready head bids in `R6Runs\heads\<lane>.json`. When the slot frees, the best bid takes it: priority first, then the oldest request. A running job is never preempted. A bid is ignored after 15 s without a refresh, for example a render waiting for memory. A new bid waits 3 s so every ready head can bid first. The 45-minute P2 to P1 safeguard still applies, and the bid carries the raised priority.
* **Below-normal priority.** Every queue client sets itself to BelowNormal, and so do all its children: UBT, UBA, the editor, UAT, ShaderCompileWorker, packaged games and Capture.ps1.
* **Cores.** These caps are defined in one place, `Pipeline.capped`, which `stage()` applies to every runner launch in every project: T3Hoops, T3Cinema in `Demo\.render`, the lane copies and the per-agent scripts that call `stage`. UBT through Build.bat and RunUAT `-ubtargs` gets `-MaxParallelActions` of at most 75% of the logical cores, which is 12 of 16. The memory budget can lower it further, and a smaller value someone asked for is kept. UBA honours it. Every UnrealEditor gets one `-ini:Engine:[DevOptions.Shaders]` override, `Pipeline.shader_caps`: at most 8 ShaderCompileWorkers (half the cores), at priority -1. UAT cooks get the same override through `-AdditionalCookerOptions`, and Capture.ps1 editor captures through `T3_SHADER_CAPS`. Commandlets ignore the percentage setting, so the override sets `NumUnused` directly.
* **Nothing outside the queue.** Nobody launches UnrealEditor, UnrealEditor-Cmd, UAT/UBT, packaging, packaged-game sessions or captures outside `Run.ps1`. Hand-driven reviews go through `Run.ps1 capture` or `autotest`.

### Queue throughput (BF3, 17 Dec)

* **Shared builds across the queue.** A plain units, build or sim request on the same inputs now joins the batch served next, even when other jobs sit between them. Same inputs means the live checkout, or the same pinned commit. A live editor capture without `-Scripts`, `-Tables` or `-Speed` also hosts them: one editor build, then the shared suite and Scout, then its capture. `-Tables`, `-Scripts`, `-Cached` and `-Speed` requests still keep their FIFO place, so no bake or import moves.
* **Early answers.** Units and build requests in a shared batch get their PASS or FAIL as soon as their stage ends. They no longer wait for the host's Scout or capture. Each request still has its own log and result, and gates are unchanged.
* **Exact-commit reuse.** After a completed `units -Committed` suite (PASS, or FAIL from a red test), the verdict is saved in `R6Runs\unit-cache\<sha>.json`. A later `units -Committed` on the same SHA is answered at once. Its log says `Reused <verdict> for <sha> from <original log>`. A crash or editor exit is never cached. Add `-Fresh` to force a rerun, for example for a suspected flaky test. Live units always run.
* **Position and ETA.** Each waiting request writes `QUEUE position=N/M eta~Xm` to its own log when the head changes, at most once a minute. `Run.ps1 status` adds `eta~Xm` per waiting job. The estimate uses typical lane times: units 1.5 min, sims 1.5 min plus about 3 s per fixture-minute, captures 1 min plus 30 s and 2.2 × the match length per seed. Requests that will join an earlier batch count as free. Watch your own log rather than polling with long watchers. Clients started before this change keep the old batching until they finish, so early ETAs can be optimistic.
* **Not changed.** A pin is never skipped because a newer commit is queued. For data-only sims use `sim -Cached` on the content lane, which already runs alongside builds. Live units moved to their own lane and priorities are now enforced, see the next two sections.
* **Measurements, 17 Dec 17:00 to 21:30 Build-lane logs.** 160 requests, 1.28 requests per batch, lane busy 3.9 h of 4.7 h. Real waits: median 4.9 min, p90 39.5 min. Units median 4.1 min, p90 38.4 min. Replaying the same arrivals and run times FIFO under both policies, units wait drops from median 9.5 and p90 36.2 min to 4.2 and 20.1 min. Sim p90 drops from 16.2 to 9.1 min, and captures stay level (p90 32.1 to 30.8 min). `python -B Game\Build\TestPipeline.py` covers absorption, hosting, ETA, early answers and reuse.

### Units lane (director decision, 17 Dec)

* **What runs there.** Live `units` without `-Committed`, `-Batch`, `-Tables`, `-Scripts`, `-Cached` or `-Speed` runs the unchanged `T3.` suite on the Units lane (mutex `Global\T3HoopsUnits`, queue `R6Runs\units-queue`, `Run.ps1 status` shows it). It never waits behind captures or sims, and no link has to replace a DLL a running suite holds. All waiting units requests share one suite run.
* **Which build it tests.** Every accepted link of the live checkout writes `R6Runs\editor-built.json`: the module files it produced (size and time), when the link started, a fingerprint of `Source`, `Plugins` and the descriptors, and the build log. The record is deleted when a relink starts. It is ignored while `editor-unverified` exists or once any module file differs from it. A request runs on the lane only if a link covers it: the link started after the request was made, or the source is unchanged since a link with stable inputs. That is the guarantee a build lane batch gives.
* **When it needs a link.** Otherwise the request first queues one `<tag>-build` on the build lane. That build joins any batch on the same inputs and is answered at the link. The request then runs on the lane. If the lane still cannot verify a covering copy, the request runs build and units on the build lane exactly as before. Everything goes to the request's own log: `UNITS LANE` lines, the link output, the set used and the log of the link it came from.
* **Never a half-copied set.** The lane copies the recorded files into `Game\Saved\UnitsLane\sets\<id>.<pid>.tmp`. It checks every size and that neither the record nor the live files changed during the copy, then renames the folder to `sets\<id>`. Only then does the project's `Binaries` junction switch to it, under the Units mutex with no lane editor running. Older sets are deleted after the switch. A copy that would leave under 50 GB free on A: is refused, and the request falls back to the build lane. A set is about 160 MB with symbols. A: had 1.1 TB free on 17 Dec.
* **Same data as the live editor.** The lane project mirrors the committed export: `Game\Saved\UnitsLane\design` and `ArtSource` and the project's `Content`, `Config`, `Source`, `Build`, `Anim` and plugin folders are junctions to the live folders. Only `Saved` and `Intermediate` are the lane's own. Deleting `Game\Saved\UnitsLane` is safe: on this machine PowerShell `Remove-Item -Recurse` and Python `rmtree` remove the junctions and leave the live folders intact.
* **Limits.** `units -Committed` still builds the export on the build lane, with the exact-commit cache. A request that needs a new link while a capture or sim holds the live DLL still waits for that batch to link, but not for its suite.

### Priority policy (director decision, 17 Dec)

* **P0** is the release train only: a request naming `-Revision release/rN`, a commit that only a `release/rN` branch holds (or its tip), `check-latest` while `Demo\latest` holds such a commit, or any request with `-ReleaseBlocker`. Since 18 Dec, release-train P0 without `-ReleaseBlocker` also needs the release owner's agent name (`r<N>...`, such as `r12Review`). Anyone else's P0 drops to their class ceiling, logged as `PRIORITY P0 -> P1: <agent> is not the release owner`. Use `-ReleaseBlocker` only for items the release owner or critic is gating. Kept P0 lines name the owner.
* **P1** is bug-fix verification and unit runs: units, build, `-Committed` pins, `-Batch` sims, `latest` on main, `check-latest`, `determinism`, content checks, imports and renders.
* **P2** is feature sims (live sims without `-Committed` or `-Batch`, including `-Cached`) and editor captures (`capture`, `editorcapture`, `autotest`).
* **Starvation safeguard** (director decision, 17 December 2026). A P2 request that has waited 45 minutes runs at P1. Its own client rewrites its ticket, so every client sorts the queue the same way, and logs `PRIORITY P2 -> P1: waited 46 min (starvation safeguard after 45 min)`. It then keeps its FIFO place among P1 requests, ahead of anything submitted after it. Clients started before 23:30 on 17 Dec do not age.
* The runner lowers a request above its class and never raises one. The request log says why, for example `PRIORITY P0 -> P1: P0 is reserved for the release train (release/rN revisions, their publish and Demo/latest checks) and -ReleaseBlocker; bug-fix verification and unit runs run at P1`. A kept P0 is logged too, as `PRIORITY P0 kept: release train (release/r10 commit 569ea123)`. A bug fixer verifying with a sim uses `-Committed` or `-Batch` to run it at P1.
* `latest` accepts only the current main commit.

<details>
<summary>Historical release policies and investigations</summary>

### R13 critic review, 18 December 2026

The director requires the release owner to stage the committed local release/r13 tip with `& .\Game\Build\Run.ps1 candidate -Revision release/r13 -Priority P0 -ReleaseBlocker -Agent r13First`. The runner writes the package to Demo/r13_candidate. Run `& .\Game\Build\Run.ps1 runner-tests` for the isolated pipeline, arm audit and QA inbox regressions.

The six blocking results are the full unit suite, 3v3 behaviour, Shipping smoke, the packaged controller sweep, the packaged arm audit across all 16 athletes and the QA inbox far-colour comparison on the same pinned editor export. The colour comparison uses the existing seed 119 reference and threshold above. Keep both PNGs under the run's far-colour directory. Report pace and scoring balance as information only.

Notify the Xbox critic with the full SHA. Request the full checklist including B and signature moves, walk band, human-timed blocks, Auto and LB availability hints, two-pad Team Select, off-ball arms through recoveries and resets, badge clutter, distant kit colours and possession pace. Wait for release before replacing the candidate. Promotion requires `CRITIC PASS r13 <full SHA>`, six green results, matching branch tip and the reviewed archive digest. Use Release.promote_candidate, retain latest_prev, prune as below, retire the clean T3-r12 worktree if present and post the SHA.

**3v3 only, studio-head decision 19 Dec 2026.** Run only 3v3 fixtures, seed banks, gates, captures and critic checks. All reports cover 3v3 exclusively. AI Help Defense owns the breakaway scoring blocker.

**Studio-head test policy, 19 Dec 2026, 00:32 Eastern.** This replaces per-owner acceptance. Land after compilation and targeted tests for the change and directly affected suites. Include logging before landing. Send filters, log markers and coverage needs to QA Batcher. No individual full suites, acceptance games, stills or progress captures. Use existing evidence for diagnosis.

After all 13 rows land, Release pins committed main to release/r13. QA Batcher owns the integration hook in the single candidate job. Run full units once and one combined 3v3 batch with the six standard and six +1000 transition fixtures. Include packaged Xbox sweeps, Shipping smoke, arms and far-colour checks on that SHA. Collect stills and short clips in this same bundle.

Owners read the shared logs for dribble outcomes against 50/25/5/20, openness bands and green rates, ability-shot apexes, transition pickups and angled turbo runs, zero AI exits in both banks, lockdown use, triple-threat holds, finish usage, frame steal/block/rebound shares and stats counts. For a failure, the affected owner fixes it and QA Batcher reruns only affected units or seeds together. Preserve unaffected evidence and its source revision. No full re-batch. Run the full human-speed critic checklist after integration passes. Keep pace and balance informational. Require exact CRITIC PASS r13 SHA and green release gates before promotion.

**Final r13 scope, 19 Dec 2026.** The director requires all 13 rows on the R6_SPLIT.md release board, including their integrated checks. The Xbox critic checks every applicable row on the exact packaged SHA. Keep 0bd09e29 as a baseline only.

* **Zero AI out-of-bounds events.** Check both AI ball handlers and off-ball players on the sidelines and baselines, including cuts, catches, chases and defensive recovery. Report any unforced exit with seed, player, possession and clock. Require zero AI out-of-bounds turnovers in the six standard 180-second Scout games and zero in the six transition games (studio reference `../Reviews/3v3/R13Transition.md`) with matching lineups and seeds increased by 1000. The release runner checks the live turnover events in each CPU-only fixture independently of the native match verdict. Keep the transition logs separate from B1 scoring and exclude human controller probes.

* **Transition turbo runner vs a defender level or ahead.** On the virtual Xbox pad at human speed, test both starting positions separately. For each, run straight to the rim and at 10, 20 and 30 degrees to either side. Report angled outcomes separately from straight runs. Record the initial gap, available turbo and finish. Under [BASKETBALL_FIRST](../design/BASKETBALL_FIRST.md), the first defender sprints back with available turbo and gets ahead of the ball below the free-throw line. A lone defender holds the paint. With help, the next defender picks up the handler and the others cover perimeter threats, corners first. Verify a set rim protector triggers a contested finish or poster check. A made contested dunk can be valid. Include a genuine breakaway with everyone caught upcourt as a control.
* **RT held within 2.5 m.** With turbo available, check immediate lockdown engagement, the pulsing red ring and LOCKDOWN portrait label. Track the 0.7-0.9 m follow gap through direction changes. Compare lateral speed with ordinary defense for the same athlete (+15-25%). Verify hounding footwork, low active hands and hard slides. Release RT and verify disengagement.
* **The AI uses lockdown.** Include ea5dc198 and fda264b9 in the final cut. Report each seed's `AI LOCKTIME` live guarded seconds, locked seconds and meanGap. For the 20-35% target divide total locked seconds by total live guarded seconds across seeds. Weight the pooled gap by locked seconds. Report unavailable ratios when the denominator is zero. Match the defender's `locked_down` flag in HelpTrace to the replay. The separate `contained` flag alone does not establish lockdown.
* **Dribble move outcome mix.** On an Xbox pad, make about 20 B moves against a set AI defender at even ratings. Count each resolved move once. Report sample size, counts and percentages for neutral, bite, severe bite and turnover against 50%, 25%, 5% and 20% respectively, each within 8 percentage points. Fail if every move ends in a turnover. Verify AI and humans share the [read and steal windows](../design/CONTROLS.md) and that AI timing, fake reads and overcommitment show human-like errors. Fully test contextual B moves and check LT+B signatures separately. Exclude right-stick dribble flicks, side-to-side doubles, half-circle spins and stick strips from all r13 critic, manual and pad trials. Keep gameplay and existing passing automated units. Right-stick dribble failures do not block r13 or trigger retries. Keep lockdown, recovery, repeated moves, signatures and RT+B blow-bys out of the baseline sample.
* **Shot meter.** Check jumpers and layups in both cameras on the packaged build. A semi-transparent halo follows the ball, stays the same size throughout the hold and fades outward over no more than one ball diameter. The glow must match the grade as it changes from red → yellow → green → yellow → red. Verify the ka-ching sounds only on your own green shots. A solid, filled or banded meter blocks release.
* **Player rings.** Check every player ring for direction indicators. Any facing marker blocks release. Verify that the P1/P2 arrows and pass crosshair remain visible when applicable.
* **Animation quality.** During the r13 pass, rank unrealistic or broken animations by severity in the critic's animation notes (studio reference `../Reviews/Anim/r13_critic_anim_notes.md`). Only T-poses, frozen animation and a ball detached from the player block release in this review. Record unnatural stepping, sliding feet, jitter, stutter and pops as follow-up notes for the animators.
* Recheck moving layup timing in traffic and in open space on the final build. Record press, release and scoop times alongside the meter and movement.

### R12 critic review, 18 December 2026

The release owner pins a local release/r12 commit and runs `& .\Game\Build\Run.ps1 candidate -Revision release/r12 -Priority P0 -ReleaseBlocker -Agent r12Review`. A complete package can go to `Demo/r12_candidate` for iteration even when a gate fails. A red build returns failure and cannot be promoted. Play3v3.cmd opens a 1600 by 900 window with Behind the Play and the input display on. The live demo stays in place.

Post each staged SHA on the release board and to the human-speed Xbox critic. Wait until the critic has finished using a candidate before replacing it. Re-cut after owner fixes. For final promotion, require all owner reports, all four gate results and the critic's exact `CRITIC PASS r12 <full SHA>` message. Verify the recorded archive digest and branch tip with Release.promote_candidate. Rotate the tested archive into latest, retain latest_prev, run Build/Prune.ps1, remove the previous release worktree as described below and post the published SHA. A rebuilt package requires another review.

### Release policy from 18 December 2026

The studio head deferred balance until further notice. This supersedes the earlier release profiles for all publications, including watcher pins. Report score margins, close games, ordinary, assisted and special points shares, opponent points per advantage possession and win-rate parity for analysis only. Do not tune play to keep scores close.

Require the full unit suite, six complete 3v3 fixtures with valid evidence, set contacts at most 0.25 per completed possession, all six native shot checks including rim and breakaway decisions, and at most 5% pooled clock violations. Keep the packaged 3v3 Shipping smoke. Before rotating the demo, run BF1's committed Controls3v3.pad against that same package and require a passing row for every case and a passing summary. A missing sweep blocks publication. Pair fixtures remain informational.

### R11 compact HUD test build, 17 December 2026

The studio head extended the R10 two-check decision to R11 on 17 December 2026. The compact HUD test build uses the same six 180-second 3v3 fixtures. Only the pooled set-contact rate (at most 0.25 per completed possession) and native shot choice (six passes out of six) block AI acceptance. Missing or inconsistent evidence cannot qualify. Margins, pace and other AI targets remain informational. The full unit suite, package integrity and 3v3 Shipping smoke remain mandatory. Pair fixtures run separately for information.

Use `Game\Build\Run.ps1 latest -Revision release/r11` for publication. Watch.ps1 pins the local R11 tip by SHA. Only latest with an explicit test branch or its pinned tip uses this decision. Main, other releases and direct sims retain the full B1 diagnostics even when main points to the same commit.

Replay the scoped release log with `python -B Game/Build/Round6/TrioBalance.py $log --test-train release/r11`. Substitute `release/r10` for the previous build. Omitting `--test-train` gives the strict B1 grade. The legacy checks below remain recorded for review.

### R10 test build decision, 17 December 2026

The studio head directed the release owner on 17 December 2026 to use only two blocking AI checks for this 3v3 test build. Require at most 0.25 resolved ball-handler impacts with set defenders per completed possession across the six B1 fixtures, and passing 3v3 shot choice in all six games. Use the existing G5 stance or low-speed definition for each impact and the existing native shot checks. Keep the full unit suite and packaged 3v3 Shipping smoke mandatory.


Report score margins and pace (9.5 to 14 seconds), plus other AI diagnostics, without vetoing R10. Revisit margins and pace after this test build. This exception supersedes the general B1 release requirements below for R10 only. Preserve the full diagnostic reports and thresholds.

The published build at `2bdf91296cac51d8a304c3798c2a9c1abd79ea15` passed the full original audit before the decision. No waiver or rebuild was needed. See the release record (studio reference `../Demo/latest/BUILD_INFO.txt`) and the recorded Scout log `20261217-234407-342_r10ShipTrio_latest.log`.

| Check | Observed | R10 status |
|---|---|---|
| Set-defender contacts | 18/99 = 0.182 | PASS |
| 3v3 shot choice | 6/6 | PASS |
| Units | 280/280 | PASS |
| Shipping 3v3 Solstice 119 | 4-4, six active slots | PASS |
| Mean margin | 2.67 points | Informational |
| Mean pace | 10.20 seconds | Informational |

### 3v3 candidate gate

* **INFO · 3v3 finish variety.** Run `python -B Game/Build/FinishUsage.py` offline against the existing integrated logs. Record the measured SHAs, AI finishes, primary clips used / available and unused count from FINISH_USAGE (studio reference `../design/live/FINISH_USAGE.md`). Flag coverage gaps or later selector changes. No separate game run or pass threshold.

**Studio-head decision, 17 December 2026.** [Basketball First](../design/BASKETBALL_FIRST.md) targets about 10 live seconds per completed possession. For 3v3 only, the pooled mean must fall within **9.5–14 s inclusive** (previously 10–14 s). All other thresholds stay unchanged.

The AI owner submits one committed Scout request per candidate. Use `& $run sim -Committed -Revision $sha -Agent trioAI -Fixtures Game\Build\TrioFixtures.txt -MatchLength 180` with the full candidate SHA and matching fixture file. Reuse that request's log even if the engine reports FAIL. Do not add a second smoke for 119. The pair fixtures retain their native scoring for informational reporting only.

Run `python -B Game\Build\Round6\TrioBalance.py $log` on the scoped log. This reads the six matches offline. Require exit 0 and green native gates for the candidate. A live checkout can supply diagnostics only. The [scoring contract](AI_SCORING.md#b1-release-checks-for-3v3) defines the pooled gates. Record the SHA, individual reasons and pooled counts in Balance.md (studio reference `../Reviews/3v3/Balance.md`). Run `python -B Game\Build\Round6\TestTrioBalance.py` for synthetic failures.

The runner adapter `Round6.TrioBalance.report_batch(r, selected, failed, log)` takes a single request after Scout closes its log and records native failures. It adds the report and failure to that request only. The standalone CLI uses the same `result(log)` for previously queued jobs. Neither a native PASS alone nor an unavailable sample proves the candidate passed.

</details>

## Laptop deliveries

Laptop deliveries arrive in `<workspace>\Inbox\<category>\` via `T3__` Taildrop routing. Don't look in Downloads. Send `T3__audio__MUS_Menu.wav` to deliver `Inbox\audio\MUS_Menu.wav`. Categories are audio, ui, writing, design, environments, characters, video, title and misc.

The per-user T3 Inbox Router task starts at logon and catches up on missed deliveries. Check `Inbox\_router.log` for receipts and `<filename>.prev` for the previous version. Run `.\Game\Build\InboxRouter.ps1 -Install` to register and start it on this PC.

## Recordings

Keep each 1080p60 full-match master in `Demo\Recordings` on the desktop only. For delivery, send the `_720p.mp4` copy at 720p60 with H.264 CRF 26, the slow preset, stereo AAC at 128 kbps and faststart. Short review clips can keep their existing settings.

Record into `Demo\Recordings`. Keep each MP4 and its matching `<movie stem>.logs` folder together when moving to `Demo\Progress`.

Run this from `Demo\Recordings`, replacing `Match` with the recording's base name.

```powershell
ffmpeg -i Match.mp4 -vf "scale=-2:720" -r 60 -c:v libx264 -crf 26 -preset slow -pix_fmt yuv420p -c:a aac -b:a 128k -ac 2 -movflags +faststart Match_720p.mp4
```

Check the duration, resolution, frame rate and audio before sending the smaller copy.

## Content lane

Use `-Scripts Build/Audio/ImportGemini.py` or your own Game-relative importer to import before checking. Scripts calling `recompile_material` enable rendering automatically. Add `-Render` for other GPU-dependent imports. List packages in `-Assets` and choose the registered `-Arena`. The runner includes newly written assets. The separate content mutex serializes artists, cached scouts and paced comparisons. A private project under Saved/ContentLane copies the editor DLLs and config and links live Content. Prime with one successful build after a clean checkout. Imports **write live assets**. Coordinate edits to the same files and keep importers content-only. Use `import` for scripts that also change C++ or need the regular project layout. Check the log for the map report, asset and dependency counts and screenshot path.

Register maps under [QuickPlay] with +Arena, and music under [ArenaMusic.MapName] with Track and BuzzerAtS or repeated +Playlist entries. Bind mesh, portrait, materials and clips through [Athlete.id] in Config/DefaultGame.ini and keep the authored roster and DT_AbilitiesV2 consistent. See [README](README.md) for import steps. Existing slots accept replacement looks without C++. The current gameplay schema still fixes 16 IDs, eight per side. A seventeenth playable slot requires gameplay and HUD work.

## Cinematic renders

Trailer and Environment can run Movie Render Queue (MRQ) alongside a build. From the repository root, this example renders three Solstice frames to `Game\Saved\RenderLaneProof\LS_Solstice`. Omit the frame options for the preset's full range.

```powershell
& .\Game\Build\Run.ps1 render -Agent venue -Priority P1 -Commit 3168c32 -Map /Game/Solstice -Sequence /Game/VenueReel/LS_Solstice -Preset /Game/VenueReel/CourtOutput -OutputDir Game\Saved\RenderLaneProof -StartFrame 108 -FrameCount 3
```

`-Commit main` is the default. The runner resolves it once at submission. Use a local commit hash to pin a build. `Run.ps1 build -Committed -Commit 3168c32` tests that same revision on the build lane. Check all three lanes with `Run.ps1 status`. Each render has a job log and Unreal log under the output folder's `_logs` directory. The preset copy writes into a folder named for the sequence. Use separate output roots for alternative takes of the same sequence.

For batches, pass `-Shots path\to\shots.json` with a JSON array. Each entry overrides any shared shot arguments. For example, save this list and supply `-Preset /Game/VenueReel/CourtOutput -OutputDir Game\Saved\CourtReview` on the command line.

```json
[
  {"Map":"/Game/Finals", "Sequence":"/Game/VenueReel/LS_Finals", "Priority":"P1"},
  {"Map":"/Game/Rooftop", "Sequence":"/Game/VenueReel/LS_Rooftop", "Priority":"P2"}
]
```

Each entry is one shot. Another requester can take the next turn between entries. The render lane uses `Global\T3HoopsRender` and a private Git/LFS export at `Demo\.render\Game`. It keeps its own Binaries, Intermediate and Saved directories and shares the A: DDC. Only changes to source, plugins or the project descriptor require a new editor build. The runner checks free RAM, Windows commit headroom and NVIDIA VRAM before each shot and again after setup. With pending build work it reserves 8 GiB of RAM and commit headroom and requires 3.5 GiB of free VRAM. A waiting render releases the mutex. An active shot finishes before the next resource check. Heavy GPU captures can still slow a shot.

Use `-LocalAssets 'VenueReel/LS_Finals.uasset','Finals.umap'` for intentional live overrides relative to Game/Content. The next sync restores committed assets. Trailer sequences committed under art/Trailer/Sequencer appear at /Game/RBTrailer. The existing trailer queue helper and RenderCourts.ps1 use private copies of the artists' live cinematic packages. Set `$env:T3_RENDER_REVISION='3168c32'` to pin these helpers, then remove the variable to follow main. Log and frame roots remain art/Trailer/work and Game/Saved/CourtsMRQ. Environment can also run `python Game\FloorReview.py --render <sha>` to submit the floor review manifest. Authoring scripts that change live assets still use the regular queue.

During verification on Dec 17, the live editor build ran from 08:37:39 to 08:39:46 UTC (127.39 s). Solstice rendered three 1080p frames in 41.55 s after 33.12 s of preset setup. Trench Line rendered 52 frames at 1440p in 62.59 s, including about 60 s concurrent with the build. These timings include process startup and exclude queue time.

## Releases and tickets

### Prune test renders after every release cut

Studio rule, 19 December 2026. **Only raw frames may be deleted after capture.** Preserve the original logs, audio mix, scripts, traces, archives and all other evidence. Keep readable Scout, debug, audio and input logs alongside every MP4 in its own `<movie stem>.logs` folder. Include external logs with `ArchiveFilm.py --extra` or `EncodeFilm.py --log`. Keep the movie and logs together through Prune. Never delete the capture directory.

For critic recordings use `-FullMatchProof -ArmAudit -PadTrace=<play>/trace -HelpTrace -BlockTrace`. Before removing raw frames, verify the movie, archive and sidecar against the originals. Check actual clip IDs for observed finishes, all six slots' positions in `trace.help.tsv`, and audio cue events against release grades and ownership. Keep the logs even on failed runs. A live pad recording has no separate Scout run unless one was actually made.

After release, inspect `& .\Game\Build\Prune.ps1 -DryRun` before running `& .\Game\Build\Prune.ps1`. Stop if the plan deletes anything except raw capture frames or separates movies from their logs.

After each successful publication, use `git worktree list` to identify the previous release worktree and check it for local changes. Preserve any local work. Remove the clean worktree with `git worktree remove <path>`, then run `git worktree prune`. Verify the previous release branch still exists. For r12, keep `<workspace>-r11` through candidate review and remove it only after publishing r12.


<details>
<summary>Historical release policies and investigations</summary>

### Release train change, 17 December 2026


The original R10 watcher debounced local release/r10 for five minutes and passed the exact observed SHA to Run.ps1 latest. It exports committed inputs and verified local LFS objects into ignored Demo\.pipeline. The complete unit suite, all six native 3v3 results and the pooled B1 audit at 180 seconds per fixture must pass before packaging. Shader errors, missing references and failed packaging still block rotation. The packaged Solstice smoke runs 3v3 seed 119 for 60 seconds with its B1 roster and requires six active slots, a passing native result and the existing map, roster and music checks.


### Ultimate timing gate (RB-043, studio change on 2026-12-17)

Previously the four-second limit included every second after filling, including possessions where the required role or action was impossible. The studio now splits that interval at the first legal, safe opportunity. Both clocks use live match seconds. Each meter fill creates a charge. Only the oldest outstanding charge per athlete can claim a given window.

* **Response** (medianWindowToFireS) runs from the first qualifying AI decision to Gameplay accepting the activation. It never restarts on a pass, change of possession or missed opportunity. The median across fired charges must be at most 4 s. A qualifying decision must pass Gameplay's CanUltimate on the court and the normal delayed planner's Ultimate check, including the tell, remaining clock and visible counters. Record this before choosing a play. A safe opportunity left unspent at the horn fails the gate. A fire missing its observed window is reported as unobserved and excluded from response timing.
* **Setup** (medianSetupS) runs from full to that first opportunity. A charge still waiting at the horn contributes the elapsed wait as a lower bound and increments noWindow. The initial soft target is 4 s, subject to tuning after observation. Missing opportunities increase the setup statistic and do not contribute zeroes to response. An empty sample prints NA.
* **Continuity** (medianFullToFireS) still reports the original total delay among fired charges. Median components need not add up. Round6/Balance.py exposes the separate intervals. Historical logs without the new fields report NA for them.

### Ultimate count approval (RB-049, 2026-12-17)

The studio rule is to fire soon after full whenever a safe trigger exists. The old team quota could fail an athlete who never filled or had no chance to fire. It could also conceal a second player's unused charge in the team total. The release gate now evaluates **each actionable charge**. The first safe decision must occur after filling or on the fill tick. Scoring moves require time for the kit's tell plus the release margin on both clocks. Defensive counters can act immediately on a legal play. A frozen match supplies no window. Only an actual decision counts, so no fixed end-of-game cutoff discards a usable late chance.

Every eligible charge must fire. The skipped-window limit remains zero and the median response limit remains four seconds. Skips use the same live and delayed checks as eligibility. Athlete rows (AI OPPORTUNITY) report fills, neverFilled, eligible and unused. AI WINDOWS retains noWindow and unobserved. AI ULTGATE compares served and eligible and keeps minUltPerTeam from design/AI_TUNING.json only for legacyQuotaMiss. A zero denominator flags setup for review and earns no activation credit. The per-athlete design pace is a reporting benchmark of 2 to 3 times live seconds divided by 180, giving 0.67 to 1.00 at 60 s and 1.00 to 1.50 at 90 s. There is no rounded individual minimum. Score, skill, outlet and movement gates are unchanged.

The table applies both rules to the **same recorded decisions** from gateScout_sim and gateFixShort_sim, before the Spin and kit changes. No row contained a skip, unused safe charge or unobserved fire. A dash means there was nothing to grade.

| Seed and length | Fires A/B | Fills | No safe window | Served/eligible | Old quota | New count |
| --- | --- | --- | --- | --- | --- | --- |
| 119 60 s | 0/0 | 1 | 1 | 0/0 | Fail | - |
| 119 90 s | 1/1 | 4 | 2 | 2/2 | Pass | Pass |
| 13 90 s | 1/0 | 3 | 2 | 1/1 | Fail | Pass |
| 404 90 s | 0/0 | 4 | 4 | 0/0 | Fail | - |
| 42 90 s | 1/0 | 3 | 2 | 1/1 | Fail | Pass |
| 73 90 s | 2/0 | 3 | 1 | 2/2 | Fail | Pass |
| 97 90 s | 0/1 | 4 | 3 | 1/1 | Fail | Pass |

The 60 s 119 fill at 57.533 had no legal opportunity. Across the six longer games, all seven opportunities were served, but 14 other charges never had a safe decision. The old quota failed five games. Seed 73 still failed the margin check.

#### RB-049 verification after integration

The 90 s opportunityScout_sim run used the new Spin command, new Ultimate kits and the shared checkout's in-progress defender timing. Compare the two gate columns within a row. Differences from the earlier scores also include gameplay and AI changes.

| Seed | Score | Fires A/B | No safe window | Served/eligible | Old quota | New count | Other failures |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 119 | 5-13 | 2/2 | 1 | 4/4 | Pass | Pass | Margin |
| 13 | 4-12 | 0/0 | 4 | 0/0 | Fail | - | Margin |
| 404 | 11-8 | 1/1 | 1 | 2/2 | Pass | Pass | None |
| 42 | 9-12 | 0/1 | 2 | 1/1 | Fail | Pass | None |
| 73 | 8-8 | 1/2 | 2 | 3/3 | Pass | Pass | None |
| 97 | 11-13 | 0/0 | 4 | 0/0 | Fail | - | None |

Ten charges fired on ten opportunities, with zero skips and a 0.000 s median response in each game with opportunities. Fourteen charges lacked a safe window. Every setup median exceeded the four-second soft target, so creating chances remains an open issue. The larger diagnostic set still caught both eight-point losses. The release fixtures remain 119 at 60 s and 97 at 90 s on the committed build.

### Recurring fixture investigation (RB-046, 2026-12-17)

The blocking match fixtures come from Build\TrioFixtures.txt. See the 17 December 2026 release decision above. The six 90-second pair fixtures remain optional diagnostics. Never infer a short fixture result from part of a longer game.

The starting evidence is in `Build/R6Runs` under `spinCurrent_sim` (90 seconds), `biteShip_latest` (committed 60 and 90 second smokes) and `windowB_sim` (the earlier 42 failure).

* **119, score.** At 90 seconds the 8-19 result failed the six-point margin limit. Both teams cleared the two-point floor. Camille made all four ordinary arc shots, plus Orbital Three. Val made three Skywire dunks, had one blocked and lost another to No Fly Zone. The log records four ordinary rim attempts because the counter ends the last play before a field goal resolves. At 60 seconds the release candidate was 7-10. Its failures were an intercepted outlet and no team A Ultimate. Val filled at 54.583 on a made three, then spent the remaining 5.417 seconds off offense. She had no legal activation before the horn.
* **13, score.** At 2-10, the losing team met the points floor exactly. Three of its four rim attempts were blocked and its only three missed. The score was 2-7 until Ji-Yeon's three at the horn. All four offensive Ultimate activations ended in steals. A fired charge can satisfy the count gate even when it creates no points.
* **404, Ultimate count.** The 9-11 game failed the one-per-team minimum. Luana fired once. Tala reached full at 51.433 and Defne at 52.250. During both subsequent possessions every one of Tala's 67 legally planted decisions had a valid Total Eclipse counter in the delayed view. These repeated checks occurred over just two possessions. Nadege never filled. The team had no safe trigger. Tala was right to decline the counter, but waiting on a covered spot cost time. One possession ended on the shot clock.
* **42, outlet.** In the earlier 11-8 game Dani stole the ball at 57.30, passed at 57.82 and Ji-Yeon intercepted at 57.83. Both mandatory passes were attempted. One completion out of two missed the 80% requirement. The later 14-11 game completed both and passed. With one to four chances, 80% requires a perfect game.

The temporary diagnostic run (`traceGate_sim` and `traceShort_sim`) reproduced 119, 13 and 404 and compared delayed predictions against actual positions for diagnosis only. None of those live positions go to the planner.

* At 83.167 on 119, the planner priced Skywire at 2.00 points with zero risk. Amara had 107 meter points. Her extrapolated position had just left the counter radius, but her last observed position still covered it. No Fly Zone fired 0.20 s later. The revised forecast checks both positions with Gameplay's counter rules.
* On 13, the nearest defenders were 2.35, 2.33, 1.81 and 1.93 m away at the four scoring activations. The old forecast assumed they would brake after reacting. The revised forecast also projects a closeout and asks Gameplay whether a poke lands within that athlete's tell window. The gate still counts activations regardless of scoring outcome.
* On 404, the planner now checks the prospective plant before stopping. It resumes ordinary play when the midline setup is covered. Moving forecasts clear stationary time, so a moving handler cannot inherit a completed plant.
* On the 119 smoke, Amara's pass at 41.350 was intercepted at 41.42. Mina was 0.85 m from the delayed estimate at release. The same early interception pattern appeared on the historical 42 run. Only 119 has a position trace for this miss. The outlet forecast now reserves the first step a defender can take during perception delay on possession changes. It still audits every mandatory outlet.

#### Verification on the shared checkout

The six 90-second reruns used the same seeds (gateScout_sim). Timing, dunk, reaction and ability changes landed concurrently, so the difference cannot be attributed to the AI alone. These results cover Tala's HalfCourtMoon rules.

| Seed | Score | Ultimates A/B | Mandatory outlets completed/required | Failed checks |
| --- | --- | --- | --- | --- |
| 119 | 5-8 | 1/1 | 2/2 | None |
| 13 | 10-8 | 1/0 | 0/0 | Ultimate count |
| 404 | 9-10 | 0/0 | 1/1 | Ultimate count |
| 42 | 10-5 | 1/0 | 0/0 | Ultimate count |
| 73 | 15-2 | 2/0 | 1/1 | Ultimate count and score |
| 97 | 11-11 | 0/1 | 1/1 | Ultimate count |

Mean absolute margin was 4.00. All five required passes connected, with no opportunity to retest the specific 42 miss. No skipped-window check failed. On 404 four charges had no safe window and the shot clock violation did not recur. On 119 Val still ran out of time twice against a charged Amara. Setup remains a problem. On the original 13 trace the four rim decisions at 9.717, 43.467, 56.800 and 69.267 each showed zero projected risk and 2.00 expected points. Those are decision estimates before resolution. The better score alone cannot establish that ordinary block risk is calibrated.

The separate 60-second 119 smoke (gateFixShort_sim) ended 5-10 with no activations. Only Amara filled, at 57.533, with no eligible decision in the remaining 2.467 s. Both publication fixtures therefore still fail Ultimate count. The gateFix_sim suite passed 90/93 including LastSeenCounter, MoonCounter, OutletSight and TellClose. SpinRead, BaseSpin and LaunchLimits failed in this build. Spin integration was held pending handoff.

#### Gate proposals for studio review

The score and outlet proposals below remain unapproved and inactive. RB-049 above supersedes the original Ultimate proposal.

* **Scoring.** Keep the scoring floor per game. Evaluate the six-point margin against the mean absolute margin over the fixed fixture set, with individual scores still reported. The starting six margins were 11, 8, 2, 3, 2 and 3, averaging 4.83. Moving from two release fixtures to this suite would increase the simulation workload. Keep large individual margins visible for inspection.
* **Outlets.** Keep zero missed mandatory passes per game, but pool completion across fixtures before applying 80% and always show the denominator. The six baseline games provided only six opportunities in total, all completed. Two games had none.
* **Ultimates.** Report fills, safe opportunities, attempts and successful resolutions separately. Apply the team minimum only when an eligible safe window occurred, retaining the existing first-window response, missed-window and unspent-window checks. A game with no opportunity should be flagged for setup review, never recorded as a successful activation. Keep an independent count of how often teams get no opportunities so that avoiding setups cannot masquerade as improvement.

BUILD_INFO.txt records commit, UTC time, gates and log. Play90, Watch90, Test1Min, Watch1Min and Autotest accompany Windows. A failed run leaves the last good files and adds BROKEN.txt. Retry with latest after resolving a lock or missing LFS object. On successful rotation the previous good version is in `Demo\latest_prev`. The first green needs no previous copy. Legacy package, capture and autotest still target round6.

Claim the highest-priority open item in your area on [TICKETS](TICKETS.md). Commit each status change separately with `git commit --only -m "RB-004 Doing (Hair)" -- Game/TICKETS.md`. Check for concurrent changes first. Attach verification evidence before closing. No pushes.


</details>

## Initial measurements

Local seconds excluding queue time, 17 December 2026. These were different revisions under concurrent load. Round 6 editor and unit times are estimates from log timestamps. Scout includes editor startup.

| Stage | Round 6 | Continuous |
|---|---:|---:|
| Warm editor, unchanged | ~2.40 | 2.19 |
| T3 units | ~21.50 | 23.11 |
| One 60 s Scout | 16.11 | 13.50 |
| Six 90 s Scouts | 12.89 | 13.50 |
| Cook | 26.96 | 33.78 |
| BuildCookRun including cook | 69.20 | 103.43 |

Round 6 Scout already ran unpaced. The 1x and 20x audits for seed 119 matched exactly, including balance failures. Four cached requests shared a 20.05 s pass over 12 distinct fixtures. Run `python Game/Build/TestPipeline.py` for the queue and publication regressions.

The first automatic green on 043f6a2 took 157.98 s in BuildCookRun with a cold Shipping build. On 53feebc two clients shared a 33.62 s changed editor build and 27.25 s unit pass. The incremental cook saved 241 packages and skipped 1,421 unchanged ones. Shipping compilation took 58.52 s versus 33.59 s in Round 6. Compare local logs in Build/R6Runs with tags 015107-553, 012001-091, 014503-353, 020414-868, 020501-027, 020331-560, 020057-287 and 022203-139.
