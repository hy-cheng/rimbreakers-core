# RIMBREAKERS animation gaps

## 21 December 2026 follow-up

The original inventory below is a historical baseline. Its counts predate the web action resolver. Signature and Power skills are retired and excluded from this follow-up.

| Mechanic | Current web animation | Remaining check |
|---|---|---|
| Hard screen | Seed 119 gives the defender a backward fall, shoes up, bounce, dizzy pause and get-up. Ordinary screens retain recoil. | Check floor contact in both cameras. |
| Poster dunk | Seed 123 sends the defender away from the dunker with a flailing fall and seated recovery. Travel is visual only. | Check rim clearance and return to play. |
| Ankle breaker | A directional slip, seated bounce and scramble replace the generic stumble. | Review the transition to guard. |
| Passing | Chest, bounce, lob, whip and baseball deliveries have distinct poses. The bridge uses the native lead point and throw vector. | Check release heights in motion. |
| Catch and rebound | Moving and set catches now have separate tracks. Rebounds have their own gather. | Check transitions to shots. |
| Handles and cuts | The active dribble clip drives the transfer. Cuts, seals, pinned reactions and spin-offs have dedicated footwork. | Review ball depth and recovery into normal strides. |
| Triple threat, post and finishes | Jab, go, pump, back-down, drop step, hook, Euro, scoop, floater, putback and five dunk types have authored poses. | Check ball contact and transitions in motion. |

The six triple-threat moves share a planted stance and use joint constraints. The jumping hook releases overhead at 0.46 seconds. Seed 404 reproduced the hook in 3v3 with player control at tick 1472, 55 ticks of post movement and a shot. Screen, poster and hook checks sampled the rig against simulation states. Full-match visual review remains open. Defensive whiffs and fly-bys are deferred.

## Original check

20 December 2026 | Local web build | Gameplay and art

**Start with pass, catch and rebound.** A low bounce pass, a high lob and a chest push currently use the same passing arms. The receiver needs a readable catch before the next action. A rebound should finish with the ball pulled in, while a block should finish with the hand extended.

## Core move inventory

The [Guard timing manifest](../ArtSource/Animations/OffenseBasics_v2/Guard/clips.json) contains 45 entries grouped into 26 families. Left, right and repeat takes are grouped together. This is one original library, not the entire game.

- **Missing** (8) means no dedicated body action was found for that event.
- **Shared** (10) means a generic action carries the move. A shared jumper may already be good enough.
- **Partial** (8) means a move-specific cue exists but a phase or variant is missing or needs an in-game check.

These ratings concern body animation. The simulation can still move the ball, apply contact and score correctly. The last column gives suggested stylized beats, not a requirement for new capture.

| Move family | Takes | Web coverage | Distinguishing beat |
|---|---:|---|---|
| Pass Chest | 1 | Shared | Chest-height push is the base for all five deliveries. Give the wrists a snap and a short reset. |
| Pass Bounce | 1 | Missing | Drop the shoulder and drive both hands down toward the floor. |
| Pass Whip | 1 | Missing | Rotate the torso and sling the ball one-handed across the body. |
| Pass Lob | 1 | Missing | Lift the release above the brow and finish with an open palm. The alley-oop receiver has a separate cue. |
| Pass Baseball | 1 | Missing | Load behind the ear, step through, then throw overhand. |
| Catch Move | 1 | Missing | Reach ahead on stride, absorb the ball and carry momentum into the next action. |
| Catch Set | 1 | Missing | Show target hands, catch in the shooting pocket and settle both feet. |
| Rebound | 1 | Missing | Track up, secure with two hands, pull to chest and land wide. The current airborne pose can read as a block. |
| Between | 4 | Shared | Current cross needs a split stance and ball passing between the knees. |
| Behind | 4 | Shared | Hide the transfer behind the hip and receive on the opposite side. |
| Hesitation | 4 | Shared | Rise, hang the dribble for a beat and drop into the drive. |
| Quick | 4 | Partial | Basic crossover exists. No separate repeat rhythm or authored hand change. |
| Spin | 4 | Partial | Torso twist exists. Add a planted pivot, visible back turn and opposite-hand exit. |
| Step Back | 4 | Partial | Retreat lean exists. Add a push-off and a two-foot brake before the shot. |
| Finger Roll | 1 | Shared | Open the palm and peel the ball off the fingers at full extension. |
| Reverse | 1 | Shared | Carry under the basket and finish on the far side, protecting the ball with the rim. |
| Floater | 1 | Shared | Use a short one-foot rise and early soft release above the contest. |
| Euro Step | 1 | Partial | Lateral movement drives a lean. Add two opposite plants and switch the ball away from help. |
| Catch Shoot | 1 | Shared | Connect a set catch directly to the rise without an intervening dribble. |
| Pull Up | 1 | Shared | The jumper exists. Show the last dribble and hard brake before the rise. |
| Three | 1 | Shared | Reuse the jumper. A deeper load or longer finish is enough if the shot needs distinction. |
| Fadeaway | 1 | Partial | Has a backward lean and leg change. Check separation from the step-back at release. |
| Pump Fake | 1 | Partial | Hip dip and tilt exist. Bring the ball to the eyes and snap it back without leaving the ground. |
| Cut | 2 | Missing | Plant the outside foot, turn the shoulders and show the receiving hand on exit. |
| Box Out | 1 | Partial | Wide seal exists conditionally. Separate first contact, hold and turn to rebound. |
| Screen | 1 | Partial | Set stance exists. Add brace, contact recoil and a distinct opening step on the roll. |

## Additional gaps outside the Guard manifest

| Family | Existing coverage and missing beats | Native reference |
|---|---|---|
| Double crossover and triple threat | Generic crossover and pump fake. Missing the second transfer, jab, retreat, reset and jab-to-go distinction. | [Handle selector](../Game/Source/T3Hoops/OffenseView.h), [jab tracks](../Game/Source/T3Hoops/TripleThreatMotion.h) |
| Post scoring | Post lean exists. Missing a clear back-down bump, drop-step pivot, shoulder shield and one-arm hook. | Post motion (retired at 5b5603d, `../Game/Source/T3Hoops/PostMotion.h`) |
| Dunk variations | Shared gather and airborne pose with some special overrides. Eight native tracks A, B, C, E, F, G, H and I lack a corresponding eight-way body selection. Prioritize takeoff, ball path, rim contact, hang and landing. | [Dunk tracks](../Game/Source/T3Hoops/DunkTracks.inl) |
| Alley-oop, putback and jump pass | Jump-pass legs and an alley-oop cue exist. Missing clear catch-to-slam, rebound-to-tip and airborne throw transitions. | Athlete view (retired at 5b5603d, `../Game/Source/T3Hoops/AthleteView.cpp`), jump pass (retired at 5b5603d, `../Game/Source/T3Hoops/JumpPassView.h`) |
| Off-ball and loose ball | Running and guarding exist. Missing call-for-ball, deny stance, cut plant, interception catch and loose-ball scoop into a turn. | Athlete view (retired at 5b5603d, `../Game/Source/T3Hoops/AthleteView.cpp`), secondary motion (retired at 5b5603d, `../Game/Source/T3Hoops/SecondaryMotion.h`) |
| Defensive contact | Reach, block, hands-up and stun exist. Missing whiff recovery, fly-by turn, hand-check recoil, two-hand jam, attacker jolt and distinct light versus hard screen impacts. | [Defense brief](DEFENSIVE_CONTACT.md), screen study (local `private-docs/THIRD_PARTY.md#screen-impact-motion-study`) |
| Falls and recovery | Generic low stun and landing compression. Missing directional ankle break, backward fall, seated recovery, get-up, contested stagger and return pickup. | Native reactions (retired at 5b5603d, `../Game/Source/T3Hoops/AthleteView.cpp`), secondary timing (retired at 5b5603d, `../Game/Source/T3Hoops/SecondaryMotion.h`) |

## Signatures and ultimates

The [roster](../examples/roster/players.json) supplies the descriptions below. Six quick-match players have twelve pose hooks in home (studio reference `../Web/src/render/2d/moves/homeSpecials.ts`) and away (studio reference `../Web/src/render/2d/moves/awaySpecials.ts`) code. A hook can be a lean or arm adjustment. It does not prove a complete sequence. The other ten named pairs are expansion work if those players return. The boss row has no named pair in this manifest.

| Player | Signature | Ultimate | Web |
|---|---|---|---|
| Val | Skywire - Launch off the drive for a dunk. | Return to Sender - Sling it to a teammate, catch the lob and windmill a monster dunk. | Pose hooks |
| Camille | Second Sight - Step back left and see every contest coming before your next jumper. | Orbital Three - Soar high and drain a deep three; nearby defenders reel. | Pose hooks |
| Dani | Glass Comet - Hold and release a fast bank-shot three off the glass. | Breakaway Swing - Throw down a one-handed windmill off the drive. | Power_Breakaway_Swing |
| Ji-Yeon | False Exit - Fake a move; if your defender bites, they're slowed side to side. | Vanishing Act - Spin past the defense and throw it down. | Outside web lineup |
| Amara | Roofline - Jump extra high to block near your rim. | No Fly Zone - Reject a dunk or close two near your rim. | Pose hooks |
| Mina | Pickpocket - Dart at the dribbler for one try at stripping the ball. | Hijack - Rip the ball away from a shooter or a special move. | Pose hooks |
| Soraia | Lane Raider - Lunge into a passing lane for one try at the pass. | The Heist - Pick off a pass and start your team's break. | Pose hooks |
| Freya | Glass Cleaner - Shoulder through to box out for the rebound. | Seat Filler - Swat a close shot into the seats and floor the shooter. | Outside web lineup |
| Ruby | Tremor Hook - Load the hip, then drop in a hook shot that's harder to contest. | Seismic Slam - Rise straight up, arc over the hoop and hammer it down. | Outside web lineup |
| Ish | Lookaway Lob - Throw a no-look lob to a cutter; wide open, it's a dunk. | Ricochet - A no-look lob off the glass for a teammate slam. | Outside web lineup |
| Luana | Stampede - Burst forward three strides, bowling defenders aside. | Double Helix - Double spin into an uncontestable fadeaway for two. | Outside web lineup |
| Tala | Lantern Drop - Hold and release a high floater that drops in. | Ankle Tax - Break your defender's ankles, then throw down a monster dunk. | Outside web lineup |
| Defne | Eclipse - Slide in and plant an arm up to smother jumpers. | Total Eclipse - Pin a shot against the glass. | Outside web lineup |
| Nadège | Talon Swoop - Swoop in from behind with a long reaching block. | Raptor Dive - Swoop in on a shot or finish and swat it away. | Outside web lineup |
| Saran | Hex Lock - Trap the dribbler in a hex zone that slows them. | Strip & Flip - Strip the dribbler and flick it to a teammate. | Outside web lineup |
| Jade | Slingshot - Fire a fast outlet pass that gives the catcher a turbo boost. | Air Mail - A frontcourt laser to a teammate for a thunder slam. | Outside web lineup |

**Integration gap.** The rig (studio reference `../Web/src/render/cartoonRig.ts`) consumes the pose overrides. The separate front and behind special effects and the move floor and VFX helpers (studio reference `../Web/src/render/2d/moves/basketballMoves.ts`) have definitions but no callers in the web source reviewed. Test one move at a time before adding more art. Confirm that its tell, action and recovery read without effects.

## Evidence and limits

Six 60-second AI simulations at 60 Hz used seeds 119, 88123 and 42 in both team sizes. A temporary Node probe read the live WASM state and evaluated the web action selector and move classifier. It saw 1,156 chest-pass and 160 bounce-pass player frames choose the same base pass action with no subtype. These are frame counts, not pass counts. A pose label can persist after a play. The audit therefore checked the selector (studio reference `../Web/src/render/cartoonRig.ts`) and bridge (studio reference `../Web/wasm/bridge.cpp`) as well. The bridge exposes the pose string but lacks a general current move clip and normalized animation phase.

This is a source and simulation audit, not a frame-by-frame visual review. Rare moves absent from those runs were judged from source. No gameplay, artwork or timing was changed.
