---
name: rimbreakers-move
description: Private studio workspace only. Requires the art library, capture tools and playable Web client. Turn a basketball clip, TikTok link, capture ID or motion idea into playable Rim Breakers 3v3 movement. Use for new moves, acting or transition fixes, including off-ball reactions and complaints about a specific time in a game recording. Includes source capture, hand and foot contacts, animation, input parity, gameplay footage and independent review.
---

# Rim Breakers movement

Work from the T3 project root. A **clip or link and a description of what should happen** are enough. Use existing local evidence for an identified move or bug. Infer ordinary controls from the closest existing action. Ask only about a missing source or a design choice that would materially change the play. If the user requests a study alone, stop after that study.

Read `AGENTS.md`, `Art/ART_REVIEW.md` and the playbook (studio reference `../../../Art/Motion/FlowReview/Capture/Moves/README.md`). Use the commands there from the project root. Check active file ownership before editing.

## Motion Library

Keep the [Gameplay tab](http://127.0.0.1:5173/experiments/toon/library.html#gameplay) current with each animation handoff. Add or update the move's stable key in `Art/Motion/FlowReview/Capture/Recovered/Gameplay.json` using the final local 60 Hz game film, its path relative to `Art/Motion/FlowReview`, action IDs and inclusive zero-based movie frame ranges. Label derived slow motion and distinguish paired, solo and defensive plays. Replace superseded ranges before cleaning up old films. Keep original research and tracked sources on their own clocks.

Run the catalog rebuild and check below for gameplay changes too. Verify the move appears in search and plays the intended frames from its direct link in the local library. Keep private footage and generated indexes local.

Use the existing [Motion Library](http://127.0.0.1:5173/experiments/toon/library.html) for animation reference searches, cataloguing and handoffs. Give the owner a direct library link ending in `#<source-id>`. Do not create separate Markdown catalogues, galleries or contact sheets for delivery unless requested. Private review films and the required provenance manifest serve separate purposes.

For a new study, preserve the original ID and source clock. Add named ranges, movement notes and limitations to the existing library inputs. Use reviewed source windows for film-only material and the capture workflow for tracked motion. Rebuild with `python -B -I Art/Motion/FlowReview/Capture/Recovered/catalog.py`, repeat with `--check`, and confirm the source ID and ranges in the generated library.

## Storage for every assignment

Check the shared reference manifest at `../../../../RimBreakers-References/Manifest.md` before research. Log every downloaded video immediately, even an unused candidate, with a label, specific animation purpose, source URL or ID, library path and date. Add the useful time range and decision after viewing. Reuse existing originals and record additional purposes. Include the manifest entry in the handoff.

Apply animation QA storage (local `private-docs/STUDIO.md#animation-qa-storage`) to every artist, reviewer and remote worker. Use a unique OS temporary folder outside Art for intermediate frames, renders and test takes. Set `FLOW_SCRATCH` or direct outputs there explicitly. Remove frames after each verified encode. Between revisions, verify the new takes, check references and clear your superseded recordings, renders and duplicate traces. Track removals throughout the job. At review close retain the final review videos and necessary evidence and clean the remaining scratch. End substantial QA reports with measured retained, removed and remaining scratch sizes by machine, plus paths and reasons for leftovers.

When the owner approves a replacement, remove superseded before/after videos for that motion during the same closeout. Verify the approved film, check references and update affected links first. Keep the approved final and necessary evidence. Report any comparison still required by another review.

## From idea to recorded play

For gait, make the smallest and largest playable bodies the two acceptance cases. Confirm their sizes in the current roster. Follow each athlete through the same route on and off the ball, at a matched jog and at their own sprint speed. Compare torso, hips, knees, shoe support, heel recovery and ball against the source by movement phase. Let cadence vary with travel and body size. Include a true plant and turn into a new drive as well as a retreat. Keep the six-slot match for context and show the two extremes side by side.

Across all moves, judge hand and ball timing at normal speed. Small gaps and slight finger overlap are fine. Literal contact is optional. Check the impression of control, release or deflection before asking for a correction.

1. Open the weakest existing play first. Resolve a reported time against the first **movie** frame. Follow the affected player and any interacting opponent through recovery. Save all six simulation slots for replay. Use the two size extremes as the visual acceptance cases for shared movement. Record the version and symptom before changing code.
2. For a link or local clip run the command below. In PowerShell keep URLs inside single quotes. Inspect the survey and original at full speed. Identify the continuous action and rerun with `--frames FIRST LAST` for that interval. Use `--offline` to require the library.

   ```powershell
   $moves = 'Art/Motion/FlowReview/Capture/Moves'
   python -B -X utf8 "$moves/prepare.py" '<link, file or library ID>' '<move and intent>'
   ```

   Use the printed `Move.json` to hand off the exact source, clock, assignment, phases and decision record. Verify an existing capture before reuse. For a new reference follow Tracking.md (studio reference `../../../Art/Motion/FlowReview/Capture/Moves/Tracking.md`) and verify paired playback. Mark obscured intervals and uncertain hands explicitly.
3. Assign separate owners for animation, whole-figure review and motion/timing review. Give each the record, film, artist contacts, the prior objection, their writable files and expected deliverables. Follow the capture procedure and register real frames and matching generated keys before editing. Preserve source media outside game assets.
4. Freeze a failing controller input plus eligibility and interruption controls. Describe approach, transfer, release, load, recovery and next action in physical hands, supporting shoes and game ticks. Note what is fixed by the controls and which poses are flexible.
5. Fit the motion into the main 3D renderer. Keep both ends, different eligible athletes and adjacent actions working. Read `Pace` in the playbook for a successful crossover. Preserve response, defensive reactions, possession, burst and release. Only change the simulator when changing gameplay is in scope. Rebuild and retest the installed pair after any such change.
6. Record the installed main game at 60 Hz. Send the first useful play to both reviewers. Check normal speed, slow motion, world joints, the ball, supporting feet, both cameras and both ends through recovery. Return visible misses to the artist with exact ticks. Start fresh independent checks on the revised version. Keep incomplete or hidden portions open.
7. Update the movement library, transition cases, lessons and decisions. Run the refresh and tests in the playbook. Give the user a short normal-speed main-game film linked by absolute path, controls or trigger, time cues, what changed and what remains unverified. Identify a work in progress clearly. Keep local builds separate from deployments.

Leave the next agent a reproducible starting point. Store the source ID and exact frame range, gameplay input file and member, simulator and renderer hashes, film path, two reviewer decisions, unchanged controls and any unresolved issue beside the review. Avoid relying on chat history.

## Repeatable two-player review

- Warm the installed game from tip-off when earlier steps, turns or support history can affect the pose. Re-find the action after a simulation change. Save a failing replay before editing and keep a passing control. Run both sizes through the same trigger. If the CPU takes a different route, identify the equivalent event and record its own clock.
- Compare the source, authored pose and final render at matching phases from entry through recovery. Trace the whole body, both soles, contact and ball at 60 Hz. Measure in the player's facing or travel frame as appropriate. Check what the camera actually shows. For an intermittent fault, identify the first stage that introduces it.
- Keep verification short. Use the saved inputs and joint traces to isolate the weakest phase. Reuse one focused set of clips for both reviewers, covering the original miss, its recovery and an unchanged control on both ends and cameras. Expand the set only for a specific visible issue. Record what was seen, what was measured and which moments were hidden.
- Lead with a short normal-speed side-by-side film of the two sizes with names, action, camera and tick. Include a synchronized source or before/after comparison where useful. Keep the input recipes, compact joint traces, build pins, decisions and viewing cues together. Verify playback and archive hashes before cleanup.

## Launch and weight transfer

Review every jump from the last plant through landing. Use the smallest and largest bodies at both ends, and keep a known good finish and a failing take as controls. Check early, on-time and late releases, including the shortest available gather. Record each tick at 60 Hz. Watch normal speed in Action and Broadcast before stepping through the same frames.

- Measure the displayed hips, each whole knee and both soles. Account for foot pitch. Report the last tick of support, the first clear tick, the fraction of upward speed built by last support, and the largest change in hip speed and knee angle. Use the athlete's leg length to judge travel. Exclude cuts, pauses, hit stops and falls.
- Look for a continuous load, a decisive hip and knee drive and a final heel lift over the toe. Preserve the power of a fast launch. Flag a straightening knee that skips the drive, both feet leaving flat together, or a second acceleration after toe-off. Check that a held shot keeps moving, that the wrist finishes on release and the landing absorbs the descent.
- On a quick pass or change of direction, look for weight crossing the planted foot before release, a free foot that steps instead of skating, and arms that finish the previous action. Follow the ball through each bounce, touch and separation with motion effects disabled as well as enabled. Verify timing, grip and trajectory before judging blur.

## Driving out of a move

- Reopen the original film before judging a change. Start with the [shuttle](http://127.0.0.1:5173/experiments/toon/library.html#tt-7721604771370601759) F54–71 for braking, F72–89 for the loaded turn and F90–114 for the rise. Check the [running dribble](http://127.0.0.1:5173/experiments/toon/library.html#tt-7481334120346373394) F0–114 and the side views F146, F162 and F242. Use CMU 127_08 and 35_17 for heel recovery and a real example of the particular move for its support order.
- Follow the weight from the last plant into the new lane. Let the hips load, the head dip and the shoulders drive forward together as the supporting knee travels over the shoe. Preserve a low exit that the previous move already supplied. Watch for a second dip, a late dive at full speed or an abrupt change of heading when velocity hits zero.
- During forward acceleration, drive the knee up with the calf tucked, land under the knee and push the ground back. Let the rear heel release into one continuous swing. Use short, quick opening steps, then lengthen them and rise over roughly five steps. Count actual alternating contacts for each body. Keep the long reaching foot for braking, retreats, deliberate splits and jabs. Let lateral defense keep its stance. A hard constraint that makes the shoe drag or the player stumble needs revision.
- When control changes mid-step, follow the same shoe from the last support through one heel recovery into the next strike. Check the tread, ankle, knee and hip together. A heel can rise over a planted toe. Watch for a second lift without contact, a foot changing its mark on landing, or a knee snapping straight as the animation changes.
- Trace both feet across a speed change. Flag a second landing on the same foot, a loaded shoe moving before the other leg comes down or a sudden change in the swing direction. Check the toe in court space during a pivot. Distinguish a deliberate hop or split from an interrupted step using the original footage. Include a brief slowdown followed by a burst, a full stop, a collision and a finish entered with both shoes airborne.
- Recheck straight running with and without the ball alongside turns, catches, crossover and spin exits, cuts, rolls, closeouts and interrupted drives. Check physical left and right, the same player under both cameras and both ends, then inspect the next move. Revisit the original film whenever the timing or silhouette looks wrong. A clean joint trace alone cannot approve a move.
- Check the ball after the final leg and hand adjustments. Follow each throw past the loaded knee, through its floor beat and into the receiving hand. Look for the first visible defender leaning through a screen or crossing shoulders with the runner. When another body hides the push or bounce, keep the original replay and add a clear angle or an open-lane repeat.
- Carry the last real support into the next move. Check a direct screen-to-catch as well as a roll. On a moving catch or a pull-up, follow the last free bounce even when the action changes before the ball reaches the floor. For a one-foot floater, check which foot just landed against the [gather](http://127.0.0.1:5173/experiments/toon/library.html#tt-7520851959369223442) F26–59. Watch for the same shoe lifting and landing twice.
- At a crowded turn, compare the head, shoulders and feet of the nearest teammate as well as the defender. Let a runner come up when the lane closes. Keep a clear run alongside someone as the control. Check the forefoot in world space when a turning heel appears to slide.
- Compare the same forward acceleration frames before and after. Project the ankle and knee onto the travel direction and check foot velocity both on court and relative to the hips. A shoe can already be ahead when it leaves a wide brake. Check that it comes back immediately. Forcing it behind the knee in one tick can produce a stumble. Do the same check for a moving catch, a short manual pass and the first free dribble. The high heel starts falling while the knee is still coming up. Watch the free arm after control changes hands.
- Follow a closeout through the last planted toe, takeoff, ball release and landing. When two helpers jump, check both heads, raised arms, knees and landing marks at the same instant. Keep a real block as a control for a missed contest. When one camera stacks the bodies, use the other view and the world joints to check separation.
- Compare the browser recording with the headless replay after the last adjustment. If a tiny difference changes which sole is planted, fix the decision at the contact boundary. Check the original input again before accepting a tolerance.
- Keep checking support as speed falls to zero. When a receiver turns in place, track which foot carries the weight while the other steps out. Look for both shoes lifting without a jump, a straightening knee or a quick second landing. Check the first live bounce and the return to the hand.
- Repeat the transition on the broadcast replay clock. Use 60 Hz only for game logs and tests. Compare the ticks immediately before and after each action change. Check pause, resume and rewind on the same cast. The transition must preserve the last planted foot into takeoff.
- On a simulation change, rerun the controls and locate the current event. Retire the superseded sprint review and its links once the current inputs are verified. Keep source originals, reusable controls and evidence still needed by other reviews.
