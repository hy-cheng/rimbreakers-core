# Round 3 / Basketball basics

**Round 5 handoff.** [AI overhaul](AI_OVERHAUL_SPEC.md) supersedes the bot timings, routes, crash assignments and verification below. Keep the underlying move windows and player controls. Apply its reachable catch rule to both sides. Use [GDD Ultimate rules](GDD.md#ultimates-changed-in-round-5) and [tuning](AI_TUNING.json) for all meter events. Bank overflow and earn again immediately at commitment.

Quick Match work order for UE 5.9. Build all P0 systems first, then P1. All are required. This replaces conflicting [round 2](ROUND2_SPEC.md) rules and verification. Keep [GDD](GDD.md) clocks, contact, resources, specials, camera and Rail otherwise. Use shared tuning, live seconds, floor metres, inclusive limits and stable athlete index for final ties. Humans, bots and local prompts query the same rules. Keep 360-point stat lines. Add the replacement slot below.

## P0 / One Shoot decision

Require fresh actionable live carry. Resolve swept grounded contact first, then preview and latch the first matching row at press. Freeze feet during the read, retain approach sample. Release before 0.15 s = pump fake on every row, show ball and return to dribble at +0.32 s, no shot, cost, perfect or defensive Ultimate target. Preserve existing exposure until real commitment. At 0.15 s start real gather, no cancel. Release up to 0.95 s from press (auto-up then) launches a finish or releases a timed jumper. Keep existing timing clock from press. Debit power on commitment, stop sprint drain from press. At launch recheck bodies, never upgrade a latched move. Use the shared contact rule on the grounded approach. Later help must block the flight. No flight before release except fade drift after commitment. A held button never starts another action. Sample floor distance d to attacking rim and camera-relative movement u (normalized after dead zone, WASD diagonals normalized). Directions with zero length fail dot tests.

- Drive = input strength ≥0.45, dot toward rim ≥0.60 and inward velocity ≥1.5 m/s after movement. Under = d ≤1.25, even stationary. Power approach retains round 2 positive input dot toward rim at strength ≥0.20.
- Away = strength ≥0.65 and dot ≥0.70 away from rim or away from nearest opponent within 2.25 m. Ignore the opponent test on a drive or a power approach with turbo held, so outrunning a trailer never spoils a finish.
- Wide open = both opponents strictly farther than 1.75 m from carrier AND rim and farther than 1.10 m from the finite carrier-to-rim segment. Count even recovering opponents. Sample once. A late rotation still blocks.
- Free dunk radius D = 3.20 if base Finish ≥80 or base Power ≥75 (Val, Amara, Freya), otherwise 1.85. Under works for everyone. No RNG, tier or Rail changes move selection.

| First true at Shoot down | Action | Turbo debit |
|---|---|---|
| Under or driving, d ≤ D, wide open, no away lean | Auto dunk, even with RT | 0 |
| RT, ≥20 available, power approach, d ≤5.50 | Power dunk | 20 |
| Away | Timed fadeaway | 0 |
| Under or driving, d ≤3.20 | Auto layup | 0 |
| Otherwise | Timed jumper | 0 |

Insufficient fuel skips only row two. Stop sprint drain on commitment. Display the winning move before press, plus the modifier option and missing fuel if relevant. RB/LB remain separate. Use ordinary two-point, 0.90 s blockable dunk flight for both dunks. No timing bonus. Skywire retains its own cost and radius.

**Layup.** Lock the nearer sideline hand (centre tie right), high opposite knee. From button up gather 0.18 s grounded, lift and release at +0.38 s, travel toward rim up to min(1.65, max(0,d−0.60)) by release. Sweep grounded travel, cancel on stumble. Arc rises for 0.26 s then drops for 0.24 s. Two points. At release roll once against clamp(64 + 0.40 × effective Finish − 4 × max(0, press d−2) − 20C, 5, 98) percent. C = 1 for any defender within 1.40 m (1.85 m with hand up) facing shooter within 60° at release, else 0. No stacking or perfect award.

**Fade.** Keep facing hoop. From +0.15 to +0.45 s drift 0.75 m along locked input, clamped at bodies and bounds, stopping at release. Use last grounded spot for rating, deep penalty and points. Use actual release position for contest and flight. Jumper and fade both release on up or +0.95 s. Chance = clamp(35 + 0.6 × effective rating + timing − 12 × max(0, distance−6) − 20C − 10 if fading, 5, 100) percent, where the last deduction alone is conditional. Finish through 3 m, Range beyond. Timing +12 within 0.06 s of 0.55, −20 beyond 0.15 error, else 0. Perfect counts for meter. Rail applies before math.

**Counters.** All real gathers close poke exposure. Defense Ultimate sees ordinary gather through ascent or pre-impact, measured from launch per kit. Normal jump blocks only ascending released balls or pre-impact dunks, active +0.15–0.45 s, swept hand radius 0.70 + 0.008 × Guard, multiply by 0.80 against fades. Block overrides roll, live deflection. Release must beat both horns, dunk launch counts as release.

## P0 / Own the glass

1. At every field attempt release (including dunk launch) both defenders seek their own matchup and offense crashes. Use a visible floor target S at the projected carom, including a plausible target on makes, rim for dunks. Reveal no roll. On airborne shots face ball until in seal stance, then track ball with head and put back toward challenger. Only grounded actionable players within 3 m of rim and 1.20 m of S may start a seal. Pair opposite teams nearest first within 1.60 m, one opponent each. A shooter or blocker joins only after recovery. Freeze the target at release. For long or airball misses that fall outside the eligible zone, use ordinary loose recovery.
2. Auto brace (AI always, human defenders hold LT/Left Ctrl through release or during flight) when between opponent and S (dot from rival toward athlete vs rival toward S ≥0.70, athlete strictly closer) for 0.12 s. At S any farther rival qualifies. Hold back against opponent, feet wide, cap shuffle at 1.2 m/s. Maintain 0.80 m gap by stopping inward movement, allow tangential sliding. Break if geometry fails for 0.10 s, on action, leaving range or stick directly away from S ≥0.75 for 0.10 s. Disable ordinary plant/stumble for these pairs. No automatic movement of human feet.
3. Every simulation tick rank all eligible players by Power + 50 × (1.20 − distance to S) + 20 if sealed. Higher wins, then closer. A challenger leading by ≥10 for 0.15 s breaks the weaker seal and can step through the vacated lane (release brace and resume normal separation). Re-evaluate after movement. Mark current leader with a team-colored solid chevron pointing at S and a back arc on each seal, hollow chevron on challenger. Keep control ring visible.
4. Jump from eligibility with Y/Q to trade seal for height. Snapshot position score including seal on takeoff, retain only while within their catch radius of S and airborne on this attempt. At rim miss freeze rankings of eligible grounded players and these jumpers. Highest owns the board unless another eligible jumper's vertical lift at rim contact exceeds that leader's by ≥0.35 m (ground = 0, lift = 1.25 sin(π × jump age / 0.65)). Among qualifying challengers take highest lift then position score. Show winning chevron and guide carom to winner's hands over 0.18 s, secure once, cancel remaining jump into landing, no second contest. With nobody eligible jump to collect loose within 1.20 m, ties by higher Power then nearer. Make, swat, airball or dead ball clears seals and reservations. Respect horn touch lock. Spring Soles adds 0.25 m to catch eligibility. Only secured boards change clock, control or awards under GDD rules.
5. Crash early with RT, run around the free hip or time Y to beat the seal. No attack button breaks a seal. A help defender who jumps early gives up the spot. When the offense secures a board by jumping with Y/Q or from the floor within 1.25 m of rim during live play, immediately start one free two-point layup without a second input, no dunk upgrade and no dribble exposure. Use normal layup counters and timing from secure, tag PUTBACK. Limit to one putback per possession to prevent loops. Otherwise retain carry. Respect the 6 s rim reset before starting.

## P0 / Break the defender, punish repeats

[Design tuning](ROUND3_TUNING.json) supplies the programmer's QuickMatch defaults. Every right-stick crossover variant uses the same sequence, exposure, roll, travel time and recovery gates. This never changes RB False Exit.

1. Require a fresh right-stick flick from neutral to strength ≥0.45 (or arrow key down) and 0.80 s since previous start. Return to neutral before another flick. Lock carry actions, switch hands and sweep 0.90 m along input over 0.40 s, clamped by bodies and bounds. Variants substitute direction and distance only. Record assigned on-ball defender at start if grounded, actionable, facing and within 1.65 m. No target means travel only.
2. Per handler, another accepted crossover or replacement starting ≤1.80 s after previous start repeats. Reset after longer gap, completed pass release, genuine shot commitment, loss of control. Neither idling nor a fake shortens the repeat window. First flash +0.15–0.25 s, normal poke rules. Repeats swing wide with double amber hand icon and audible slap for 0.33 s at +0.05–0.38 s. During that window increase guaranteed timed poke range to 1.65 m and facing half-angle to 80°. Separate live catch exposure still applies. Never roll a second steal chance.
3. AI reads the visible repeat flash, waits 0.15 s, starts a legal X poke if in range and facing with time left for +0.12 s contact (lands +0.32). Respect team 2 s poke spacing, whiff locks and ordinary reach restrictions. No input reading. A strip or interrupted move cancels the break roll.
4. At +0.40 s with same live carrier and still actionable original mark within 1.65 m, draw once uniformly [0,100). Break if the draw is below the fake-out chance. Fake-out chance (%) = clamp(45 + 0.65 × (Handle − Guard) − repeat penalty, 10, 80). Subtract 30 percentage points before clamping for a repeat within 1.80 s of the previous start, otherwise subtract zero. Failure leaves defender free and carrier at normal endpoint. Success drops plant, wrong-foots defender at 25% speed without actions for 0.35 s, adds a swept 0.45 m step over 0.12 s along move, then unlocks carrier. No teleport through bodies, no automatic score or meter award.

Art add Crossover_Wide and AnkleBreak. Fallback widen dribble socket on Dribble_Run and lean Charge_Stumble away from the step. Show the flash independently of animation playback.


## P1 / Pass lanes

Pass immediately on A down. Sample LT at that instant for a lob. Holding A never repeats or changes the pass. Aim toward partner, lead current velocity by up to 0.20 s (cap 1 m, clamp in bounds). Lock end. On arrival catch within 0.80 m at the receiver's actual position, otherwise leave the ball loose. Let u be fraction of horizontal trip completed, duration = distance / speed with 0.12 s minimum. Sweep moving defenders against ball over each eligible subinterval, including partial frames. Ignore protected automatic restarts only.

| Carry input | Type | m/s | Pick window u | Height in m |
|---|---|---:|---|---|
| A | Chest / bullet | 16 | 0.05–0.95 | 1.35 |
| A, Soraia only | Bounce | 13 | 0.05–0.35 or 0.75–0.95 | Linear 1.35 to 0.12 at 0.60 then back |
| LT + A | Lob | 10 | 0.05–0.20 or 0.80–0.95 grounded, 0.05–0.95 active jump | 1.35 + 1.70 sin(πu) |

Face incoming ball within 60° and pass within horizontal radius 0.35 + 0.006 × Guard. Automatic for actionable grounded defenders including Cut Thread slide. Active jump (+0.15–0.45) may also pick any type in its listed jump window (same as ground for non-lobs). Windows abstract vertical reach. No poke required. Whiff, stumble and other action locks exclude picks. Earliest valid intersection wins, then shortest gap. Transfer directly, charge passer turnover, award interceptor the GDD stop value once plus normal shared gain, new possession once. Completed live catches keep 0.30 s exposure. A deny one metre up a 5 m lane meets a chest pass at u=0.80. Bounce beats a middle defender, lob beats a grounded middle defender, neither bypasses good endpoint coverage.

## P1 / Three movement state machines

Update destinations every 0.15 s, steer and face continuously. Use visible cues, round 2 decision delay (0.45 down to 0.25 s) for tactical changes, immediate assignment on catch, shot, turnover or loose ball. Hold tactical targets ≥0.45 s unless interrupted. Keep action locks, plant, reflex and spending gates from round 2. At first control pair rivals by minimum total distance, hold matchups until possession flips. Change on/off roles with the marked handler, retain assignments during passes. No double chase.

**Facing and control.** Human and AI alike rotate toward live ball up to 720°/s regardless of travel, retain last heading at zero offset. During shot flight track ball with head, keep shooter-facing checks for blocks and Ultimates, allow seal pose to take body priority. Committed moves keep authored heading. Stick moves human freely in camera space, including backpedal and slides. No auto chase or forced jump. A/E instantly selects partner, never swaps assignments. On loss of team control only, select nearest defender to new handler (intended receiver on restart), once. Manual override persists through rival passes. Ring follows own catches and recoveries.

| On-ball defense | Motion and transition |
|---|---|
| Recover | Run goal-side to point 1.15 m from handler toward own rim, capped at rim. Enter Face-up within 0.55 m of target. After poke whiff recover for at least 0.60 s after lock. |
| Face-up | Low stance, slide laterally at up to base speed to mirror handler along that line, stop within 0.20 m and plant. Recover beyond 1.65 m target error or if beaten goal-side. Use timed poke on exposure and jump on visible gather per shared gates. |
| Box | On every release seek inside of mark toward S, seal on arrival. Committed blocker joins when free. If trailing, jump for projected apex at rim (start 0.325 s before). Exit on resolution. |

| Off-ball defense | Motion and transition |
|---|---|
| Deny | Stand on receiver-to-ball segment min(1 m, 25% of length) from receiver, arm extended. Dead band 0.20 m. On pass step to nearest reachable eligible lane point, respect pick windows. |
| Help | When driving handler enters 3 m and beats primary (primary farther from hoop than handler), sag to 1 m from rim on ball side. Leave on kick-out, beyond 4 m or after 1.20 s. Stay in Deny 0.75 s before helping again. |
| Box | Every release interrupts Deny/Help. Same inside route, seal and jump choice as primary. On loose ball chase, then reassign on control. |

| Off-ball offense, both teams | Motion and transition |
|---|---|
| Space / relocate | Pick opposite wing or corner (±5 m lateral, 1 or 4 m upcourt from rim toward centre) or high slot (6 m toward centre), in bounds. Prefer ≥4 m from handler, then greatest nearest-defender gap, then shortest run. Hold destination 1.20 s. Rechoose when crowded within 1.5 m or handler changes sides. |
| Backdoor | If mark sits within 0.8 m of pass segment and ≥0.6 m nearer ball than receiver for 0.30 s, or leaves to Help, plant and sprint behind to far block 1.5 m lateral from hoop for 1.10 s. Takes priority over flash. |
| V-cut / flash | After 1.20 s covered within 1.75 m without overplay, run 1 m away for 0.30 s, plant, then flash diagonally 2 m toward ball on clearer side over 0.60 s. Both cuts return to Space with 1.50 s cut cooldown. |
| Call / receive | Overlay while separation ≥1.75 m and chest lane clear for 0.20 s. Raise hand and pulse team hand icon for 0.50 s, cooldown 2 s. Continue route. On pass meet locked target. AI handler favors clear calls when pressured within 1.5 m, drives open lanes and attempts by 2 s remaining. |
| Screen / roll | When the handler is pressured within 1.5 m and no cut is active, the AI partner automatically sets up 0.90 m to the clearer side of the handler, 0.60 m toward rim. Lock target, cancel if unreachable in 1.20 s. Set feet 0.20 s then hold 0.75 s. Only while set, sweep grounded defenders at 0.80 m gap and slide around, no stun or steal. Roll to far block for 1.10 s. Override spacing/cuts, cancel on pass, shot or loss. 3 s screen cooldown per team. |
| Crash | Every release overrides routes. Sprint toward S, seek open side, run around the free hip if sealed with ≥0.45 s left and side clear, else time jump as above. Seal if inside. Shooter joins when free. Chase unresolved loose ball, exit on control. |

## P1 / Final bindings and scope

| Gamepad | Keyboard | Offense | Defense |
|---|---|---|---|
| Left stick | WASD | Move | Move, automatically face the ball |
| RT | Shift | Turbo | Turbo |
| X | Space | Tap to pump fake, hold and release for a shot per the decision table | Timed steal poke |
| A | E | Pass | Switch player |
| LT + A | Left Ctrl + E | Lob | Switch player as usual |
| Y | Q | Jump for an offensive rebound or putback | Jump to block or rebound |
| LT (hold) | Left Ctrl (hold) | Lob modifier | Defensive stance, slide, plant to body-block and automatically box out |
| Right stick | Arrow keys | Flick for a crossover, spin or step-back | Hold for a hand-up contest |
| RB | R | Signature skill | Signature skill |
| LB | T | Ultimate | Ultimate |

B is unused. AI teammates screen and cut automatically. There are no screen or play calls. Each athlete can spend 30 turbo on one skill per possession and 100 personal meter per Ultimate. Timed skills retain their release rules.

Select a duo with left/right or A/D and confirm with A/Enter. Pause with Menu/P. Discard stale releases on ownership changes. Resolve a block before a rebound on the same jump.

- **X defense.** Ordinary dribble stays safe. A facing poke checks once at +0.12 s within 1.30 m, whiff locks 0.90 s.
- **Stance.** Hold LT for lateral slides at 1.15× base speed instead of sprint. Plant after 0.25 s facing the handler at ≤0.50 m/s. Releasing LT drops the plant. A drive bowls the defender aside under the [shared contact rules](BASKETBALL_FIRST.md). Amara’s High Hands contests a nearby paint catch without stopping the driver. AI holds stance in Face-up and Box.
- **Hand up.** Hold the right stick off centre while grounded to extend the facing contest from 1.40 to 1.85 m. Apply the same single −20 at release. Raising a hand cannot block a shot. Show distinct poses for hand up, plant and seal.
- **Ultimate counter.** Offense tell shows open hand from +0.30 through +0.55 s of 0.75 s. Only ordinary timed X poke contact in that window can strip (same range, facing and whiff, no Needle Rush). Spent meter stays spent. Resolve simultaneous commitment, Defense Ultimate, poke contact, release in that order. A strip changes possession once. Preserve defensive Ultimate zones, guaranteed flight and all meter rules.

| Basic | Decision and reason |
|---|---|
| Fake, crossover | IN. Sell a shot or change lanes, risk a timed reach. |
| Screen | IN. AI sets the pick and rolls automatically. |
| Boxing out, putback | IN. Inside position wins a real second chance. |
| Auto-switch | IN on loss only. Preserve manual coverage afterward. |
| Spin, step-back, bank, bounce, alley-oop, swipe, High Hands | OUT of base, IN as replacements below to distinguish matchups. |
| Hesitation, euro, floater | OUT of base. Reserve for future dribble or shot cards to keep one drive read. |
| Give-and-go, trap | OUT of base. Reserve for RB so A never waits for a double tap or calls a second defender. |
| Post-up, drop step, hook | OUT of base. Reserve for a post specialist's RB chain. |
| Chase-down | OUT of base. Reserve extra rear reach for a jump replacement. |

### Character contract

Add flat string ReplacesMove to athlete row and importer, exact Base:Variant tokens in [data](characters.json), one per athlete. Dispatch once after identifying the base action, before ordinary resolution. Keep base gates and costs unless specified. Invalid conditional variant uses base. Passive and RB remain separate. Fixed now, compatible with future swappable move cards, no inventory or deck UI. Eight current rows, four per role, 16 possible mixed-role duos. Use immutable base stats for dunk radius.

| Athlete | ReplacesMove | Difference |
|---|---|---|
| Val | Lob:AlleyOop | Lob to partner cutting inward ≥1.5 m/s with target within 1.5 m triggers ordinary free dunk on legal catch if still wide open, else catch. Pass stays pickable. |
| Camille | Crossover:StepBack | Retreat 1 m directly from hoop over 0.40 s. Away lean on next X naturally fades. |
| Dani | Jumper:Bank | Plain jumpers from 2–6 m at 25–60° off centre line toward midcourt hit glass at 75% flight, +5 points of chance before clamp. |
| Ji-Yeon | Crossover:Spin | Turn through 1.15 m over 0.40 s. Keep False Exit separate. |
| Mina | Poke:Swipe | During pass only, X with movement toward ball (dot ≥0.60) adds 0.40 m pick reach for +0.10–0.25 s, deflect loose instead of catch, whiff normally. Otherwise ordinary poke. |
| Amara | HandUp:HighHands | While free, face a paint catch within hand range to raise a normal contest. A drive can still bowl Amara aside. |
| Soraia | Chest:Bounce | Unmodified A uses low trajectory and windows above to skip middle denial. |
| Freya | Seal:Anchor | Seal forms in 0.08 s and gives +30 instead of +20. |

Amara's Bedrock now boosts seal bonus 60% after 0.40 s stationary until moving or jumping. Freya's Clear Deck extends her own S eligibility to 1.50 m (tier 3, 2 m) for this shot from activation through rim resolution within 3 m of either rim. No displacement. Mirror in roster and import data.

## P1 / 3D Artist handoff

Use placeholder inventory (studio reference `../ArtSource/Placeholder/README.md`), 30 fps, gameplay-driven travel and ball sockets. Lock root, mirror sides, warp to events above. Never apply FBX travel twice. New clips below, right column ships until ready.

| Read | New clips | Existing fallback |
|---|---|---|
| Seal, fight for inside, win board | BoxOut_Seal, BoxOut_Contest, Rebound_Catch | BodyBlock_Brace turned back to rival, Run short shuffle, Block with two palms |
| Scoop / automatic putback | Layup_L, Layup_R | Jumper with raised opposite knee and one hand high at +0.38 |
| Lean, fake, jumper / bank | Fadeaway, PumpFake | Jumper tilted 15° or reverse before lift, normal Jumper for bank |
| Free, power, oop, Skywire | Reuse Dunk_Tomahawk, Dunk_Long | Warp hand socket to catch then rim at +0.90 |
| Chest, lob, bounce, pass pick | Pass_Bounce, Intercept | Pass_Chest, Pass_Lob, lower wrist for bounce, Steal_Lunge for catch |
| Cross and variants | Crossover, StepBack, Spin | Dribble_Run with hand swap, reverse step or rotate pelvis |
| Face, help, deny, contest | Defensive_Slide_L/R, Deny_Stance, HandUp | Idle_Ready plus mirrored Run, extended arm and raised Block palm |
| Stance, High Hands, switch, recovery | Reuse BodyBlock_Brace, HandUp_Contest, Run | Rotate to ball, switch ring immediately |
| V, backdoor, flash, call, relocate, crash | Cut_Plant, CallForBall | Brake Run for 0.10 s then Sprint_Turbo, lift free hand |
| Pick and roll | Screen_Set | BodyBlock_Brace tucked elbows then Cut_Plant fallback |
| Poke, swipe, jump, tell counter, Clear Deck | Swipe | Steal_Lunge/Steal_Whiff, Block, Ultimate_Offense with exposed socket, wide brace for Clear Deck |


## Round verification

From round 5 use the [single AI match](AI_OVERHAUL_SPEC.md#one-minute-verification) with `-autotest -matchlength=60`. Reserve the old scripted checks for explicit `-autotest=basics` only. Keep Val/Mina versus Camille/Amara running through turnovers, inbounds and rebounds. Report elapsed live time, final score and any failure in one match summary.
