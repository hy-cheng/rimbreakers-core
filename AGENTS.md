# Working on Core

Start with the [assignment guide](docs/agents.md) and [test matrix](docs/testing.md). For a standalone checkout, run the CMake and CTest commands in the [README](README.md). Scope changes to the requested rule, include a reproducer and report what remains untested. Keep deployment separate from code review.

The following studio instructions apply when the relevant products and art library are available. See [workspace setup](REPOSITORIES.md).

## Rim Breakers game direction

The main game is **3D**. Play and verify gameplay at [localhost](http://127.0.0.1:5173/) through Web/index.html and Web/src/main.ts. Use the main game for input, camera, movement, animation and player-facing QA. Use Web/live.html for Live broadcast checks. Keep production and development on the same 3D player and ball renderer.

Web/experiments/toon/game.html is an experimental spectator and analysis tool. Label its evidence experimental. It simulates ahead and cannot establish playable input timing or main-game approval. Shared 3D runtime modules live in Web/src/render/play. The page itself is not a game entry point.

Keep the retired 2.5D court renderer disconnected, including URL flags, comparisons, replays and fallbacks. Preserve legacy source and assets for reference unless removal is requested. Shared HUD, court graphics, portraits and effects remain in use. See [renderer routing](Web/RENDERING.md).

## Rim Breakers palette

Use `#FDD102` (RGB 253, 209, 2) wherever yellow or gold is used in the game, Live broadcast, UI and new brand artwork. This is the approved split wordmark B yellow. Use `var(--rim-yellow)` in CSS and `gold` in canvas code. Keep Turbo lime and preserve other non-yellow team and feedback colors.

Use Turbo green `#D8FF3E` for Turbo and positive stat updates. Scoreboard navy is `#090D16` (score strip `#090D16EE`, win probability `#090D16EB`). The clock panel is `#242D43`. Live player cards use `#091322CC`, standalone cards use `#0B1221EB`, and meter tracks use `#44506B`. See `design/ART_BIBLE.md`, `Web/src/brand.css` and `Web/src/render/2d/ink.ts`.

## Concept art preferences

Prioritize fast iteration. Start with rough, simply shaded concepts at lower resolution when supported. For character exploration, group 4-6 designs on one sheet when useful. Generate independent sheets concurrently when possible and show each as soon as it finishes. Reserve polished, high-resolution renders for selected designs or explicit requests.

Save artwork under `A:\Games\T3\Art`, using subfolders as needed.

For future RIMBREAKERS full-body hero concepts, follow `Art/HERO_ART_GUIDE.md` and the approved examples in `Art/HeroConcepts/Expansion18/prompts.json`. Save each exact generation prompt, ordered reference paths and output name alongside its sheet. Keep a separate transparent full-body PNG per approved hero in `Art/UIHeroes` for UI reuse, with alternates kept separately.

## Artist collaboration

For a basketball video, TikTok link, move concept or a reported animation issue, use [rimbreakers-move](.agents/skills/rimbreakers-move/SKILL.md) and [the video-to-game playbook](Art/Motion/FlowReview/Capture/Moves/README.md). A link and a description are enough to start. The agent handles capture, movement analysis, gameplay input, implementation and independent review.

Whenever an animation is added, show the user in-game footage from the main 3D game. Link a playable recording at normal speed covering the approach, move and recovery. Identify the move and label work in progress clearly. Include any useful additional angles or slow motion alongside the normal-speed take.

For 3D basketball animation, allow higher jumps, faster movement and brief controlled slides when they strengthen the move at gameplay speed. Preserve input response, direction, possession, shot and pass timing, and recognizable support. Compare every changed move in the playable game against its source through recovery. Send visible misses back to the artist and recheck the revised version. Historical scoring backtests are unnecessary for animation-only changes.

For the Iverson Quick crossover and triple threat, prioritize dramatic movement at gameplay speed. Match the reference's change in stance width, deep weight shift and explosive first stride. Allow minor positional snaps, clipping and departures from exact tracking when they improve the move. Do not shrink the action solely to eliminate these artifacts. Preserve input response, direction, possession and release timing.

For every new basketball motion reference, check the source video for a visible defender (often the black figure). When the reaction is clear, capture and publish it alongside the attacker and ball on the same source timestamps. Include the approach, reaction and recovery where visible. Verify player identities against the video through overlaps and turns, and confirm both figures play together in the motion library. Mark hidden or unreliable intervals as unknown. Do not default an unreviewed defender to absent or invent missing reactions.

For RIMBREAKERS 3v3 animation work use the [shared transition manifest](Art/Motion/FlowReview/Capture/Transitions/Index.html) alongside the [action list](Art/Motion/FlowReview/Capture/Coverage.md). Keep the manifest current when a transition changes, a failure appears or a review lands. Follow the [review record guide](Art/Motion/FlowReview/Capture/Transitions/README.md), update the affected cases and decisions, then run `node Art/Motion/FlowReview/Capture/Transitions/refresh.cjs` from the project root. This is also available as **Movement transitions** in the T3 Games project scripts.

Use movement, direction, pressure, contact and actual support to select ordinary transitions. Player IDs locate evidence and artwork. Verify across different eligible players and both directions. Keep genuine signatures and kit-specific paint separate from shared movement rules.

For RIMBREAKERS art, animation and visual QA, start as many 2D or 3D artist agents as needed without asking again. Give each artist distinct file ownership and check for work already in progress. Keep the main conversation responsive while artists work in parallel.

For every visual request, the lead sets the quality bar before work begins using the latest user direction, the strongest relevant approved work and `Art/ART_REVIEW.md`. Start an independent art reviewer alongside the creators, including for concepts, revisions, environments, character art, UI, broadcast, effects, animation and promotional work. Split independent reviews across specialties or batches whenever a single reviewer would slow the artists. Assign one owner to each decision and give the artists and reviewers each other’s contact details at kickoff.

Reviewers have authority to return work directly to the artist. Review the first useful proof, trade concrete visual feedback and corrected evidence directly, and recheck the delivered revision in context. Nobody signs off on their own work. Each reviewer can approve their scope in parallel. The lead resolves disagreements and checks the assembled result. Keep iterating on visible misses without waiting for the user to catch defects. Report any unverified scope honestly. Review approval does not replace user decisions about design, scope or deployment.

Pass every finding to the responsible artist and independent reviewer. Relay across agent boundaries when direct contact is unavailable. Record lessons in the relevant art review guide so the next pass can reproduce them. Include the exact input and viewing conditions, symptom, evidence, cause or uncertainty, rejected attempts, correction, unchanged controls, version and reviewer decision. Index the guide and turn recurring defects into reusable checks. Start each pass by reading the affected lessons and replaying the weakest case. See `Art/ART_REVIEW.md` and the [motion review index](Art/Motion/FlowReview/README.md).

For every RIMBREAKERS animation, keep two independent reviewers involved through the assembled retake. One checks the painted whole figure and contacts. The other checks motion, timing and intent through the entire play. Keep both current with the latest user direction, [review procedure](Art/Motion/FlowReview/Capture/README.md), reference decisions, recorded inputs, candidate version, prior objections and limitations. Route new findings to both roles and the artist. Start a fresh independent check for each changed pass, including when an earlier review has finished. Record each decision against its exact version. A finished task or a local approval leaves the other decisions open.

For animation, meet or exceed `Art/HeroConcepts/OnCourtStyles/Demo/Cel/CelFirst.mp4` for whole-body fluidity, weight transfer and acting. Use approved painted references for the final art. Follow `Art/Motion/FlowReview/Seams/REVIEW.md` for the motion comparison and evidence loop.

For every animation and transition, follow [motion capture and ImageGen keyframes](Art/Motion/FlowReview/Capture/README.md) before editing. Split the play at changes of action, hand, support and camera. Register actual capture frames and generated whole-body keys for each feasible phase and view. Check the contact, fold, release and next action. Reuse a pair only where it matches the movement and viewing angle. Record missing or occluded evidence explicitly and keep that decision open. Preserve sources outside game assets. Recheck every changed phase on the installed 3v3 renderer at 60 Hz, both cameras and ends. A local pass on a joint, portrait or previous action cannot approve the whole play.

Once the user approves a concept, use it as the visual target for implementation. Compare each changed pass side by side with the approved art at gameplay scale and in close-up. Give the artist agent specific visual feedback and keep working with them until the result holds up in game. For characters, check likeness, proportions, silhouette, clothing, joints and movement. Do not wait for the user to point out obvious gaps or reapprove routine refinements. Limit QA to what changed. Show the result with visual evidence and flag any remaining limitations.

Illustrated heroes should read as a single painted figure. Use fine, light-sensitive contours and connected shadow planes. Account for the renderer’s contour pass and avoid thick black outlines, duplicated joint strokes and circular limb caps. Keep faces and internal details crisp. Preserve natural foreshortening and check for visibly elongated limbs during transitions and ball contact.

The user approved the Dec 22 knee alignment in Web/src/render/2d/kneeAlignment.ts. Use Art/Motion/StrideAudit/Knees/aligned.mp4 and Art/Motion/Handles60/Support/pair.png as knee references only. In front and rear views, show knee flexion through foreshortening and thigh overlap over the calf. Keep the loaded knee over its own foot as the opposite leg opens. Preserve profile strides, crossing steps and genuine cuts. Do not widen the hips or swing the knees sideways to make the bend visible. Correct shoe artwork independently of the approved knee projection.

Layups require 60 Hz motion. Review the drive, gather, release and landing with the player and ball sampled together every simulation step in both cameras. Use 60 fps footage for review and derive slow motion from all frames. Keep 15 Hz idle caching separate from live movement.

For every animation change, inspect hips, knees, ankles and shoes together through entry, contact and recovery in Action Cam and Broadcast at gameplay size and in slow motion. Check both sides. Keep toes tracking the knees and direction of travel, with a natural forward or slightly outward stance. Reject inward-pointing feet, bowed or reversed knees, sliding that undermines the plant and abrupt shoe flips. Verify the final painted shoes as well as joint coordinates.

For every basketball animation, judge the hand and ball together at normal gameplay speed. The hand can pass close to the ball without touching it. Accept small gaps and slight finger overlap when control, timing and direction read clearly. Use slow motion and distances to diagnose visible misses. Do not require exact contact or a retake for a fingertip gap alone. For a shot block or tip, allow roughly a foot of ball correction at the hit. Show a quick deflection unless the defender actually gains possession.

On close dribbles, let the ball pass through other players' feet and shins. Preserve the natural bounce and stride. Skip clearance checks, corrections and retakes for those overlaps unless the user flags an egregious case.

Keep checking the ballhandler's own legs. On a between-the-legs dribble, allow up to one third of the ball diameter to overlap the handler's leg. Check that the ball passes through the stance and rises to the receiving hand without hooking behind the back. Incidental shoe overlap on a bounce remains acceptable. Check planted support, hand changes and other body contacts separately.

For straight forward dribbles and pushes viewed from behind in Action Cam, keep the ball-side elbow close to the shoulder-to-wrist line. The triceps hides much of the forearm as it rises and falls in depth. Keep the wrist and ball in rhythm through the full bounce. Check both hands. Let the elbow open naturally during turns, crossovers, cuts and lateral reaches. Do not apply a global elbow clamp.

For changes to player proportions, heads, turn poses or footwear, require an independent whole-player check at the actual game size. Include the [rejected phone catch](Art/Motion/FlowReview/Seams/ArtReview/Phone7195/Rejected.png) and [Dani’s crossover](Art/HeroConcepts/OnCourtStyles/DaniDrive/Turn853/Dani853.png). At seed 75, ticks 7195–7198 in portrait Action Cam, reject an oversized head or hair mass, a missing neck or shin, opposing feet, a sideways blade-like shoe or a turn that swaps jerseys in one tick. Check the lead-in and recovery too. Judge the skull against the athlete’s upright figure and shoulder span. Compare the lifted and planted shoes to worn footwear. Keep the same physical support leg across camera changes. A face or joint approval cannot override a failed full pose.

## RIMBREAKERS gameplay alerts

Keep the area under the clock clear. Place gameplay feedback at the action in both cameras. Follow the affected player for reactions, personal status and controls, the scoring hoop for finishes, and the crossing point for boundary calls. Use the shared semi-transparent, ink-outlined comic lettering from SMOTHERED, PUMP FAKE! and LAID OUT! with a short fade and no background. Avoid duplicate messages and keep the ball, faces and HUD clear.

For regular dunks, rotate through short comic exclamations beside the rim. Show one per make and avoid immediate repeats. Keep dedicated poster, alley-oop and buzzer-beater calls.

Show Turbo exhaustion once per depletion as a small, semi-transparent spray of sweat beside the head. Avoid text and repeated pulses while the player stays exhausted.

## Local storage and cleanup

Use a unique temporary directory per trial. In `finally`, remove only the temporary files that run created after verifying their paths. Do not leave QA copies in `node_modules` or archive routine local builds. For requested local release archives, retain the latest two verified packages and any explicitly pinned versions. Preserve failed rollback and recovery files.

Keep original art, concepts, approved references, final comparisons, reproducible inputs and referenced evidence. Render frame sequences and intermediate variants in scratch space. Before clearing scratch, verify the final review files are readable and retain any frames needed to reproduce a defect. Leave other agents’ work and files of uncertain ownership alone.

## Local Git repositories

Use one shared `staging` branch in each of Core, Live, 3D, Circuit, Site and Fastbreak for routine work and progress commits. Everyone has standing permission to commit and push their own work to `staging`. Do this regularly without asking the user or waiting for DevOps. Check the branch and coordinate file ownership before editing. Stage only your changes. Integrate other contributors' commits without force-pushing, resetting their work or changing branches underneath them.

If an experiment could break shared work, use a temporary branch from that repository's `staging` in an isolated checkout. Test it, merge the verified changes back into `staging` and retire the temporary branch once its work is safely integrated. Do not create a separate branch per agent or ordinary task.

Reserve `main` for authorized releases. Pushing or merging to `main` in `Site` or `Web` triggers production deployment of the website or Live respectively. Never use a production push to test changes. Verify the exact revision and its dependencies before promotion. Keep Circuit and Fastbreak out of website deployments.

Use the repository that owns each file. The workspace root is `rimbreakers-core` (native 3v3 game and shared inputs). `Web/` is `rimbreakers-live` (including the WASM bridge). `Web/src/render/` is the pinned `rimbreakers-3d` submodule used by Live and Circuit. Commit and push renderer changes there before updating the pin in Web. `Web/circuit/`, `Site/` and `Duo/` each have an independent history. Check status inside each affected repository and commit changes separately. The root status cannot show edits in the nested repositories. See [the repository guide](REPOSITORIES.md).

Keep studio art, concepts, recordings, generated builds and local state out of Git. Preserve the installed runtime assets, required source data and regression fixtures.

## RIMBREAKERS products and website releases

Live and Circuit share the same 3v3 gameplay, simulation and AI. Keep their product-specific features and build outputs separate. Fastbreak (2v2) is its own game in `Duo/`.

Only upload the Live game build to the website. Never upload Circuit or Fastbreak builds there. Treat an unqualified request to deploy the game to the website as Live only. Verify the build target before uploading.

## RIMBREAKERS servers and QA

The live game is 3v3 only. Keep its gameplay, backtests, replay fixtures, QA and release checks focused on 3v3.

Fastbreak is an active standalone 2v2 prototype in `Duo/`. Reuse 3v3 code and assets freely as read-only inputs. Keep all 2v2 fixes, adapters, tests and build outputs in Duo. Apply customizations through Duo wrappers or in memory during the Duo build. Never add 2v2 branches, flags, hooks, imports or other scaffolding to 3v3 code or configuration. Keep Duo out of live builds and deployments.

Before finishing 2v2 work, verify that 3v3 files and behavior remain unaffected. Only port a fix to 3v3 or integrate the modes when the user explicitly asks.

Keep Vite HMR at http://127.0.0.1:5173/ running as the only persistent RIMBREAKERS server. Agents may start as many temporary development and test servers as needed, including the preview on port 4173. Each agent must stop every temporary server it starts and its child processes in `finally`, even on errors or cancellation, and verify each listener closed. Leave other agents’ active servers alone.

Run up to **three concurrent QA browsers** across all agents in this workspace. Count each browser instance once. Exclude its tabs, child processes and the user's regular browsers. Start immediately if fewer than three are in use. At capacity, continue offline work until a browser closes. Use a separate temporary browser profile and scratch directory per run. Launch with `--mute-audio`, include `mute=1` in the game URL and close only your own browser in `finally`. Never trigger Windows popups or use `msg.exe`. During PM sweeps check for leftover Vite, Node, Chrome and Edge processes. Stop only confirmed abandoned project processes.
