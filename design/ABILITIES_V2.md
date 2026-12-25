# Abilities V2.1 · playbook

**Change from V2.** Val, Amara and Mina retain their showcases. Camille takes the apex jumper Orbital Three. Sina inherits Camille’s entire vertical slam as Landslide with a new palette and voice line. Every LB now settles a score or a stop on this play. Left Margin opens with a diagonal step-back, Clear Deck steps to the carom, Afterburn commits to three strides and Eclipse steps into a planted contest. Tier-two passives are unchanged.

Use the [shared rules](ABILITY_DESIGN_FRAMEWORK.md) and [answer matrix](ABILITY_BALANCE.md) with the [flat rows](ABILITIES_V2.json). For production see the [four showcase moves](#four-showcase-ultimates--gameplay-and-shot-list), [twelve new shot lists](#twelve-new-ultimates--shot-list) and [asset handoff](ABILITY_MIGRATION.md).

**Read a card.** RB/R costs 30 turbo once per athlete per possession. LB/T costs 100 personal meter. Nine scoring calls, including Nour’s, fix the caller for 0.75 live s. Ordinary facing poke contact at +0.30–0.55 s inclusive strips. Mina can answer every tell. Amara covers rim finishes. Specialists can answer only the named tells in their gates. At +0.75 the score locks if both clocks permit. Seven stops show their legal geometry before the press and resolve immediately on a valid press. After a real knockdown, [scoring calls reopen one live second after everyone stands](ABILITY_DESIGN_FRAMEWORK.md#falls-and-the-next-play). No shove.

Distances are floor metres, d to the attacking rim. pp means percentage points. On new scoring LBs, + times count from launch after the tell. Stop shot lists use wall seconds from acceptance. S is the visible projected carom. Relative sides face the attacking hoop. RB shots use normal timing from press unless noted. A timed RB commits on press with minimum release at the normal read threshold and no fake. A hold without a stated release uses a fresh press only. A fixed flight or marker consumes no extra input. Tells start at press. Effects without timers resolve once on the named action. Explicit input conditions are in addition to shared eligibility. AI conditions narrow the productive choices for bots only.

Each action heading shows primary family, tier-zero budget and (impact × reliability × duration × area − counterplay − setup) inputs. Upgrades are cumulative. Only the bold RB parameter changes at tier three. Passives and replacements retain their stated tier-zero or unlock values thereafter.

## 01 · Valerie "Val" Kovacs / Offense · 97

She wants the clock red. From beyond the arc she calls her partner into the biggest dunk in the arena.

**T1** +5 Power, +5 Handle. **T2 · Live Wire** At 4 s or less on the shot clock, gain 12 Finish for this attempt. **T3** **Skywire takeoff range 7 → 7.5 m.**

### RB · Skywire — Finish · 30 (48, 0.8, 1, 1, 5, 3)

Drive with ball at d ≤ 7 m. **AI** Take a clear takeoff beyond ordinary dunk reach or save the power debit when help cannot arrive.

Launch on press for a normal 2-point dunk in 0.9 s. No second debit.

**Read** Track the long arm high, coral cable draws to the rim on takeoff. Circle fills over the final 0.45 s. **Answer** Deny the takeoff angle early or time a jump to meet the cable before impact.

### LB · Circuit Breaker — Finish · 61 (100, 0.8, 1, 1, 10, 9)

Carry at d = 6.25–11 m with partner on court, anywhere. **AI** Fill the deep wing, call when no strip or legal guaranteed answer is forecast. Favor the two when any make wins.

If the tell survives, launch a guaranteed 2-point monster dunk at +0.75 s. Sling the ball to the partner in 0.22 s as Val takes off. Partner auto-lobs from her actual position. Val catches at flight age 0.94 s, then windmills through contact at 1.48 s. Apply the shared rim break and knockdown.

**Read** Pull wide on an overhead winding fist. Twin live wires connect both wrists to the rim, then a spinning silhouette bends the whole basket. **Answer** Strip during the tell, meet Amara’s rim gate or get Mina into range. Crowd the deep takeoff before the call. Clear the impact ring.

### Move · Alley-Oop — Creation · 6 (12, 0.8, 1, 1, 2, 2)

`Lob:AlleyOop` · Lob to an inward cutter at ≥1.5 m/s with target ≤1.5 m from rim. **AI** Prefer it on a safe wide-open break.

On wide-open legal catch launch a free ordinary dunk immediately, otherwise ordinary catch.

**Read** Wide frame, raised wrist and cutter arrow. **Answer** Jump into the lob or cover the rim before the catch.

## 02 · Camille Laurent / Offense · 98

She measures the arc to the centimetre. Then she rises seven and a half metres above it.

**T1** +5 Pace, +5 Guard. **T2 · Set Square** Plant for 0.5 s without moving before starting a jumper to widen its perfect window by 25 ms on each side. **T3** **Left Margin read duration 1.6 → 2 s.**

### RB · Left Margin — Read · 30 (38, 0.9, 1.1, 1, 5, 3)

Carry beyond the arc at d ≤ 8 m. **AI** Step away from a closing mark with room on the left. Compare the discs before shooting.

Step 0.8 m diagonally back and left at 45° away from the hoop over 0.20 s. Sweep to contact or bounds, preserve exposure and lock other inputs until the step ends. Then for 1.6 s while carrying, show both sides the facing contest discs and their 0.35 s velocity projections. Her next plain jumper begun in time uses a 0.36 s timing centre. Normal error bands and gather. Ends on pass or other shot.

**Read** Hold sideline. The left heel rules a chalk line and her index finger draws the forecast discs. Hollow becomes solid at actual reach. **Answer** Shade the left step, brake short of the forecast, close with hand raised or jump on gather.

### LB · Orbital Three — Finish · 62 (105, 0.8, 1, 1, 12, 10)

Carry within 1.0 s of a catch anywhere, including a restart once protection ends. **AI** Flash to space, request the pass and shoot on the first safe catch. Check Mina, Defne and the poke at the real catch spot. Count three even from inside.

Guaranteed three. Lock at tell end. If inside the 6 m arc, drift back to the line first. Rise 7.5 m, hang and fire left-handed at +0.82 s from takeoff. Swish at +1.55. The net ignites and defenders within 2.5 m of the rim reel without a fall.

**Read** Left fingers frame the hoop. A chalk step-back becomes a vertical launch shaft. A white-hot tracer threads the net and rings the basket like a bell. **Answer** Deny the catch, smother the caller during the tell or answer with Mina or a legal Total Eclipse. No extra window on the drift.

### Move · Step-Back — Mobility · 6 (10, 0.9, 1, 1, 2, 1)

`Crossover:StepBack` · Flick on ball. **AI** Retreat if the endpoint opens a qualifying jumper.

Replace cross travel with 1 m directly away from the hoop.

**Read** Track heels, two chalk ticks behind her. **Answer** Stay upright on the arc and reach on a repeat.

## 03 · Daniela "Dani" Reyes / Offense · 96

She sells the jumper with a grin. By the time her rivals come down, she’s already scored.

**T1** +5 Handle, +5 Finish. **T2 · Second Laugh** Gain 10 Range for a jumper started within 2 s of a team offensive rebound. **T3** **Glass Comet deep allowance 2 → 2.5 m.**

### RB · Glass Comet — Gamble · 29 (46, 0.8, 1, 1, 5, 3)

Hold RB at d = 7–9 m, release like a jumper. **AI** Find the shallow end first. Shoot only above the specialty three floor.

Timed bank three. Discount 2 m of deep penalty. Glass at 0.75 of normal flight. Exclude plain Bank bonus.

**Read** Widen to glass, high bent wrist draws a comet tail from the gather. **Answer** Contest her wrist or jump early into the rising arc. Long misses expose transition.

### LB · Double Take — Finish · 62

Carry 2.5–7 m from the rim with a rival within 2.5 m. **AI** Draw a rival into fake range and leave room for the tell.

Pump fake so convincing every nearby defender jumps — she spins under for a monster dunk.

**Read** Sell the fake, spin under the jumping defenders and break the hoop. **Answer** Poke 0.30–0.55 s into the tell or answer with No Fly Zone, Iron Gate, Raptor Dive, Six Walls or Short Circuit. Stay outside 3 m or be airborne at FakePeak to avoid the jump.

### Move · Bank — Finish · 5 (9, 0.9, 1, 1, 1, 2)

`Jumper:Bank` · Plain jumper at 2–6 m and 25–60° off the hoop-to-centre line. **AI** Include bonus in shot ranking.

Glass at 0.75 of flight and +5 pp before clamp.

**Read** Hold sideline, show angled wrist and glass glint. **Answer** Close the diagonal or contest as usual.

## 04 · Ji-Yeon Park / Offense · 96

She sells the wrong exit. The crowd gets the joke when the defender commits first.

**T1** +5 Range, +5 Finish. **T2 · Curtain Call** Chains dribble moves back-to-back; pokes can't touch her mid-chain. **T3** **False Exit slow duration 1.25 → 1.5 s.**

### RB · False Exit — Disruption · 29 (48, 0.8, 1.1, 1, 7, 6)

Carry with lateral input and a facing mark within 2.25 m. **AI** Sell toward a moving contain defender before taking the other hip. Skip if an exposed catch is threatened.

Feint in place for 0.3 s, preserving existing exposure. If the original mark moves ≥0.2 m along the shown lateral axis during the feint, cap her lateral stance speed at 0.65× base for 1.25 s. No stun or extra break roll. Otherwise return to carry with no effect.

**Read** Track hips, throw one shoulder under a false exit arrow. A bitten defender leaves a broken shoe print. **Answer** Stay square, drop stance to run or switch the help. No forced movement.

### LB · Vanishing Act — Finish · 60

Carry within 2.5–6 m of the rim with both rivals within 5.5 m. **AI** Attack converging help inside the valid pivot range.

Under close pressure: a pivot spin into a guaranteed dunk.

**Read** Plant, spin through pressure, rise and break the hoop at rim contact. **Answer** Poke 0.30–0.55 s into the tell or answer with No Fly Zone, Iron Gate, Raptor Dive, Six Walls or Short Circuit.

### Move · Spin — Mobility · 7 (11, 0.9, 1, 1, 2, 1)

`Crossover:Spin` · Flick on ball. **AI** Use on a clear turning lane with favorable break odds.

Cross 1.15 m along input with turning footwork.

**Read** Track waist, pivot heel paints a spiral. **Answer** Shade the endpoint or reach on a repeat.

## 05 · Amara Okafor / Defense · 98

She never chases the highlight. It comes down into her hands.

**T1** +5 Pace, +5 Finish. **T2 · Bedrock** After standing still for 0.4 s, increase the seal bonus by 60% until moving or jumping. **T3** **Roofline bonus reach 0.6 → 0.8 m.**

### RB · Roofline — Counter · 30 (50, 0.8, 1, 1, 6, 4)

Defend within 3 m of own rim. **AI** Jump to intersect a visible blockable ascent or dunk when extra reach helps.

One vertical standard jump with +0.6 m block reach. Normal landing and loose deflection.

**Read** Tilt to palms, a horizontal roof bar rises with the knees. **Answer** Release beyond her bar or wait for her landing.

### LB · No Fly Zone — Counter · 62 (100, 0.85, 1, 1, 11, 12)

Defend grounded within 3 m of own rim against a rim finish, its tell or a committed jumper inside 3.5 m. **AI** Guard inside the rim circle and commit on the first valid threat.

Instant guaranteed catch rejection at press. Secure at her feet. Judge jumpers and layups at the release spot, even if the shooter moves afterward. Dunks release at the rim. Perimeter shots and threes are safe. Stop credit once. No second loose ball.

**Read** Wide arms, a ceiling cracks above the rim. Track her climb and thunderous two-hand catch. **Answer** Pull her out to defend a cutter or screen before committing. A fake can draw an ordinary jump. Once she accepts, the stop is final.

### Move · High Hands — Counter · 6 (13, 0.8, 1, 1, 2, 2)

`HandUp:HighHands` · Face an opposing pass catcher in the paint within hands-up range while free. **AI** Shade the rim and turn toward the cut before the catch.

Raise a hand for the normal contest window on the catch. A drive can still bowl Amara aside and keep the ball.

**Read** Show the raised palm with both feet on the floor. **Answer** Fake, wait out the hand or pass to another cutter.

## 06 · Mina Takahashi / Defense · 98

She treats a dribble like a dare. Missing one leaves the entire sideline open.

**T1** +5 Guard, +5 Handle. **T2 · Quick Fuse** On personally stealing a dribble, gain 20 turbo once per defensive possession. **T3** **Needle Rush lunge 1.4 → 1.7 m.**

### RB · Needle Rush — Gamble · 30 (52, 0.8, 1, 1, 8, 4)

Face a dribbler within 2.5 m. **AI** Pin to touchline, predict an in-range finish with help behind. Respect reach spacing.

Show for 0.25 s. Sweep up to 1.4 m down the locked line over 0.15 s. On arrival face original ordinary dribbler within 1.3 m to strip even if unexposed. Otherwise normal whiff. Cannot touch a tell or gather.

**Read** Low track, loaded fingers and a thin stripe fix the line. **Answer** Pass, commit a shot, start LB or turn off the stripe. Attack her recovery.

### LB · Short Circuit — Disruption · 62 (100, 0.85, 1, 1, 11, 12)

Grounded, facing the original attacker within 2.5 m during a rival LB tell or blockable committed field attempt. Use launch spot once airborne. **AI** Close the strong hip and spend on first visible eligible commitment.

Instant guaranteed steal at her feet. Against a released attempt rip the ball from its path. One stop, no extra stumble award or movement lock.

**Read** Drop to a sprinter crouch. A zigzag streak splits the attacker’s silhouette, camera cuts to a palm already carrying away. **Answer** Pass away, shoot beyond reach or force a whiff first. Facing and range must both hold on press.

### Move · Swipe — Disruption · 6 (13, 0.8, 1, 1, 2, 2)

`Poke:Swipe` · X during a pass with movement dot toward ball ≥0.6. **AI** Use if only extended reach intersects the pass.

+0.4 m pick radius at +0.1–0.25 s. Deflect loose instead of catching. Normal whiff on miss.

**Read** Track open palm and fan arc. **Answer** Lob over a grounded swipe or attack the whiff.

## 07 · Soraia Vance / Defense · 97

She sees the second pass before the first. Offer the easy lane and take it away.

**T1** +5 Pace, +5 Range. **T2 · First Read** For 2 s after personally intercepting a pass, her next pass travels 35% faster. **T3** **Cut Thread slide 1.6 → 1.9 m.**

### RB · Cut Thread — Mobility · 29 (48, 0.8, 1, 1, 5, 4)

Defend a live rival pass with direction input. **AI** Slide only toward a reachable eligible pick interval after perception.

Sweep up to 1.6 m along input in 0.25 s, normal picks active. Miss locks for 0.4 s.

**Read** Hold lane wide, scissor fingers and a taut thread snap toward the ball. **Answer** Lead beyond her endpoint or lob through the grounded gap.

### LB · Dead Angle — Disruption · 62 (100, 0.85, 1, 1, 11, 12)

Face a live rival pass of length ≥ 6 m before catch, within 5 m of its remaining floor segment, or meet the same geometry on the Spotlight or Pick Six tell line. Partner must be grounded and actionable. **AI** Shade the long diagonal. Fire at the first perceived legal segment while partner can receive. Ignore short returns and protected balls.

Instant guaranteed interception and outlet. Soraia takes one stop, her partner resumes carrying at her own feet. One change of sides, no extra loose ball.

**Read** Scissor two fingers. A seam opens across court, she steals the ball mid-stride and flicks it back through the closing slit. **Answer** Use short links, drive through the seam, turn her head or pull her partner into a jump. A scoring relay already launched is safe.

### Move · Bounce — Creation · 6 (12, 0.85, 1, 1, 2, 2)

`Chest:Bounce` · Tap ordinary pass. **AI** Prefer when middle denial blocks chest but bounce gaps clear.

Replace chest with 13 m/s bounce and standard bounce pick intervals.

**Read** Low wrist, camera holds the skip ticks. **Answer** Deny the endpoints or close early on the slower pass.

## 08 · Freya Lindqvist / Defense · 97

The captain plants first. When she gives the order to clear the lane, even the ball obeys.

**T1** +5 Guard, +5 Finish. **T2 · Captain's Share** On securing a rebound, restore 15 turbo to her partner once per possession. **T3** **Clear Deck scoop step 1.2 → 1.5 m.**

### RB · Clear Deck — Glass · 29 (42, 0.85, 1, 1, 4, 3)

Grounded within 3 m of either rim on a boardable flight, before rim contact. **AI** Step onto S from outside ordinary catch reach with ≥ 0.25 s left and an open lane.

Drop the shoulder and sweep toward S up to 1.2 m over 0.25 s. Release seal on press. No jump or seal during travel. Stop at contact, S or rim touch. Rank from actual feet with ordinary board reach and lift.

**Read** Wide on the inside foot. A hooked iron skid leads to a two-hand scoop. **Answer** Seal the skid line or jump over the low reach.

### LB · Iron Gate — Counter · 61 (100, 0.85, 1, 1, 12, 12)

Planted within 3 m of own rim, facing a blockable committed attempt from d ≤ 5 m or a Vanishing Act or Lights Out tell from d ≤ 5 m. Double Take qualifies throughout its dunk band. **AI** Set the inside foot early. Take the first eligible finish or close tell before leaving stance to jump.

Guaranteed block. Swat the ball into the seats and floor the shooter with the pressure wave. Freya resumes with the replacement ball on her spot.

**Read** Lock both heels. The incoming trail shatters against a motionless palm, then the arm swings like a gate. **Answer** Pull her out of stance, shoot beyond 5 m, or cut behind her planted side.

### Move · Anchor — Glass · 7 (10, 0.95, 1, 1, 1, 2)

`Seal:Anchor` · Enter ordinary seal position. **AI** Win inside early, jump only if beaten.

Form seal in 0.08 s for +30 rank instead of base.

**Read** Hold glass wide, heel stamps an iron bracket. **Answer** Circle outside or jump for height.

## 09 · Sina Taufa / Offense · 98

An easy smile, a broad shoulder and a soft hook. On the catch she can bring the whole basket down.

**T1** +5 Pace, +5 Range. **T2 · Low Tide** Dribble within 1.5 m of a rival continuously for 1 s. Next shot started within 2 s gets +10 Finish. **T3** **Fault Line contest reduction 8 → 11 pp.**

### RB · Fault Line — Finish · 31 (44, 0.9, 1, 1, 6, 3)

Carry at d ≤ 4.5 m with rival within 2 m. **AI** Turn the hook over the free shoulder when the block lane is clear.

Exposed hip load for 0.35 s then release stationary hook at +0.55 s. Use normal layup points, flight, Finish and range math with contest reduced by 8 pp.

**Read** Tight on one planted foot, garnet crack curls over the releasing shoulder. **Answer** Poke the exposed gather or jump at the high wrist.

### LB · Landslide — Finish · 61 (100, 0.8, 1, 1, 10, 9)

Carry at d = 2–7.5 m within 1.5 s of a catch, including a restart after protection ends. **AI** Relocate to an open elbow, request a safe feed and check both guaranteed answers. Never use for a needed three.

If the tell survives, launch a guaranteed 2-point monster dunk at +0.75 s. Rise nearly straight up, arc over the hoop and hammer down left-handed at flight age 1.55 s. Apply the shared rim break and knockdown.

**Read** Left fingers frame the rim. A vertical garnet light shaft becomes a top-down bullseye. Her palm drives the rim to the floor. **Answer** Deny the catch, force her beyond range, time the tell poke or use either legal showcase answer. Clear the impact ring.

### Move · Drop Step — Mobility · 6 (10, 0.9, 1, 1, 1, 2)

`Crossover:DropStep` · Lateral cross at d ≤ 4.5 m. **AI** Attack the open hip with a clear finish.

Cross 1 m at 65° to rim on chosen side. Same exposed pivot and sweep.

**Read** Heel digs in, short crescent at ankle height, stay wide. **Answer** Cut off the angle early or poke the exposed pivot.

## 10 · Ishani “Ish” Menon / Offense · 96

She counts assists aloud. Her best shot comes off somebody else’s hand.

**T1** +5 Finish, +5 Power. **T2 · Sightline** Partner shot begun within 1.5 s of catching her live pass gets +8 to the shooting rating. **T3** **Skyline Feed lob speed 13 → 15 m/s.**

### RB · Skyline Feed — Creation · 29 (48, 0.8, 1, 1, 6, 3)

Carry, partner cutting inward at ≥1.5 m/s within 7 m of hoop. **AI** Lead a safe cut if the receiver can meet it for an oop or legal follow-up.

Immediate no-look lob at 13 m/s with ordinary lead and lob picks. On a wide-open catch within 2.25 m launch free ordinary dunk, else ordinary catch.

**Read** Frame both hands, head turns away and orchid ring marks the catch. **Answer** Jump across flight or deny the landing ring to force a catch.

### LB · Spotlight — Creation · 61 (100, 0.8, 1, 1, 10, 9)

Carry at d ≥ 8 m with partner within 6.5 m of the attacking rim and at least 6 m from Ish. **AI** Stay high as the roller cuts. Check the passing line for Dead Angle and the caller for tell pressure. Use the open glass from either half.

Guaranteed two for her partner, one assist for Ish. The no-look behind-the-back lob skips off the backboard at +0.78 s. Partner catches at +1.04 and slams in reverse at +1.38.

**Read** Look to the empty wing, carve an orchid loop behind the waist and let the glass finish the pass. **Answer** Deny the cutter before the call, jump the tell line with Dead Angle or poke Ish.

### Move · Skip — Creation · 6 (11, 0.9, 1, 1, 2, 2)

`Chest:Skip` · Ordinary pass over 5 m. **AI** Use across a grounded middle defender.

Throw bounce at 15 m/s using existing bounce pick windows.

**Read** Long wrist flick and broken skip trail, wide. **Answer** Trap the endpoint.

## 11 · Luana Ferraz / Offense · 98

The starter’s pistol is a change of control. She races the ball and laughs on the way back.

**T1** +5 Power, +5 Range. **T2 · Head Start** During first 4 s of team control, reduce her sprint drain by 50%. **T3** **Afterburn burst distance 3.5 → 4.2 m.**

### RB · Afterburn — Mobility · 31 (47, 0.9, 1, 1, 6, 5)

Carry with direction input within 4 s of team gain or in own half. **AI** Choose an open sideline with a safe stopping point before the next front.

Launch a low three-stride burst along locked input, up to 3.5 m in 0.42 s. Keep ordinary exposure. A drive bowls defenders aside and slows through contact. Teammates and boundaries still limit travel. No steering, second action, break roll or sprint drain during travel.

**Read** Track ankle height. Three green sole prints fire in sequence as the headband snaps taut. **Answer** Shade the lane early or poke an exposed runner at the endpoint.

### LB · Double Exposure — Tempo · 61

Double spin into a fadeaway, too far away to contest — guaranteed.

Carry 2.5–5.5 m from the rim with a rival within 2.5 m and room for the fade. Score two or three based on the shooter’s position at ShotRelease. Poke during the first spin or use Short Circuit or a qualifying Total Eclipse.

### Move · Long Stride — Mobility · 6 (10, 0.9, 1, 1, 2, 1)

`Crossover:LongStride` · Forward flick with rimward dot ≥0.6. **AI** Use on a clear diagonal to beat a trailing hip.

Cross 1.1 m along input, same timing.

**Read** Follow the long knee drive and paired stride marks. **Answer** Brake into her lane or poke a repeat.

## 12 · Tala Dizon / Offense · 97

She sketches crescents in the air and waits for the big defender to blink.

**T1** +5 Power, +5 Range. **T2 · Paper Wings** When a rival lands within 2 m after an empty jump, next shot started within 1.5 s gains +10 Finish. **T3** **Lantern Drop contest reduction 8 → 11 pp.**

### RB · Lantern Drop — Finish · 29 (44, 0.85, 1, 1, 5, 3)

Hold RB at d = 2.5–5 m. **AI** Float before help arrives when the rising path clears.

Timed stationary two using jumper math with Finish. Reduce contest by 8 pp. Ball rises for 0.4 s to 5 m above floor then falls for 0.35 s.

**Read** Tilt slightly, one raised knee and a lilac lantern at the apex. **Answer** Jump to meet early ascent, or hold hand high and stay ready for the board.

### LB · Lights Out — Finish · 62

A Shammgod that breaks her defender's ankles — then a monster dunk.

Carry 6–10 m from the rim. Target the nearest rival within 3 m and 60° of the rim direction at activation. After the 0.75 s tell, sell a Shammgod and force that defender to buckle at PullBack, including a human-controlled rival. Drive into a guaranteed two-point dunk. Answer during the tell with a timed poke, No Fly Zone, Short Circuit, Raptor Dive or Six Walls.

### Move · Paper Fake — Tempo · 6 (10, 0.9, 1, 1, 1, 2)

`Fake:PaperFake` · Tap shoot for fake. **AI** Use to bait a hand when a follow-up still fits.

Return to carry at +0.26 s from press. No shorter exposure.

**Read** Hold angle on a quick raised knee and paper flutter. **Answer** Keep feet down through the read.

## 13 · Defne Aksoy / Defense · 98

She files every jump shot. The next one comes with a correction in plum ink.

**T1** +5 Handle, +5 Finish. **T2 · Mirror Step** When nearest opposing carrier within 3 m reverses lateral velocity sign through nonzero samples, gain +10 Pace for 2 s. **T3** **Eclipse closeout step 1.1 → 1.4 m.**

### RB · Eclipse — Counter · 30 (45, 0.9, 1, 1, 6, 5)

Face a rival carrier within 4.5 m, including a tell or gather. **AI** Step into a likely pull-up with ≥ 0.18 s to spare. Save the LB for a legal stop.

Sweep along the locked bearing up to 1.1 m over 0.18 s, braking 0.8 m short of the target or at contact. Plant and auto-raise for 0.55 s. Contest facing jumpers, fades and floaters within 2.4 m at 29 pp total. Feet and bearing fixed, no jump until arm drops.

**Read** Pan with the long step. A plum fan snaps open at full extension. **Answer** Release early, fake then drive past the planted arm or pass across.

### LB · Total Eclipse — Counter · 62 (100, 0.85, 1, 1, 11, 12)

Face the shooter within 6 m on a committed blockable jumper, fade, bank or floater or an Orbital Three tell. Both require d ≥ 4 m at the real shooter or caller. **AI** Shade the long wrist from the high side. Commit on real gather or eligible tell before jumping.

Guaranteed block. Black out the shooting lane, dash past the release and pin the ball flat against the square. Defne resumes carrying at her feet.

**Read** A white corona closes on her raised hand. The spinning ball leaves a plum print against the glass. **Answer** Drive inside 4 m, turn her with a skip, hook instead or call from outside her reach.

### Move · Long Shadow — Zone · 6 (10, 0.9, 1, 1, 1, 2)

`HandUp:LongShadow` · Hand up while planted. **AI** Use when already square outside normal contest.

Contest to 2.05 m until plant drops.

**Read** Hold, rigid wrist casts a long tapered shadow. **Answer** Change angle or drive past her set feet.

## 14 · Nadège Pierre-Louis / Defense · 98

She narrates the chase from behind. The wings come out just as the runner looks safe.

**T1** +5 Range, +5 Handle. **T2 · Hunter’s Mark** While sprinting behind the carrier toward own rim, reduce sprint drain by 30%. **T3** **Talon Swoop leap 3 → 3.5 m.**

### RB · Talon Swoop — Mobility · 30 (48, 0.85, 1, 1, 6, 5)

Trail a rival within 5 m on a rimward drive or its committed attempt. **AI** Jump only when swept travel intersects a rising ball or dunk.

Standard jump sweeping up to 3 m along locked rimward line over 0.45 s. +0.4 m block reach. Replace landing lock with 0.55 s on miss.

**Read** Track from side, folded shoulders spread copper wing trails. **Answer** Pull up early, feed across or delay until the wings close.

### LB · Raptor Dive — Mobility · 62 (100, 0.85, 1, 1, 11, 12)

Trail the attacker by a positive distance along her rimward axis, within 12 m of her launch spot, on a committed blockable dunk or layup or a Double Take, Vanishing Act or Lights Out tell. **AI** Stay behind the break on the inside shoulder. Fire on the first eligible gather, dunk flight or sprint tell. Skip pull-ups.

Guaranteed chase-down block. Soar over the runner, clamp ball and dunk hand against the glass, peel the ball free and resume carrying at her own spot.

**Read** A long copper shadow overtakes the ball before the wings fold around the rim. **Answer** Brake to put her in front, pull up, hook or pass across the chase.

### Move · Rear Claw — Counter · 6 (12, 0.85, 1, 1, 2, 2)

`Jump:RearClaw` · Ordinary jump from behind a shooter. **AI** Use if a rear sweep reaches.

Trade +0.25 m block reach for +0.1 s landing recovery.

**Read** Track shoulder, short copper claw. **Answer** Go early or punish recovery.

## 15 · Saran Batbayar / Defense · 96

The deadpan wrestler knows a corner only needs two people. The gap she leaves is the gamble.

**T1** +5 Pace, +5 Finish. **T2 · Heavy Hedge** On first opposing dribble within 1 m per possession drain 15 turbo. **T3** **Hex Lock field duration 1.25 → 1.55 s.**

### RB · Hex Lock — Zone · 29 (43, 0.85, 1.1, 1, 6, 5)

Defend within 5 m of handler with partner within 3 m. **AI** Trap by sideline when partner contains and no free scoring outlet opens.

Outline fixed regular hex at handler, circumradius 1.65 m. After 0.4 s for 1.25 s reduce opposing carrier running cap inside by 25%.

**Read** Stay wide, palms clap, flat olive honeycomb lights underfoot. **Answer** Leave the outline, cross, pass or shoot. No solid walls.

### LB · Six Walls — Zone · 61 (100, 0.85, 1, 1, 12, 12)

Both defenders grounded, actionable, facing and within 2.5 m of the same ordinary dribbler for 0.25 s. The same timer runs through a Double Take, Vanishing Act or Lights Out tell. **AI** Herd toward a sideline. Close on the first lit sixth panel before the pass. Avoid sending help off an open outlet unless the pinch can arm first.

Guaranteed steal at Saran’s feet. Slam the six walls shut, rake the ball out and put the handler on the floor.

**Read** Count the panels with her fingertips. Two closing palms fold the cage into a single sharp line. **Answer** Pass, shoot or split the open side before the sixth panel lights. Separate either defender or break facing.

### Move · Wide Base — Zone · 6 (10, 0.9, 1, 1, 1, 2)

`Plant:WideBase` · Hold stance to plant. **AI** Slide to cover the corner before the drive arrives.

Plant in 0.18 s but stance slide cap becomes 1.05× base.

**Read** Hold, elbows tucked over square heel marks. **Answer** Force lateral recovery.

## 16 · Nour El-Sayed / Defense · 95

She points downcourt the instant possession turns. Her partner races the pass to the far rim.

**T1** +5 Finish, +5 Pace. **T2 · Second Wave** Once per possession recover 30 turbo if partner scores within 4 s of team gain. **T3** **Riptide Outlet catch grant 18 → 24 turbo.**

### RB · Riptide Outlet — Creation · 29 (44, 0.85, 1, 1, 5, 3)

Carry in own half within 3 s of team gain. **AI** Use immediately as the mandatory outlet if safe and the best available delivery.

Wind up 0.18 s, then chest at 23 m/s. Receiver gains 18 turbo on live catch. Wind-up preserves exposure.

**Read** Frame both ends, overhand wind-up paints a green wake along the preview. **Answer** Rotate into the preview, deny the catch or poke an exposed passer.

### LB · Pick Six — Creation · 60 (100, 0.8, 1, 1, 10, 10)

Carry in own half within 4 s of a live team defensive board, strip or interception. Partner must be ≥ 6 m ahead along the court. **AI** Read the leak immediately. Take the scoring outlet on the first safe decision if the tell beats pressure, Dead Angle and the clock.

Guaranteed two for the runner, one assist for Nour. Thread a flat full-court laser through two reaching hands. Catch in stride at +0.64 s, double-clutch slam at +1.24.

**Read** Pull the ball to the ear, snap the elbow through a narrow green wake and let the receiver tear it open. **Answer** Stay level with the runner before the call, press Nour, poke the tell or cut the projected line with Dead Angle.

### Move · Spiral — Creation · 6 (11, 0.9, 1, 1, 2, 2)

`Lob:Spiral` · Lob from own half. **AI** Use when it beats a middle defender and catch is reachable.

Speed 12 m/s with usual lob pick windows.

**Read** Frame lane, shoulder high, narrow corkscrew. **Answer** Jump through the arc or shade receiver.

## Four showcase Ultimates · gameplay and shot list

**Timing convention.** Tell and flight markers use live seconds. Camera and audio slow beats below use wall seconds at the stated simulation rate, then return to normal. No extra slow on top of the base signature flash. Keep the elevated sideline, rings, full poke radius, clocks and nearby help readable until the window is closed. Use only reversible lens moves before commitment resolves. A strip cuts straight to live pursuit with a short electrical snap. Discard all queued camera cuts, throw props and break events. No banner carries gameplay information.

### Val · Circuit Breaker

* At press she circles a fist above her head. A twin cable joins her throwing hand, the partner and hoop. A rising generator whine and the partner’s answering clap identify the play even off camera. The open palm flashes over the common contact window. Do not take the ball from her during this beat.
* At successful release count the dunk as launched. Switch to a wide, low sideline tracking shot with a strong horizontal pan. Val flings the single ball backwards to her partner while taking off. Use a high, speed-stretched cinematic relay from anywhere, including under the rim. At flight +0.22 s the partner plants visually, leans back and whips a two-arm overhead lob, with a boot spark and a bass drum crack. Blend on the actual partner at her current location, even in recovery, using an upper-body overlay. No input, legal pass check, teleport, added catch, forced feet or recovery reset. After the throw allow normal movement. Neither AI nor human can veto it.
* Drive Val’s root continuously from launch to rim in 1.48 s. Peak root lift 4.6 m at +0.94 s. At catch cut parallel to the ball at her outstretched hand, drop to 0.22× for 0.28 real s, mute the crowd except a ratchet click. A windmill becomes a 360° tomahawk turn. Spiral cable coils around her arm, speed snaps back with a turbine shriek. Track the last diagonal into the shared break. Let the support sink and shake before the ring comes off.
* Shooter and scorer are Val. The relay is staging, never a pass, turnover, extra touch, pocket of immunity for the partner or a free assist. Preserve a real eligible prior assist and its original timer. Award no perfect for either slam.

### Sina · Landslide

* **Existing Corner Pocket performance.** Retarget the complete take to Sina. Keep the pluck, lateral hang, handedness, landing and timing intact. Tint the white marks garnet with gold edges. Sina calls “Coming down!” on the hang. The shared basket impact and full fall set follow unchanged.

* Carve the hoop into a rectangle with her left thumb and index finger. Fold into a still, narrow crouch. A metronome gives way to a single intake of breath. Four thin chalk corners close around her feet. The exposed palm stays visible.
* On launch tilt vertically from floor level, leaving a straight garnet pencil line. At flight +0.52 s she has gained 7.5 m root height directly above takeoff. Keep that height to +1.05 s while traversing to directly over the hoop. Cut to a true overhead view centred on the rim as the floor shrinks. From +0.78 s run 0.18× for 0.35 real s. Her legs tuck perfectly square, the left arm cocks like a piston. Kill arena sound except a tiny metal ping.
* Drop vertically through the crosshair, lock the elbow and drive down left-handed at flight +1.55 s. Cut to a low baseline lens on impact. A compressed air crack, a square burst of gold scoring lines and a downward cone of dust distinguish her slam. She lands on one knee, already looking at the inbound. No jumper, rating check or arc bonus.

### Common monster impact and restart

* Interpolate the cinematic waypoints continuously with eased vertical segments and swept horizontal motion. End at normal dunk contact height. After release ordinary players can run out. No late blocks, possession changes or physical collisions with the airborne scorer. Show the real 2.5 m danger circle around the attacked rim from press through impact, including a floor inset when out of frame. At the horn complete the timely launch and score first.
* At contact award two once. Sample all **other** athletes by floor-centre distance ≤ radius before formations, including the passer, friendly or rival, even mid-jump. Scorer hangs above the blast. Everyone in range falls where they are, without horizontal displacement. Cancel actions and pending inputs, no stumble, steal, foul, meter, extra turnover or second knockdown. The hit is not a shove. No depth test against glass props.
* Use a single unscaled dead-ball presentation clock. At +0 the net whips, support drops 0.45 m, rig shudders, camera jolts once, metal shears and glass bursts. At +0.12 s fracture the backboard, detach the bent ring and net, scatter bright safety-glass chunks and sparks. A radial dust front crosses the warning ring. Ring clang, glass rain and a low crowd roar. By +0.45 s broken rim and shards lie visibly on the floor. Debris is cosmetic, never collides with players or ball. Hold the wreck until +0.9 s, sweep it away, then lower a spare hoop on yellow rails. Ratchet, lock clunk and ready light at +1.65 s. Restore intact anchors, collision, scoring plane and net before inbound. No extra live time or score sensor while broken.
* **Knockdown has real control cost.** Fall and hold through crew +0.75 s, then serve 1.2 s of get-up lock. Advance at wall rate during the remaining repair, leaving 0.30 s at defaults. No action, input buffering, contest, automatic pick, movement or body-block until upright. Keep lock across the new possession ID and dead-ball formation. If either conceding player is down, wait the remaining get-up time for the receiving pair before starting the normal protected inbound. Advance every fallen player together during that wait. This covers both down without reassigning the throw. During the standard 1 s inbound freeze residual locks like all statuses. Thus if only the scorer’s teammate fell she misses the first 0.30 live s of defense. Keep her down in formation, select the nearest actionable teammate and ignore switch-to-downed requests until upright. Affected receivers can never lose the ball while incapacitated.
* If play continues award the conceding side the next ID once at score, clear outgoing marks, settle the prior ID’s awards and discharge only the conceding team’s active Rail and refresh RB once. Hold shot clock and match clock throughout repair, any stand-up wait and inbound. No repeated awards on catch. Game over skips inbound. At a tying horn restore an intact court and clear remaining falls before unique sudden-death setup. Pool a spare per basket and reset on rematch. Reduced-motion mode keeps wide framing, ring and sound markers with identical simulation and lock timing.

### Amara · No Fly Zone

* When ready, light a buttressed arc at her own rim. Both palms spread only when a target is legal. A low organ chord splits as she clamps the attempt. Charge and possession resolve at acceptance. Freeze gameplay for 0.95 wall s, use presentation-only doubles, suppress all inputs and preserve the real ball at her feet until resume.
* Start at the attacker’s shoulder with a tracer following the stolen attempt. On an unlaunched tell show a hollow imagined arc breaking away from the exposed ball. Cut below the backboard at +0.18 s. Amara rises 4.9 m, arms like a roof. At +0.36 s stretch the catch animation at 0.15× for 0.26 wall s. Fingers close on the ball as a luminous ceiling fractures. Drop audio to a glove pop. Return wide on the two-foot landing with a sub-bass impact and concentric floor chalk. Resume on her actual spot, holding the only ball. No rebound or hoop damage.

### Mina · Short Circuit

* When ready draw a short fan at her shoes. Its teeth light only with legal facing, distance and target. She coils low, snaps her wrist and vanishes on a zipper sound. Change possession at acceptance, then freeze gameplay for 0.8 wall s with the same input rule.
* Whip parallel to the floor past split cyan and white speed lines. At +0.16 s frame her fingers curling round the ball, even on a rising tracer. At +0.24 s play the snatch at 0.12× for 0.22 wall s. A torn afterimage of the handler buckles ankle-first as Mina leans almost flat. Dry sneaker squeal, a cable snap and sudden stereo rush. Pull to sideline past a zigzag afterburn burst, reveal her grinning over the ball in a runner’s start at her actual spot. No actual fall, free travel or second action lock.

Both stop cameras use a single frozen tableau. Wrap the actual ownership change and camera as one transaction before new live input. Hide the live mesh ball while its proxy is visible. No second simulation ball, elapsed live time, meter tick, collision or camera chain. Skip to normal play immediately in reduced-motion presentation while retaining the same frozen duration.

## Twelve new Ultimates · shot list

**Stage the read first.** Use the four-showcase timing convention above. Keep a visible hand and the whole contest during every scoring tell. A stop on an unlaunched tell uses an imagined ball trail from the exposed hand. All post-launch beats below are live seconds, with slow lengths in wall seconds. Each stop instead runs its entire cut in frozen wall time with local animation retiming. Hold the last pose only until the stated return. Preserve clocks, input gates and outcomes in reduced motion. Keep a wide shot, print the silhouette on the floor and play the same audio markers.

Each entry names the **new VFX**. Only Val and Sina use the breakable basket. **Fall + get-up** means the shared full-body set and real lock. All other reactions are doubles with no control cost. The [handoff](ABILITY_MIGRATION.md) lists rig and clip needs.

### Camille · Orbital Three

* **Tell.** Give the left-hand salute and sight the hoop between two fingers. Trace a chalk arc behind her heels if inside. Click three metronome ticks while holding the sideline, the exposed palm and all nearby hands in frame. She stays on the catch spot until the whole tell survives.
* **Step-back.** At +0.75 from press commit all three points for horn and counter purposes. On or beyond the 6 m arc jump from the spot. Inside it, skim backwards to exactly 6 m over 0.30 live s before jumping. Project away from the hoop along the radial line. If outside the court use the nearest in-bounds point on the arc, ties toward midcourt then her left. Directly under the hoop use the midcourt direction. A luminous heel line connects the two spots. The drift is locked staging, with no second press, cost or strip.
* **Jump.** Count the following live times from takeoff. Tilt straight up beside a white pencil line. Reach 7.5 m root lift at +0.52, stay directly above the takeoff spot through +1.05. The knees tuck square. Set the ball above the left eyebrow, guide hand opening. At +0.78 run 0.18× for 0.35 wall s, cut level with her shooting eye and kill the crowd. At +0.82 snap the left wrist through a chalk crosshair. Hold the gooseneck against the tiny floor below. Track a burning white streak down from the apex. She lands on both feet at the launch spot as the ball arrives at +1.55.
* **New VFX · intact hoop.** Cut behind the glass for a clean swish. Light the cords from top to bottom, ring the rim like a bell and send one white pressure wave over the paint with a bass kick. Sample only rival floor centres within 2.5 m at score. During a 0.32 wall s scoring insert they rock back with arms windmilling and recover on their feet. Return wide on her raised three fingers. No real displacement, knockdown, get-up, guard, damage or repair. The net cools before the normal inbound.

### Dani · Double Take

* **Tell.** Keep Dani and the nearby defenders in frame for 0.75 s.
* **Flight.** Raise the ball at FakeStart. At FakePeak every grounded rival within 3 m takes a full block jump, including humans and tired defenders. Charge normal turbo and Heavy Legs. Turn through HalfSpinStart and HalfSpinEnd, planting at PivotPlant and stepping through at StepThrough. Choose an eligible A/B/C bridge at activation. Scale only the selected bridge’s forward displacement from StepThrough to BridgeEnd. B can step back at short range. Preserve the opening and power dunk. Score two and break the hoop at RimContact. Airborne defenders cannot trigger a poster.

### Shared reach and miss

After the tell, each unoccupied defender within 1.5 m of a reachable ball can make one missed swipe per scoring Ultimate. Use the defender’s near hand and the DefReach_Miss timing. Vanishing Act aligns the reach with the middle of the spin. A paired jump, ankle-breaker, fade reaction, poster or knockdown takes priority. A missed swipe cannot steal, topple the defender or fire ANKLES!

### Ji-Yeon · Vanishing Act

* **Tell.** Show pressure for 0.75 s.
* **Flight.** Follow PivotPlant, SpinStart and SpinEnd into Takeoff. Track the ball through Apex. Score two and break the hoop at RimContact. Continue through RimHangEnd and Land. Use authored rotation without smoke or glitter.

### Soraia · Dead Angle

* **Ready.** Draw a notched ruler to the nearest point of the pass lane. The teeth touch when she faces a legal segment. Cross two fingers in front of her eyes to a taut string harmonic.
* **Stop · 1.05 wall s.** Look down the pass from the receiver’s hands. At +0.18 whip sideways across the entire court. Her shoulder disappears through one slash and emerges at the ball. At +0.31 play 0.14× for 0.26 s. Freeze her gaze on the old passer as the fingers close in a one-hand hook. A sharp snip cuts all ambience. At +0.66 unwind at the waist into a blind wrist outlet. Pan back through the slit to the partner catching chest-high on the stereo snap. Return wide on the new carrier.
* **New VFX.** Split seam, stitched afterimage and reversed thread. Keep the partner’s real location visible through the gap.

### Freya · Iron Gate

* **Ready.** Two heavy brackets slide under planted heels. Lock the last tooth only on a valid shot or tell. Stand tall with a squared chin and the blocking palm raised like a stop sign. Two bolt clicks precede the strike.
* **Stop · 1.10 wall s.** Start on the shooter’s sightline. At +0.20 cut to a floor-level profile of an immovable palm. At +0.32 play 0.12× for 0.25 s. Compress the ball and fracture its speed trail in dead silence. At +0.62 swing from the shoulder, blast the shooter onto her back and follow the ball into a sea of hands. A vault slam, bass wave and surprised crowd answer. Pull back to Freya catching the court return against her hip without taking a step.
* **New VFX · Fall + get-up.** Fractured velocity streaks, a single air ring and seat flash. The wave hits the shooter alone. The crowd ball vanishes before the return appears.

### Ish · Spotlight

* **Tell.** Offer the empty wing a two-finger signal. Twist the head farther that way as the ball sinks to the opposite hip. Frame both hands and the true receiver line. A muted rim tap from the receiver answers a finger whistle.
* **Flight.** Circle behind her back at release so the wrist fills frame. The ball loops behind the hips and sails above the entire defense. Keep Ish looking the wrong way in the foreground. At +0.75 switch to 0.18× for 0.26 wall s. Glass at +0.78 folds the arc back into the court like a hinge. A harp slide reverses on the thunk. Rack focus to the partner at 3.6 m lift, catching behind the head at +1.04 and folding into a two-hand reverse slam at +1.38. End on Ish with her palm still out for the high five.
* **New VFX.** An orchid loop draws the whole pass in one stroke. Illuminate the impossible bank angle, then erase the line from the glass back to her fingertips. Use a deep net pop with no fracture sound.

### Luana · Double Exposure

The tell overlaps the first spin. At ReactionStart the rival selected on activation steps the wrong way. Play both athletes from their starting axes. Release at ShotRelease and finish the fade through Ready.

### Tala · Lights Out

Begin the Shammgod after the tell. Start the follow step at FollowPush, join the ankle-breaker at the profile’s defender start frame and force the break on WrongPlant at F35. The hand comes down at F46. Preserve the captured steps through F43. Ease the remaining distance correction into the drive and bridge. Pick an eligible power dunk once, then score and break the hoop at its rim contact.

### Defne · Total Eclipse

* **Ready.** Raise a flat hand between the shooter and the light. A plum arc closes into a white corona only at legal distance, angle and shot type. Narrow the eyes as the arena hum filters away.
* **Stop · 1.00 wall s.** Start just over the shooter’s wrist. At +0.16 dim the stands and follow a silhouette racing across the lens. At +0.35 play 0.15× for 0.24 s. Catch up to the spinning ball in profile as Defne’s splayed fingers overtake it. At +0.55 punch the ball dead against the painted square with a rubber slap and an abrupt vacuum sound. Hold the imprint as her palm curls around the ball. Restore light on the peel and cut wide to her tight two-arm cradle.
* **New VFX.** Travelling shadow, ring of light and ball-seam print on intact glass. Keep the shooter upright. Her raised follow-through is still empty when the light returns.

### Nadège · Raptor Dive

* **Ready.** Fold shoulders low behind the runner. A copper chevron on the floor points along the chase axis, its wings opening only on a valid finish. Cue a descending whistle.
* **Stop · 1.18 wall s.** Start tight on the dunk hand. At +0.20 widen to reveal a leap from as far back as halfway. Track a 5.2 m climb, elbows tucked, trailing legs kicking out as the shadow overtakes the runner. At +0.52 use 0.16× for 0.30 s. Open both arms, dive over the shoulder and sandwich the ball against the glass at +0.76. Cut behind the board for the talon scrape and bass hit. Peel away with the ball under one wing. End back on her true spot.
* **New VFX.** Wing shadow, copper feather wake and three claw streaks across intact glass. Let the attacker’s hand slide harmlessly clear on impact. No fall.

### Saran · Six Walls

* **Ready.** Count six hollow panels around the dribble during the quarter-second pinch. Light them in sequence with wooden ticks. Any broken condition opens the ring immediately. On the last tick both defenders lower their weight and show palms.
* **Stop · 1.04 wall s.** From overhead drop into the cage at +0.15. At +0.29 stretch to 0.15× for 0.26 s. The partner takes the high exit, Saran rakes under the bounce with one hand and slams the other palm shut at +0.59. Cut outside on a six-part metal crash. The handler drops seated, still reaching for a bounce that never comes. Saran steps out of the silhouette holding the ball at one hip. A lone dribble breaks the silence.
* **New VFX · Fall + get-up.** Folding honeycomb panels, pressure seam and a hexagonal dust print. No wall collider, partner displacement or second steal.

### Nour · Pick Six

* **Tell.** Lift the ball to the ear and sight along the off arm. A thin line splits the court toward the runner. Two short cadence calls and a shoulder wind-up precede the snap.
* **Flight.** Cut to a long lens directly behind the release. At +0.29 play 0.14× for 0.28 wall s as the low spiral threads two reaching fingertips a ball-width apart. Their sleeves whip back on the sonic crack. Catch up to the runner’s open hands at +0.64 without cutting away from the ball. Rise alongside a 3.4 m leap. Tuck to the waist, double-clutch and punch down facing forward at +1.24. Cut back to Nour’s throwing arm still pointing through the basket as the crowd answers the cadence.
* **New VFX.** Compressed green wake, split pressure cones and a bright seam travelling down the net. Stage the two near-misses on doubles. Keep the receiver running through the catch.
