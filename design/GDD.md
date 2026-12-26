> **Historical reference.** Early duo design. These notes describe earlier studio builds. Commands, branches and asset locations are archival. Use the [3v3 build guide](../README.md) and [current contribution policy](../CONTRIBUTING.md).

# T3 / Game design

Working rules for UE 5.9 C++. All numbers are initial playtest values. [Roster](CHARACTERS.md) · [DataTable rows](characters.json)

## Pillars (changed in round 2)

- **Own the play.** One player controls both athletes through passes and defensive switches. A well-timed block can stop Skywire. Save a Defense Ultimate for a rival Ultimate.
- **Make the second athlete matter.** Every pairing has a scoring threat and a specialist who can win back possession. Either can finish the break.
- **Show the risk.** Read a committed jump, an empty turbo gauge or a streak at a glance. Keep the ball visible through every effect.
- **Build a different duo each run.** Draft for chemistry, scout the next matchup and decide which partner gets the next improvement.

## Art direction

Stage-light a semi-realistic arena with a bright hardwood court, a dark seating bowl and muted materials. Reserve sharp anime cel shading and crisp outlines for characters only. Match their rim light and cast shadows to the arena. See STYLE_NOTES.md (studio reference `../Inbox/STYLE_NOTES.md`).

## Match (changed in round 2)

One human and an AI partner face two AI rivals on a compact 24 × 14 m full court. Use a tight elevated sideline view. Frame the handler and attacking hoop with 10% margins in the frontcourt. Allow distant players edge arrows on breaks. Fixed ends, 3 minutes of live play, no halves. Start with a seeded coin flip for possession. At a regulation tie, the team that lost the opening flip starts untimed sudden death. First basket wins.

- Score 2 inside or on the 6 m arc, 3 outside, measured at the last grounded position. Dunks always score 2. Allow releases before either horn to resolve, including a committed dunk. No new touches after the game horn except blocks.
- A 12 s possession clock resets on change of control, or to 6 s on an offensive rebound after rim contact. At expiry allow a released shot to reach the rim. An airball at expiry turns over. A loose ball alone never resets the clock.
- After a make, the conceding side restarts under its basket. Last touch out gives the other team a sideline restart. Freeze clocks for the 1 s automatic inbound to the inbounder's partner. Protect the inbound pass through the catch. No fouls, free throws, backcourt violations or substitutions. Shots off the iron stay live.
- Each athlete starts with 100 turbo. Sprint costs 20/s. Recover 15/s after 0.75 s without spending. Clamp to 0–100. Discrete actions require the full cost. Action and status timers use live seconds.

### Inputs (changed in round 3)

Use the [round 3 work order](ROUND3_BASICS_SPEC.md) for precise thresholds, transitions and the single verification match. Camera-relative movement. Ring follows own catches and recoveries. Select nearest defender on loss once, then preserve manual selection through enemy passes.

**Controls: see [CONTROLS.md](CONTROLS.md), the single source for bindings (studio director, 17 Dec).** The classic sim-basketball layout chosen by the studio head. Offense: right stick for dribble moves and spin, X shoot, A pass, RT+A alley-oop (LT+A unassigned), RT+A alley-oop, RT sprint/turbo, Y post-up or jump, B call a pick. Defense: right stick on-ball defense and contest, X poke, A swap (3v3: A plus a stick direction), Y block or rebound, LT intense defense, RT turbo (held near the handler = lockdown). RB skill, LB Ultimate, Start pause. No icon passing; no charges or shoves. Skills and Ultimates cost earned charge (see BASKETBALL_FIRST).

Select a duo with left/right or A/D and confirm with A/Enter. Pause with Menu/P. Discard stale releases on ownership changes. Resolve a block before a rebound on the same jump.

### Possession and live gate (changed in round 2)

Start a possession at first live control, on a different team securing control or being awarded a restart, and at the opening of sudden death. Increment once per event, never again on its inbound catch. Refresh all four signatures together. A pass, switch, tip, block to loose, same-team recovery, retained sideline ball or offensive board keeps the same ID, even when the clock changes. A make awards the conceding side the next possession if play continues.

Each signature costs 30 turbo once per ID. Spend on valid start even if interrupted. Require a fresh press for either special, an actionable athlete and running live play after the first clock tick. Discard pre-tip, inbound, paused, horn and recovery inputs for humans and bots. Never buffer. Invalid starts cost nothing. Protected catches are never exposed.

### Resolution (changed in round 3)

Base speed 4 + 0.03 x Pace m/s. Snapshot approach on press. Tap under 0.15 s fakes, otherwise release to shoot, automatic at 0.95 s. Let d be distance to the attacking rim. Free dunk range D is 3.20 m with base Finish >=80 or Power >=75, otherwise 1.85 m. Under means within 1.25 m. A drive needs 1.5 m/s inward and input dot >=0.60. Wide open requires both rivals beyond 1.75 m from handler and hoop and beyond 1.10 m from the lane.

| First true at Shoot down | Action | Turbo debit |
|---|---|---|
| Under or driving, d ≤ D, wide open, no away lean | Auto dunk, even with RT | 0 |
| RT, ≥20 available, power approach, d ≤5.50 | Power dunk | 20 |
| Away | Timed fadeaway | 0 |
| Under or driving, d ≤3.20 | Auto layup | 0 |
| Otherwise | Timed jumper | 0 |

**Layup.** Lock the nearer sideline hand (centre tie right), high opposite knee. From button up gather 0.18 s grounded, lift and release at +0.38 s, travel toward rim up to min(1.65, max(0,d−0.60)) by release. Sweep grounded travel, cancel on stumble. Arc rises for 0.26 s then drops for 0.24 s. Two points. At release roll once against clamp(64 + 0.40 × effective Finish − 4 × max(0, press d−2) − 20C, 5, 98) percent. C = 1 for any defender within 1.40 m (1.85 m with hand up) facing shooter within 60° at release, else 0. No stacking or perfect award.

**Fade.** Keep facing hoop. From +0.15 to +0.45 s drift 0.75 m along locked input, clamped at bodies and bounds, stopping at release. Use last grounded spot for rating, deep penalty and points. Use actual release position for contest and flight. Jumper and fade both release on up or +0.95 s. Chance = clamp(35 + 0.6 × effective rating + timing − 12 × max(0, distance−6) − 20C − 10 if fading, 5, 100) percent, where the last deduction alone is conditional. Finish through 3 m, Range beyond. Timing +12 within 0.06 s of 0.55, −20 beyond 0.15 error, else 0. Perfect counts for meter. Rail applies before math.

**Counters.** All real gathers close poke exposure. Defense Ultimate sees ordinary gather through ascent or pre-impact, measured from launch per kit. Normal jump blocks only ascending released balls or pre-impact dunks, active +0.15–0.45 s, swept hand radius 0.70 + 0.008 × Guard, multiply by 0.80 against fades. Block overrides roll, live deflection. Release must beat both horns, dunk launch counts as release.

A jump lasts 0.65 s with 0.30 s recovery. Facing means within 60 degrees. Chest at 16 m/s and lob at 10 m/s can be picked automatically at facing radius 0.35 + 0.006 x Guard. Soraia replaces chest with bounce at 13 m/s. Use the work order's swept windows. Protect automatic inbounds only.

### Rebounding (changed in round 3)

Both defenders box on every release. The best-positioned attacker crashes while the other covers transition. Hold LT on defense to seal automatically from inside position. Press Y to jump for the board. Inside chevron shows leader by Power + 50 per metre closer inside 1.20 m of projected carom + 20 for a seal. At rim miss award to leader unless beaten by at least 0.35 m of jump lift. If nobody qualifies, the ball stays loose. The first live offensive board within 1.25 m of the hoop converts to a free putback layup, whether secured with Y or from the floor. Jump to collect loose within 1.20 m, ties by higher Power then nearer.

### Stops and contact (changed in round 3)

- Poke a facing exposed carrier within 1.30 m at +0.12 s. Live catch exposes 0.30 s, False Exit its 0.30 s cross. Regular dribble stays safe except Needle Rush. Every whiff locks actions and interceptions for 0.90 s at 35% speed. Keep locks through switches.
- A right-stick flick crosses 0.90 m in 0.40 s. Fake-out chance (%) = clamp(45 + 0.65 × (Handle − Guard) − repeat penalty, 10, 80). Subtract 30 percentage points before clamping for a repeat within 1.80 s of the previous start, otherwise subtract zero. Success adds 0.45 m and wrong-foots the mark for 0.35 s. On repeats the ball is exposed for 0.33 s (+0.05–0.38 s instead of +0.15–0.25 s), with poke reach of 1.65 m and an 80° half-angle. Spin and step-back share these rules. See [tuning](ROUND3_TUNING.json).
- **Stance.** Hold LT for lateral slides at 1.15× base speed instead of sprint. Plant after 0.25 s facing the handler at ≤0.50 m/s. Releasing LT drops the plant. A drive bowls the defender aside under the [shared contact rules](BASKETBALL_FIRST.md). Amara’s High Hands contests a nearby paint catch without stopping the driver. AI holds stance in Face-up and Box.
- **Hand up.** Hold the right stick off centre while grounded to extend the facing contest from 1.40 to 1.85 m. Apply the same single −20 at release. Raising a hand cannot block a shot. Show distinct poses for hand up, plant and seal.
- Use the same drive sweep against standing and moving defenders before launch. Steer off-ball bodies apart within 1.20 m, separate to 0.62 m without displacing handler or plant. A set screen stops inward defender movement at 0.80 m for 0.75 s then rolls. Ignore airborne bodies.

### Ultimates (changed in round 5)

Start empty each match. Carry the full personal balance through possession changes and overtime. Each 100 earns a charge. Show a full bar plus any excess. Bank every point above 100. Deduct exactly 100 on valid commitment and resume earning immediately, including during the tell and flight. No cooldown, discarded overflow, refund or free refill. Apply the same rules to humans and bots.

All four gain 5 on each completed possession changing sides. Add 16 for a make, 12 for an assist (partner scores within 3 s of catch without another pass), 6 for a perfect release, 18 for a stop (block, strip or interception), 12 for a defensive board and 8 for forcing a stumble. Include Ultimate baskets, assists and defensive Ultimate stops. Award each category once per athlete per outgoing possession ID. Spending never clears those flags. No award for pressing a button, taking contact or interrupting the same attempt twice. Target 2–3 uses per athlete over 180 s. See [meter tuning](AI_TUNING.json) and [implementation](AI_OVERHAUL_SPEC.md#meter-and-ability-uptime).

Spend 100 on commitment, no turbo or refund. [Roster](CHARACTERS.md) defines each zone and finish. Only the selected human athlete or a rival bot may spend. In autoplay all bots may spend. Switch to the defensive specialist to answer a tell.

- **Offense** requires control. Lock the launch spot and show a 0.75 s ground tell. No pass or cancel. Flash open hand at +0.30 through +0.55 s. Ordinary timed poke contact during that window strips without refund. Needle Rush cannot interrupt. Release must beat both clocks. After release the listed points are certain. Ordinary blocks and contests cannot stop this flight.
- **Defense** takes control immediately at the defender's feet against a visible rival Ultimate tell, committed ordinary gather (including signature shots), ascending ordinary shot or pre-impact ordinary dunk. Keep facing and plant checks tied to the shooter through ordinary flight. Check zone at press using the launch spot, never a descending shot or released Ultimate. A late or out-of-zone press spends nothing. Resolve simultaneous valid starts as offense commitment, defensive answer, timed poke, then release. One stop, one possession change. Show the catch with a trailing ball image while the real ball transfers.

### Third Rail (changed in round 2)

Keep it separate. A streak sustains pressure until the opponent answers. A full bar buys one play even for a defender who never scores.

Three personal makes ignite immediately. Before ignition a partner make resets progress, a personal miss (including blocked shot) or turnover clears it, rival scores leave it intact. Charge bad passes to passer and clock violations to handler. Ultimate baskets count. While active pin turbo at 100 for every cost and add 25 Finish and Range after normal rating caps, then clamp final shot chance. Keep the signature limit, meter cost and normal counter windows. No timer. Misses, turnovers and partner makes cannot discharge it. Only a rival basket or match end clears active rails to zero. Show three overhead ticks, rising notes, persistent electric contour and trail, then spark out on discharge.

### AI and presentation (changed in round 5)

Use the [AI work order](AI_OVERHAUL_SPEC.md) and [tuning](AI_TUNING.json) for every partner and rival. One skilled policy throughout the run. Only roster tiers and upgrades scale. Read public cues after 150–200 ms, steer through shared movement and contact, never snap. Pass ahead on breaks, run screens, attack clear lanes, select shots by expected points and seek each skill and Ultimate opportunity. Defenders face the ball, contain, rotate and recover on foot. Human feet remain manual.

Every signature gets 0.15 real seconds of hit-stop at 30% speed, up to 10% punch-in, a 0.22 s color flash and a 1.15 s name pop. Keep the ball and pose legible without text.

## Run structure

1. **Draft.** Shuffle two role piles of four unique athlete cards using the run seed. Reveal two from each without replacement. Pick one Offense and one Defense in either order. Preview all four possible duos before locking. Unpicked cards leave the draft. The pair stays together for the run. Start with zero credits, no items and both athletes at tier 0.
2. **Scout.** Play five games. Before games 1–4 choose between two revealed legal rival pairs drawn from the other six athletes. Avoid the last opponent pair. Game 5 is a fixed seeded finalist shown from the start. Rival tiers by game are 0/0, 1/0, 1/1, 2/2, 3/2 (Offense/Defense). Full turbo, fresh streaks and ready signatures every game.
3. **Win and improve.** Wins 1–4 each award 30 credits and one mandatory free tier at an upgrade stop. Choose either uncapped athlete. Then visit an event after games 1 and 3 or a shop after games 2 and 4. Return to the map. Example event, Night Practice, offers +5 to one chosen stat for the next game or 15 credits now. Show duration and resulting values before selection.
4. **Finish.** A loss immediately ends the run. Winning game 5 clears it. Discard tiers, credits, temporary bonuses and items. Save between nodes with seed and committed choices. Restart an interrupted match from tipoff with the same seed. Persist a decided result before showing rewards.
5. **Between runs.** Bank one stamp per win plus two on a clear. Every three lifetime stamps unlock a cosmetic in order, starting with a trail, portrait frame and court palette. First clear also unlocks a harder circuit with 10 s possessions. Keep all eight athletes available from the start. No permanent stat bonuses.

### Upgrades and items

Tier 1 adds five points to each of two specified stats. Tier 2 unlocks a personal passive. Tier 3 improves one signature parameter, replacing its base value. Four free tiers create a choice between 3/1 and 2/2. Apply permanent run gains, then temporary modifiers, then clamp ratings to 0–100.

Each shop offers two distinct seeded items from the following pool for 40 credits each. Buy or skip. One item per athlete, assign at purchase, no duplicates or resale. Show replacement confirmation. Items last through the run.

| Item | Effect on wearer |
|---|---|
| Relay Tape | Restore 10 turbo on an assist, once per possession. An assist requires a partner make within 3 s of the catch without another pass. |
| Spring Soles | Increase rebound catch radius by 0.25 m. |
| Grip Wrap | Gain 8 Handle while above 50 turbo. |

### Roster expansion and implementation (changed in round 3)

Spend exactly 360 across Pace, Handle, Finish, Range, Guard and Power. Each base stat is 30-90, at least one <=45. Require unique lines. Offense needs >=80 Handle, Finish or Range and <=55 Guard. Defense needs >=80 Guard or Power and >=65 Guard. Add one situational signature, one conditional passive and one 100-meter role Ultimate with a visible tell or defensive zone. Counters must work at tier 0. Never give a regular skill an unanswerable finish or automatic proximity strip.

Aim for 45–55% win rates across balanced matchups. Avoid pairs that can chain denial without a recovery window.

Assign one fixed ReplacesMove token per athlete per the work order. Swappable cards remain future work. Use flat FTableRowBase rows with Name = Id. Signature fields describe regular skills. Skill fields remain tier-2 passives. Replace SignatureValue with Tier3SignatureValue at tier 3. Bind conditions by Id, never parse prose. Store usage, meter, tier and timers outside immutable rows.

## Player flow (changed in round 3)

**Title -> Draft -> Run map -> Match -> Reward -> Upgrade -> Event or shop -> Run map**

- Title offers New Run, Continue when saved, Quick Match, Collection and Settings. Confirm before replacing a save. Quick Match bypasses the run.
- Draft shows role slots, stat bars with numeric values and move previews. Disable invalid choices with a reason. Allow undo until lock.
- Map highlights next rivals, their tiers, later stops, credits and equipped items. Confirm matchup to tip off.
- HUD shows score and clocks above, four strips for labeled turbo, ready/spent signature, Ultimate meter and Rail. Shared team panels and floor shapes, white control ring, gold carrier diamond, local shot choice and separate shot meter. Cull overlapping names. Show rebound landing and remappable prompts.
- Reward shows score, credits earned and key plays. Upgrade previews before/after values for both athletes. Confirm once, then autosave. Loss or final win goes straight to run recap, stamp unlocks and Redraft or Title.

## First playable (changed in round 3)

Keep Quick Match, rematch, side select, both input schemes, Val + Mina versus Camille + Amara and three bots. Implement all eight kits with test lineups for the reserve four. Keep tier 0, placeholder assets and no run systems, passives, multiplayer or cinematics. Verify with [one AI-vs-AI minute](AI_OVERHAUL_SPEC.md#one-minute-verification) using `-autotest -matchlength=60`. Allow at most a handful of unit tests.

## Studio decisions

1. Should the release support local co-op or versus play alongside solo runs? This affects switching, camera and controller ownership.
2. Is a five-game run targeting 20–25 minutes the right session length?
3. Should future roster unlocks expand the draft automatically or let players curate their two role piles?
