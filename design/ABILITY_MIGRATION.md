# Ability V2.1 · handoff after round 5

**Scope.** This is an opt-in design proposal. Keep the round 5 build, live [roster](characters.json), animation files, [AI tuning](AI_TUNING.json) and [basketball rules](ROUND3_BASICS_SPEC.md) untouched. Use [cards](ABILITIES_V2.md), [framework](ABILITY_DESIGN_FRAMEWORK.md) and [matchup checks](ABILITY_BALANCE.md) together. The expansion brief (studio reference `../Inbox/characters/chars_09_16/CHARACTERS_09-16.md`) predates the current contact rule. Retain identities and visual motifs only where compatible.

## Programmer

1. **Load separately.** Import [ABILITIES_V2.json](../examples/roster/players.json) into a versioned flat table keyed by Name = Id. Reuse the existing eight IDs. Add eight rows, two role pools of eight, choose one from each, and expose 64 test duos. Do not randomize the existing verification lineup or switch the draft without the expanded roster assets. Validate unique IDs, stat lines, 360 total, bounds, role minimums, one legal replacement, costs, tells, primary IDs, upgrade and budget on import. New ratings remain subject to the same clamps.
2. **Fields.** Signature is RB, Skill is the tier-two passive, Move describes ReplacesMove, Ultimate is LB. Dispatch by Id, UltimatePrimary and replacement token. Human text is display copy. Use the union of flat fields with optional unused fields defaulted to zero, false or empty. Validate required fields per ID before defaulting. Import whole numbers into float fields where seconds, metres, rates or multipliers are allowed, including whole-valued defaults. S means live seconds except WallS, M metres, Mps metres/second, Pct percent, Pp percentage points, Deg degrees, Scale and Fraction unitless. SignatureValue has SignatureUnit and SignatureParameter. Substitute Tier3SignatureValue once. Bonus points and rank inputs never mean shot points.
3. **Upgrade as a set.** Version stays integer 2 for the flat schema. Detect the 2.1 content by the complete primary set below and the four retained primaries. Reject a mixed table. Keep PartnerMonsterDunk on Val, move VerticalMonsterDunk intact to Sina and keep RimCatch and FacingSnatch on Amara and Mina. Preserve their defaults, gates, timing and break data. For those four infer Score, Score, Stop, Stop respectively. For the others read UltimateMode. Never dispatch by roster role. Nour still drafts in Defense. UltimateGuaranteed applies after the tell for Score and at valid press for Stop. Zero UltimateTellS means instant. The old GlobalDefenseCastS column is retained for schema compatibility only. Six Walls uses its own UltimateArmS before the press.
4. **Replace old effects.** Delete the twelve old handlers, including any lingering durations, board markers, bait holds, tethers, relay tickets and team modifiers. Reset stale state on load. Validate the table against the [answer grid](ABILITY_BALANCE.md#ultimate-answers). UltimateAnswers is a pipe-separated allowlist of exact UltimateName values for specialist stops only. Resolve to IDs at import. Validate every reference. Amara and Mina accept all scoring tells. A specialist’s ordinary trigger never admits an unlisted tell. Keep earlier swept events ahead of new inputs, then scoring commit → defensive LB → timed poke contact → release. Check horns strictly at launch. One spend per accepted caller. Discard every event queued for a canceled play.
5. **Action state.** Keep costs, locks, snapshots and timers outside the immutable rows. Latch tags, line, original actor, scorer and a single play ID. Mark a timely release at tell completion, including partner LBs. Drive one score from UltimateFlightS. Validate mirrored CinemaFlightS, catch and relay markers. Keep actual feet separate from cinematic doubles, with the four retained performances using their existing rules. For ApexThree, add UltimateDriftS to UltimateFlightS only below UltimateArcM. The release check for the clocks is still at tell end. Validate the mirrored drift and apex markers. Emit one make and at most one assist. Use the [credit and ownership rules](ABILITY_DESIGN_FRAMEWORK.md#shared-contract) for partner dunks, crowd swats and outlets. Never simulate a second loose ball. Hide the live ball under a proxy and hand off sockets without a duplicate frame.
6. **Knockdowns.** Persist one victim mask and a shared scoring guard across IDs. Use the new fall rows’ matching UltimateGetUpS and UltimateGuardAfterUpS for the short recovery and global grace interval respectively. A zero UltimateFallS on a stop stages the fall inside the freeze. Keep BreakGetUpS separate. Start grace only after the last real lock clears. Suppress repeat falls during guard. Freeze it on every non-live clock. Preserve the original crew repair and protected restart. Select an upright athlete, discard inputs during locks and expose remaining guard to humans and bots.
7. **RB migration.** Reload SignatureValue and Tier3SignatureValue as metres for Clear Deck, Afterburn and Eclipse. Remove the old board-radius grant, free-running multiplier and held contest override. Sweep the new step, burst and closeout against real bodies and bounds. Preserve base exposure. Read Eclipse’s fixed radius separately from step length. Re-time the planted hand and three footfalls. Start Left Margin with a 0.20 s diagonal step-back before the read timer. Keep her ordinary straight Step-Back separate. Preserve the other twelve RBs and all tier-two passives.
8. **AI and telemetry.** Use the new card gates with public perception. Rebuild scoring windows for all nine callers, including the two scripted scoring outlets. Use actual lane length, standing time, pinch duration and chase geometry. Keep scoring LBs out of ordinary shot and board tests. Preserve Val and Sina’s ring evasion. Log actor, caller, recipient, press snapshot, eligibility, rejection reason, spend, counter, contact, launch, hit mask, remaining locks, grace, clock deltas, ownership and award flags for each play. Keep reduced motion and full motion identical in time and result. Pause freezes all clocks.

### Dispatch and production checklist

Each row needs new VFX, camera and audio. Use the [timed shot lists](ABILITIES_V2.md#twelve-new-ultimates--shot-list) for pose keys and slow beats. Only the retained Val and Sina slams need the breakable hoop and radial falls. **Fall** requires a full fall, grounded hold and get-up on every possible victim rig. All other body reactions use doubles only.

| Caller | UltimatePrimary | Result | Fall | Animator and new VFX |
|---|---|---|---|---|
| Camille | ApexThree | 3 | — | New apex jumper, heel trail, tracer, igniting net and standing recoil |
| Dani | BreakawaySwing | 2 | — | Carry the last dribble into the one-arm Power_Breakaway_Swing windmill. A direct press inside the gather circle has a 0.15 s pickup. |
| Ji-Yeon | PivotSpinDunk | 2 | — | Authored spin and hoop break at RimContact |
| Soraia | LaneCutOutlet | Pick to partner | — | Split-step snatch, blind wrist pass, receiver catch and stitched seam |
| Freya | GateSwat | Block to self | Shooter | Rooted swat, return catch, pressure ring and fractured streaks |
| Ish | BlindGlassLob | Partner 2 | — | Behind-back release, reverse catch finish and hinged orchid trail |
| Luana | DoubleSpinFade | 2 or 3 at release | — | Double Exposure reverses a spin into a fadeaway |
| Tala | ShammgodDunk | 2 | Closest front defender | Lights Out uses the authored Shammgod and one eligible power dunk |
| Defne | BlackoutPin | Block to self | — | Closeout, one-hand pin, peel, corona and seam print |
| Nadège | ChasePin | Block to self | — | Chase dive, high clamp, peel and moving wing shadow |
| Saran | CageStrip | Strip to self | Handler | Paired high-low trap, seated fall and six folding panels |
| Nour | SplitLaser | Partner 2 | — | Ear-high throw, running double-clutch catch and split wake |

## Animator and VFX

Inventory checked against 22 placeholder takes (studio reference `../ArtSource/Placeholder/README.md`) and 26 Basics takes (studio reference `../ArtSource/Animations/Basics/README.md`). The 48 include two obsolete shove takes. Leave those unused. No requirement to create all-new clips for 48 actions. Reuse named takes with root locked, sides mirrored, additive upper body and event-driven socket alignment. At 30 fps let game events drive exposure, contact, catch and release between samples. Keep IK on the ball and rim. Never apply authored travel twice.

**Retain four performances, transfer one.** Check both Guard and Forward takes under ArtSource/Animations/Signatures_v2 for existing Ultimate, partner lob, hook, skill and directional fall assets. Treat these as candidates for reuse until integrated. Keep the original four clips intact. Assign the full Corner Pocket take to Sina. For the other twelve, plan new performances from the table above. Prototype the two partner slams with Alley_Oop_Finish plus a reverse or double-clutch layer, and use Pass_Intercept into Pass_Chest for the returning outlet. Mirror or retarget for every legal partner. An off-screen receiver still needs aligned hands. Cap decorative audio and restore normal framing on interruption.

| Athlete | RB blend or fallback → cue | Ordinary move → cue |
|---|---|---|
| Val | Dunk_Long → landing circle | Pass_Lob + Alley_Oop_Finish → cutter arrow |
| Camille | StepBack + CallForBall → left heel ruler | StepBack → heel ticks |
| Dani | Jumper → comet trail | Jumper → glass glint |
| Ji-Yeon | Crossover_L/R shoulder only → false arrow | Spin → heel spiral |
| Amara | Block → roof bar | HandUp_Contest → raised palm at a paint catch |
| Mina | Steal_Lunge + Steal_Whiff → needle stripe | Swipe → fan |
| Soraia | Defensive_Slide_L/R + Pass_Intercept → thread | Pass_Bounce → skip ticks |
| Freya | Defensive_Slide + Rebound_Catch → scoop skid | BoxOut_Seal → iron heel |
| Sina | BodyBlock_Brace + Layup_R/L → fault arc | Spin → pivot trail |
| Ish | Pass_Lob + Alley_Oop_Finish → orchid ring | Pass_Bounce → long skip |
| Luana | Cut_Plant + Sprint_Turbo → three footfalls | Crossover_L/R → stride marks |
| Tala | Layup_R + Jumper → paper lantern | PumpFake → paper flutter |
| Defne | Defensive_Slide_L/R + HandUp_Contest → planted fan | HandUp_Contest → long shadow |
| Nadège | Sprint_Turbo + Block → copper pinions | Block → claw |
| Saran | Skill_Activate + BodyBlock_Brace → olive floor hex | Defensive_Stance_Idle → wide base |
| Nour | Pass_Chest with overhand layer → green wake | Pass_Lob → spiral |

### New or modified assets

* **Shared monster package, required.** Build intact, sagging, detached and replacement hoop states. Separate support, rim, net and pre-fractured safety-glass backboard. Add a floor wreck, spare carriage, rail and cleanup pass. Create glass, falling metal, sparks, dust, distance-calibrated shockwave and safe perimeter decal. Keep scoring collision independent of fragments. Supply full-body Knockdown_Fall, grounded hold and GetUp for all rigs. Blend from jump or run, no horizontal travel. Start with brace-to-stumble only for a rough preview. It cannot communicate the shipped prone state. Record support groan, glass shower, clang, rail motor and ready latch.
* **Val.** Extend signature into high one-hand catch, full windmill rotation and hanging tomahawk. New overhead partner throw additive compatible with all partners, including grounded, moving and recovering poses. Preview with Pass_Lob and retimed Alley_Oop_Finish into Dunk_Tomahawk. Provide two sockets, one ball owner at a time. Author a horizontal tracking rig, cable path, spinning trail and wind-up/clap audio.
* **Sina · Landslide, full retarget.** At 84 Power and 86 Finish she can carry the vertical slam. Retarget the complete existing Ult_Corner_Pocket take to Sina, including the left-hand frame, pluck to 7.5 m at +0.52, airborne drift over the hoop through +1.05, left-hand strike at +1.55 and knee landing. Keep the 1.5 s catch gate, 2–7.5 m range, camera, sound effects, rig break, 2.5 m all-others fall and restart. Change only the name, white VFX to garnet and gold, and the hang line to “Coming down!” Preserve the source clip. No post-up intro, sprint or hook splice.
* **Camille · Orbital Three, new take required.** Author a separate left-handed apex jump shot. Add a 0.30 s step-back lead-in inside the arc only. Reach 7.5 m at +0.52, hang through +1.05 directly above the takeoff point, snap at +0.82 and land square by +1.55. Match the ball socket to the guide-hand release. Add heel chalk, a burning tracer, net ignition, rim tone and a 0.32 wall s two-arm balance recovery for rivals inside 2.5 m. Preserve the hoop, no fall clip or repair. Keep the salute and held wrist readable in reduced motion.
* **Amara and Mina.** Extend the authored catch and snatch with a surrogate ball tracer. Amara needs a two-hand clamp, floor landing and ceiling shards. Mina needs a close hand insert, extended runner pose and ankle-break afterimage. Use AnkleBreak_Stumble on the echo only. Record glove pop, organ, sneaker and zipper cues. No gameplay stumble.
* **New scoring and stop sets.** Extend the floater silhouette. The three additional knockdown plays need a shorter rise than the rig break. Re-time the fall set, adding a seated trap victim and paired ankle slips. Keep doubles for impossible travel and height. Build disposable score-panel and sky layers for courts with no hanging board or low ceilings. Glass prints and banks must leave the basket intact.
* **Readability.** A shared floor camera is the default for new RBs and moves. Never crop either endpoint of a live pass or the defender’s hand during a tell. Keep public projections clear of the control ring, overhead Rail and rebound S. Restore normal framing on any interruption. Tie decorative audio to the action rather than adding extra freezes.

## Acceptance cases for the next implementation

| Scenario | Required invariant |
|---|---|
| Tell poke at 0.30, 0.55 and just outside | Endpoints strip, outside does not. Simultaneous guaranteed answer wins. One debit each accepted, one stop, no cinematic scoring after cancellation. |
| Val with partner far away, falling, under rim or controlled by a human | Single ball. Partner animates wherever she is, no input consumed. No phantom assist, pick, snap or owner handoff. |
| Both slams just before horn, at horn, and with all other athletes in radius | Launched before resolves once. At horn fails. No inbound until intact. Pins, rebound and collision cannot cancel the score. |
| Partner only down, one receiver down, both receivers down, all clear | Validate down mask at impact, no input until upright, one protected inbound and the documented residual time. Test both ends and overtime. |
| Amara at 3 m, Mina at 2.5 m facing or turned, defender airborne | Exact gates apply. No trigger on fake, late descent or released showcase. Frozen cameras never reset meter flags. |
| All 63 scoring/stop pairings, facing and range edges, plus a poke at the same instant | Match the answer grid. Poke loses to a legal answer. At exactly +0.75 neither the tell nor a specialist block is legal. One score or stop, never both. |
| Breakaway Swing on the drive and in the lane | Spend the meter once, use the windmill on both entries, score two and finish the landing even during hoop repair. Nearby defenders keep their own jump decisions. |
| Ish and Nour with any partner, defended, in recovery or moving out after press | Locked partner scores two and caller assists once. No teammate input required. Test Soraia on the fixed tell line, a real short pass, an expired pass and the Val relay. |
| Camille at 0, 5.99, 6 and 9 m, near a baseline, launch just before horn | Inside only, drift to a legal arc point. Score three in every case if the tell survives. No late answer, real fall, hoop damage or extra charge. Test Defne at 3.99 and 4 m caller depth. |
| Sina on a catch at both range edges and +1.50 s | Match every original Corner Pocket beat, two points, break, fall mask and crew wait. Test the friendly passer inside and outside the ring. |
| Two defenders at 5.5 m for Ji-Yeon, a poke at +0.55 | A timely poke cancels the dunk. Otherwise score two and break the hoop |
| Freya loses plant, Defne faces a hook, Nadège draws level, Saran loses one facing at 0.24 | Reject free. Repeat with legal gates. Secure one ball at the stopper’s feet and no extra out, board or loose phase. |
| Saran or Freya into a banked scoring LB, a second defensive hit or a fast normal make | Allow ordinary play. Reject scoring LB during get-up and for 1 live s after everyone stands. No repeat fall or timer extension. Pause, restart and ID changes cannot consume grace. |
| Clear Deck into a seal, Afterburn into a plant, Eclipse into a pump fake | Clear Deck stops at the seal and preserves board rank. Afterburn bowls the defender aside and retains the ball. Punish the locked closeout. Verify both travel distances at tiers zero and three. |
| Tier 3 and Rail together | Change one RB value only. Infinite fuel grants no extra RB, no added LB and no extra putback. |
| 100 plus overflow, two charges, forced turnover during tell | Debit once per accepted cast, earn immediately, preserve outgoing award flags, no discarded overflow. |

No implementation or animation playback is asserted by this design pass.
