# Opening roster

Eight adult professionals. At tier 0 each regular skill costs 30 turbo once per possession. Third Rail waives the cost only. Each passive unlocks at tier 2. All distances are court metres. Left and right for moves are relative to facing the attacking rim.

| Athlete | Role | Pace | Handle | Finish | Range | Guard | Power |
|---|---|---:|---:|---:|---:|---:|---:|
| Valerie "Val" Kovacs | Offense | 78 | 55 | 90 | 44 | 35 | 58 |
| Camille Laurent | Offense | 54 | 74 | 48 | 90 | 54 | 40 |
| Daniela "Dani" Reyes | Offense | 66 | 78 | 52 | 85 | 42 | 37 |
| Ji-Yeon Park | Offense | 82 | 90 | 64 | 57 | 36 | 31 |
| Amara Okafor | Defense | 40 | 38 | 70 | 34 | 90 | 88 |
| Mina Takahashi | Defense | 90 | 68 | 45 | 41 | 82 | 34 |
| Soraia Vance | Defense | 73 | 63 | 39 | 59 | 84 | 42 |
| Freya Lindqvist | Defense | 46 | 45 | 75 | 36 | 68 | 90 |

## Move rules (changed in round 3)

Each athlete replaces one base move at tier 0. See the [replacement table](ROUND3_BASICS_SPEC.md#character-contract) for effects. A facing poke within 1.30 m landing 0.30-0.55 s into the Ultimate tell strips the ball.

RB/R spends a signature on commitment. Both sides refresh on a new team possession, including a defensive board, never a pass or offensive board. LB/T spends 100 personal meter. Use the [GDD](GDD.md) for live gates, awards and priority. Offense locks in place for 0.75 s before release. Any eligible Defense Ultimate can take the ball during that tell. Distances use floor centres. All defensive triggers require a rival attempt and include the shared Ultimate tell, even before a dunk leaves the floor.

For new rows keep the [role and budget checks](GDD.md), one situational signature, one tier-2 passive and one role Ultimate. Give the Ultimate a unique pose, measured entry condition and counter that works at tier 0. No tier improves an Ultimate.

## Valerie "Val" Kovacs / Offense

**Replacement**  Lob -> AlleyOop

`val_kovacs` / A high-voltage ace who wants the ball when the clock turns red.

**How to play**  Attack a cleared lane early or save turbo for a long takeoff against a late rotation.

**Skywire**  Signature while driving toward the rim within 7 m. Launch a blockable 0.90 s dunk for the signature cost alone. Mark the landing circle for the last 0.45 s.

**Circuit Breaker** (Ultimate)  Drive toward the rim within 6 m. Vault into a two-hand reverse dunk for 2 over 0.90 s. **Counter**  Deny the drive before commitment or land a poke 0.30–0.55 s into the tell.

**Live Wire** (Passive, tier 2)  At 4 s or less on the shot clock, gain 12 Finish for this attempt.

| Tier | Change |
|---|---|
| 1 | +5 Power, +5 Handle. |
| 2 | Unlock Live Wire. |
| 3 | Increase Skywire takeoff radius to 7.5 m. |

## Camille Laurent / Offense

**Replacement**  Crossover -> StepBack

`camille_laurent` / A cool left-handed tactician who measures the court in passing angles.

**How to play**  Relocate to the left wing and call for the ball as the defense collapses.

**Left Margin**  Hold Signature within 0.6 s of a catch outside the arc, release to shoot. Step 1.2 m to her left before a timed jumper. The step stops at bodies or the boundary. Timing starts after the step.

**Corner Pocket** (Ultimate)  Catch and activate within 0.8 s at over 6 and up to 8 m from the rim. Freeze in a left-handed salute, then fire a flat three over 0.65 s. **Counter**  Deny the catch or land a poke 0.30–0.55 s into the tell.

**Set Square** (Passive, tier 2)  Plant for 0.5 s without moving before starting a jumper to widen its perfect window by 25 ms on each side.

| Tier | Change |
|---|---|
| 1 | +5 Pace, +5 Guard. |
| 2 | Unlock Set Square. |
| 3 | Extend Left Margin step to 1.7 m. |

## Daniela "Dani" Reyes / Offense

**Replacement**  Jumper -> Bank

`dani_reyes` / A mischievous trick shooter who grins before attempting the improbable.

**How to play**  Stretch coverage beyond the arc and punish a defender who turns away after a miss.

**Glass Comet**  Hold Signature at 7 to 9 m from the rim, release to shoot. Shoot a high bank three. Ignore the first 2 m of deep distance penalty. Normal timing, contests and blocks apply.

**Double Take** (Ultimate)  Carry 2.5–7 m from the rim with a rival within 2.5 m. Pump fake so convincing every nearby defender jumps — she spins under for a monster dunk. **Counter**  Poke 0.30–0.55 s into the tell or answer with No Fly Zone, Iron Gate, Raptor Dive, Six Walls or Short Circuit. Stay outside 3 m or be airborne at FakePeak to avoid the jump.

**Second Laugh** (Passive, tier 2)  Gain 10 Range for a jumper started within 2 s of a team offensive rebound.

| Tier | Change |
|---|---|
| 1 | +5 Handle, +5 Finish. |
| 2 | Unlock Second Laugh. |
| 3 | Ignore up to 3 m of deep penalty on Glass Comet. |

## Ji-Yeon Park / Offense

**Replacement**  Crossover -> Spin

`ji_yeon_park` / An unpredictable showstopper who lives for the moment a defender bites on a feint.

**How to play**  Bait a reach, cross into space and read the help defender for a finish or kick-out.

**False Exit**  Signature plus lateral movement while dribbling. Fake opposite for 0.15 s then cross 1.8 m toward the input in 0.30 s. Bodies stop the dash. Expose the ball during the cross only.

**Vanishing Act** (Ultimate)  Carry within 2.6–3.6 m of the rim with both rivals within 5.5 m. Under close pressure: a pivot spin into a guaranteed dunk. **Counter**  Poke 0.30–0.55 s into the tell or answer with No Fly Zone, Iron Gate, Raptor Dive, Six Walls or Short Circuit.

**Curtain Call** (Passive, tier 2)  Chains dribble moves back-to-back; pokes can't touch her mid-chain.

| Tier | Change |
|---|---|
| 1 | +5 Range, +5 Finish. |
| 2 | Unlock Curtain Call. |
| 3 | Extend False Exit dash to 2.3 m. |

## Amara Okafor / Defense

**Replacement**  Plant -> Charge

`amara_okafor` / A calm, immovable presence who lets challengers come to her.

**How to play**  Stay between the driver and the hoop and commit only when the ball rises.

**Roofline**  Signature on defense within 3 m of own rim. Jump straight up for a block with 0.6 m extra reach for this jump. Normal jump timing and landing recovery apply.

**No Fly Zone** (Ultimate)  Stand within 3 m of own rim against a rim finish or a jumper inside 3.5 m. Spread both arms and pull the ball down into her stance. **Counter**  Shoot outside the paint or pull her away from the rim.

**Bedrock** (Passive, tier 2)  After standing still for 0.4 s, increase the seal bonus by 60% until moving or jumping.

| Tier | Change |
|---|---|
| 1 | +5 Pace, +5 Finish. |
| 2 | Unlock Bedrock. |
| 3 | Raise Roofline bonus reach to 0.9 m. |

## Mina Takahashi / Defense

**Replacement**  Poke -> Swipe

`mina_takahashi` / A fearless sparkplug who takes every dribble as a personal challenge.

**How to play**  Pressure the ball, force a change of direction and turn a clean strip into a break.

**Needle Rush**  Signature facing the opposing handler within 2.5 m. Telegraph for 0.20 s then lunge up to 1.4 m over 0.15 s. Face and strip the original dribbler within 1.3 m on arrival even without exposure. A pass, shot commitment, Ultimate tell or escape beats it. Miss recovery is 0.90 s.

**Short Circuit** (Ultimate)  Face the shooter within 2.5 m. Dash low, swipe upward and secure the ball at her feet. **Counter**  Pass across court or create more than 2.5 m of space.

**Quick Fuse** (Passive, tier 2)  On personally stealing a dribble, gain 20 turbo once per defensive possession.

| Tier | Change |
|---|---|
| 1 | +5 Guard, +5 Handle. |
| 2 | Unlock Quick Fuse. |
| 3 | Extend Needle Rush lunge to 1.9 m. |

## Soraia Vance / Defense

**Replacement**  Chest -> Bounce

`soraia_vance` / A patient analyst who sees the next three passes before the first leaves the hand.

**How to play**  Shade the outlet lane and step into the pass while your partner contains the drive.

**Cut Thread**  Signature plus direction on defense while a pass is airborne. Slide up to 1.6 m in the chosen direction over 0.25 s with the normal interception radius active. Recover for 0.4 s on a miss.

**Dead Angle** (Ultimate)  Stand within 1.5 m of the segment from launch to rim, projection in the middle 60% inclusive. Scissor across the line and snatch the shot one-handed. **Counter**  Change the angle with a skip pass or shoot from directly under the rim.

**First Read** (Passive, tier 2)  For 2 s after personally intercepting a pass, her next pass travels 35% faster.

| Tier | Change |
|---|---|
| 1 | +5 Pace, +5 Range. |
| 2 | Unlock First Read. |
| 3 | Extend Cut Thread slide to 2.1 m. |

## Freya Lindqvist / Defense

**Replacement**  Seal -> Anchor

`freya_lindqvist` / A veteran captain who organizes the paint with a glance and a shoulder.

**How to play**  Claim inside position before the shot lands, then choose a putback or an outlet.

**Clear Deck**  Signature during a live shot before rim contact within 3 m of either rim. Extend personal rebound eligibility to 1.5 m from the target for this shot. Freya can jump immediately.

**Iron Gate** (Ultimate)  Be planted within 4 m of the shooter, facing them. Brace wide, hammer the attempt down and collect it at her feet. **Counter**  Force a rotation and shoot before she replants.

**Captain's Share** (Passive, tier 2)  On securing a rebound, restore 15 turbo to her partner once per possession.

| Tier | Change |
|---|---|
| 1 | +5 Guard, +5 Finish. |
| 2 | Unlock Captain's Share. |
| 3 | Increase Clear Deck radius to 2 m. |

## Expansion art update · Nour El-Sayed (#13)

Nour wears a cropped black-and-white panda warmup with a green-trimmed hood, round ears, paired eye patches and a short dark fringe. Her Aegis badge sits above the 13. Paw prints mark the sleeves, and a white pom tail clips to her shorts. Bamboo-green trim, court sneakers and a left-arm play card complete the kit. The [kit roster](../ArtSource/Characters/_Kit/docs/ROSTER_ASSEMBLY.md) lists the parts. Her 177 cm Guard base and v3c face are unchanged.
