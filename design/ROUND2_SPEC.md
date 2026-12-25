# Round 2 / Quick Match work order

Build in priority order. [GDD](GDD.md) governs shared rules, [roster](characters.json) supplies per-athlete values and [move cards](CHARACTERS.md) describe counters. Use live seconds except presentation beats. Current [round 3 rules](ROUND3_BASICS_SPEC.md) supersede this historical work order. Verify each round with one scripted 1-minute match using `-autotest -matchlength=60`. Allow at most a handful of unit tests.

## P0 / Close the possession and contact loopholes

- [ ] **Tables.** Update FAthleteRow and the HoopsAssets import before regenerating DT_Roster. Remove SignatureCooldown, add int32 SignatureUsesPerPossession, UltimateCost and UltimatePoints, float UltimateRadiusM, UltimateTellS and UltimateFlightS, FString UltimateName, UltimateTrigger, UltimateEffect and UltimateCounterplay. Radius is the outer distance in the trigger, including perpendicular distance for Soraia. Bind secondary conditions by Id. Retire DT_Rules.Skywire in favor of Val's 7 m row. Remove steal odds and AI ReachOdds. Put shared tuning in QuickMatch. Keep the default four and allow injected test lineups for all eight.
- [ ] **Live gate.** Route bot and human actions through one validator. Drop edges until live time advances, including the 1 s inbound. Reset pending actions on restart.
- [ ] **Possession ID.** Centralize Gain, Restart and overtime. Record last used ID per athlete. Reject repeats even after 10 s, deduct 30 once on start.
- [ ] **Body sweep.** Use the GDD 0.80 m gap and 60 degree facing cone. Sweep normal drives and grounded skill movement before launching. Drop plant on movement above 0.5 m/s, action or loss of facing.
- [ ] **Poke.** Replace RNG with a fresh X/Space press and one sample at +0.12 s. No passive strips. Lock retries, jumps, passive intercepts, plants and special cancels during reach and 0.90 s miss recovery. Keep recovery attached through switches.
- [ ] **Dunk.** Share one eligibility query with HUD and bots. Require actionable carry, positive input dot toward hoop, turbo modifier and 20 fuel within 5.5 m. Skywire uses R/RB instead and costs 30 total.

## P1 / Personal resources and eight kits

- [ ] **Ledger.** Clamp 0-100. Award the GDD event deltas once per category per outgoing ID before the shared +5. No baseline on tip or overtime setup.
- [ ] **Ultimate resolver.** Fresh LB/T, 100 required. Evaluate position at commitment, keep the 0.75 s tell visible with a shrinking floor disc. Defense resolves instantly. Follow GDD priority. An ordinary timed poke landing 0.30–0.55 s into the tell strips without refund. Needle Rush cannot interrupt.
- [ ] **Third Rail.** Preserve 3 makes, pin fuel to 100 and apply +25 Finish/Range before shot math.

### P1 / Athlete moves

Each row requires both moves. Rejected starts preserve resources. Use the GDD shot math for regular jumpers.

- [ ] **Val.** Skywire at 7 m shows landing cue for final 0.45 s.
- [ ] **Camille.** Left Margin at 6.5 m, catch +0.60 s steps left 1.2 m at 10 m/s before timing begins.
- [ ] **Dani.** Glass Comet at 9 m leaves 12 points of deep penalty.
- [ ] **Ji-Yeon.** False Exit fakes 0.15 s then crosses 1.8 m in 0.30 s unless blocked.
- [ ] **Amara.** Roofline at 3 m adds 0.6 m reach only for the jump.
- [ ] **Mina.** Needle Rush from 2.5 m warns 0.20 s then travels up to 1.4 m in 0.15 s. Check facing and 1.3 m on arrival.
- [ ] **Soraia.** Cut Thread slides 1.6 m in 0.25 s through an airborne pass lane, recovers 0.40 s on miss.
- [ ] **Freya.** Clear Deck within 3 m of either hoop extends personal rebound eligibility to 1.5 m for this shot and allows an immediate jump.

## P1 / Read the play before pressing

- [ ] **Team and ownership.** Match coral stripe and circular floors against teal panels and square floors. Keep personal accents. White ring = selected, gold diamond = carrier only, follow free ball with hollow gold reticle. Stack labels with 6 px clearance at 720p, hide lower-priority names and crossing lines before covering ball, meter or control cues. Label all 4 turbo and Ultimate bars, show ready/spent skill and role.
- [ ] **Local cue.** Beside controlled carrier show distance over 5.5 m, NEED 20 below cost in range, DRIVE for wrong heading, otherwise DUNK with both buttons. Light when modifier held. Separate Skywire ready icon to 7 m. Put shot rings above shoulder.
- [ ] **Camera.** Start at 39 degrees horizontal FOV versus 47, 18 m back and 14 m up. Track 60% carrier / 40% target rim in frontcourt, follow ball on breaks. Smooth over 0.20 s, widen to fit ball, controlled athlete, shooter apex and entire target board. Use edge arrows for distant players.
- [ ] **AI.** Target opposite wing 4 m wide. When drive enters 5.5 m and weak-side mark helps within 1.75 m of carrier, cut to far block 2 m from hoop for 1.2 s then reset. On release send partner to projected rebound if within 8 m, otherwise advance to outlet 5 m from rim. Help inside 3 m for at most 1.2 s.
- [ ] **AI defense and spending.** React to exposed ball after 0.15 s only if contact will fit. On miss retreat goal-side for 0.60 s after recovery before another attempt. Team waits 2 s between poke/Rush starts. Rival bots answer a legal tell after 0.45 s, otherwise stop an ordinary attempt after 0.45 s if still legal. Spend offensively when no defender is within 1.2 m and both clocks allow the tell (ignore untimed game clock). Human partner saves meter.

## P2 / Animation and impact, required for review

- [ ] **3D Artist / dunks.** Compress knees and load ball low for first 0.12 s of committed motion, trail legs to 0.55 s, extend arm fully by 0.80 s, snap wrist at 0.90 s, absorb landing for 0.20 s. Skywire adds deep single-leg coil and overhead windmill. **Code fallback** key torso pitch, squash, limb angles and hand socket on existing flight. Landing is cosmetic.
- [ ] **3D Artist / signatures and contact.** Left Margin plants right foot, leans left and holds left wrist down 0.30 s. Roofline goes straight up with parallel palms. Rush drops shoulder and scissors legs. Comet arches back, False Exit sells opposite hip, Cut Thread lunges sideways, Clear Deck sets a wide brace. Brace wide on plant, throw shoulders back on stumble, overreach on whiff. **Code fallback** rotate rigid limbs and torso, offset hips, attach directional streaks for 0.20 s.
- [ ] **3D Artist / Ultimates.** Key the eight roster poses, freeze the strongest silhouette during impact. **Code fallback** pose limbs procedurally, draw role-colored arc or catch afterimage for 0.30 s. Keep real possession authoritative.
- [ ] **Effects.** Apply GDD signature hit-stop, punch, flash and name pop once per valid start. Give Ultimates the same beat at release or defensive catch. Show 3 overhead Rail ticks, persistent electric outline even at rest and 0.25 s moving trail.
