---
name: rimbreakers-move
description: Private studio workspace only. Requires the art library, capture tools and playable Web client. Turn a basketball clip, TikTok link, capture ID or motion idea into playable Rim Breakers 3v3 movement. Use for new moves, acting or transition fixes, including off-ball reactions and complaints about a specific time in a game recording. Includes source capture, hand and foot contacts, animation, input parity, gameplay footage and independent review.
---

# Rim Breakers movement

Work from the T3 project root. A **clip or link and a description of what should happen** are enough. Use existing local evidence for an identified move or bug. Infer ordinary controls from the closest existing action. Ask only about a missing source or a design choice that would materially change the play. If the user requests a study alone, stop after that study.

Read `AGENTS.md`, `Art/ART_REVIEW.md` and the playbook (studio reference `../../../Art/Motion/FlowReview/Capture/Moves/README.md`). Use the commands there from the project root. Check active file ownership before editing.

## Motion Library

Use the existing [Motion Library](http://127.0.0.1:5173/experiments/toon/library.html) for animation reference searches, cataloguing and handoffs. Give the owner a direct library link ending in `#<source-id>`. Do not create separate Markdown catalogues, galleries or contact sheets for delivery unless requested. Private review films and the required provenance manifest serve separate purposes.

For a new study, preserve the original ID and source clock. Add named ranges, movement notes and limitations to the existing library inputs. Use reviewed source windows for film-only material and the capture workflow for tracked motion. Rebuild with `python -B -I Art/Motion/FlowReview/Capture/Recovered/catalog.py`, repeat with `--check`, and confirm the source ID and ranges in the generated library.

## Storage for every assignment

Check the shared reference manifest at `../../../../RimBreakers-References/Manifest.md` before research. Log every downloaded video immediately, even an unused candidate, with a label, specific animation purpose, source URL or ID, library path and date. Add the useful time range and decision after viewing. Reuse existing originals and record additional purposes. Include the manifest entry in the handoff.

Apply [animation QA storage](../../../STUDIO.md#animation-qa-storage) to every artist, reviewer and remote worker. Use a unique OS temporary folder outside Art for intermediate frames, renders and test takes. Set `FLOW_SCRATCH` or direct outputs there explicitly. Keep final review videos and necessary evidence. At review close clean intermediate renders and remove owned, superseded test recordings after verifying replacements and checking references. End substantial QA reports with measured retained, removed and remaining scratch sizes by machine, plus paths and reasons for leftovers.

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
- Iterate on the weakest phase. Check the assembled revision against the original miss and the unchanged controls. Recheck both ends and cameras. Distinguish footage inspected by eye from automated checks and record any hidden or uncertain intervals.
- Lead with a short normal-speed side-by-side film of the two sizes with names, action, camera and tick. Include a synchronized source or before/after comparison where useful. Keep the input recipes, compact joint traces, build pins, decisions and viewing cues together. Verify playback and archive hashes before cleanup.
