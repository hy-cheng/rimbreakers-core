# RIMBREAKERS | Controls (canonical)

**Owner: studio director. This is the single source for bindings.** The in-game controls screen (Pause › Controls), the input code (G1 for 2v2, U2 for 3v3) and the tests must match it. It's based on the classic sim-basketball gamepad layout the studio head chose (17 Dec), with RIMBREAKERS changes: the bumpers fire the skill and the Ultimate, RT + A throws an alley-oop, and there is no icon-passing mode. Everything can be remapped. Keyboard keys are in brackets.

All directional input is **camera-relative** in both cameras (Broadcast and Behind the Play). In Behind the Play, a held stick keeps its direction through the possession swing until it is released or turned more than about 45°.

## Offense (your team has the ball)

| Input | Keyboard | Action |
|---|---|---|
| **Left stick** | WASD | Move |
| **Right stick** | — | **Optional advanced dribbling** (B stays the main dribble-move button): **flick** = single crossover; **flick from one side to the other** = double crossover; **half-circle** = spin in that direction. A separate second crossover within 1.8 s exposes the ball, but the deliberate double crossover counts as one move. It uses the same move code as B |
| **X** | Space | **Shoot.** Tap = pump fake. Hold and release = shot; the game picks layup, dunk, jumper, fadeaway or step-back from context. Perfect release is 0.94–1.06 s |
| **A** | E | **Pass** to the teammate the left stick points at (2v2: your partner) |
| **LT (hold) + face button** | Ctrl + key | **Signature move** if one is equipped in that slot (X shot/dunk, A pass, B dribble, Y post/rebound); otherwise the normal action. Costs turbo. There is no normal lob (studio head, 17 Dec) |
| **RT + A** | Shift + E | **Alley-oop.** If the targeted teammate is **open with a clear path to the rim**, he reacts instantly, bursting to the rim, and the lob meets him at the apex. He doesn't need to be running already. If a defender is **face-guarding him or in his path**, it's resolved like a **poster**: he only gets the oop if he overpowers that defender (the same Power and turbo comparison as posterizing) and dunks over him. Otherwise it's just a **normal pass**. Never a dead input (thresholds in data) |
| **RT** | Shift | **Sprint / turbo.** RT + X near the rim = power dunk or posterizer. Turbo plus a dribble move against a set defender = **blow-by** (costs turbo) |
| **Y** | Q | **Post-up** near the paint: hold to back the defender down. Elsewhere, or with the ball off the rim = **jump** for an offensive rebound or putback |
| **B** | F | **Dribble move.** One button, with the move chosen from speed and direction relative to the defender: slow or sideways gives a crossover (between the legs when tight), jogging sideways gives behind the back, driving at the defender gives a spin, fast with the defender backing off gives a hesitation, and stick away from the defender gives a step-back. Turbo + B against a set defender is a blow-by attempt. Kit moves replace their slot. Calling a screen is removed for now; the AI still screens on its own |
| **RB** | R | **Skill** (spends one full team POWER segment). Never a dead input: with no full segment the POWER bar blinks red, a soft deny sound plays, and the input display shows `RB → NO POWER` |
| **LB** | T | **Ultimate** (needs this athlete's Ultimate dial full). Never a dead input: if it isn't ready, the chip blinks red and a soft deny sound plays |
| **Start** | P / Esc | Pause |
| **D-pad, Back** | — | Not used yet (no plays or timeouts) |

## Defense (they have the ball)

| Input | Keyboard | Action |
|---|---|---|
| **Left stick** | WASD | Move; auto-faces the ball |
| **Right stick** | Arrow keys | **On-ball defense.** Hold = hand up / contest |
| **X** | Space | **Steal poke.** Only lands in exposed windows; a miss locks you out for 0.9 s |
| **A** | E | **Swap players** to the teammate nearest the ball. 3v3: A with a left-stick direction swaps to the teammate in that direction |
| **Y** | Q | **Jump**: block or rebound |
| **LT** | Ctrl | **Intense defense** (hold): stance and slides (capped at about 3 m/s), cut off the driver, box out on shots |
| **RT** | Shift | **Sprint / turbo**: close out and recover. **Hold RT within 2.5 m to face up and follow the ball handler,** shading the middle to guide her toward the corner. Use LS to shade or drop back. Push away or release RT to disengage. Lockdown drains turbo. Outside that range, RT sprints |
| **B** | F | Not used on defense |
| **RB** | R | **Skill** |
| **LB** | T | **Ultimate** |
| **Start** | P / Esc | Pause |

## Rules the controls rely on

* **No charges and no shove input.** Running into a defender bowls them aside (see BASKETBALL_FIRST). There is no take-charge input. Defenders hand-check and jam cutters automatically (see DEFENSIVE_CONTACT.md); no button does it.
* **No icon passing.** A pass goes where the left stick points.
* **Screens are always legal.** Calling a pick makes a teammate set it.
* **Your AI teammates cut automatically.** Cutting isn't a button.
* **Post-up** backs the defender down slowly, scaled by Power vs Power. From the post, the left stick drives a drop step or spin to the rim, X shoots a hook or turnaround fade picked by context, and A kicks the ball out. Backing down never commits a foul and bowls weakly under the Contact rule.

## PlayStation controllers (PS4 DualShock 4 / PS5 DualSense)
Same layout, same positions. Only the glyphs change. Prompts and button hints (e.g. the POWER bar hint) show the glyphs of the controller actually in use.

| Xbox | PlayStation |
|---|---|
| A | Cross (✕) |
| B | Circle (○) |
| X | Square (□) |
| Y | Triangle (△) |
| LB / RB | L1 / R1 |
| LT / RT | L2 / R2 |
| Left / right stick | L3 / R3 sticks |
| Start | Options |
| Back | Touchpad press / Share-Create |

## Menus

A or Enter confirms; B or Esc goes back. Results screen: A = Rematch, X = Change Teams, B = Main Menu.

## Input display and controller testing (18 Dec)

* **On-screen input display:** a compact controller graphic at bottom centre. It lights each held button, shows trigger fill and stick deflection, and uses the active device's glyphs. Under it, the action the game resolved is shown for about 1 s (e.g. `X → DUNK`, `RB → NO POWER`, `X → (ignored: <reason>)`). Toggle with F8, Pause › Controls › Show inputs, or `-ShowInputs`. It reads the game's own input and action events; there is no parallel input path.
* **Release gate:** every binding above is swept by a virtual controller on the packaged build that goes through the real input path. No release ships without it.

## Turbo drive rule (18 Dec, studio head)

With turbo held, moving toward the rim and inside the paint (about 4.5–5 m, set in data), X gives a **dunk or layup, never a pull-up jumper**. The dunk is chosen over the layup by dunk ability, run-up and open path. If contested, it resolves as a poster check. Without turbo, the context picker may choose a floater or jumper.

## Auto Ultimates (18 Dec, studio head)

Reactive Ultimates (defensive, off-ball, catch-and-shoot and turnover ones) **fire automatically** at the first legal moment once charged. That applies to every athlete, including the human-controlled one and AI teammates. Their chip shows **AUTO** instead of the LB hint. LB can still fire one early if it's legal. Active Ultimates (offense with the ball) stay on LB. The classification is data (`Trigger: Auto|Manual`) and uses the same legality check as LB and the HUD.

## Defensive stickiness and lockdown auto-follow (18 Dec, studio head)

* **Passive stickiness:** every on-ball defender within about 2 m who is between the handler and the rim gets a modest lateral assist that keeps them in front. Its strength scales with Defense and lateral speed. It never exceeds the defender's max speed or acceleration. It breaks on a winning dribble move, a turbo burst with a Handle edge, a screen, or a bitten fake. For humans it adds to the stick input and never fights it. It should feel sticky, not cheaty.
* **RT lockdown auto-follow:** holding RT near the handler makes your defender automatically mirror the ball handler while turbo drains. The left stick fine-tunes depth and angle. Releasing RT, or running out of turbo, returns full manual control. Good moves can still beat it, at a lower rate.
* **Shared rules:** blow-bys, stickiness and lockdown share one resolution. Against a set defender, blow-bys succeed about 15% at −10, 25–40% when even, and about 50% at +10. Against lockdown the rate is lower.
* **Footwork, not teleporting:** stickiness and lockdown move the defender only through defensive slides and shuffles with real foot plants, hip turns, short seal or body-up contact poses, and a drop step or turn-and-run when beaten. The assist is capped at what those animations can carry.
* **Channel, don't wall:** the defender shades toward the middle and paint and guides the handler toward the sideline or baseline corners. A contained drive ends toward the corner, not stopped dead.

## Signature moves (18 Dec, studio head, inspired by NBA Live 06 Freestyle Superstars)

* **Hold LT + a face button = the signature version of that button's action,** if one is equipped:
  * LT + X: signature shot or dunk
  * LT + A: signature pass
  * LT + B: signature dribble move
  * LT + Y: signature post move or rebound
* **Why LT and not L1/LB:** LB is the Ultimate, and LT is free on offense. On defense, LT stays as intense defense.
* **4 slots per hero.** Each hero ships with the slots that fit their identity: dunkers have a signature dunk, ball handlers a signature dribble. Empty slots fall back to the normal action. Later, slots become **equippable** (loadout and unlocks).
* **Cost and edge:** each signature move spends a chunk of turbo and has a modest gameplay edge over the normal move, e.g. finishing through contact or a stronger blow-by roll, plus its own animation. It never uses POWER, which stays for the RB skill.
* **Naming:** players see "Signature Move". In code it's separate from the RB skill (internally `Signature`), to avoid a name clash.

* **Long signature dunks** (Dunk_H/I, 3.6–4.5 m takeoff) are **signature-only**, reached by LT+X when equipped. They stay out of the ordinary dunk draw, so the 3.5 m power-dunk limit is unchanged (director ruling, 18 Dec).

## Rim finishes and timing (18 Dec, studio head)

* **Dunk:** no timing input and no prompt. Once the rim-attack picker commits to a dunk, the outcome is decided only by the contest and poster checks.
* **Layup:** uses **the same shot meter as jumpers**, the same widget and look, but it fills in sync with the layup gather and rise while the player keeps moving (no stop). Release X in the perfect zone, set in data. Early or late lowers the chance, and contests apply. If the human doesn't release, it auto-releases at the end of the animation with an average result. The AI uses the same timing, scaled by Finish.
* **Jumper:** the existing hold-and-release timing and prompt.
* **Lockdown is strong and obvious** (18 Dec, studio head): holding RT within range engages it **immediately** (human or AI). The defender gets a **lateral speed and acceleration boost** (data, about +15–25%), paid for by turbo drain, and stays **glued** to the handler at about 0.7–0.9 m, mirroring every change of direction. It uses the aggressive hounding animations (body-up, low active hands, hard slides) with real footwork. Good moves can still beat it, at a lower rate. It ends when turbo runs out. It shows the red pulsing ring and LOCKDOWN on the portrait. Passive stickiness stays modest; only lockdown is strong.

## Dribble move outcomes (18 Dec, studio head)

These rates cover a dribble move (B, the right-stick moves, LT+B) against a **set** defender **controlled by the AI**, at **even ratings**. (**When a human defends**, there are no dice; see below.)

| Outcome | Rate |
|---|---:|
| Doesn't bite, stays with you (neutral) | 50% |
| Bites (handler gains a step or an advantage) | 25% |
| Bites terribly (stumble or ankle break, wide open) | 5% |
| Turnover (steal or strip) | 20% |

Rates are data, shifted by Handle vs Defense and move quality. Lockdown pushes outcomes toward stays-with and turnover. A recovering defender bites more. Spamming repeat crossovers adds steal risk. Signature moves get a modest edge. Turbo+B blow-by attempts use their own table.

**Human defender (PvP, or a human guarding an AI handler): skill-based.** Each dribble move shows a **fake direction and a true direction**, with a read window of about 0.2–0.35 s that the handler's animation makes readable.
* **Stays with you:** the defender stays centred or follows the true direction.
* **Bites:** the defender moves toward the fake. A harder commit gives a bigger advantage.
* **Bites terribly** (stumble or ankle break): the defender hard-commits to the fake with turbo, or reaches on the fake side.
* **Turnover:** the defender presses steal inside the move's exposure window, on the correct side, with a strip chance scaled by Defense vs Handle. A mistimed or wrong-side reach gives the handler an advantage.

Ratings change the window widths. Stickiness and lockdown help movement but never decide the outcome. AI handlers against a human defender resolve the same way.

**One resolution for everyone:** AI defenders use the same read and steal windows as humans, through the same code, with human-like imperfection: reaction delay, fake reading, timing error and over-commit, all scaled by Defense and difficulty. They're tuned so that even ratings land near the 50/25/5/20 table. The AI is never frame-perfect. (Studio head: the AI was hitting the timing too well, so every dribble move became a turnover.)
