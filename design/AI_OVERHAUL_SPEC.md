# Round 5 / Basketball AI overhaul

Programmer work order for Quick Match. Replace the Bot and Partner branches in Strategy.cpp, including emergency shots, fixed hoop pursuit and probability rolls for action choice. Keep [basketball rules](ROUND3_BASICS_SPEC.md), [GDD](GDD.md) and [kits](CHARACTERS.md) except where changed here. The new meter and live catch rules apply to **everyone**.

Import [AI_TUNING.json](AI_TUNING.json) alongside QuickMatch through HoopsAssets. Sections map to the policies below. Load once, validate required fields and log the active version. All distances are floor metres, times are live seconds, probabilities are fractions unless marked Pct. Use sharedReference as an import parity check against live rules, including [crossover data](ROUND3_TUNING.json). Read actual physics, move gates, upgraded values and shot math from the same functions as players. If round 4 changed a shared limit, update the reference and use the shipped human limit. Never install separate bot physics.

## One policy for the whole run

1. **Observe.** Before any actor acts, record a timestamped public snapshot. Include both rims, boundaries, arc, paint, side, spacing spots, score, shot and game clocks, possession and phase, ball path, visible carom, lineup, six effective ratings, replacements, turbo, remaining skill, meter, Rail, public movement, facing, plants, locks, gathers, flashes and calls. Derive mark, pressure, openness and lane risk for every player. Infer cooldowns from observed plays. Exclude inputs, future commands, private routes, queued releases, random draws, hidden shot outcomes and unrevealed landing points.
2. **Decide at 20 Hz.** Consume public samples at least 150 ms old, giving 150–200 ms to react. Predict forward by sample age using visible velocity, committed motion and turn limits. Advance known clocks. Read own controls, pose and resources for execution. Evaluate both teams from the same snapshot. No changes based on a rival's command earlier in the frame. Immediately invalidate stale commands on a switch, turnover, lock or dead ball. New tactical responses still wait for perception. Aim scheduled releases, jumps and poke contacts on simulation ticks once the cue has been perceived.
3. **Select.** Remove illegal and unsafe choices first. Honor committed actions. On offense take the first safe breakaway, then a safe return to a cutting human, then a reasonable ready Ultimate, then a usable signature, then the highest utility ordinary play. Defense prioritizes a legal Ultimate stop, then an effective signature, then reachable block, strip or contain. Role transitions below gate the eligible actions. Hold a valid movement plan for 0.30 s, then switch only for a gain greater than 0.12. Re-score the incumbent. Break the hold for invalid paths, possession/flight changes, time-critical actions, a safe outlet, an opening to finish, or a closing deadline. Never restart the timer for steering adjustments. Break ties by lower risk, earlier release/arrival, lower cost, then stable athlete and candidate order.
4. **Execute every simulation tick.** Emit FCommands only, including neutral and button-up edges. Recheck shared legality at execution. A failed gate cancels the action, never supplies unseen information for a replacement. Keep match RNG exclusively for actual game rules. No difficulty branches, random aim errors, missed-read rolls, input prediction from controls, score-based boosts or extra resources. Quick Match tier 0. Run rival Offense/Defense tiers by game remain 0/0, 1/0, 1/1, 2/2, 3/2. Only the advertised upgrades change. The human's partner uses this same policy.

### Steering contract

Target a point and arrival velocity. Simulate braking before turns and stops. Desired speed is the lesser of the legal cap and sqrt(2 × braking acceleration × remaining distance) for a stop. Ease off within 0.20 m. Sweep the proposed path, slide tangentially around bodies, respect plants, screens and bounds. Use the shared motor in Contact.cpp and facing integration in Match.cpp. Reference speed 4 + 0.03 Pace, sprint ×1.30 at 20 turbo/s, damped velocity change capped at 90 m/s² and facing at most 720°/s. Run the round 4 damping and braking code at simulation step size inside forecast slices too. Preserve every action's travel, turn, recovery, stamina and stance restrictions. Sprint beyond 2.2 m when it saves time. Reserve 30 for a reachable unused skill, otherwise 20 for a power approach. Spend through reserve to prevent a basket or win a clear break.

**No positional snapping, ever.** A matchup, closeout, catch, seal or role change cannot write position, heading or velocity. Use continuous swept shared travel for authored moves, including dashes and dunks. Keep dead-ball formations outside live simulation. Never align a player to a marker, socket, opponent or ball. A beaten defender must run the distance. Include the catch fix below even if round 4 already removed defensive snapping.

For forecasts, copy public state into scratch storage. Roll out in 0.05 s slices with the same motion limits, sweeps and action locks, splitting at exact move events. For each rival model continued movement and the earliest legal redirect after perception toward the relevant lane, release or catch. ETA includes turning, acceleration, stamina, obstacles and braking. Use continuation for the expected location, redirect for safety margins and counter threats. Do not mutate match state. Reuse these estimates for all decisions.

## Ball handler

### Search the floor

At each decision simulate 0.45 s along every rim-relative angle in drive.anglesDeg, plus tangents around the active pick. Include the braking distance after the last slice. Consider both opponents along the entire path. Reject exiting the court or approaching the boundary within 0.35 m while still moving out. Reject inward intersection with a set front at any point. A set front is grounded, facing the approach and planted, or will finish the visible plant before arrival. Inflate its 0.80 m stop radius by 0.20 m. Allow paths moving away from existing overlap. Reject unavoidable moving-body collisions too. If a late plant cuts the chosen route, brake and peel off on the first perceived update. Contact still resolves normally.

Use drive.value coefficients in this order. Clamp each normalized feature to [0,1]. Rim gain is the reduction in distance to the rim. Possible travel is the legal straight-line travel under the chosen sprint plan. Use zero progress if stationary. Measure the smallest projected centre gap to either rival during the path.

```text
Drive = base + progress * rimGain / possibleTravel
      + clearance * minPathGap / fullSpaceM + weakMark * (1 - Guard/100)
      + finish * opensFinish + screen * usesPick + createSkill * enablesUnusedSkill
```

Use nearest projected lane defender for Guard. A free lane gets the full weak-mark term. Count opensFinish only for a legal above-threshold rim attempt at the endpoint. A pick counts when it delays the pursuer. Prefer attacking a low-Guard switch and making the rim protector leave the paint. If blocked, compare the best safe side-step/retreat with a reset worth 0.55 (protect, reverse the ball or wait for a pick). Never default to moving at the rim.

**Crossover.** Against an actionable facing mark within 1.65 m, compute clamp(45 + 0.65 × (Handle − Guard) − 30 × repeat, 10, 80)%. Require ≥52%, no repeat within 1.80 s, shared cooldown clear, at most one per uninterrupted touch and a clear swept exit. Compare expected post-move Drive on success and failure weighted by those odds against the best normal route. Simulate the actual spin or step-back, including the extra success step. Step-back may instead create an above-threshold jumper. Only bait with these gates satisfied. Brake at 1.35 m for at most 0.30 s, show the direct line, then flick across the free hip. Abort if the exit closes. Bait never permits a collision.

### Score the shot before pressing

Extract a pure preview from Choose, HandleShot, Shoot and the move-specific launch code. Enumerate actual commands (neutral, inward, power, away, signature), including press sweep, launch position, drift and gather. Use the resulting move, never force a dunk from a stationary jumper command. Predict to actual release. Use the last grounded distance d for points and rating, press distance for layup penalty. Use effective stats after upgrades and passives, then Rail +25 to Finish and Range. C is one if any projected defender faces the shooter within 60° at release and is within 1.40 m (1.85 with grounded hand up), else zero. Never stack contests.

```text
rating = Finish if d <= 3 else Range
error = abs(plannedHold - 0.55)
timing = +12 if error <= perfectWindow, -20 if error > 0.15, else 0
jumpPct = clamp(35 + 0.60*rating + timing - 12*max(0,d-6-cometAllowance)
                - 20*C - 10*fade + 5*bankReplacement, 5, 100)
layPct = clamp(64 + 0.40*Finish - 4*max(0,pressDistance-2) - 20*C, 5, 98)
EV = points * (makePct/100) * (1 - stopRisk)
```

Perfect window defaults to ±0.06 s. Aim for 0.55 s from the actual timing start, after Left Margin's step. Shorten only to beat a block or clock, recomputing timing. Use 0.18 s holds for ordinary finishes, add 0.38 s to layup release. Apply Dani's +5 only to qualifying plain banks at 2–6 m and 25–60°. Only Glass Comet subtracts its signature allowance from deep distance. Dunks including Skywire are 100% before stops. Score 2 through 6 m, 3 beyond, always 2 for layups/dunks. Use roster points for Ultimates.

Forecast blocks against the actual ascending arc or pre-impact dunk using shared swept hand tests. Set stopRisk to 1 for an already committed intersecting block or clearly ready in-zone defensive Ultimate, 0.65 for a feasible reactive block after visible gather and latency, otherwise 0. Use the greatest threat once. Skip a clearly countered Ultimate. A released Ultimate is certain. These estimates affect selection only. Game resolution still samples actual timing, contest, blocks and RNG once.

Let t be the lesser remaining clock at the decision, ignoring untimed overtime. Interpolate shot.evByTimeS linearly, clamping endpoints. Require raw EV ≥1.62 at 12 s, ≥1.40 at 6 s and ≥1.00 at 2 s. At exactly 2 s the gate holds. Only at t < 2 may a below-floor shot qualify. Never exceed 7.6 m on ordinary threes. Require make probability after stops ≥48% on threes, ≥30% in desperation, even for Glass Comet. Only legal range-specific abilities may exceed the distance cap. A hopeless heave stays illegal at the horn.

Score eligible shots as EV plus 0.12 for layup/dunk and 0.06 if open with no stop threat. Keep bonuses outside the gate. At ≤3 s choose the best viable scoring sequence now. Include travel, catch, timing, step, gather or tell and leave 0.05 s before either horn. At <2 s take the best reachable look, improving position only if the release still fits. If none can score, protect and advance instead of launching a hopeless three.

In the last 10 s, prioritize winning, then tying, then points. Down three on the last possession, hunt a legal three via relocation, screen or kick-out. Down multiple possessions, minimize time to a good release. Tied with the last shot, time a secure look to leave about 0.20 s, taking an uncontested finish sooner if it will close. Ahead with game clock shorter than shot clock, protect in space and pass away from pressure to run out the game. Never forfeit a winning possession to meet a usage quota. In sudden death maximize chance of any make.

### Read every receiver before choosing a shot

Evaluate every teammate every decision, even without pressure or a call. Project the same bounded endpoint as BeginPass, receiver position plus 0.20 s of velocity capped at 1 m. Flight takes max(0.12 s, distance/speed). Compare chest at 16 m/s (Soraia bounce at 13 instead) and lob at 10. Include active pass modifiers. Verify the receiver can meet the target within 0.80 m, accounting for momentum and time to perceive the pass. In Basics.cpp remove the live receiver position assignment. Catch at the player's actual position within reach, otherwise leave the ball loose at the endpoint with passer last touch. Preserve protected inbounds at the receiver's hands.

For each defender and each eligible flight interval, sweep the moving ball against predicted position, locks, facing and reach. Use pass fraction windows from sharedReference.pass, including bounce gaps, airborne lob picks, active Swipe and Cut Thread. Clearance = separation − (0.35 + 0.006 × Guard + active reach bonuses). Any predicted pick rejects that path. Otherwise risk = clamp(1 − minimum clearance / 0.65, 0, 1), zero if no eligible interval. Include the possible redirect after seeing release. Require risk ≤0.35, catch before either horn and time for a finish or continuation. An open catch has ≥1.75 m to both projected defenders. Pressure means a defender within 1.50 m of the carrier.

**Mandatory outlet.** A breakaway receiver is open at the lead point, at least 1 m closer to the rim than the handler and can reach the far dunker spot or rim at least 0.20 s before either defender, counting flight. Also check a leak-out during the first 2 s after a defensive board, strip or interception. For a leak-out require the same open, ahead and safe tests plus an unobstructed forward drive at the catch, even before a full rim advantage develops. Pass at the first actionable decision with a safe path. No pressure, call, matchup, skill or utility requirement. Take the lowest risk, then quickest delivery. Prefer a clear lob when it enables Val's free alley-oop (inward ≥1.5 m/s, endpoint within 1.5 m, wide open on catch). If all paths are unsafe, move laterally to reopen one and check again. Exclude only sequences that cannot beat the clock or surrender a secured win.

Otherwise evaluate the receiver's best shot or drive from catch, without recursively calling Pass. Use pass.value:

```text
Pass = (1-risk) * max(eligibleShotUtility, Drive, reset)
     + open*isOpen + pressure*underPressure + cut*isCutting
     + createSkill*createsTrigger - flightPerS*flightTime
```

Reward a trigger only if the receiver can actually use it. An inward cut has rim velocity ≥1.5 m/s on a clear path. Read a lob over middle denial and an ordinary pass against a jumping interceptor. Suppress immediate returns for 0.65 s unless a new cut, trap or mandatory outlet appears. Never pass to escape an EV gate without a viable next play.

## Partner and team offense

Use the same routes for both sides. Spot coordinates are (depth back toward midcourt from attacking rim, lateral offset), mirrored about centre line. Opposite side follows the ball. Recompute only after the hold or a real change in coverage.

- **Transition.** On securing a defensive rebound, steal or pick, the free partner sprints immediately after perception up the clearer sideline, 3.5 m wide, then angles behind the last defender to the far block. Show hands and keep moving for the lead pass. If covered or the outlet window ends, fill the weak wing. Stay on the glass until control is secured.
- **Space.** Consider corner (1, ±6.3), wing (4, ±5), top (6.4, 0) and dunker (0.6, ±1.5). Prefer an in-bounds spot ≥4 m from the handler and ≥1.5 m off the projected drive. Rank by safe passing lane, playable open shot EV, defender gap, weak side and shortest travel. Keep non-shooters near a clear finish when the handler stays outside. Hold 1.2 s unless crowded, the lane changes sides or a better route triggers. If no spot qualifies, maximize separation outside the drive. Call after 0.20 s open with a safe pass, show for 0.50 s, cool down 2 s.
- **Cut.** Backdoor when the mark stays within 0.8 m of the pass segment and ≥0.6 m nearer the ball for 0.30 s. Basket-cut when the mark turns away from the receiver toward the ball and moves to help for 0.25 s, or both defenders commit to the handler. Attack the vacant far block for 1.10 s, never cross the driver's path. If the rim is occupied, hold the weak-side kick-out. After 1.2 s covered inside 1.75 m without overplay, V-cut 1 m away over 0.30 s then flash diagonally 2 m into the clear lane over 0.60 s. Resume spacing with 1.5 s cut cooldown.
- **Screen.** When pressured without an open cut, approach the clearer shoulder 0.60 m rimward and 0.90 m lateral from handler. Prefer the side forcing the weaker defender to switch. Lock the point, abandon if unreachable in 1.20 s or if it obstructs an escaping handler. Set feet 0.20 s then hold 0.75 s with the normal 0.80 m screen sweep. Team cooldown 3 s from approach. The handler drags the mark across the set shoulder, rejects the screen if overplayed, shoots over an under if EV clears, or turns the corner against a trailing defender. Against a switch attack the mismatch. Against two defenders on the ball release the roller. Roll hard to the far block for 1.10 s when the screen ends. Pop to a clear wing instead if help protects the rim and the pop creates a better legal shot. Never remain beside the handler. Cancel the screen on pass, shot or loss.
- **Glass.** On every release choose the attacker with earliest reachable inside position at visible S before rim contact, breaking ties by Power. Crash around the free hip with ≥0.45 s left, otherwise seal or time a jump. The other retreats toward centre via an outlet 5 m back from the rim. If neither can get there, nearest follows the possible loose bounce while the other protects against the break. Respect shooter recovery, actual seal rank, jump eligibility and automatic putback. Remove Glass.cpp's forced double crash. On loose balls send the nearest free player and keep the partner in support.

**Human control wins.** Use observed human travel to vacate their lane and screen only from the side. A teammate never calls a switch, pokes a teammate, takes possession from a controlled player, competes for a human-reserved board or spends the human side's Ultimate. Yield a loose ball the human can already secure. In normal Quick Match Gain selects the catcher immediately. Drop all stale bot actions on selection. If a mode leaves a bot carrying beside a human, return to the human on the first safe open cut, including give-and-go, without waiting for a call. Never force a pass from human hands.

## Defense

- **Get back.** On loss, nearest by legal ETA protects the basket on the inside line. The other picks up the most advanced open receiver or contains the ball if the rim is covered. Match the two opponents by minimum combined goal-side ETA once set. Keep assignments through flight, change ball role at catch. Respect the human's manual mark. Communicate a switch through observed coverage, never command the human.
- **Contain.** Target the predicted handler plus a unit vector toward the defended hoop times cushion, capped at the hoop. Start at 0.85 + 0.50 Pace/100 + 0.35 Handle/100 metres using handler ratings. Trim 0.35 m for Range ≥75, with a minimum of 0.85 m. Slide in stance, shade the stronger route, brake and plant. If the handler is closer to the hoop than the defender or target error exceeds 1.65 m, drop stance and chase the reachable inside intercept. If beaten to it, trail the near hip or rotate to the helper's mark. Return to stance within 0.55 m. No recovery speed bonus.
- **Deny and rotate.** Shade from receiver toward ball by min(1 m, 25% of segment). Step into a pass only if a legal pick interval remains reachable. If the driver beats the primary inside 3 m, the helper protects a point 1 m from the rim on ball side. The beaten primary peels to the vacated receiver. Switch permanently once the helper contains and the primary covers the outlet. Otherwise recover on a kick-out, retreat beyond 4 m or after 1.20 s. Wait 0.75 s before helping again. Against a pick go over on a shooter, under on a driver when the shot is poor, switch if the screener's defender reaches contain sooner and the other can cover the roll.
- **Close out.** On perceived pass or kick-out sprint toward the catcher's goal side. Start braking one stopping distance before a 1.30 m gap. Release turbo, raise hand and slide. Late means a real open shot or a fly-by. Never cancel inertia, jump recovery or sprint drain. When protecting a lead against a needed three, stay attached to the shooter by positioning and concede the lower-value inside route.
- **Reach.** Only start X if the visible cue plus perception permits contact 0.12 s after press inside an actual exposure with range and facing. Ordinary reach 1.30 m at 60°, repeated cross 1.65 m at 80°. The first cross flash alone is too short. The wide flash lasts from +0.05 to +0.38 s. A live catch lasts 0.30 s. Include False Exit and charge stumble. Schedule a tell poke from the visible tell onset to land within +0.30–0.55 s. Never anticipate a hidden press. Respect 2 s team spacing for poke/Rush, 0.90 s whiff and 0.60 s recovery pursuit afterward. Needle Rush and pass-only Swipe retain their separate legal triggers.
- **Contest and box.** Show a hand on approach. Jump only on visible commitment with projected ascending ball or dunk contact during +0.15–0.45 s, using 0.70 + 0.008 Guard reach (×0.80 against fade) and the shared flight. Designate the earliest effective blocker, leaving the other on the glass. Assign both defenders Box on every release. Seek S plus 0.35 m toward the respective mark, hold stance to seal inside. Blocker joins after landing and recovery. If losing rank and eligible, target jump apex at rim contact (half of 0.65 s before impact). Release seals on resolution. Get back on an offensive board, leak only on secured change of control.

## Meter and ability uptime

**Shared rule change.** Moves.cpp Award currently clamps at MeterMax, wasting overflow. Commit already debits on acceptance. Store an uncapped integer balance. Start at zero, ready at ≥100, subtract exactly 100 on accepted LB before the next event, including on a defensive answer. Show a full bar and excess as +N. Never clamp the stored value for HUD or AI. A second banked charge remains ready through the normal action lock. No recharge delay or refund for a strip. Preserve the outgoing possession's award flags until all its events are accounted for. A spend is a debit, never an award category.

Import ability.meter into shared rules for **all** players. Replace the Ultimate exclusion in Basket. Credit a defensive Ultimate as a stop before Gain changes sides. Combine the existing Block, Strip and Pick award bits with that defensive answer into one stop category. Rename the old Stop bit used for a charge to ForcedStumble and keep it separate. Award once per category per athlete per outgoing ID, including same-tick events after spend. A completed change of sides pays each athlete 5 once. No free award for tip, OT setup, a pass or retained rebound.

| Event | Gain |
|---|---:|
| Make, including Ultimate | 16 |
| Assist within 3 s, including Ultimate | 12 |
| Perfect release | 6 |
| Block, strip, interception or defensive Ultimate, shared stop category | 18 |
| Defensive board | 12 |
| Forced stumble | 8 |

Initial economy aims for 2–3 fires per athlete in 180 s. A reference workload of 30 changes, 4 makes, 2 assists, 2 perfect releases, 2 stops and 1 defensive board yields 298 points. Use balance.exampleAwards only to check the arithmetic. Check actual earnings, balance carried and wasted opportunities separately. Adjust shared income first if both roles fill too slowly. If charges sit ready, fix access and trigger timing before raising income.

**Ultimate first opportunity.** On reaching cost, actively create the kit's legal zone. Fire at the first perceived actionable chance that can help the score and beat the horns. Use CanUltimate and [roster triggers](CHARACTERS.md) for all eight, including catch windows, drive, proximity, segment, facing and plant. For offense, avoid a publicly full, actionable matching defender already able to counter during the tell or a clear timed strip. Pull that defender out by passing, screening or changing angle, then retry. A full meter outside legal coverage alone is no veto. On defense take the first legal tell, committed gather, rising attempt or pre-impact dunk. Never wait for a hypothetical later Ultimate. Only a charge earned with ≤10 s of regulation left may be held for a better decisive play, at most 2 s and never past the last useful window. All other charges retain immediate priority. No clutch hold in overtime.

**Skills expire every possession.** Reserve fuel, move to trigger and use at the first productive window. Keep trying after a skip. Require Ready, live controls and the roster's actual trigger. Never refresh on a pass or offensive board. A safe breakaway, necessary game-winning play or ready Ultimate wins conflicts. Skip an otherwise legal skill only for a clear loss such as a certain pick, block, open basket conceded, missed horn, failed shot gate or loss of more than 0.45 expected points versus the best immediate scoring play. Compare like-for-like raw EV before preference bonuses. Never burn a skill into empty space.

| Athlete | Create the opportunity and execute |
|---|---|
| Val | Attack the clear shoulder into Skywire range. Launch on the first clear takeoff before the rim protector rotates. If covered, draw help and find the cutter. |
| Camille | Fill the open arc with room to step left. Feed her outside and trigger Left Margin within 0.60 s of the catch. Forecast the swept endpoint and time the jumper after the step. |
| Dani | Relocate into a safe 7–9 m Glass Comet window. Use its reduced distance penalty and high bank flight, still checking the three floor. |
| Ji-Yeon | Draw the contain defender to one hip. Use False Exit laterally into a free lane with a clear follow-up, avoiding a visible ready strip. |
| Amara | Occupy the rim side within 3 m. Time Roofline to intersect an actual attempt with its extra reach. |
| Mina | Pressure the weaker handler into a sideline. Face within 2.5 m, forecast the telegraph and lunge, use Needle Rush when it reaches a live dribble without yielding an unguarded rim. |
| Soraia | Shade the most valuable passing lane. Trigger Cut Thread in flight toward a reachable pick window, accounting for the slide and recovery. |
| Freya | Seek inside position within 3 m of either hoop. Use Clear Deck during live flight to secure or challenge the board before rim contact. Preserve the legal jump. |

## One-minute verification

Extend the existing FRegulation driver and summary. Run **one** `-autotest -matchlength=60` match at fixed 60 Hz, seed 119 by default. Promote round 4's Watch match from FRegulation::End to the main test and remove the nested match loop. Reuse Start with ForceAI enabled, Human and Selected unset, tier 0 Val/Mina vs Camille/Amara, real coin flip, RNG, movement, hit-stop and clocks. Split the harness flag from Basics in Match.cpp and Hoops.cpp. Bare autotest uses four live Bot controllers. Keep the legacy scripted regression accessible only via explicit `-autotest=basics`. Never chain it. Its forced shots, fixed draws, caroms, script commands and expected 8–4 score invalidate an AI sample.

Count through 60 live seconds (±0.02 s), resolving any timely attempt under horn rules. Snapshot regulation score before sudden death and end the test there, allowing a tie. Keep normal play overtime unchanged. Track decisions before dispatch and accepted actions after simulation. Use a read-only observer independent of the selected action. No forced scenarios, parallel matches, extra launches, seed fishing or retries for a better result.

Emit these key/value lines with numeric substitutions. Repeat SKILL per athlete, ULT per charge and FG per zone and team. Log EVENT only on violations, missed opportunities and justified skill skips. Preserve seed, live time, possession ID, actor, reason and relevant values.

```text
AI EVENT seed=<s> live=<t> id=<id> actor=<i> kind=<kind> reason=<reason> actual=<x> limit=<y>
AI DRIVE attempts=<n> intoSet=<n> baits=<n> latePlants=<n>
AI SHOT decisions=<n> belowEV=<n> lateBelowEV=<n> hopeless3=<n> automatic=<n>
AI BREAK chances=<n> made=<n> failed=<n> missed=<n> unsafe=<n> completion=<ratio|NA>
AI MOVE liveSteps=<n> snaps=<n> maxErrorM=<m>
AI SKILL actor=<i> possessions=<n> reachable=<n> used=<n> skipped=<n> rate=<ratio|NA>
AI ULT actor=<i> fullAt=<t> fireAt=<t|NA> fullToFireS=<s|NA> heldS=<s> skippedWindows=<n> bank=<points>
AI FG team=<side> zone=<zone> makes=<n> attempts=<n> fg=<ratio|NA>
AI MATCH seed=<s> live=<t> games=<n> score=<a>-<b> margin=<n> skillRate=<ratio|NA> ultA=<n> ultB=<n> medianFullToFireS=<s|NA> snaps=<n> result=<PASS|FAIL> reasons=<codes>
```

### Counters and gates

- **Drives.** Count a continuous inward drive once per carrier and defender until disengagement or ownership change. Independently sweep the issued path against perceived set fronts before collision response. Fail on any inward command into an established stop disc, even if a slide prevents overlap. Log correct stopped baits separately. Count unavoidable plants first visible inside braking time as late plants. Continuing inward once a response is possible fails. Target **0** intoSet.
- **Shots.** Latch predicted EV, floor, t, distance and selected command at press. Count each discretionary committed attempt once, including signature shots and interrupted attempts. Exclude fakes, automatic putbacks and automatic oop launches from discretionary counts. Any below-floor decision at t ≥2 s or hopeless three at any time fails. Report late exceptions separately, including which clock bound the shot. Never judge the decision by the roll or a later contest.
- **Breaks.** Independently enumerate the mandatory outlet test every perception tick before priorities. Open a chance on the first actionable safe decision. Deduplicate by possession, passer, receiver and uninterrupted window. A safe release that decision is made on completion or failed on turnover. No release is missed even if the handler scores. Track unsafe-only looks separately. Require chances = made + failed + missed, **0 missed**, made/chances ≥80% when present.
- **Snaps.** For every live athlete substep, record start, independently permitted integrated displacement (including swept authored travel, bounded contact and separation), and end. Check every position write and continuity into the next step. Any direct relocation or unexplained displacement >0.001 m fails. Include catches, switches, closeouts, collisions and recovery. Never whitelist an entire action or use observed displacement as its own allowance. Exclude only non-live formation setup. Require **0 snaps**.
- **Skills.** Once per athlete × possession, count reachable if a legal, physically useful trigger exists at an actionable perceived tick or can be created within the rollout from that tick using a legal route and available fuel. Count before priorities, EV choice and skip reasons. Include accepted uses. Keep bypassed, countered, interrupted and competing opportunities in the denominator. Ignore impossible triggers such as a pass ending before the defender can react. Used means accepted RB, once per ID. Require pooled sum(used)/sum(reachable) ≥70%. Report each athlete separately.
- **Ultimates.** Timestamp each earned charge when balance crosses a cost multiple, FIFO. Match it to valid commitment, including interrupted tells. Report full-to-fire in live seconds including time off-role. Keep unspent charges visible as held to horn, outside the median. A skipped window is a perceived legal reasonable opportunity ignored beyond the first decision, excluding documented counter, outlet, feasibility and clutch exceptions. Require ≥1 fire per team and **0 skipped windows**. Target median ≤4 s, flag slower results for diagnosis. Never force spending during the opponent's possession to clear a timing target.
- **Match.** Require one complete regulation, both teams ≥2 points and absolute margin ≤6. Missing summaries, missing controller coverage, no shots, no movement samples, inconsistent counts or failed gates produce FAIL and nonzero status. Use NA and flag no coverage for a genuinely absent opportunity or empty zone, never claim 100% on zero observations. Median and zone targets are diagnostics for a single minute.

## Balance across ordinary play

Aggregate existing distinct seeds over future play and round logs only. Repeated seeds with identical lineups and settings count once. Separate by matchup, equal upgrades and game length. After ≥20 distinct equal-tier minutes aim for ≥75% with both scoring and margin ≤6. Check mirrored equal-stat sides for 45–55% wins, splitting regulation ties evenly. Use normal 180 s games to check the 2–3 Ultimate target by athlete and role. Report usage and scoring by side before changing ratings.

Use actual grounded scoring distance for jumpers. Group all dunks, layups, oops and putbacks at the rim. Count blocks as misses, including blocked dunks. Exclude guaranteed Ultimates, pre-release strips and fakes. Include discretionary signature field goals. Diagnose after ≥30 attempts per zone. These are observed FG% goals, never clamps on shot outcomes.

| Zone | Definition | Target FG% |
|---|---|---:|
| Rim | Finishes and jumpers through 1.25 m | 62–90% |
| Short | Other shots over 1.25 through 3 m | 48–78% |
| Mid | Over 3 through 6 m | 42–72% |
| Arc | Over 6 through 7.6 m | 38–68% |
| Deep | Beyond 7.6 m, legal specialty attempts only | 30–60% |

If a side stalls, inspect safe outlets, lane rejections, time to first look, blocks and ability access by lineup. Adjust spacing, threat forecasts or shared income against evidence. Never alter make rolls, hide a miss, handicap a leader or inject mistakes to meet a target.

## Bravado and posterization, round 7

Bravado is the sole deliberate exception to the no-mistakes rule. A CPU rim protector may attempt a normal vertical block against a dunker who holds the required turbo advantage. Use the same delayed public view as any other play. Legal Ultimate counters and defensive skills take priority. With no challenge, defend on the ground with hands up and goal-side positioning. Never trigger a fall or force a score in the AI.

The base probability is `defense.bravadoChallengeRate` in AI_TUNING.json. Multiply by Guard / 80 clamped to 0.35-1.15, saturating at certainty. Zero disables the exception. Use a stable draw per possession, dunker and defender. Replanning does not reroll or consume the match RNG. The score, team, fixture seed and player identity do not affect the probability.

The handler compares remaining turbo after the power dunk payment with the nearest rim protector. Save that amount on the approach, then check both defenders, body position, release time and EV before gathering. The gameplay rule checks actual fuel and swept hand contact at the rim. Scoring Ultimates, Skywire, alley-oops and defensive skill jumps do not qualify. A turbo edge alone never counts as a poster.

Count POSTERIZER events once by scoring team and by controller on both sides at contact. CPU-only simulations have zero human participants. Report human-controlled examples separately. The target is roughly one to two highlights per 90-second game over the mixed fixtures, with no per-game quota.
