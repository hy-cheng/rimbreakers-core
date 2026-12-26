# RIMBREAKERS | UE5 C++ to Web transfer audit

**21 December 2026, 00:52 Eastern source cutoff · source and staged data at <workspace> · existing binary sampled separately**

## Decision

[26 proposed drops](#safe-to-drop-doesnt-apply-to-new-game) · [24 engineering tickets](#6-what-we-need-to-do) · [File manifest](#appendix-a--reconciled-file-manifest) · [INI ledger](#appendix-b--every-configured-key) · [Asset ledger](#appendix-c--package-and-recording-ledger) · [State ledger](#appendix-d--per-member-transfer-ledger)

Restore the **gameplay timing data and input decoder first**. A rig cannot show a defender bite that never started, a step-back that became a stationary jumper, or a signature command that was never sent. In parallel, give Web a resolved action and clock per athlete. Keep the simulation authoritative. Follow with ordered events and tactical reads, then expand the lineup and modes.

| Disposition | Confirmed boundary | Consequence |
|---|---|---|
| **FIX (P0)** | Six TimingV2 files absent, plus an unported Trio import | Reads can terminate early, separation disappears, chain and fumble motion degrades, paired tracks cannot sample. |
| **FIX (P0)** | Web builds FCommands directly, skipping FCourtInput | No human Pick, Post, SigHeld or real spin decoding. Trio pad screen/oop and defensive X/RS are misrouted. |
| **FIX (P0)** | Web overrides the pull-up target from 1.00 to 0.50 seconds | Deliberate rule change affecting grading, shot clocks within the action and CPU planning. Establish a native baseline before tuning. |
| **FIX (P0)** | Pose name replaces most per-athlete view decisions | Web receives raw poses, timers, a live screen override and a separate dunk playback record. Most per-athlete takes, synchronized partners, progress and contacts remain unavailable. |
| **FIX (P1)** | Latest state and strings replace transient events and detailed reads | Web guesses banks, breaks, reactions, readiness and route intent. Repeated or simultaneous plays can disappear. |
| **FIX (P2)** | Two fixed exhibitions replace draft, seats and run state | All 17 rows enter the loader. Six distinct athletes are playable through the current entry points. |

**Evidence scope.** Paths below use **G** = `Game/Source/T3Hoops/`, **W** = `Web/wasm/`, **S** = `Web/src/`, **I** = `Game/Config/DefaultGame.ini`, **A** = `ArtSource/Animations/OffenseBasics_v2/`. Bare C++ filenames are under G. Numbers after filenames are one-based source lines. The appendices enumerate the manifest, guarded regions, INI, assets and audio. “Absent” refers to this checkout, “unexported” to the live Web interface. No UE executable, cooked Content tree, native replay trace or complete source art was present to establish frame-equivalence. No rebuild, browser or source edits were used.

**Read-only runtime check.** Node loaded `Web/public/sim/rimbreakers_sim.mjs` and its existing WASM (SHA-256 `220f02e59c1a43f855bad61d2b9196609a726b5536c69c003db5be22a0974222`). Init and both home starts returned 1. Via W/bridge.cpp:591-653, seed 119, 60 seconds, 3,600 steps each, 2v2 finished 2-2 with six possessions and zero sets. 3v3 finished 5-8 with six possessions, five sets called, one reaching its last phase, one denied, one advantage and two open looks. These are smoke observations for that artifact, not balance estimates or certification of the concurrent pick-and-roll rebuild. The QA match uses Harness and ForceAI, so it bypasses real input, the JS reader and drawing. Match.cpp:706-724 explicitly skips sudden death in Harness. Live play still has OT.

## Safe to Drop (Doesn't Apply to New Game)

These are proposed exclusions for review. **No files or functionality were removed.** Approval would cover the implementation in the second column only. The listed behavior stays in scope for the Web hybrid. File inventories below inherit this distinction, including every omitted test, guard, native path and generated binding. A FIX tag calls for reproducing or verifying behavior in the Web implementation. P0 is feel, controls and testability, P1 is presentation, feedback and validation, P2 is roster and modes.

| Disposition | UE-only subsystem, asset or hook | What it did and why Web can leave it behind | Web obligation |
|---|---|---|---|
| **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** | Module and platform bootstrap · T3Hoops.cpp:1-2, T3Hoops.Build.cs:1, I:1-15 | Registered the UE module, maps, cooker and project. Emscripten and Vite own packaging. | FIX (P0) B build integrity |
| **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** | UHT, reflection and generated headers · HoopsData.h:1-43, W/ue_shim/CoreMinimal.h:49-67 | Generated UE metadata and UObject plumbing. Typed Web schemas cover this boundary. | FIX (P1) Q schema checks |
| **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** | Editor commandlets, package saving and asset registry · HoopsData.cpp:332-375,480-639, RulesBake.h:4-11 | Built and saved uassets. Web can consume validated portable tables. | FIX (P0) B/D/E timing, FIX (P1) Q validation |
| **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** | Editor texture streaming and startup gates · HoopsStreamingData.cpp:17-35, CourtTiming.cpp:9-65 | Built streaming metadata and waited for UE PSOs, RHI and shader compilation. Browser assets have their own readiness lifecycle. | FIX (P0) C load and tick discipline |
| **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** | UDataTable, FName pool identities and LoadObject paths · Match.cpp:109-115, Roster.cpp:117 | Located cooked objects by package name. JS needs stable content IDs. | FIX (P1) Q typed table validation |
| **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** | Animation notifies as UObject instances · CourtMarker.h:1-12, Match.cpp:77-83,148 | Scanned UE notify arrays. Numeric marker tables can represent the same gates. | FIX (P0) B deflect and contact times |
| **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** | Persona rig checks and UE root lock at runtime · TrioMotion.cpp:160-219 | Inspected skeleton and bForceRootLock on both UE binds. Web cannot perform asset validation on absent uassets. | FIX (P0) E verify upstream and ship marker/root data |
| **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** | Skeletal meshes, skeletons, clothing, material slots and sockets · Hoops.cpp:509-597 | Bound UE skinned meshes and follower layers. The hybrid draws its own bodies and joints. | FIX (P0) H ball grip and body scale, FIX (P2) U identity |
| **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** | AnimBlueprint, AnimInstance, BlendSpace and sequence seeks · AthleteView.cpp:40-49,306,485,519, RimStride.cpp:2349-2504 | Sampled UE takes on a bone hierarchy. Sprite poses can sample portable tracks and intent. | FIX (P0) G/H/I take, clock, pairing and mirror |
| **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** | UE bone controllers, stride proxies, CMU/optical and upper-body rig tables · CourtPlayback.inl:1-10, RimStride.cpp:940-1116, UpperMotion.inl:199-224 | Drove UE bone transforms. Exact bind-space samples are unnecessary for a different rig. | FIX (P0) H plants, weight, reach and release |
| **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** | Hair springs, native postprocessing and proof passes · CourtSprings.cpp:13-52, FlatCast.cpp:70-134, ValCrisp.h:69-78 | Styled UE hair, materials and lens passes. Web supplies silhouette, accent and motion. | FIX (P1) R visual identity |
| **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** | Camera actor, projection and near-plane engine calls · CourtCameraActor.h:1, CourtCamera.cpp:202-259 | Moved UE camera components and clip plane. Three.js supplies lens transforms. | FIX (P0) F input basis, FIX (P1) P framing |
| **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** | Map packages, load travel and world lookup · I:405-417, TrioFront.cpp:139-192 | Moved between levels using FURL, World and map IDs. Browser scene and match state replace travel. | FIX (P2) T/X side, seed, draft and court rules |
| **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** | UE arena actors and optional TrenchWeather reflection · SolsticeSection.cpp:4, CourtEcho.cpp:13-36 | Controlled scene-specific meshes and a plugin weather actor. There is no corresponding UE world in Web. | FIX (P1) P scene response where appropriate |
| **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** | Goal skeletal hardware, shard mesh transforms and winch samples · ReactiveGoal.cpp:11-69,140-202, ShardLayout.inl:1, Winch.inl:1 | Animated UE goal components and repair parts. The Web hoop has its own geometry. | FIX (P1) N recoil, break and repair timing |
| **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** | Pressure and steal lens materials, paint and primitive assets · TakeoffRipple.cpp:12-55, StealPulse.cpp:9, Hoops.cpp:388-390 | Drew effects with UE materials. Web shaders and canvas already provide the corresponding surface. | FIX (P1) N cue timing and visibility |
| **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** | Canvas/HUD draw calls, packaged atlases and fonts · CompactHUD.cpp:1, CourtGlyphDraw.cpp:1, Hoops.cpp:171,3124-3245 | Painted UE screen elements. Browser layout and vector drawing can express the same reads. | FIX (P1) O legibility, rings and feedback |
| **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** | UE texture paths for badges, floors, portraits, results, cards and banners · HoopsData.cpp:398-409, Hoops.cpp:295-315,495-501, ActionBanner.cpp:29-75 | Looked up native UTexture2D packages. Web can use its own images or vectors. | FIX (P1) O message semantics, FIX (P2) U recognizable rows |
| **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** | Title movie player, reveal sheets, kinetic materials and menu widgets · TitleReveal.cpp:12-63, KineticMenu.cpp:1, LoadingTips.cpp:109 | Hosted the old front end. HTML and Web assets handle navigation and help. | FIX (P2) X onboarding and accessible controls |
| **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** | SoundWave assets, audio components, native mixer and cue package overrides · CourtAudio.cpp:92-154,325-471, FrontAudio.cpp:1 | Managed UE voices, attenuation and recorded overrides. Web Audio owns playback, streaming and volume. | FIX (P1) M event roles, mix and variants |
| **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** | UE music player and game-instance persistence · Music.cpp:178-202,265, MusicPlayer.cpp:124 | Managed native track lifetime and history. Browser clocks and storage cover both. | FIX (P1) M venue, countdown and buzzer sync |
| **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** | PlayerController, FKey, Windows XInput polling and injected devices · CourtControls.cpp:127-175, SeatLobby.h:30-34, VirtualPad.cpp:79-1242 | Read native devices and supplied automation inputs. DOM/Gamepad samples and fixtures replace platform hooks. | FIX (P0) F accurate semantics, FIX (P2) V seats |
| **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** | UE config hierarchy, SaveGame, command-line switches and console registry · CircuitRun.cpp:249-293, Hoops.cpp:4025-4042, CourtReport.cpp:36-60 | Persisted preferences, runs and launch overrides. Browser settings and test options cover the applicable state. | FIX (P2) X/Y saves, FIX (P1) Q explicit defaults |
| **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** | PIE drills, screenshot stages, virtual rails and proof-only branches · Review.cpp:5, SpringReplay.cpp:3, Match.cpp:1734-1842, Strategy.cpp:9-11 | Injected editor-only scenes, traces and capture controls. They would distort live Web gameplay. | FIX (P0) J deterministic scenarios outside live play |
| **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** | UE automation registration, Unreal assertions and report sinks · Appendix A tests, CourtReport.cpp:5-60, CourtFrameProfile.cpp:6-52 | Registered native tests and rendering metrics. Node and Web diagnostics supply the harness. | FIX (P0) J regression cases, FIX (P1) S1 AI measures |
| **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** | UE task, lock and wall-clock wrappers · W/ue_shim/HAL/FileManager.h:1-13, Misc/ScopeLock.h:1-6 | Exposed engine time and concurrency primitives. The present synchronous simulation receives explicit deltas. | FIX (P0) C tick consistency, reassess if threaded |

**Retained by design.** No restoration ticket for trio RB skills/POWER, a direct jab button, an icon wheel, manual chest/bounce toggles or public James selection. These are either deliberately gated or unsupported by the inspected UE control contract. They are not UE-only subsystems being dropped.

## 1. Build boundary

W/build_wasm.ps1:14-31 selects **66 of 268 cpp files** plus W/bridge.cpp. Of 202 exclusions, 147 are dedicated test files and 55 are other units. There are **143 headers**. A recursive literal include walk from these sources reaches 71 native headers and 13 of 30 inlines before preprocessing. Two of those inlines are editor-only proof code. Headers are included by callers, never independent build inputs. Appendix A identifies each file. The script uses the source directory for quoted includes before its -I search, so Match.cpp:21 resolves the local CourtMarker.h, with notification support supplied by the shim.

**Retained.** Match, Basics, Behavior, contact, defense, dribbling, shooting, pass/loose-ball physics, charge, Roster, SetPlay, Strategy, TeamPlay, screens, help, the AI units and all four Trio simulation units are selected. The presence of a unit does not establish usable data or an exposed API. ChargeRules.cpp:2 guards its implementation, for example. The observed set counters and the live `Screen_Set` override already cover part of pick-and-roll.

### What was in the 55 omitted units

| Disposition | Native location | Non-rendering work that must be preserved or deliberately replaced |
|---|---|---|
| **FIX (P0)** | AthleteView.cpp:88-520,548-886,1445-1672 · RimStride.cpp:318-498,940-1116,2349-2504 · CourtSprings.cpp:13-52 · FlatCast.cpp:70-134 | Chooses takes by priority, hand, body, role and timing. Seeks markers, pairs participants, derives contacts, applies travel/upper-body transitions, hair response and saved style. Web has independent procedural art and IK. |
| **FIX (P0)** | Hoops.h:33 · Hoops.cpp:633-688,716-850,2157-2166,2229-2289,3124-3245,3947-4042 | GameMode/HUD host coordinates starts, seats, pre/post-step diffs, input, highlights, camera, audio, feedback and settings. A direct Step call omits that orchestration. |
| **FIX (P0)** / **FIX (P2)** | CourtControls.cpp:5-246 · CourtSeats.cpp:131-242 · SeatLobby.cpp:72-155 · CourtGlyphs.cpp, CourtGlyphDraw.cpp, InputDisplay.cpp:131-279, PadProbe.cpp:65 | Context decoding, chord arbitration, per-device state, seat ownership, glyph choice, feedback for refused actions. |
| **FIX (P1)** | CourtCamera.cpp:9-259 · CourtHeadroom.cpp:1 · DunkHighlight.cpp:1 · AthleteView.cpp:1669 · CourtTiming.cpp:9-65 · CourtFrameProfile.cpp:6-52 | Filtered and held input basis, flip confirmation, ground and air framing, near clipping, headroom, showcase eligibility, warm-up, frame pacing and measurements. Web has its own sideline/2k camera and bounded catch-up. |
| **FIX (P1)** | CourtAudio.cpp:45-480 · Music.cpp:46,178-202,265 · MusicPlayer.cpp:124 · FrontAudio.cpp:1 · FinalCountdown.cpp:1 | Notify cues, mix priority and concurrency, venue and history, regulation-aligned tracks and countdown. |
| **FIX (P1)** | ReactiveGoal.cpp:69-202 · TakeoffRipple.cpp:12,55 · StealPulse.cpp:9 · CourtEcho.cpp:13-36 · SolsticeSection.cpp:1 | Goal response and repair phases, event-driven effects, venue feedback and presentation synchronization. The break decision still runs in Match. |
| **FIX (P1)** | ActionBanner.cpp:29-129 · CompactHUD.cpp:1 · PlayerRing.cpp:1 · SkillBanner.cpp:8 · TopGrade.cpp:4-62 · TrioCues.cpp:3-129 · LegendarySplash.cpp:1 · Results.cpp:1 | Event selection and retention, readability, target preview, assignment and route hints, player/ability status, release feedback and results. |
| **FIX (P2)** | HeroDraft.cpp:11-82 · TrioFront.cpp:8-192 · Watch.cpp:7-38 · KineticMenu.cpp, TitleReveal.cpp:12-63, LoadingTips.cpp:109 | Format choice, draft and rematch/shuffle logic, travel serialization, menu navigation, intro and control-aware tips. |
| **FIX (P2)** | CircuitData.cpp:26 · CircuitRun.cpp:45-293 · CircuitChoices.cpp:54-248 · CircuitMatch.cpp:17-100 · CircuitScreen.cpp:1 | Catalog, seeded draft, contracts, cards, upgrades, saves, rewards, run-specific match setup and intervening choices. |
| **FIX (P0)** / **FIX (P1)** | HoopsData.cpp:4-466,480-635 · HoopsStreamingData.cpp:3-35 · T3Hoops.cpp:1-2 | Editor bake, validation and asset binding need a portable equivalent. Texture-streaming preparation and module bootstrap are engine-specific. |
| **FIX (P0)** | ArcProof.cpp, PlayLab.cpp, Regulation.cpp:4-423, Review.cpp, SpringReplay.cpp, VirtualPad.cpp:79-1242 | Proof scenes, scripted input, replay and assertions. Regulation.cpp is a harness. Actual clock handling remains in Match.cpp:1432-1443. |

**FIX (P0)** **Build risks.** W/build_wasm.ps1:32-49,62-69,84-108 compares cpp times, CoreMinimal.h and two bridge inlines. Other native headers, shim headers, generated tracks and compiler options can change without invalidating dependent objects. The generator is not invoked. Staging copies into an existing directory and embeds the whole tree, allowing stale optional files to survive. The explicit linker list lacks four functions used by JS, but KEEPALIVE at W/bridge.cpp:486,534,557,564 works. The sampled module exposed all 18 functions, including shot window, archetype, max fuel and the optional playback pointer. Treat export-list drift as a maintenance risk.

## 2. Data and shim

All **ten** staged files under W/build/data matched their root-relative source bytes. W/build_wasm.ps1:85-91,106 embeds eight design JSONs, I and optional A/Guard/clips.json. W/ue_shim/Misc/Paths.h:5-10 maps /data/Game and its Config directory. The A tree here contains Guard only. Simply extending Copy-Item cannot restore missing source data.

### Missing inputs and actual fallback

**FIX (P0)** Paths in this table are relative to A/TimingV2/. W/parity_data_loader.inl:33-36 silently returns an empty art object on failure. Its Ready check at 541-546 tests charge availability when enabled, spin MaxS, gravity and risk bands. It has no completeness gate for these seven files or even the base move map.

| Disposition | Missing files | Native requirement → Web reader | Runtime consequence |
|---|---|---|---|
| **FIX (P0)** | `Guard/branches.json`, `Forward/branches.json` | HoopsData.cpp:118-121,242-274,311-327 → W/parity_data_loader.inl:403-410,413-483,532-538 | No authored transition root, resume frame, rig-specific spawn or fumble take. Generic Fumble, duration max(free flight, remaining span), live ball and estimated exit remain. Chain destination and risk roll still run. See HandleRisk.cpp:238-269,289-321 and Match.cpp:1650-1656. |
| **FIX (P0)** | `DefenderReact/profiles.json` | HoopsData.cpp:123-169 → W/parity_data_loader.inl:176-239 | Scalar tune and pair names survive. Missing root, wrong plant, recover and visual cues make the ordinary/severe read resolve early, SetBite return and visual responses skip. See DefenderReact.cpp:70-95,151-163,224-228,278-315. Affects actual separation, locks and visibility. |
| **FIX (P0)** | `StepBack/profiles.json`, `StepBack/Guard/shots.json`, `StepBack/Forward/shots.json` | HoopsData.cpp:170-241 → W/parity_data_loader.inl:242-304 | Stick thresholds and handedness survive. No side × stagger profile, hop root, plant, gather, release or rig sockets. StepBack.cpp:42-74 turns a regular request into a stationary jumper and skips the card hop. Require all four combinations (bitmask 15). |
| **FIX (P0)** | `Trio/profiles.json` | HoopsData.cpp:459-463, TrioMotion.cpp:35-219 → no Web reader at all | Native editor additionally requires both Guard and Forward packages under /Game/Hoops/{bind}/TimingV2/{clip}, skeleton and forced first-frame root lock. T.Trio stays empty. Requests and AI routes can still exist (TrioPlay.cpp:9-97), but Enabled is false and resolver lacks profile + MoveTiming roots (TrioMotion.cpp:222-224,364-368,398-422, AthleteView.cpp:852). |

**FIX (P0)** **Trio manifest.** TrioMotion.cpp:12-31,133-158 requires Trio_ScreenSet, Trio_ScreenRoll, Trio_ScreenPop, Trio_FightOver, Trio_GoUnder, Trio_ScreenBump, Trio_BoxOut, Trio_BoxPinned, Trio_BoxSpinOff, Trio_HelpStunt, Trio_RotateSlide, Trio_Closeout, Trio_VCut, Trio_Backdoor and Trio_RelocateJog. Preserve partner markers, loop policy, two-foot holds, mirror, plants, root offsets and transitions. Bake verified neutral data on the asset-owning machine. Do not pretend the empty shim can validate UE skeletons.

### Data that made it across

| Disposition | Input and native comparator | Web disposition and residual risk |
|---|---|---|
| **FIX (P1)** | design/ABILITIES_V2.json:1-2162 · HoopsData.h:29-43 · HoopsData.cpp:372-419 | W/bridge.cpp:77-115,183-187 creates DT_AbilitiesV2, resolves answer names and registers both tables. Compared the union of **238** top-level row keys against W/generated_data_loader.inl:4-265. Name is the row key and UltimateTiming is handled separately. Remaining keys have generated matches. W/parity_data_loader.inl:128-173 handles Dani, Ji-Yeon, Luana and Tala markers. This is key coverage, not validation of all typed values. Unknown answers are retained. Boss invariants, duplicate ultimates, missing clips and StarBadge/StarFloor binding checks are omitted. HoopsData.cpp:536-610 also checks 17 rows, James, every primary, budget, version, tell, poke, ordered markers, stat bounds, distinct lines, 420-point public builds, role/star validity and nine attackers. Mirror these in Q. |
| **FIX (P1)** | design/AI_TUNING.json:1-130 · AIImport.inl:3-129 and equality checks from 133 | W/bridge.cpp:41-66,143-181 and W/generated_data_loader.inl:267-597 flatten keys case-insensitively via FName. Matched **295** numeric/boolean key paths after flattening (decision 11, drive 45, shot 12, pass 18, partner 35, defense 40, ability 16, verification 19, sharedReference 99). Verification lineup is separate. notes, run and balance are outside both import contracts. Derived pass speeds and meter fields remain. Web skips strict schema, scalar/array size, range, monotonicity, shared-rule, lineup and roster consistency checks. A failed section can leave defaults. |
| **FIX (P0)** | design/ROUND3_TUNING.json:1-99 · HoopsData.cpp:17-117,434-458 | All 28 expanded Crossover keys have setters (W/generated_data_loader.inl:598 onward). W/bridge.cpp:121-141 ignores setter failure. HandleMoveTimeScale and Spin, Quick, Hesitation, Euro_Step profiles feed W/parity_data_loader.inl:484-531. Invalid entries can be skipped. Match.h:333-337 returns DefaultTiming on a miss. |
| **FIX (P0)** | A/Guard/clips.json:1 · design/HANDLE_RISK.json:1-12 · design/SPIN_GESTURE.json:1-11 | Guard has 45 top-level entries, not 45 guaranteed loaded moves. W/parity_data_loader.inl:306-410,484-531 filters OB_ names, handles repeats, legacy profiles, exposure/cancel, normalized roots, bounce and spin directions. Missing Guard returns early after scalar tuning. Match.cpp:149-159 still installs default, signature and double-cross timing. |
| **FIX (P0)** | design/DEFENDER_REACT.json:1-10 · design/STEP_BACK.json:1-7 | Thresholds, offsets, reaction IDs, LeftHanded and selection tuning load separately from the missing tracks above. Data-driven activation without tracks is insufficient. |
| Retained | design/CHARGE.json:1-48 · ChargeRules.cpp:2-85 | W/parity_data_loader.inl:82-126,549-563 imports policy, costs, availability, format scales, refill, awards and caps. SpecialEconomy.cpp:4-12,37-69,175 uses the earned economy. Missing/unsupported charge with earned specials enabled blocks initialization. |
| **FIX (P1)** / **FIX (P2)** | I:1 onward · Match.cpp:94-199,219-285 | W/bridge.cpp:71-75 loads I once. Base still sets ForwardRig and affects effective Handle. Match and BasketballFirst set both formats to 180 regulation, 18 possession, 8 offensive board, 0.92/0.58/0.80 flight, 0.72/0.78 speed scales and 1.20 sprint (I:532-538,591-605). An explicit match length overrides regulation. Detailed key inventory below. |

**FIX (P1)** W/gen_data_loader.py:4-31,38-92 uses a line-based USTRUCT/UPROPERTY parser, selected nested types and float/float-array AI sections. Unsupported types and formatting changes can disappear silently. W/bridge.cpp:68-75,183-189 caches successful init. There is no hot reload or provenance check. design/characters.json and design/ULTIMATE_REACH.json have no runtime read in the inspected native import chain. Do not substitute them for the roster or invent dependencies. Generated tables such as TripleThreatMotion.h:4, AlleyLayers.inl:1, GuardFootwork.inl:2, HandlerTracks.inl:1, JumpShotTracks.inl:5 and PowerDunks.h:24 carry baked data even when their authoring JSON is absent.

### Shim consequences

* **FIX (P1)** W/ue_shim/CoreMinimal.h:49-67,112-120 disables editor and automation, erases reflection and UE_LOG, makes ensures boolean-only and checks abort. Missing track warnings and many diagnostics are silent. The editor-only bake is a dependency of native cooked data. Editor capture scripts and proof scenes are separate from gameplay.
* **FIX (P0)** CoreMinimal.h:1250-1275 and Engine/DataTable.h:1-24 implement an in-memory registry/row store. Only /Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2 and /Game/Hoops/DT_Rules.DT_Rules (row QuickMatch) are registered. Match.cpp:77-83,148 reads /Game/Hoops/Athlete/Swipe.Swipe, cue deflect_start. It always takes **0.10 s** here. The native notify value is unavailable, so a numerical difference is unproven. Animation/AnimSequence.h and Animation/AnimNotifies/AnimNotify.h supply types, no asset population.
* **FIX (P1)** / **FIX (P2)** CoreMinimal.h:1277-1365 lowercases sections/keys, keeps last scalar, appends + arrays, ignores - and ! and does not separate filenames or merge UE hierarchy. No persistence. CoreMinimal.h:1366 onward returns empty command line, false Param/string/int Value, with a real float tuple parser used by DribbleRead.cpp:42-46. Match.cpp:175-199,257-260 thus defaults to level -1, passives on, no tier boosts or basics command-line mode.
* **FIX (P1)** Validate name and stream behavior in Q. CoreMinimal.h:403-450,898-925 provides case-insensitive interned names and a seeded stream. Numeric indices depend on intern order. Never export them as stable clip IDs. Json.h:132-147,229 is a small parser with per-code-unit Unicode handling. HAL/FileManager.h:1-13 supplies zero app/platform time, HAL/IConsoleManager.h:1-11 retains defaults, Misc/ScopeLock.h:1-4 has no locking. InputCoreTypes.h and Engine/EngineBaseTypes.h provide types only. Algo/RandomShuffle.h uses its own fixed 1337 stream. These are compatibility limits, not evidence of changed match RNG or a stopped game clock. Frame deltas drive Step.
* **FIX (P0)** / **FIX (P2)** Game/Config contains only DefaultGame.ini here. No DefaultInput.ini, per-user GameUserSettings.ini or native asset packages. Missing [CourtControls] bindings are recoverable from CourtControls.cpp:5-44 and CourtControlsTests.cpp:31-70. User preference keys, unused config, package templates and audio are enumerated below.

## 3. Snapshot contract and missing signals

**FIX (P0)** **Wire inventory.** W/bridge.cpp:192-232,355-439,486-494,530-589 → S/sim/types.ts:1-116 and S/sim/wasmClient.ts:4-72,103-218. All named snapshot slots have corresponding JS reads. The ABI reserves **252 32-bit words (1,008 bytes)** even in pairs. There is no version, size negotiation, sequence or timestamp separate from the clocks. JS derives index and team and caches metadata on start.

| Offset in words | Contents, in wire order |
|---|---|
| 0-19, int | phase, teamSize, playerCount, score0/1, team, owner, selected, human, ot, paused, made, rimHit, blocked, sky, oop, ultimate, perfect, power0/1 |
| 20-35 | time, clock, live, freeze, flash, pop, ballX/Y/Z, courtLen/Wid, threeRadius, rimInset, reboundX/Y (float), hasRebound (int) |
| 36 + 28i, six float records | x/y/z, vx/vy, faceX/Y, fuel, meter, maxMeter, air, hold, lay, crossAge, reach, stun, down, lock, stance, palm, planted, sprinting, hot, chain, sigReady, ultReady, points, dunks |
| 204 + 8i, six mixed records | shotCue (int), shotProgress, shotSweetSpot, shotWindow, shotChancePct, shotCoverage and shotGradeTag (int), shotGradeAge. JS converts grade to text, using coverage for untimed attempts. |
| Optional playback | Separate 104-byte block, ten words then clip[64]. Elapsed, duration, takeoff, apex, catchAt, index, caller, poster, power, roll. S/sim/types.ts:67-80 and S/sim/wasmClient.ts:103-106,165-179 alias the phase markers to dunk timing when applicable. |
| Other getters | Banner, Message, Id, DisplayName, StarArchetype, MaxTurbo, Pose or Screen_Set, SignatureName, UltimateName, live target and green half-width. QA is a separate string. |

**Concurrent change verified.** W/bridge.cpp:233-285,355-359,534-538 now supplies phase elapsed/duration, conditional caller, Orbital Three takeoff/apex and owner dunk data. It snapshots entry RNG without another draw. Ordinary dunks use a track/fallback name and index. Ultimate dunks use UltimatePrimary and only selected kinds expose a take index or catch marker. An ordinary alley uses Alley.Apex for catchAt. S/render/3d/takeoffWave.ts:115-124 reads takeoff. S/render/2d/ball.ts:28-33,70-77 calls S/render/2d/dunks/playback.ts:26-34,58-76, which uses seeded Web pools and remaps special names. This is a real partial port. It is not a general per-athlete animation channel.

**FIX (P0)** / **FIX (P1)** **Lossy conversions.** Height(i) supplies player z. Ball Z is rate-limited to 16 m/s whenever dt > 0 outside Loose and GatheringLoose, including Shot and Pass despite the comment (W/bridge.cpp:386-391). Freeze combines Freeze, HoldFrame and LegendaryLeft by max. Power counts full segments. Meter is ultimate Charge/ChargeCost. Ready is affordability (Match.h:915-918), as is ultReady, unlike CanFireUltimate and UltimateBlocker (Match.h:796-816). Made is sampled at release and hasRebound is the predicted miss during Shot, not confirmed score, pickup, or rebound ownership (Match.cpp:978-985). Do not use these as contact edges.

**Second runtime probe.** With the same artifact, _sim_start(0,119,180,1,n), 10,800 zero-input ticks at 1/60, reading the pose getter for every slot after every step, yielded 1,149 Screen_Set player-ticks in pairs and 729 in trios. Both runs returned Celebrate_Score, Frustrated_Miss and Rebound_Catch. Playback clips also included Dunk_F, Power_Drop_Step, Dunk_A and PartnerMonsterDunk in pairs, Power_Drop_Step and Dunk_Tomahawk in trios. These strings are genuinely transmitted. They do not encode playback phase. A player-tick is one slot at one sample, not one pick.

### 3a. Action and animation

**FIX (P0)** The native view is a priority selector and time mapper. W/bridge.cpp:568-574 makes one explicit substitution, ScreenUse::Planted → Screen_Set, and otherwise returns A[i].Pose. S/render/cartoonRig.ts:15-31,83-147 and S/render/2d/moves/basketballMoves.ts:96-178 classify by phase, message, motion and elapsed time since a changed string. Consecutive identical takes and held or warped time cannot be reconstructed reliably.

| Disposition | Native inputs and decision | What the Web presentation loses |
|---|---|---|
| **FIX (P0)** | Match.h:101-132,164-205,254-278 · AthleteView.cpp:88-201,253-366,656-730 | MoveClip vs Pose, PoseTime remaining vs authored age, FinishClip/Age/Lift/Land/Origin/Axis, facing basis, hand, mirror, body rig, contact markers, take restart, overlays and priority. No common start serial or source time. Preserve clocks even if the art differs. |
| **FIX (P0)** | TripleThreat.cpp:224-251,277-388 · AthleteView.cpp:403-452,808-816 · RimStride.cpp:1058-1116 | ThreatState move, side, age, fake count, marked defender and read result. TT_Catch/CatchMirror, TT_Hold/HoldMirror, TT_Jab_L/R, TT_Pump, TT_Reset and opposite-side TT_Go_L/R are view decisions. No dedicated TS paths. Generic PumpFake/OB_Pump_Fake is partial. |
| **FIX (P0)** | DefenderReact.cpp:70-95,151-163,224-315 · AthleteView.cpp:289-307,403-412 | Bite clip, CatchSide, Lunge, Elapsed vs Age, wrong plant, recovery, severity, earned space, swipe-miss/chase response and GuardState. TT_BitePump, TT_RecoverPump, TT_BiteJab_L/R and TT_RecoverJab_L/R need real timing data first. Lock/Stun alone cannot select these. |
| **FIX (P0)** | Contact.cpp:544-615,722-748 · HandleRisk.cpp:158-269 · Match.h:125-193,677-681 | StickCross, DoubleSide, hand transfer, Link source/destination/age, repeat, clean chain, SigMove/Id/serial, read outcome, exposure, dribble/handle phase and LastFumble serial/socket/velocity. Web infers spin/step-back from text and uses crossAge. It loses precise plant, bounce and safe-cancel windows. |
| **FIX (P0)** | SetBook.h:9,63,92,116,122 · SetPlay.cpp:727-765 · PostUp.cpp:26-105 · AthleteView.cpp:153-168 | The offensive Elbow job is Seal and can drive a Post command. This differs from Glass box-out Seal/Sealed/Rival and defensive GuardState.SealLeft. No assignment, back-down mark, drop direction/age or hook state. Power_Drop_Step in the dunk sidecar does not mean Post.Drop. The pose classifier maps that string to generic postup if it appears as a pose. The native selector can choose it without setting Pose. |
| **FIX (P0)** | Contact.cpp:19-35,123-146 · TrioPlay.cpp:9-97 · TrioMotion.cpp:267-305,364-422,460-505 · RimStride.cpp:2485-2504 | Set is visible. Approach, paired navigator, over/under/bump, slip/roll/pop, contact outcome, interruption, plant mask, root, blend-in, spin-off, help and rotation are missing. Planted can also represent a shooting passive. A single boolean cannot identify a paired screen. |
| **FIX (P0)** | PassFacing.cpp:45-115 · JumpPass.cpp:4-67 · Match.h:206-222,643-659,694-699,737,884-903 | Receiver, targeted aim, Throw hip/look/wrap and release, pass subtype, alley plan/catch/underthrow, jump-pass hand, lift and landing, catch boundary and spill. Pass names can survive. Web heuristically detects jump passes from chest pose and height. |
| **FIX (P0)** | Glass.cpp:26-182 · AthleteView.cpp:738-761,1502 · Match.h:198-205,820-824 | Leader, rank, takeoff, seal contest, catch time, winner, Put and EFinish::Putback. S/render/2d/valReceive.ts:28 and cartoonRig.ts:83,234 special-case Val. basketballMoves.ts:132 folds Putback into layup. Generalize the full sequence to every athlete. |
| **FIX (P0)** | Basics.cpp:208-267 · Match.cpp:945-996 · AthleteView.cpp:275-281,548-759,802-816 | CatchJumper, CatchFloater, FloatShot, Hook, Fade, StepBack, lay variant/hand/contest, Euro vs running/contact, run-in, cut, warped lay elapsed/button/ground rate, release lift and follow. TS estimates Euro from lateral velocity, fade from range drift and hook as postup (basketballMoves.ts:115-140). |
| **FIX (P0)** | Match.h:672-675,988-997 · Match.cpp:619-633,657-675 · AthleteView.cpp:329-366,548-603 | The sidecar preserves takeoff, apex, locked-poster flag, selected indices and a dunk key. Missing are distinct DunkActor, root, paired defender, poster variant, synchronized progress, exact hang, let-go, landing, monster and reactions. Ordinary Web pool selection can diverge from the simulation take. |
| **FIX (P1)** | Match.cpp:659-687 · SecondaryMotion.h:75 · AthleteView.cpp:193-261,341-366 · Hoops.cpp:688 | Celebrate_Score, React_Wave, Frustrated_Miss, seated recovery, sparks, knockdown, highlight beats and caller/receiver follow-through need duration, priority and role. No dedicated celebration classifier in cartoonRig.ts:15-30. |
| **FIX (P1)** | SigMoves.h:296-350,433-438 · Match.h:126-132,841 · S/render/2d/moves/homeSpecials.ts:22-50, awaySpecials.ts:18-63 | Team-gated per-ID overrides use local clocks and legacy names. Examples include Needle Rush/Facing Snatch vs Mina’s Pickpocket/Hijack and Cut Thread/Dead Angle vs Soraia’s Lane Raider/The Heist. Some strings are internal aliases. activeSignature/activeStop compare live copy (basketballMoves.ts:33-43). Use stable move IDs, caller/target and authoritative stage instead of copy or team. |

### 3b. Audio, impact, camera and VFX

**FIX (P1)** S/main.ts:187-207 updates audio per fixed tick, then renders camera and VFX once after up to six ticks. S/audio/sfx.ts:197-314 and S/render/vfx.ts:80-208 compare state and strings. This loses intermediate edges even at 60 Hz if two events overwrite Message inside one Step. There is no general event queue. Keep existing banks, effects, crowd and score-delta confirmation.

| Disposition | Native site | Missing payload or timing |
|---|---|---|
| **FIX (P1)** | Match.cpp:361-381,959-985 · Hoops.cpp:744-793,805-806 · LooseRace.cpp:21-60 | Bank, Scoop, shooter, Origin/Goal, swish vs glass/kiss vs iron, side and contact point. UE cues bank/kiss at 75% of flight. Elapsed/Duration now exist, so the bank and scoop flags are the immediate gap. sfx.ts:259-264 guesses from position/height. The loose-ball solver has incoming normal velocity locally, **no persistent universal impact-speed field**. Instrument actual contacts there, distinguish scripted markers and predicted makes. |
| **FIX (P1)** | Match.cpp:619-633,1518 · Match.h:338-352,967,988-993 · CourtAudio.cpp:330-336 · ReactiveGoal.cpp:69-202 | BrokenEnd, Repair, CrewTime, poster/monster, hang release, victim/fall mask, goal side and repair. Web guesses hot/ultimate dunks, plays shatter/crash at 0.09/0.44 s (sfx.ts:211-225). Native 1.80 → 1.68/1.35 means 0.12/0.45 s and includes monster posters and qualifying long power dunks. No separate general glass-shattered boolean established. |
| **FIX (P1)** | Match.h:374-423 · Contact.cpp:123-146 · ScreenContact.cpp:13-173 · Hoops.cpp:724-730,807-850 | ScreenCall vs actual hit, setter, defender, screen result, laid out, box seal, ankle, body collision, steal subtype, swat/glass pin, high grab, block jump stacks, turbo, cue actor. A latched ScreenHit lacks per-contact identity. |
| **FIX (P1)** | CourtAudio.cpp:45-154,236-325 · Hoops.cpp:773-850 · Match.h:677-699 | Per-actor recorded alternates, notify crossings, cut/plant, bounce phase, release/catch, special activation vs defense wall, green cue ownership, pitch and cooldown. Web has approximations, including actual samples. Preserve the explicit no-ready-loop policy tested at CourtAudio.cpp:656. |
| **FIX (P1)** | CourtAudio.cpp:337-471 · Music.cpp:178-202,265 · FinalCountdown.cpp:9-48 | Regulation clock edge vs delayed Final, last-ten ticks, rising pulses, stomp/chant, roar, buzzer tail, venue, music cue-in/crossfade, rail and tell filtering. sfx.ts:235-256 keys horn to Final. Test an airborne horn attempt and OT independently. |
| **FIX (P1)** | CourtCamera.cpp:34-259 · Hoops.cpp:353-368 · DunkHighlight.cpp:1-40 · CourtHeadroom.cpp:1 · S/render/court.ts:14-167 | UE mode-specific pitch/FOV, handler/ball lookahead, foreground clipping, air headroom, end confirmation and highlight eligibility/cooldown are not imported. Web implements its own tracking. Missing Shake, StopLeft, LegendaryActor/Left, hold, paired dunk detail and contact timing constrain accurate cuts and hitstop. |

### 3c. HUD, tactical and AI telemetry

* **FIX (P1)** **Set and defense.** Match.h:356-361, SetPlay.h:8-24, SetPlay.cpp:102-219, AIScreenUse.h:9-29 and TrioPlay.cpp:355-456 hold Audit.Set trip/index/phase/mirror/slots/exit, Audit.Trio, picks, coverage switch, marks, route clocks, pass windows and plans. Only QA aggregates are exported. TrioCues.cpp:25-76 computes live/committed pass target, oop, reciprocal mark and screen/roll cues. S/render/hud.ts:70-109,129-149,264-278 cannot distinguish these. Keep opponents’ private plans in diagnostic mode.
* **FIX (P1)** **Shot quality is partially transferred.** W/bridge.cpp:294-353,522-527 captures OnRelease only for GMatch, estimates live chance, uses full green width normalized by span and expires grades at 1.1 s. S/render/2d/shotMeter.ts:40-82 displays coverage, percentage and grade. ShotOpenness.h:10-39 and ShotOpenness.cpp:147-189 contain continuous Team/Top, Defender, Contesters, GapM, HandUp, WideOpen, Earned/Source, GoodS, bonuses/costs and signed offset. Web splits native Contested at Team ≥ 1 into two labels. It omits those details plus rating, deep penalty, points and release socket. Share the native estimator to avoid divergence from Match.cpp:961-979, especially untimed layups.
* **FIX (P1)** **Abilities.** Match.h:338-352,374-423,534-535,796-816 and InputDeny.cpp:1-15 expose state, earned grants, denials, legal use and reasons beyond cost. LeftMargin (TrioSkills.cpp:101-114, Hoops.cpp:3149-3164) projects opponents from Camille’s ReadTimer. Moves.cpp:101-126 and Contact.cpp:296 tie it to the retained skill path. A TS effect named Left Margin is not that mask/forecast. Do not force a retired skill into 3v3. Also missing are per-slot signature loadout, passive, Buff/Slow, HeavyLegs, Hex team/position/duration, charge progress, legendary freeze subject and active stop participants.
* **FIX (P1)** **Notices and results.** Match.cpp:361-381,1348, LegendaryFreeze.cpp:22-26, Match.h:338-348,682-699,735,976-980 and ActionBanner.h:4 distinguish Actor, Last, Notice, Reason, RejectTime, reset type, turnover counts, action kind, victim and occurrence. Poster, Slam, Three, Rejected, Ankles, Buzzer, LaidOut, Tipped, Stolen and Ultimate are richer than message text. Web does show recent text and bounds status. It lacks structured whistle/turnover/denial data, fresh IDs and live steals, blocks and ultimates, despite QA printing them. Violations is also used for harness checks (Match.cpp:1942), so do not interpret it as a whistle enum.

## 4. Input and control parity

**Native path** · CourtControls.cpp:5-44,91-246 → CourtCamera.cpp:9-32 → SpinGesture.cpp:1-85 → Hoops.cpp:2229-2289 or CourtSeats.cpp:131-242 → Match.cpp:1598-1609,1716-1721,1843-1877 → Contact.cpp:417-765. Keyboard/pad tokens below are test expectations from CourtControlsTests.cpp:31-89 and ControlsGuide.h:59-99. The missing GInputIni prevents verification of every shipped alternate.

**FIX (P0)** **Web path** · S/input/controls.ts:4-43,60-204 → S/sim/wasmClient.ts:75-96 → W/bridge.cpp:496-527. Bits 0-15 match on both sides in order Turbo, Pass, Shoot, Release, Reach, Jump, Ultimate, Special, Stance, Palm, Lob, ShootHeld, CallScreen, SpecialUp, SkillHeld, Analog. Two vectors and spin are separate. Compared with Match.h:72-90, **SigHeld, Post, Pick, PlainLob, Pause, ScreenEdge, OopHeld, ScreenCalled, GoUnder, PassTarget, Take and ContextFamily** are absent from Step input. Pause has a separate API. ScreenCalled/GoUnder are AI navigation (Steering.cpp:191-192). Take/ContextFamily are internal choices. Keep those internal unless building a test interface.

| Disposition | Operation | Baseline → current Web behavior and impact |
|---|---|---|
| **FIX (P0)** | Move, turbo, camera | UE sums keyboard and LS, clamps, flags analog and reads StickCurve (I:1053-1057). Web WASD **or arrows** takes priority over LS >0.2, Shift/RT works, analog speed still reaches C++. Web rotates by current 2k matrix. UE holds yaw through changes until neutral/deflection, locks flick basis and resets on handoff (I:219, CourtCamera.cpp:9-32). |
| **FIX (P0)** | Context dribble and advanced stick | F/B face is Pick. Arrows/RS are separate dribble directions. UE samples the full gesture with neutral, buffer and reversal, decodes spins before world rotation. Web L/B face emits Reach plus a movement-derived flick (default +Y), RS emits normalized threshold/reversal pulses at 0.55/0.35. No raw stick history, no Pick, spin always defaults to 0 (S/sim/types.ts:118-161). Simple crosses work. Context, paid B, buffered chains, controlled double return and spin diverge (Contact.cpp:544-615,722-748, HandleRisk.cpp:109-154). |
| **FIX (P0)** | Shoot, tap fake, catch | Space/X → J or Space/X with buffered press, held and release. Basics.cpp:108-120,227-253 still handles early release/pump vs committed shot. Turbo approach can defer a finish (Contact.cpp:678-712). Web lacks UE ShotKey/SkillKey ownership checks and catch reassignment (Hoops.cpp:2251-2289). Test a complete inter-tick tap, release after switch, catch-and-shoot and blur. |
| **FIX (P0)** | Triple threat | Manual idle catch can settle. Manual action relinquishes that state (TripleThreat.cpp:231-251). AI chooses jab/pump/rip and reads (277-388). No dedicated native human jab button established. Restore visible cues and the real decoder. Treat new direct jab bindings as a design change. |
| **FIX (P0)** | Post, block, rebound | Q/Y edge jumps, held Jump supplies Post on offense. Web U/Y only sends Jump. Back-down, held post plus shot, drop and paid Y post unavailable to human control. Block/rebound edge remains. See PostUp.cpp:26-105 and Contact.cpp:639-669. |
| **FIX (P0)** | LT signatures and lockdown | UE Ctrl/LT → SigHeld on offense plus face slots X/A/B/Y, Stance on defense. Costs turbo (I:1143-1155). Web C/Ctrl/LT sets Stance on both sides. This can affect Brace and shot choice and never activates SigHeld. Preserve lockdown and defensive assistance (Defense.cpp:210-311). |
| **FIX (P0)** | Pair vs trio shoulders | In pairs R/RB is Special and T/LB Ultimate. In trios R/LB is Ultimate and T/RB screen. Web E/RB always Special, Q/LB always Ultimate. Pair skill press/hold/up works. In trios Match.cpp:1719 drops Special/SpecialUp. Pad RB is effectively wasted. RB skill retirement is intentional (Match.h:828-831, SkillsRetiredTests.cpp). |
| **FIX (P0)** | Call vs set a screen | Web keyboard B calls through bit 12. Match.cpp:1843-1850 validates owner/cooldown and calls AI. UE trio pad RB arms a 0.5 s pending call, canceled by pass, possession or handler change (CourtControls.cpp:207-228). No such Web timer or pad call. Setting a screen is a distinct off-ball stationary stance/brace or route check (Contact.cpp:19-35,123-146). Native offense Decode also clears Stance. No proof of a dedicated human set-screen button. |
| **FIX (P0)** | Pass, lob, jump pass | E/A → K/A. Directional choice survives. Pair turbo+A and keyboard Shift+pass remain. Native trio pad uses RB+A. Web uses RT+A in both formats. Missing OopHeld loses the explicit human cut/roll preference even where turbo produces a lob request (PassFacing.cpp:60-81). No PlainLob, receiver lock or explicit target through ABI. CourtSeats.cpp:211-219 computes PassTarget from intent. No native icon wheel established. Chest/bounce/skip are kit and distance choices (PassFacing.cpp:45-50, Basics.cpp:525), not proven separate buttons. JumpPass.cpp:4-27 still accepts Pass when eligible. |
| **FIX (P0)** | Defense, steal and switch | Native Shoot becomes Reach, held RS becomes Palm, offensive gestures clear, Pass switches aimed teammate unless frozen (CourtControls.cpp:201-246). Web X remains Shoot, L/B reaches, I raises hands, no analog hands-up. Y jumps, K/A + Move still switches via Match.cpp:1605-1609. Missing freeze suppression and ownership guards can change queued actions. |
| **FIX (P0)** / **FIX (P2)** | Pause, restart, devices | UE P/Escape/Start pauses, paused C/Y changes camera, menu supports seats and resume. Web toolbar handles pause, restart with new seed, format restart and Watch toggle (S/main.ts:127-167). V camera and M mute are documented (Web/index.html:182-199). No gameplay pause binding in controls.ts. One first-connected pad is merged with keyboard. Buttons are buffered and pad levels polled every 4 ms, but held turbo/modifiers and axes can change before a buffered edge is sampled. Test quick chords and paused input leakage. |

## 5. Modes, roster and rules

* **FIX (P2)** W/bridge.cpp:441-463,591-599 uses **Val + Mina vs Camille + Amara** in pairs and adds **Dani vs Soraia** in trios. S/main.ts:63-70,127-167 defaults to 3v3 AI, starts 180 seconds, toggles formats and home human control. S/sim/wasmClient.ts:42-59 hardcodes side 0. W/bridge.cpp:468-479 returns from AI to home regardless of original side. S/render/rosterBreakdown.ts:54-89 displays the paused participants only.
* **FIX (P2)** The other ten public rows include both Scorers and all three Playmakers. The seventeenth row is the requested LeBron boss, keyed `james`, displayed JAMES. HoopsData.h:34-35, TeamSelect.h:15 and TrioFront.cpp:67-74 exclude bosses from public selection. HoopsData.cpp:382-389 validates his special profile. Match.h:934-938 makes him dunk-only in trios. Roster.cpp:106-140 validates size, existence, roles and duplicates but does **not** enforce public visibility. Apply both gates. Pairs require four unique IDs and one Offense/Defense each. Trios require both roles per side, forbid duplicates within a side and allow mirrors across sides.
* **FIX (P2)** S/render/2d/triggerHifiHome.ts:8-16 and triggerHifiAway.ts:8-18 cover six IDs. S/render/2d/cast.ts:20-42 can recolor by team and falls back to reserves. Swapping an existing hero still breaks some team-specific special overrides. Use roster identity, role, frame, kit and legal loadout separately.
* **FIX (P2)** TrioFront.cpp:49-74,118-192, HeroDraft.cpp:11-82, Watch.cpp:7-38 and CourtSeats.cpp:131-242 preserve format, side, seed, draft, seats, reconnect/switch, auto-continue and simultaneous device commands. Web sends empty arena and zero JoinedSides, so no local reservation on first inbound (Match.cpp:276-280). No lobby/seat serialization or local multiplayer. CourtSeats.h:5-17 models keyboard plus four XInput devices and a local limit of four. The native game remains limited to six active slots. A roster picker does not require expanding that limit.
* **FIX (P1)** **Shared rules.** Both team sizes use FMatch, including timing profiles, charge, AI, scoring and OT. Pair POWER and specials vs trio pressure, passes, manual screen requests, set eligibility and press-mode ultimate rules remain (SpecialEconomy.cpp:37-69, Match.h:781-806, SetPlay.cpp:102-162). S/render/hud.ts:141,264-275 and Web/index.html:192-198 still advertise PWR and skill controls in trios. The short QA tie is explained by Harness. Do not “fix” this with unconditional OT or re-enable RB skills.
* **FIX (P0)** **Timing deviation.** Match.cpp:25-38,114-115 and JumpShotTracks.inl:5 set Release = 1.00. W/bridge.cpp:287-292,463,599 overwrites Perfect to 0.50 in play and QA. Match.h:534-535 also shifts the ReadTimer target from 0.81 to 0.31. Layups use their own span (ShotOpenness.cpp:180-188). S/main.ts:187-207 bounds accumulated time at 0.1 s. Native manual play subdivides Dt, Watch uses fixed steps (Hoops.cpp:2257-2289). Compare deterministic command traces by tick, including long frames.
* **FIX (P2)** **Difficulty and court.** GameDifficulty.h:9-27 reads EasyDifficulty, otherwise Normal. Easy changes human trio timing and opposing CPU shot adjustments (ShotOpenness.cpp:9-21,166-179, Match.cpp:972-974). No settings source on Web. Native uses level name (Hoops.cpp:2157-2160). Web venue display is independent. Match.cpp:202-215 already scales length, width and inset. W/bridge.cpp:392-395 multiplies length/width a second time if an arena is supplied later. I:390-395 scale 0.85 would export 0.7225 of full size. CornerThreeM is absent from the snapshot (Match.h:959). Latent, not active for the empty arena.
* **FIX (P2)** **Circuit.** CircuitMatch.cpp:17-46,100-153 starts seeded 90 s pairs, changes dunk limits, court conditions, boss rules, techniques, tier/passive behavior and per-step effects. CircuitRun.cpp:60-293 and CircuitChoices.cpp:54-248 control draft, equipment, progress, saves and rewards. None is represented by the ordinary quick-match start or by the level command-line fallback.

### Row ledger

Source lines are the Id fields in design/ABILITIES_V2.json. Star archetype is independent of the Offense/Defense validator.

| Line | ID | Role / star | Selection | Skill / ultimate copy |
|---:|---|---|---|---|
| 4 | val_kovacs | Offense / Highflyer | Both | Skywire / Return to Sender |
| 140 | camille_laurent | Offense / Sharpshooter | Both | Second Sight / Orbital Three |
| 276 | dani_reyes | Offense / Sharpshooter | Trio only | Glass Comet / Double Take |
| 418 | ji_yeon_park | Offense / Playmaker | Fixed out | False Exit / Vanishing Act |
| 558 | amara_okafor | Defense / Rim Protector | Both | Roofline / No Fly Zone |
| 678 | mina_takahashi | Defense / Lockdown | Both | Pickpocket / Hijack |
| 802 | soraia_vance | Defense / Lockdown | Trio only | Lane Raider / The Heist |
| 929 | freya_lindqvist | Defense / Rim Protector | Fixed out | Glass Cleaner / Seat Filler |
| 1061 | sina_taufa | Offense / Highflyer | Fixed out | Tremor Hook / Seismic Slam |
| 1202 | ishani_menon | Offense / Playmaker | Fixed out | Lookaway Lob / Ricochet |
| 1333 | luana_ferraz | Offense / Scorer | Fixed out | Stampede / Double Helix |
| 1475 | tala_dizon | Offense / Scorer | Fixed out | Lantern Drop / Ankle Tax |
| 1609 | defne_aksoy | Defense / Rim Protector | Fixed out | Eclipse / Total Eclipse |
| 1741 | nadege_pierre_louis | Defense / Highflyer | Fixed out | Talon Swoop / Raptor Dive |
| 1873 | saran_batbayar | Defense / Lockdown | Fixed out | Hex Lock / Strip & Flip |
| 2008 | nour_el_sayed | Defense / Playmaker | Fixed out | Slingshot / Air Mail |
| 2140 | james | Offense / Highflyer | **FIX (P2)** Boss only, no Web path | - / - |

## 6. What we need to do

**Ownership rule for the proposed tickets.** Each destination below has one writer across all waves. Sources are read-only references unless explicitly in the write column. New modules are proposals. A owns every bridge call site and shared TypeScript interface. B alone owns build/staging and generated artifacts **after** the current rebuild owner hands off. C owns page wiring. These are proposed scopes after current owners hand off. The bridge, rig, dunk playback, arena and VFX changed during inspection. Recheck active ownership before assigning any of them. Other engineers return independent adapters plus fixtures. No concurrent changes to shared files, no separate relinks per ticket.

**Sequence.** First freeze additive contracts and fixtures with A. B starts asset recovery immediately. C–J can use recorded/synthetic fixtures while B/D/E recover timing. Merge each provider behind A’s contract, then run a single integration build and replay gate. P1 and P2 can build against fixtures independently. S = isolated mapping or check, M = one subsystem and tests, L = cross-system work or external asset dependency.

### P0 · Playable parity

| Disposition | Ticket / size | Exact source → exclusive write scope | Acceptance |
|---|---|---|---|
| **FIX (P0)** | A · L · ABI and timing | Match.h:72-90,101-298,338-439,677-699, Match.cpp:114-115,961-979 → W/bridge.cpp, S/sim/types.ts, S/sim/wasmClient.ts, W/web_contract.h | Preserve existing offsets. Add version, counts, session/tick, optional action/event/read buffers and start options. Register providers once per start after assignment. Restore native Perfect by default for parity runs and expose the intentional fast option explicitly. Verify pair/trio strides and reject incompatible builds. |
| **FIX (P0)** | B · L · Recover and stage | HoopsData.cpp:118-173,459-463, TrioMotion.cpp:160-175, Match.cpp:77-83 → W/build_wasm.ps1, W/asset_manifest.json, Web/scripts/stage_timing.py, Web/public/sim/rimbreakers_sim.{mjs,wasm} | Recover the seven exact files from the asset pipeline plus verified Swipe timing and rig metadata. Record hashes and provenance. Stage cleanly, track header dependencies, run generator consistency and export checks. Fail parity builds with exact missing paths. Keep any degraded build visibly marked. |
| **FIX (P0)** | C · M · Host | Hoops.cpp:2157-2166,2229-2289, CourtTiming.cpp:9-65 → S/main.ts, Web/index.html | Mount controls, event drain, HUD and later picker/seat adapters. Pause/resume/restart, focus, edge ownership, catch-up and hints by team size. Deliver every tick’s events before drawing. |
| **FIX (P0)** | D · L · Gameplay tracks | HoopsData.cpp:17-327, DefenderReact.cpp:70-95, StepBack.cpp:42-74, HandleRisk.cpp:238-321 → W/parity_data_loader.inl, W/timing_checks.h | Require valid, complete profiles before committing. Test ordinary/severe/Euro reads, four step-backs, both rig sockets, spin directions, chain resume, intentional legacy fallback and failure injection. |
| **FIX (P0)** | E · L · Trio profiles | TrioMotion.cpp:12-219,364-422, TrioPlay.cpp:9-97 → W/trio_loader.inl, W/trio_playback.h | Install the 15 validated paired timings and roots together, confirm mirrored plant masks, set→roll/pop, impact, seal→spin-off and interruption. No invented root data. |
| **FIX (P0)** | F · L · Command decoding | CourtControls.cpp:91-246, CourtCamera.cpp:9-32, SpinGesture.cpp:70-85, Hoops.cpp:2251-2289 → S/input/controls.ts, W/web_input.h | Send raw device levels/edges and stick basis. Reuse ReadStick once. Match native tests for context B, LT slots, held Y, X steal, RS palm, switch, handoff, freeze, same-tick tap and 0.5 s RB/A arbitration. |
| **FIX (P0)** | G · L · Resolve actions | AthleteView.cpp:88-520,548-886, RimStride.cpp:318-498,1058-1116, Glass.cpp:142-182 → W/web_actions.h, W/action_ids.h | Produce take ID, restart serial, source age, span, normalized phase, side, mirror, actor/partner, priority, blend, contact and release markers. Preserve raw pose for diagnostics. Trace hold/jab/go, bite/recover, post vs elbow seal, all finishes, board, celebration and screen pairing. |
| **FIX (P0)** | H · L · Rig and ball | AthleteView.cpp:656-886,1445-1504, RimStride.cpp:940-1116 → S/render/cartoonRig.ts, S/render/2d/poseBlend.ts, S/render/2d/ball.ts, S/render/2d/valReceive.ts, S/render/2d/dunks/playback.ts | Consume G and E clocks for every slot. Separate physical and filtered ball coordinates. No release lag, hand swap jump, duplicate take restart or contact drift during freeze/landing. |
| **FIX (P0)** | I · L · Move vocabulary | TripleThreat.cpp:224-388, PostUp.cpp:26-146, SetBook.h:63-122, AthleteView.cpp:403-452,738-761 → S/render/2d/moves/basketballMoves.ts, S/render/2d/moves/actionPoses.ts | Distinct fake, recover, seal, drop, hook, floater, Euro, jump pass, putback, board, poster, stumble, screen branches and reactions. No text-dependent classifier when authoritative IDs exist. |
| **FIX (P0)** | J · M · Replay gate | CourtControlsTests.cpp:31-156, SkillsRetiredTests.cpp:1-85, RulesBakeTests.cpp, TrioMotionTests.cpp, StepBackTests.cpp, DefenderReactTests.cpp → S/qa/parity.mjs, Web/qa/parityFixtures.json | Test raw input → decoded command → state → actions/events with fixed seeds, both formats and handedness. Compare against native traces when available. Tag provisional fixtures separately. No changes to another owner’s QA files. |

### P1 · Feedback and AI fidelity

| Disposition | Ticket / size | Exact source → exclusive write scope | Acceptance |
|---|---|---|---|
| **FIX (P1)** | K · L · Ordered events | Match.cpp:361-381,619-633, Match.h:374-439, LooseRace.cpp:21-60, Contact.cpp:123-146, Hoops.cpp:724-850 → W/web_events.h, **future native instrumentation only** G/LooseRace.cpp, G/Contact.cpp, G/Match.cpp | Emit session, sequence, tick, substep, kind, actor/target, team, point, speed/normal when available and reason. Isolate GMatch from forecasts and QA. Sustain repeats and concurrent edges. Report overflow and reset on start. No physics or RNG changes. |
| **FIX (P1)** | L · M · Tactical reads | SetPlay.h:8-24, TrioCues.cpp:25-76, TrioSkills.cpp:101-114, ShotOpenness.h:10-39, Match.h:796-816 → W/web_reads.h | Expose target/commit, screen response, route, set phase and reason, forecast mask, status, true eligibility, grade breakdown and box score. Validate receiver preview against release and mark diagnostics as such. |
| **FIX (P1)** | M · L · Mix and music | CourtAudio.cpp:45-480, Hoops.cpp:724-850, Music.cpp:178-265, FrontBank.inl:2-22 → S/audio/sfx.ts, S/audio/cues.ts, S/audio/inventory.md, Web/scripts/stage_audio.py, Web/public/audio/ | Use K for audio. Separate bank, swish, block types, screen, whistle, break/crash, venue, intensity, countdown, regulation vs OT and budgeted voice priority. Require verified available recordings and retain fallbacks. |
| **FIX (P1)** | N · M · Impacts | ReactiveGoal.cpp:69-202, GoalRock.h, StealPulse.cpp:9, TakeoffRipple.cpp:12-55 → S/render/vfx.ts, S/render/3d/hoop.ts, S/render/3d/takeoffWave.ts | Drive goal side, recoil, net, repair, pressure, poster and crowd from K. Test chained breaks and replay at low draw rates. |
| **FIX (P1)** | O · M · HUD | ActionBanner.cpp:45-129, TopGrade.cpp:4-62, TrioCues.cpp:25-129, Hoops.cpp:3149-3164, InputDisplay.cpp:131-279 → S/render/hud.ts, S/render/2d/shotMeter.ts, S/render/rosterBreakdown.ts | Pair-only POWER, legal vs affordable ultimate, denial, violation, shot bands, route/target, conditional Left Margin, stacks and final stats. Repeated identical notices refresh independently. |
| **FIX (P1)** | P · M · Camera | CourtCamera.cpp:34-259, CourtHeadroom.cpp, DunkHighlight.cpp → S/render/court.ts, S/render/3d/arenaScene.ts | Test inbound flips, release framing, high arcs, loose ball, poster and both aspects. Supply F with a stable basis. Forward selected venue and avoid double scaling via A. |
| **FIX (P1)** | Q · M · Data validation | AIImport.inl:29 onward, HoopsData.cpp:372-466, ChargeRules.cpp:2-85 → W/gen_data_loader.py, W/generated_data_loader.inl, W/validate_data.py | Reject unsupported fields, schema/range/shape failures, duplicate/unresolved roster IDs, malformed INI tuples and stale output. Verify 17 rows, nine AI sections and timing hashes without editing native data. |
| **FIX (P1)** | R · M · Special presentation | SigMoves.h:296-350, Match.cpp:659-675, UltimateFinish.cpp, TrioUltimates.cpp → S/render/2d/moves/homeSpecials.ts, S/render/2d/moves/awaySpecials.ts, S/render/2d/moves/kits.ts | Stable IDs on either team, correct caller vs finisher, shared clocks across tell, impact and release. Check every public kit and mirrors. |
| **FIX (P1)** | S1 · S · AI regression | SetPlay.cpp:102-219, AIScreenUse.h:9-29, Behavior.cpp:852, Strategy.cpp:811-830 → S/qa/setParity.mjs | Fixed-seed distributions and first divergent tick for calls, exits, switches, defender reads, open looks and choice. Compare same lineups, clocks, difficulty and timing profile before retuning AI. |

### P2 · Product surface

| Disposition | Ticket / size | Exact source → exclusive write scope | Acceptance |
|---|---|---|---|
| **FIX (P2)** | T · M · Roster and draft | Roster.cpp:106-140, HoopsData.h:34-35, TeamSelect.h:15, HeroDraft.cpp:11-82, TrioFront.cpp:49-159 → W/web_roster.h, S/front/draft.ts | All 16 public choices, side and repeatable seed, both validators, mirrored trios, shuffle and explicit restricted boss scenario. No invalid row reaches Start. |
| **FIX (P2)** | U · L · Cast coverage | Hoops.cpp:295-315,495-527, HoopsData.cpp:398-409 → S/render/2d/cast.ts, S/render/2d/triggerHifiHome.ts, S/render/2d/triggerHifiAway.ts, S/render/2d/archetypeDisc.ts | Unique identity, body scale, palette, jersey, star and portrait for each selectable row, honest placeholder for unavailable art. Test both teams. |
| **FIX (P2)** | V · L · Seats | CourtSeats.cpp:131-242, SeatLobby.cpp:72-155, Match.cpp:276-280,1716 → W/web_seats.h, S/input/seats.ts | Multiple devices, per-slot commands, first tip, CPU fill, disconnect/rejoin and simultaneous switches. No duplicate ownership or ghost release. |
| **FIX (P2)** | X · M · Match setup and preferences | TrioFront.cpp:118-192, Watch.cpp:7-38, GameDifficulty.h:9-27, Hoops.cpp:3947-4042 → W/web_settings.h, S/front/settings.ts, S/front/watch.ts | Length, difficulty, venue, display preferences, controller guide, local persistence, watch shuffle/continue and rematch. Verify Easy only for eligible human-vs-CPU trios. |
| **FIX (P2)** | Y · L · Circuit | CircuitRows.inl:1-118, CircuitRun.cpp:45-293, CircuitChoices.cpp:54-248, CircuitMatch.cpp:17-153, CircuitScreen.cpp → W/web_circuit.h, S/front/circuit.ts, S/front/runSave.ts | Seeded 90 s pair run, cards, conditions, tiers, boss rules, rewards and versioned save/load. Compare a full draft→match→upgrade→reload sequence. |

**Release test order.** Validate data completeness and ABI first. Replay the same input on both engines and compare phase, owner, score, clock, action and event order at every tick. Compare numeric drift with documented tolerances. Verify inactive slots and session reset, repeated message, pause and freeze, same-tick loss/recovery, made/missed bank, poster, shot-clock restart, late buzzer and OT. Then inspect hands, feet, rim and HUD at several render cadences. A passing AI harness alone is insufficient. New file names above designate proposed ownership only. No tickets were started or implementation files changed in this audit.

## Appendix A · Reconciled file manifest

**Disposition for this file index.** Selected files are retained. For unselected units, the behavior in section 1 carries the FIX tags and the UE machinery in the drop table carries the DROP tag. Apply the same split to their headers and inlines. **FIX (P0)** for cast timing, gameplay bake, input and automated test intent, **FIX (P1)** for host feedback, audio, camera, validation and telemetry, **FIX (P2)** for runs, draft and seats. **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** for native bindings, packaging, render back ends, test registration and editor-only capture in every file below.

All names are relative to G. Classification by exact filename against W/build_wasm.ps1:14-31, then recursive literal includes from the 66 files plus bridge.cpp, resolving local folder, shim, G and W in order. This is source reachability, not a post-link symbol claim. Dedicated tests were classified by the Tests.cpp suffix. Inline automation is also disabled. Counts reconcile to **441 files** across the three extensions.

**Selected translation units (66)**

* `AIAdvantage.cpp`, `AIDriveKick.cpp`, `AIHandle.cpp`, `AIHelpDefense.cpp`, `AIJumpPass.cpp`, `AIPower.cpp`, `AIScreenUse.cpp`, `AIScreens.cpp`, `AIShotTiming.cpp`
* `AITripleThreat.cpp`, `Access.cpp`, `AlleyOop.cpp`, `Basics.cpp`, `Behavior.cpp`, `BlockContact.cpp`, `BowlThrough.cpp`, `ChargeRules.cpp`, `Contact.cpp`
* `ContextPicker.cpp`, `CourtReport.cpp`, `DefenderReact.cpp`, `Defense.cpp`, `DefensiveContact.cpp`, `Dribble.cpp`, `DribbleRead.cpp`, `EarnedSpace.cpp`, `Forecast.cpp`
* `Glass.cpp`, `HandleRisk.cpp`, `InboundMotion.cpp`, `InputDeny.cpp`, `JumpPass.cpp`, `LatePress.cpp`, `LegendaryFreeze.cpp`, `LightsOut.cpp`, `LooseRace.cpp`
* `Match.cpp`, `Moves.cpp`, `OffBallHands.cpp`, `Offense.cpp`, `OopPolicy.cpp`, `PaintPair.cpp`, `PassFacing.cpp`, `PassPressure.cpp`, `PostUp.cpp`
* `PowerDunks.cpp`, `PressureSlow.cpp`, `RimFinish.cpp`, `Roster.cpp`, `ScreenContact.cpp`, `ScreenPass.cpp`, `SetPlay.cpp`, `ShotOpenness.cpp`, `ShotSelection.cpp`
* `SpecialEconomy.cpp`, `SpinGesture.cpp`, `Steering.cpp`, `StepBack.cpp`, `Strategy.cpp`, `TeamPlay.cpp`, `TrioMotion.cpp`, `TrioPlay.cpp`, `TrioSkills.cpp`
* `TrioUltimates.cpp`, `TripleThreat.cpp`, `UltimateFinish.cpp`

**Excluded units other than dedicated tests, grouped by function in section 1 (55)**

* `ActionBanner.cpp`, `ArcProof.cpp`, `AthleteView.cpp`, `CircuitChoices.cpp`, `CircuitData.cpp`, `CircuitMatch.cpp`, `CircuitRun.cpp`, `CircuitScreen.cpp`, `CompactHUD.cpp`
* `CourtAudio.cpp`, `CourtCamera.cpp`, `CourtControls.cpp`, `CourtEcho.cpp`, `CourtFrameProfile.cpp`, `CourtGlyphDraw.cpp`, `CourtGlyphs.cpp`, `CourtHeadroom.cpp`, `CourtSeats.cpp`
* `CourtSprings.cpp`, `CourtTiming.cpp`, `DunkHighlight.cpp`, `FinalCountdown.cpp`, `FlatCast.cpp`, `FrontAudio.cpp`, `HeroDraft.cpp`, `Hoops.cpp`, `HoopsData.cpp`
* `HoopsStreamingData.cpp`, `InputDisplay.cpp`, `KineticMenu.cpp`, `LegendarySplash.cpp`, `LoadingTips.cpp`, `Music.cpp`, `MusicPlayer.cpp`, `PadProbe.cpp`, `PlayLab.cpp`
* `PlayerRing.cpp`, `ReactiveGoal.cpp`, `Regulation.cpp`, `Results.cpp`, `Review.cpp`, `RimStride.cpp`, `SeatLobby.cpp`, `SkillBanner.cpp`, `SolsticeSection.cpp`
* `SpringReplay.cpp`, `StealPulse.cpp`, `T3Hoops.cpp`, `TakeoffRipple.cpp`, `TitleReveal.cpp`, `TopGrade.cpp`, `TrioCues.cpp`, `TrioFront.cpp`, `VirtualPad.cpp`
* `Watch.cpp`

**Reached native headers (71)**

* `AIAdvantage.h`, `AICourt.h`, `AIDriveKick.h`, `AIHandle.h`, `AIHelpDefense.h`, `AIJumpPass.h`, `AIPower.h`, `AIScreenUse.h`, `AIScreens.h`
* `AIShotTiming.h`, `AITendencies.h`, `AITripleThreat.h`, `AIUltimateSpot.h`, `AbilityGrip.h`, `ActionBanner.h`, `AlleyOop.h`, `BlockContact.h`, `BowlThrough.h`
* `CarryBounce.h`, `CarryStudy.h`, `ChargeRules.h`, `ContestedLayup.h`, `ContextPicker.h`, `CourtMarker.h`, `CourtReport.h`, `Defense.h`, `DefensiveContact.h`
* `DoubleCrossTiming.h`, `DribbleRead.h`, `DriveRead.h`, `DriveSpace.h`, `DunkFlight.h`, `FinishPicker.h`, `FrameMods.h`, `GameDifficulty.h`, `HandleRhythm.h`
* `HeavyLegs.h`, `HoopsData.h`, `LatePress.h`, `LightsOut.h`, `LooseRace.h`, `Match.h`, `OffBallHands.h`, `OffenseView.h`, `PadProbe.h`
* `PaintPair.h`, `PassBoundary.h`, `PassPressure.h`, `Policy.h`, `PostUp.h`, `PosterPair.h`, `PowerDunks.h`, `PressureSlow.h`, `Scouting.h`
* `ScreenPass.h`, `SetBook.h`, `SetPlay.h`, `ShotOpenness.h`, `SigMoves.h`, `SpinGesture.h`, `SpinRig.h`, `StealSkills.h`, `StickCurve.h`
* `TravelBands.h`, `TrioMotion.h`, `TrioPlay.h`, `TrioSkills.h`, `TrioUltimates.h`, `TripleThreat.h`, `TripleThreatMotion.h`, `UltimateTiming.h`

### Excluded native headers by responsibility

* **Cast, movement and view** · `ContestedLayupView.h`, `JumpPassView.h`, `OffBallStride.h`, `PivotTakes.h`, `PostMotion.h`, `RimPlane.h`, `RimStride.h`, `SecondaryMotion.h`, `ShotGather20.h`, `ValCrisp.h`
* **Court feedback, HUD and help** · `CardState.h`, `CompactHUD.h`, `ControlsGuide.h`, `CourtFeedback.h`, `CourtGlyphDraw.h`, `CourtGlyphs.h`, `CourtPaint.h`, `CourtRead.h`, `HeavyLegsChip.h`, `InputDisplay.h`, `LegendarySplash.h`, `PlayHighlights.h`, `PlayerRing.h`, `ShotMeter.h`, `SkillBanner.h`, `TopGrade.h`, `TrioCues.h`
* **Camera, venue, effects and timing** · `CourtCamera.h`, `CourtCameraActor.h`, `CourtEcho.h`, `CourtFrameProfile.h`, `CourtHeadroom.h`, `CourtTiming.h`, `DunkHighlight.h`, `GoalRock.h`, `SolsticeSection.h`, `StealPulse.h`, `TakeoffRipple.h`
* **Audio** · `CourtAudio.h`, `FinalCrowd.h`, `FrontAudio.h`, `MusicClock.h`, `MusicPlayer.h`
* **Front end, input and match host** · `CourtControls.h`, `CourtSeats.h`, `DraftProfile.h`, `HomeHandles.h`, `Hoops.h`, `KineticMenu.h`, `LoadingTips.h`, `SeatLobby.h`, `TeamSelect.h`, `TitleReveal.h`, `TrioFront.h`
* **Run mode** · `CircuitChoices.h`, `CircuitData.h`, `CircuitMatch.h`, `CircuitRun.h`, `CircuitScreen.h`
* **Tools, test support and bake** · `AIHelpTrace.h`, `ArcProof.h`, `ArmAudit.h`, `ArmRate.h`, `FinishProof.h`, `HangProof.h`, `HeightAudit.h`, `HoopsStreamingData.h`, `LanternProof.h`, `PostProof.h`, `QAShots.h`, `Regulation.h`, `RulesBake.h`

**Reached inlines, including editor-only OpenDecisionProof and PumpProof (13)**

* `AlleyLayers.inl`, `DoubleCrossCues.inl`, `DoubleTakeTracks.inl`, `DunkTracks.inl`, `GuardFootwork.inl`, `HandlerTracks.inl`, `JumpShotTracks.inl`, `LightsOutTracks.inl`, `OpenDecisionProof.inl`
* `PaintSpacing.inl`, `PumpProof.inl`, `SpinRig.inl`, `UltimateTracks.inl`

**Excluded inlines covering bake, runs, audio, motion, goals and proofs (17)**

* `AIImport.inl`, `CircuitRows.inl`, `CourtCycles.inl`, `CourtPlayback.inl`, `CourtSets.inl`, `DunkFrames.inl`, `FrontBank.inl`, `OpticalSamples.inl`, `OpticalStride.inl`
* `PostTrace.inl`, `ShardLayout.inl`, `ShotGather20.inl`, `SoundBank.inl`, `UpperMotion.inl`, `UpperSamples.inl`, `WalkTrace.inl`, `Winch.inl`

**Excluded automated test units (147)**

* `AIAdvantageTests.cpp`, `AIBringUpTests.cpp`, `AICourtTests.cpp`, `AIDriveKickTests.cpp`, `AIHandleTests.cpp`, `AIHelpDefenseTests.cpp`, `AIInitiatorTests.cpp`, `AIJumpPassTests.cpp`, `AILateClockTests.cpp`
* `AIPowerTests.cpp`, `AIScreensTests.cpp`, `AIShotTimingTests.cpp`, `AISignatureDunkTests.cpp`, `AITendencyTests.cpp`, `AITransitionTests.cpp`, `AITripleThreatTests.cpp`, `AIUltimateSpotTests.cpp`, `AbilityArcTests.cpp`
* `ActionBannerTests.cpp`, `AirMailRangeTests.cpp`, `AlleyOopTests.cpp`, `ArchetypeRatingsTests.cpp`, `ArmAuditTests.cpp`, `ArmRateTests.cpp`, `BlockContactTests.cpp`, `BlockHuntTests.cpp`, `BowlThroughTests.cpp`
* `BumperTests.cpp`, `BuzzerTests.cpp`, `CardStateTests.cpp`, `CarryBounceTests.cpp`, `CatchFinishTests.cpp`, `ChainBufferTests.cpp`, `CircuitTests.cpp`, `ContestedLayupTests.cpp`, `ContextPickerTests.cpp`
* `ControlledRingTests.cpp`, `CounterReachTests.cpp`, `CourtCameraTests.cpp`, `CourtControlsTests.cpp`, `CourtFeedbackTests.cpp`, `CourtGlyphsTests.cpp`, `CourtHeadroomTests.cpp`, `CourtReadTests.cpp`, `CourtScaleTests.cpp`
* `CurtainCallTrioTests.cpp`, `CutLobTests.cpp`, `DefenderReactTests.cpp`, `DefenseAvailabilityTests.cpp`, `DefenseTests.cpp`, `DefensiveContactTests.cpp`, `DraftProfileTests.cpp`, `DribbleReadTests.cpp`, `DribbleShieldTests.cpp`
* `DunkArcTests.cpp`, `DunkFlightTests.cpp`, `DunkHighlightTests.cpp`, `DunkReachabilityTests.cpp`, `EliteHandleTests.cpp`, `FrameBlockTests.cpp`, `FrameContestTests.cpp`, `GlassTests.cpp`, `GuardCushionTests.cpp`
* `HandleRhythmTests.cpp`, `HandleRiskTests.cpp`, `HeavyLegsTests.cpp`, `HeroLabelTests.cpp`, `HomeHandlesTests.cpp`, `InboundRolesTests.cpp`, `InboundSteeringTests.cpp`, `JamesTests.cpp`, `JumpPassPoseTests.cpp`
* `JumpPassTests.cpp`, `LatePressTests.cpp`, `LayBoundaryTests.cpp`, `LayClockTests.cpp`, `LayupCoverageTests.cpp`, `LayupVarietyTests.cpp`, `LegendaryFreezeTests.cpp`, `LegendarySplashTests.cpp`, `LightsOutTests.cpp`
* `LongDriveTests.cpp`, `LooseRaceTests.cpp`, `ManualOffenseTests.cpp`, `MatchRecoveryTests.cpp`, `MatchedDriveTests.cpp`, `MidDriveTests.cpp`, `OopPolicyTests.cpp`, `OpennessBatchTests.cpp`, `OrbitalFrontcourtTests.cpp`
* `PaintDunkTests.cpp`, `PassBoundaryTests.cpp`, `PassFundamentalsTests.cpp`, `PassPressureTests.cpp`, `PivotTakesTests.cpp`, `PolicyGateTests.cpp`, `PolicySetupTests.cpp`, `PolicyTests.cpp`, `PossessionCatchTests.cpp`
* `PostMotionTests.cpp`, `PostUpTests.cpp`, `PressureWaveTests.cpp`, `ProgressiveRatingsTests.cpp`, `QuickPlayTests.cpp`, `ReactiveUltimateTests.cpp`, `RimAttackTests.cpp`, `RimFinishTests.cpp`, `RimPlaneTests.cpp`
* `RimStrideTests.cpp`, `RoundTwoTests.cpp`, `RulesBakeTests.cpp`, `RulesTests.cpp`, `ScreenContactTests.cpp`, `ScreenPassTests.cpp`, `SeatLobbyTests.cpp`, `SecondaryMotionTests.cpp`, `ShotGather20Tests.cpp`
* `ShotMeterTests.cpp`, `ShotOpennessTests.cpp`, `SigMovesTests.cpp`, `SkillBannerTests.cpp`, `SkillsRetiredTests.cpp`, `SpecialEconomyTests.cpp`, `SpinGestureTests.cpp`, `StabilityTests.cpp`, `StarArchetypeTests.cpp`
* `StealPulseTests.cpp`, `StealSkillTests.cpp`, `StepBackTests.cpp`, `StickCurveTests.cpp`, `ThreeTests.cpp`, `TrioCuesTests.cpp`, `TrioFlowTests.cpp`, `TrioFrontTests.cpp`, `TrioIntegrationTests.cpp`
* `TrioMotionTests.cpp`, `TrioPlayRequestTests.cpp`, `TrioPlayTests.cpp`, `TrioRobustnessTests.cpp`, `TrioSeatsTests.cpp`, `TrioSkillsTests.cpp`, `TrioUltimatesTests.cpp`, `TripleThreatTests.cpp`, `UltimateArcTests.cpp`
* `UltimateFinishTests.cpp`, `UltimatePressTests.cpp`, `UpperMotionTests.cpp`

### Conditional code index

**DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** for editor execution and test wrappers throughout this index. **FIX (P0)** for timing/charge outputs, **FIX (P1)** for import validation, and **FIX (P0)** for portable regression coverage. Every WITH_EDITOR directive in G, from opening line to matching endif, including nested and combined conditions. Ranges include any else fallback. The final column identifies the parent file scope, not a claim that every branch is gameplay. The guarded data producers on the selected include path are charge import (replaced) and Trio import (missing). The unselected HoopsData bake combines those with validation, art, policy and rules. The remaining selected editor sites stage drills, capture, reporting or tests. No full-match proof, practice command injection or editor-only mutation should run in live Web play.

| File | Guard ranges | Scope |
|---|---|---|
| AIUltimateSpotTests.cpp | 2-39 | excluded tests |
| ActionBanner.cpp | 110-127 | excluded host/tool |
| AirMailRangeTests.cpp | 3-112 | excluded tests |
| ArchetypeRatingsTests.cpp | 3-84 | excluded tests |
| AthleteView.cpp | 530-537, 541-554, 993-1026, 1041-1050, 1070-1074, 1091-1095, 1113-1126, 1189-1194, 1354-1381, 1447-1459, 1613-1624, 1629-1652, 1653-1661, 1672-1717 | excluded host/tool |
| BlockContactTests.cpp | 3-433 | excluded tests |
| BowlThrough.h | 9-11 | selected path |
| ChainBufferTests.cpp | 3-132 | excluded tests |
| ChargeRules.cpp | 2-85 | selected path / bake |
| ChargeRules.h | 64-66 | selected path / bake |
| CompactHUD.cpp | 433-640 | excluded host/tool |
| ContestedLayupTests.cpp | 2-41 | excluded tests |
| ControlledRingTests.cpp | 2-48 | excluded tests |
| CourtCamera.cpp | 53-61, 136-138, 259-384 | excluded host/tool |
| CourtCamera.h | 65-69 | excluded host/tool |
| CourtFeedback.h | 24-30 | excluded host/tool |
| CourtFeedbackTests.cpp | 4-38 | excluded tests |
| CourtSprings.cpp | 150-157 | excluded host/tool |
| CourtTiming.cpp | 5-7, 28-30, 49-53 | excluded host/tool |
| CurtainCallTrioTests.cpp | 2-72 | excluded tests |
| Defense.cpp | 513-558 | selected path |
| DefenseAvailabilityTests.cpp | 2-64 | excluded tests |
| DefensiveContact.cpp | 208-246 | selected path |
| DefensiveContact.h | 29-31 | selected path |
| DefensiveContactTests.cpp | 133-156 | excluded tests |
| DraftProfileTests.cpp | 2-61 | excluded tests |
| DribbleShieldTests.cpp | 2-146 | excluded tests |
| DunkHighlight.cpp | 184-191, 194-196, 199-202, 264-266, 294-299, 302-353 | excluded host/tool |
| FinalCountdown.cpp | 183-240 | excluded host/tool |
| FinishProof.h | 4-83 | excluded host/tool |
| HeightAudit.h | 3-148 | excluded host/tool |
| HeroLabelTests.cpp | 2-71 | excluded tests |
| Hoops.cpp | 16-22, 137-139, 167-172, 185-190, 238-240, 431-439, 536-539, 600-602, 641-643, 647-649, 676-683, 909-917, 955-957, 1003-1008, 1013-1861, 1862-1918, 1919-1923, 1925-1937, 1939-1962, 1967-1970, 1975-2100, 2298-2303, 2312-2338, 2347-2508, 2643-2646, 2655-2657, 3220-3235, 3413-3415, 3506-3519, 3578-3580, 3654-3658, 3681-3685, 3753-3763 | excluded host/tool |
| Hoops.h | 128-130, 132-135, 145-151, 219-223, 281-283, 284-287 | excluded host/tool |
| HoopsData.cpp | 4-472, 480-485, 489-637 | excluded host/tool / bake |
| HoopsData.h | 1047-1050 | selected path / bake |
| HoopsStreamingData.cpp | 3-98 | excluded host/tool |
| HoopsStreamingData.h | 12-19 | excluded host/tool |
| InputDisplay.cpp | 413-621 | excluded host/tool |
| JamesTests.cpp | 2-157 | excluded tests |
| JumpPassPoseTests.cpp | 3-76 | excluded tests |
| LanternProof.h | 7-12 | excluded host/tool |
| LayBoundaryTests.cpp | 2-91 | excluded tests |
| LayClockTests.cpp | 3-73 | excluded tests |
| LayupCoverageTests.cpp | 3-221 | excluded tests |
| LayupVarietyTests.cpp | 2-59 | excluded tests |
| LegendarySplash.cpp | 64-66, 78-81 | excluded host/tool |
| LongDriveTests.cpp | 3-47 | excluded tests |
| ManualOffenseTests.cpp | 3-124 | excluded tests |
| Match.cpp | 247-249, 1079-1081, 1163-1166, 1734-1842 | selected path |
| Match.h | 448-450 | selected path |
| OffBallHands.cpp | 93-128 | selected path |
| OffenseView.h | 111-116 | selected path |
| OrbitalFrontcourtTests.cpp | 4-170 | excluded tests |
| PaintPair.cpp | 149-260 | selected path |
| PlayLab.cpp | 424-461, 495-508 | excluded host/tool |
| PostMotionTests.cpp | 3-158 | excluded tests |
| PostProof.h | 4-69 | excluded host/tool |
| PressureWaveTests.cpp | 2-95 | excluded tests |
| Results.cpp | 102-108 | excluded host/tool |
| RimFinishTests.cpp | 3-229 | excluded tests |
| RimStride.cpp | 577-580, 2563-2571, 2584-2588 | excluded host/tool |
| RoundTwoTests.cpp | 756-868 | excluded tests |
| RulesBake.h | 4-15 | excluded host/tool / bake |
| RulesBakeTests.cpp | 3-131 | excluded tests / bake |
| ScreenContact.cpp | 174-213 | selected path |
| SeatLobby.cpp | 72-77 | excluded host/tool |
| SeatLobby.h | 17-22, 25-27 | excluded host/tool |
| SecondaryMotionTests.cpp | 3-160 | excluded tests |
| ShotMeterTests.cpp | 2-137 | excluded tests |
| SkillsRetiredTests.cpp | 3-85 | excluded tests |
| SpecialEconomyTests.cpp | 2-206 | excluded tests |
| SpringReplay.cpp | 3-115 | excluded host/tool |
| StarArchetypeTests.cpp | 2-40 | excluded tests |
| StealPulseTests.cpp | 3-76 | excluded tests |
| Strategy.cpp | 9-12, 246-248, 811-814, 823-836 | selected path |
| TrioFrontTests.cpp | 386-762 | excluded tests |
| TrioMotion.cpp | 4-8, 35-156, 159-220 | selected path / bake |
| TrioMotion.h | 37-41 | selected path / bake |
| TrioMotionTests.cpp | 3-511 | excluded tests |
| TrioSkillsTests.cpp | 5-764 | excluded tests |
| TripleThreat.cpp | 56-89, 111-114 | selected path |
| TripleThreat.h | 67-69 | selected path |
| UltimateArcTests.cpp | 4-216 | excluded tests |
| UltimatePressTests.cpp | 3-196 | excluded tests |
| UpperMotionTests.cpp | 2-85 | excluded tests |
| ValCrisp.h | 3-110 | excluded host/tool |

The 162 ranges include the editor tests. Additional selected WITH_DEV_AUTOMATION_TESTS sites include CourtReport.cpp:5,60, OffBallHands.cpp:93, PaintPair.cpp:149 and PressureSlow.cpp:74. The latter three include tests in otherwise selected files. CourtReport.cpp:36-60 also depends on build mode and command-line logging.

## Appendix B · Every configured key

I is staged in full. **Sim** means the section has a selected gameplay or timing reader. It does not guarantee every key affects this lineup. **Host** means the native consumer sits outside the Web simulation. Separate JS analogues do not read these values. A leading + denotes a repeated-array key, listed once. Counts in parentheses give the number of assignments when repeated. Section heading lines locate all keys up to the next heading.

| I line | Section | Disposition | Keys |
|---:|---|---|---|
| 1 | /Script/EngineSettings.GeneralProjectSettings | UE metadata **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** | ProjectName, ProjectDisplayedTitle |
| 5 | /Script/UnrealEd.ProjectPackagingSettings | UE metadata **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** | bSkipMovies, +MapsToCook, +DirectoriesToAlwaysCook (4), +DirectoriesToNeverCook (3) |
| 16 | StealSkills | Sim | Even, PerPoint, MinChance, MaxChance, ArrivalM, LaneS, TellM |
| 25 | CounterReach | Sim | HijackM, NoFlyZoneM, SeatFillerM |
| 30 | UltimateBanners | Host **FIX (P1)** | val_kovacs, camille_laurent, sina_taufa, dani_reyes, ji_yeon_park, ishani_menon, luana_ferraz, tala_dizon, amara_okafor, mina_takahashi, soraia_vance, freya_lindqvist, defne_aksoy, nadege_pierre_louis, saran_batbayar, nour_el_sayed |
| 49 | ActionBanners | Host **FIX (P1)** | BuzzerBeater, LaidOut, BuzzerTag, AnkleVariant, Ankles, AnkleBreaker |
| 59 | TeamSelectPosition | Host **FIX (P2)** | Guard, Forward |
| 63 | Athlete.val_kovacs | Base and Rarity only **FIX (P2)** | Mesh, MaterialFolder, Portrait, Rarity, LegendaryArt, LegendaryFocus, SkillHint, UltimateHint, Base, Scale, Clips |
| 76 | Athlete.camille_laurent | Base and Rarity only **FIX (P2)** | Mesh, MaterialFolder, Portrait, Rarity, LegendaryArt, LegendaryFocus, SkillHint, UltimateHint, Base, Scale, Clips |
| 89 | Athlete.amara_okafor | Base and Rarity only **FIX (P2)** | Mesh, MaterialFolder, Portrait, Rarity, SkillHint, UltimateHint, Base, Scale, Clips |
| 100 | Athlete.freya_lindqvist | Base and Rarity only **FIX (P2)** | Mesh, MaterialFolder, Portrait, Rarity, SkillHint, UltimateHint, Base, Scale, Clips |
| 111 | Athlete.soraia_vance | Base and Rarity only **FIX (P2)** | Mesh, MaterialFolder, Portrait, Rarity, SkillHint, UltimateHint, Base, Scale, Clips |
| 122 | Athlete.mina_takahashi | Base and Rarity only **FIX (P2)** | Mesh, MaterialFolder, Portrait, Rarity, SkillHint, UltimateHint, Base, Scale, Clips |
| 133 | Athlete.ji_yeon_park | Base and Rarity only **FIX (P2)** | Mesh, MaterialFolder, Portrait, Rarity, SkillHint, UltimateHint, Base, Scale, Clips |
| 144 | Athlete.dani_reyes | Base and Rarity only **FIX (P2)** | Mesh, MaterialFolder, Portrait, Rarity, SkillHint, UltimateHint, Base, Scale, Clips |
| 155 | PostUp | Sim | RangeM, MarkM, StopM, BaseMps, PerPowerMps, MinMps, MaxMps, BackDot, StickMin, SpinSide, DriveDeg, DropM, DropS, HookM, HookS, FollowS |
| 173 | PassFacing | Sim | BlendS, WrapS, WrapDeg, ToleranceDeg, ChestDeg, HipLagDeg |
| 181 | DunkHighlight | Host **FIX (P1)** | NearbyOpponentM, PowerChance, ShowpieceBonus, LongBonus, LongTakeoffM, CooldownS, FovDeg, ReturnS |
| 191 | BehindPlay | Host **FIX (P1)** | ForegroundM, NearPaddingM, RailMinM, RailMaxM, SetbackM, Setback3M, HeightM, PitchDeg, FovDeg, TrackS, ShotTrackS, Lateral, Lateral3, Top, ApexM, AirPullM, AirLeadS, FlipS, ConfirmS, HalfCourtM, WaitS, SettleS, bHoldInputBasisThroughFlip, HoldNeutral, HoldReleaseDeg |
| 224 | Broadcast | Host **FIX (P1)** | AirTop, AirHudTop, AirCountdownTop, AirLookAheadS, AirRiseOmega, AirReturnOmega, AirBackRatio, HeightM, PitchDeg, FovDeg, DampingS, DeadZoneM, GroundFilterS |
| 241 | ChargeCard | Host **FIX (P1)** | BreathS, SweepS, SparkS, BurstS, val_kovacs, mina_takahashi, camille_laurent, amara_okafor, dani_reyes, ji_yeon_park, soraia_vance, freya_lindqvist, james, sina_taufa, ishani_menon, luana_ferraz, tala_dizon, defne_aksoy, nadege_pierre_louis, saran_batbayar, nour_el_sayed |
| 264 | GoalRock | Host **FIX (P1)** | LightCm, PowerCm, PosterCm, LightCycles, PowerCycles, PosterCycles, Hz, Damping, LoadS, Sag, Jitter, SupportDeg, BoardDeg, NetDeg |
| 280 | Basket | Sim except MonsterPowerM **FIX (P1)** | ResetS, PickupS, ReturnPassS, ShortResetS, Restitution, MonsterPowerM, PosterMarginPct, PosterReachM |
| 290 | Athlete.james | Base and Rarity only **FIX (P2)** | Mesh, MaterialFolder, Portrait, Rarity, Base, Scale, Clips |
| 299 | Athlete.sina_taufa | Base and Rarity only **FIX (P2)** | Mesh, MaterialFolder, Portrait, Rarity, LegendaryArt, LegendaryFocus, SkillHint, UltimateHint, Base, Scale, Clips |
| 312 | Athlete.ishani_menon | Base and Rarity only **FIX (P2)** | Mesh, MaterialFolder, Portrait, Rarity, SkillHint, UltimateHint, Base, Scale, Clips |
| 323 | Athlete.luana_ferraz | Base and Rarity only **FIX (P2)** | Mesh, MaterialFolder, Portrait, Rarity, SkillHint, UltimateHint, Base, Scale, Clips |
| 334 | Athlete.tala_dizon | Base and Rarity only **FIX (P2)** | Mesh, MaterialFolder, Portrait, Rarity, SkillHint, UltimateHint, Base, Scale, Clips |
| 345 | Athlete.defne_aksoy | Base and Rarity only **FIX (P2)** | Mesh, MaterialFolder, Portrait, Rarity, SkillHint, UltimateHint, Base, Scale, Clips |
| 356 | Athlete.nadege_pierre_louis | Base and Rarity only **FIX (P2)** | Mesh, MaterialFolder, Portrait, Rarity, SkillHint, UltimateHint, Base, Scale, Clips |
| 367 | Athlete.saran_batbayar | Base and Rarity only **FIX (P2)** | Mesh, MaterialFolder, Portrait, Rarity, SkillHint, UltimateHint, Base, Scale, Clips |
| 378 | Athlete.nour_el_sayed | Base and Rarity only **FIX (P2)** | Mesh, MaterialFolder, Portrait, Rarity, SkillHint, UltimateHint, Base, Scale, Clips |
| 390 | Arena.Court_Scale85_Test | No venue supplied **FIX (P2)** | CourtScale, ThreeRadiusM, CornerThreeM, PitchDeg, AirLookAheadS |
| 397 | ArenaMusic.Court_Exhibition | Host **FIX (P1)** | Track, BuzzerAtS |
| 401 | ArenaMusic.Court_Scale85_Test | Host **FIX (P1)** | Track, BuzzerAtS |
| 405 | QuickPlay | Host **FIX (P2)** | +Arena (9) |
| 416 | Arena.StreetCourt | No venue supplied **FIX (P2)** | PitchDeg |
| 424 | MatchMusic | Host **FIX (P1)** | CrossfadeS, +Hook (10) |
| 439 | MenuMusic | Host **FIX (P1)** | +Opening (2), +Rotation (19) |
| 466 | ArenaMusic.StreetCourt | Host **FIX (P1)** | +Playlist (8) |
| 478 | ArenaMusic.Solstice | Host **FIX (P1)** | Track, BuzzerAtS |
| 482 | ArenaMusic.Rooftop | Host **FIX (P1)** | Track, BuzzerAtS |
| 486 | ArenaMusic.Boardwalk | Host **FIX (P1)** | Track, BuzzerAtS |
| 491 | ArenaMusic.RetroGym | Host **FIX (P1)** | +Playlist (15) |
| 508 | ArenaMusic.Finals | Host **FIX (P1)** | Track, BuzzerAtS |
| 512 | ArenaMusic.Underground | Host **FIX (P1)** | Track, BuzzerAtS |
| 516 | ArenaMusic.SakuraTemple | Host **FIX (P1)** | Track, BuzzerAtS |
| 520 | ArenaMusic.TrenchLine | Host **FIX (P1)** | Track, BuzzerAtS |
| 524 | Title | Host **FIX (P2)** | Background, Movie, LogoWidth, LogoCenterY, PromptCenterX, PromptCenterY |
| 532 | Match | Sim | EarnedSpecials, RegulationS, PaceProfile2, PaceProfile3, LegendaryFreezeS, LegendaryBufferS |
| 542 | TipGlyphs | Host **FIX (P2)** | B, X, A, Y, LT, RT, RS, LB, RB |
| 553 | TrioLoadingTips | Host **FIX (P2)** | ONE SKILL PER POSSESSION, READY ON THE FRAME, DEFENSE IS FASTER |
| 558 | LoadingTips | Host **FIX (P2)** | +Tip (30) |
| 591 | BasketballFirst | Sim | RegulationS, PossessionS, OffensiveBoardS, JumperFlightS, LayFlightS, FloaterFlightS, OnBallSpeedScale, OffBallSpeedScale, RunAccelMps2, SlowMps2, BrakeMps2, DampingPerS, Sprint, MaxPace |
| 608 | TravelAnimation | Sim | WalkEnd, JogStart, JogEnd, RunStart, SprintStart |
| 615 | OffBallHands | Sim | RangeM, TwoHandM, BlendS, PairCooldownS |
| 621 | OrdinaryMovement | Sim | OnBallSpeedScale, OffBallSpeedScale, RunAccelMps2, SlowMps2, BrakeMps2, DampingPerS, AirTimeS, TakeoffSpeedMps, BlockReactionS |
| 633 | BlockHunt | Sim | Low, High, Floor, Ceiling, ReadDelayS, FakeBonus |
| 641 | OrdinaryBlock | Sim | PerfectReachFraction, ReachFraction, LatePenaltyM, PopRiseM, ExtraReachM, WindowPadS |
| 649 | FinalCrowd | Host **FIX (P1)** | WindowS, PulseS, RoarS, StartHz, EndHz, BedDb, PulseDb, RoarDb |
| 661 | HeavyLegs | Sim | TurboCost, IntervalS, MaxStacks, HeightLoss, ReachLoss, TakeoffS, LandingS, DriveBonus, ReservePerStack |
| 674 | DunkLimits | Sim | Enabled, PowerM, FreeBigM, FreeSmallM, RimAttackM, MidDriveM, EuroTravelM, FrontGuardM, LongRating, +LongClip (2), +GroundClip (2) |
| 693 | AlleyOop | Sim | MinStartM, MaxStartM, MaxCatchM, LongLobRating, TurboCost, BasePct, RatingMid, FinishPct, HandlePct, StandingPct, PosterNarrowScale, PosterWideScale, BlockWindowS, RipReachM, RepeatPct, RepeatWindowS, MinCatchPct, MaxCatchPct, StumbleS, LaneRadiusM, ReactionS, BurstMps, FaceGuardM, PathM, GatherMaxM, RunInGatherM, MaxLobMps, GravityMps2, MinLeadS, BlockLiftM, LayerRate, MissDriftM, Points, +TwoHand |
| 733 | LooseRace | Sim except two idle keys **FIX (P1)** | MaxMps, MaxTravelM, LineMarginM, HardExitM, FloorReturn, FloorGrip, RollingDecel |
| 742 | LatePress | Sim | Seconds, MaxLead, HipDepthM, HipWidthM, SplitFraction, CloseM |
| 750 | GuardPressure | Sim | PassiveScale, RangeM, DriveWindowS, Single, Lock, DoubleTeam, Floor, PerPoint, MaxShift |
| 762 | Lockdown | Sim except ShuffleBlend **FIX (P1)** | StickRangeM, StickGuard, StickPace, StickCap, FollowGain, BaselineHelp, SealCapMps, SwingCapMps, TurnCapMps, SealS, SwingS, Def_Seal_L, Def_Seal_R, Def_Swing_L, Def_Swing_R, StopRangeM, StopLaneM, StopSpeedMps, ProtectM, RetreatM, RedirectM, RedirectLaneM, ExitStick, MinStick, SpinPlantCW, SpinPlantCCW, SpinHz, Cutoff_Decel_L, RetreatDribble_L, Redirect_R_Probe, Redirect_L_Drive, ShuffleBlend, ReachMarginM, ScoringRangeM, PoorShooterBelow, ExitM, EngageM, SpotM, LaneM, SetSpeedMps, ShadeM, DropM, ReleaseDot, AssistM, ShowM, Redirect, Brake, LockSpotM, LockSpeedScale, LockAccelScale, LockFollowM, LockFineTune, LockBaseChance, LockReserveS, LockBankS, LockThreatBonus, LockExposedBonus, LockLateBonus, LockHotBonus, LockLateS, LockThreatRating, DrainPerS, CloseoutCost, BlowByCost, BurstM, BurstS, FumbleScale, PokeScale, SmotherPct, MotionMps, CloseBrakeM, CloseArrivalM, ShuffleLimit, ShuffleCapMps, RunGapM, RunLagM, ResetLagM, Def_Stance_Idle, Def_Shuffle_L, Def_Shuffle_R, Def_Closeout, Def_AngleShow_L, Def_AngleShow_R, Def_DropStep, Def_Retreat, Cutoff_Decel, BallProtect_L, BallProtect_R, RetreatDribble, Redirect_L, Redirect_R |
| 857 | Contact | Sim | CheckM, CheckReleaseM, CheckViewDeg, CheckSetS, CheckChance, CheckMinS, CheckMaxS, CheckRestMinS, CheckRestMaxS, CheckInS, CheckOutS, CheckPlantS, JamContactS, JamEndS, JoltEndS, LateReachEndS, JamRangeM, JamPathDot, JamSpeedScale, JamSlowS, JamMinDeg, JamMaxDeg, JamRecoveryS, JamCost, JamRestS, JamCutMps, JamRimDot, JamSideDot, CheckHipM, CheckOffsetM, JamChestM, JamSpreadM, JamLeanDeg, BowlPowerGap, BowlClosingMps, DriveBase, DriveSlope, DriveSlopeTrio, DrivePace, MoveBonus, RecoverBonus, LockChance, MinClosingMps, FullSpeedMps, SpeedWeight, PowerPerPoint, TurboScale, MinStumbleS, MaxStumbleS, MinKeep, MaxKeep, SlowS, WeakStumbleS, WeakKeep, SideTravelM, PushS, ScreenPower, ScreenGuard, ScreenDefensePower, HardCost, FightCost, HardBonus, FightBonus, Awareness, ScreenViewDeg, CallRangeM, EscapeEdge, FlatEdge, PeakEdge, CaughtMinS, CaughtMaxS, FlatMinS, FlatMaxS, SlipS, ScreenClearM, FallFraction, RiseFraction |
| 937 | PlayerRing | Host **FIX (P1)** | ScreenHome, ScreenAway, PowerClearance, SurfaceGain, Lime, Amber, Alert, Gold, Navy, Empty, TurboRadius, TurboStroke, TurboAlpha, EmptyStroke, EmptyAlpha, EmptyPulse, EmptySeconds, SweepPeriod, SweepAlpha, SweepSpan, SpendTail, TurboLow, ChipTop, ChipMargin, ScoreWidth, ChipGap, CornerFraction, Aspect, ChipPadding, ChipBase, ChipTurbo, HintSize, FrameWidth, ControlWidth, ReadyPeriod, BarWidth, BarHeight, BarMargin, SegmentGap, Slant, BlinkSeconds, ShardSeconds, ShardCount, Receiver, ReticleSeconds, ReticleRadius, ReticleStroke, DiameterCm, HeightCm, Stroke, LocalStroke, DialStroke, Alpha, LocalAlpha, PulseHz, PulseDepth, ReadySeconds, ReadyGain, NameSeconds, FadeSeconds, Danger, Orange, Blue, StreetCourt, Rooftop, SakuraTemple, TrenchLine, Underground, Finals, Boardwalk, RetroGym, Court_Exhibition, Solstice |
| 1012 | TripleThreat | Sim | StandingMps, VisibleS, PerimeterM, HighHandle, HighUse, LowUse, ReadUse, SettleS, MaxReadS, PumpS, JabS, ReadS, ChainChance, RangeFloor, RangeFull, DeepPenaltyPerM, PumpChance, DisciplineGuard, DisciplineSlope, StancePenalty, SpentBonus, FakeQuality, TimingBonus, RepeatScale, WindowMinS, WindowMaxS, SagM, RetreatS, DriveS, ShoulderS, ShoulderBias, LaunchFraction, LungeM |
| 1048 | InputDisplay | Host **FIX (P1)** | Enabled, ActionSeconds, DenySeconds |
| 1053 | StickCurve | Sim | DeadZone, Exponent |
| 1059 | ContextDribble | Sim | +Rule (7), +Alias (3), MaxShare, ShareSample, NoRepeat, RimM, PostMinM, PostMaxM, CloseM, HipDot, BackDot, MismatchPower, MismatchInches, SigBonus, +Option (35) |
| 1143 | SigMoves | Sim | Cost, ShotPct, PosterFuel, PassRate, HandleOdds, PostPower, BoardFrames, +Move (9), +Loadout (17) |
| 1195 | LayupTiming | Sim | ShortS, LongS, Peak, Window, Penalty, Average, SlowError, FastError |
| 1205 | DribbleRead | Sim | WindowS, WindowSlope, WindowMinS, WindowMaxS, CommitStick, ExposureSlope, ExposureMin, ExposureMax, StripBase, StripSlope, StripMin, StripMax, SigGap, PaceWeight, DelayMinS, DelayMaxS, Difficulty, FumbleWeight, AttemptCloseM, LockRead, LockAttempt, RecoverRead, RepeatAttempt, ReachSeeS, EarnBitesScale, EarnBitesS, EarnTerriblyScale, EarnTerriblyS, EarnRecoverM, +Anchor (3), PlainWindowS, PlainEngageM, PlainStripBase, PlainStripSlope, PlainStripMin, PlainStripMax, PlainAttempt, CleanChainMid, CleanChainWidth, EliteHandle, EliteTopHandle, EliteStripPower, LockMismatchGap, EliteRead, EliteCommit, EliteOdds, ChainBufferFrom |
| 1275 | FrameMods | Sim | HandleDelta, FumbleCap, PlainDribbleExposed, PassSpeedScale, PassPickBonusM, LobErrorScale, BlockReachM, BlockEarlyS, ContestVerticalM, SealBonus |

### Fallback and scope checks

* **FIX (P1)** Verify fallback behavior in Q. Match.cpp:97-148 reads OrdinaryMovement then the active profile. Missing BasketballFirst AirTimeS, TakeoffSpeedMps and BlockReactionS retain OrdinaryMovement. Basket.ShortPassS is absent for games <=60 s, leaving the existing inbound duration subject to clamp (Match.cpp:283-286). Basket.MonsterPowerM belongs to ReactiveGoal.cpp:20. Match overrides in both formats come from the same staged file.
* **FIX (P1)** Verify shared defaults in Q, without inventing bindings. AlleyOop.LeftHand and Lockdown.ScoutedDriver are optional empty arrays (I:730-731,799, AlleyOop.cpp:107-108, Defense.cpp:52-55). LooseRace.LineMarginM and HardExitM (I:736-737) have no matching read in G. LooseRace.cpp:8-18 reads five different keys. These are shared defaults or unused entries, not proven Web regressions. DribbleRead Anchor rows have Gap, ReadTrue, OverCommit, Attempt and TimingSigma fields (I:1243-1245, DribbleRead.cpp:42-54). SigMoves.h:94,341-350 and PowerDunks.cpp:23-24 use array/scalar reads.
* **FIX (P1)** / **FIX (P2)** Athlete Base and pair Rarity still matter (Match.cpp:184-199, LegendaryFreeze.cpp:3-12). Mesh, MaterialFolder, Portrait, Scale, Clips, hints and splash art are host data (Hoops.cpp:295-315,495-562). Lockdown clip names can parse without an animation package (Defense.cpp:88-114). ShuffleBlend is loaded in AthleteView.cpp:40-49 only. Movement bands still inform a compiled presentation clock (TravelBands.h:26). Arena geometry is conditional on name. Pitch and air framing are host settings.
* **FIX (P0)** / **FIX (P2)** **Absent files/sections outside I.** CourtControls in GInputIni expects Move, Dribble, Shoot, Pass, Jump, Pick, Pause, Modifier, Turbo, Screen, Skill, Ultimate and TrioUltimate (CourtControls.cpp:5-44). Per-user Rimbreakers keys are CameraMode, CameraMode3v3 (CourtCamera.h:47-50), EasyDifficulty (GameDifficulty.h:14-22), ShotDebug, ReducedMotion, HighlightCamera, FlatCel and SavedDisplay (Hoops.cpp:4025-4042). Also InputDisplay.ShowInputs (InputDisplay.cpp:36-44) and ArenaHistory keyed by ArenaMusic section (Music.cpp:178-202). RecordedSFX optional overrides use stem, event or cue name (CourtAudio.cpp:128-145). Native defaults to the REC_ package. No native preference store or sound package lookup is supplied by Web.
* **Source readers for Sim rows.**
  * AlleyOop.cpp:73-108
  * BlockContact.cpp:19
  * BowlThrough.cpp:8-84
  * ContextPicker.cpp:54-69
  * Defense.cpp:13-90
  * DribbleRead.cpp:13-42
  * FrameMods.h:44-88
  * GameDifficulty.h:11
  * HeavyLegs.h:14-26
  * LatePress.cpp:12-18
  * LegendaryFreeze.cpp:12
  * LooseRace.cpp:12
  * Match.cpp:97-285
  * Moves.cpp:341-343
  * OffBallHands.cpp:7
  * PostUp.cpp:7-22
  * PowerDunks.cpp:14-24
  * PressureSlow.cpp:15
  * RimFinish.cpp:7
  * ShotSelection.cpp:256
  * SigMoves.h:94-350
  * SpecialEconomy.cpp:7
  * StealSkills.h:14
  * StickCurve.h:31-34
  * TravelBands.h:26
  * TripleThreat.cpp:14-46

## Appendix C · Package and recording ledger

**DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** applies to all native packages, loading hooks and UE path strings in this appendix. **FIX (P0)** for gameplay markers and action selection, **FIX (P1)** for event routing, HUD, arena response and audio equivalents, **FIX (P2)** for selectable cast, menus and modes. Only the two registered table paths resolve through LoadObject. Every other package reference below is absent from that registry. This distinguishes native package access from artwork or sound that has a different Web representation. Entries include templates and prefixes as written. References in editor checks include **negative** assertions such as the retired ready loop, not a request to import them. The inventory covers static references and dynamic construction sites. A complete concrete list of runtime-generated object names would require the missing asset registry.

| G file | Package literal or prefix, with line(s) | Dynamic/static load sites |
|---|---|---|
| ActionBanner.cpp | `/Game/Hoops/Banners/%s.%s` 40 | 35, 41, 75 |
| ActionBanner.h | `/Game/Hoops/Banners/%s.%s` 35 | - |
| ActionBannerTests.cpp | `/Game/Hoops/Banners/%s.%s` 88<br>`/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2` 154<br>`/Game/Hoops/Banners/BuzzerBeater.BuzzerBeater` 230 | 88, 154, 163, 229 |
| ArchetypeRatingsTests.cpp | `/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2` 30 | 30 |
| AthleteView.cpp | runtime path | 49, 306, 485, 519, 1486 |
| BlockContactTests.cpp | `/Game/Hoops/Forward` 123<br>`/Game/Hoops/Guard` 123 | 125, 192 |
| CircuitData.cpp | `/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2` 26 | 26 |
| CircuitRows.inl | `/Game/Solstice` 82<br>`/Game/Rooftop` 83<br>`/Game/Boardwalk` 84<br>`/Game/RetroGym` 85<br>`/Game/Underground` 86<br>`/Game/SakuraTemple` 87<br>`/Game/TrenchLine` 88<br>`/Game/Finals` 89 | - |
| CompactHUD.cpp | `/Game/Hoops/Banners/M_ThirdRail.M_ThirdRail` 164, 553 | 164, 441, 553 |
| CompactHUD.h | `/Game/Hoops/Banners/%s.%s` 65 | - |
| ContestedLayupTests.cpp | `/Game/Hoops/Guard/` 21<br>`/Game/Hoops/Forward/` 21 | 24 |
| CourtAudio.cpp | `/Game/Hoops/Audio/Recorded/REC_` 131, 496<br>`/Game/Hoops/Audio/Recorded/` 132, 613<br>`/Game/Hoops/Audio/` 494<br>`/Game/Hoops/Audio/Recorded/REC_SFX_Ult_ReadyLoop` 670 | 133, 145, 495, 497, 614, 670 |
| DefenderReactTests.cpp | `/Game/Hoops/` 32<br>`/Game/Hoops/%s/TimingV2/%s.%s` 169 | 33, 171 |
| DefenseAvailabilityTests.cpp | `/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2` 22 | 22 |
| DraftProfileTests.cpp | `/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2` 10 | 10 |
| DribbleReadTests.cpp | `/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2` 361 | 361 |
| DribbleShieldTests.cpp | `/Game/Hoops/` 31 | 33, 36 |
| FinalCountdown.cpp | `/Game/Hoops/Countdown/Countdown.Countdown` 31 | 31 |
| FlatCast.cpp | `/Game/Look/M_FlatCast.M_FlatCast` 89<br>`/Game/Look/PP_FlatCast.PP_FlatCast` 90 | 89-90 |
| FrontAudio.cpp | `/Game/Hoops/Audio/Recorded/` 104 | 105, 107 |
| HandleRhythmTests.cpp | `/Game/Hoops/%s/TimingV2/%s.%s` 128, 170 | 127, 169 |
| HandleRiskTests.cpp | `/Game/Hoops/` 43, 178 | 44, 179 |
| HeroDraft.cpp | `/Game/Hoops/Results/` 329 | 329 |
| HeroLabelTests.cpp | `/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2` 9 | 9 |
| Hoops.cpp | `/Game/Hoops/SkillBanner/SkillBanner.SkillBanner` 171<br>`/Game/Solstice` 194<br>`/Game/Hoops/Brand/Court_` 203<br>`/Game/Court_Exhibition` 220, 246, 4094<br>`/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2` 295<br>`/Game/Hoops/DT_Rules.DT_Rules` 322<br>`/Game/Hoops/M_Paint.M_Paint` 388<br>`/Engine/BasicShapes/` 390<br>`/Game/Hoops/Brand/Logo.Logo` 407<br>`/Game/Hoops/Results/` 500<br>`/Game/Hoops/Results/Mono/` 501<br>`/Game/Look/M_Ball.M_Ball` 509 | 171, 193, 204-205, 295, 302, 315, 322, 388, 390, 407, 496, 500-501, 509, 527, 554, 560, 584-585, 3726 |
| HoopsData.cpp | `/Game/Hoops/` 334<br>`/Game/Hoops/Stars/` 404 | 404 |
| JamesTests.cpp | `/Game/Hoops/Results/james.james` 43, 79<br>`/Game/Cast6/Mesh/James/SK_James.SK_James` 76<br>`/Game/Cast6/Materials/James/T_James_Kit_Home.T_James_Kit_Home` 77<br>`/Game/Cast6/Materials/James/T_James_Kit_Away.T_James_Kit_Away` 78 | 80 |
| JumpPassPoseTests.cpp | `/Game/Hoops/` 26 | 28-30 |
| KineticMenu.cpp | `/Game/Hoops/Banners/M_KineticMenu.M_KineticMenu` 17 | 17 |
| LayupCoverageTests.cpp | `/Game/Hoops/Stride/%s/Absorb.Absorb` 178<br>`/Game/Hoops/Stride/%s/Ready.Ready` 179<br>`/Game/Hoops/Guard` 189<br>`/Game/Hoops/Forward` 189 | 180-181, 195 |
| LegendarySplash.cpp | `/Game/Hoops/LegendarySplash/%s.%s` 21, 36 | 37, 53 |
| LegendarySplashTests.cpp | `/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2` 59 | 59, 86 |
| LightsOutTests.cpp | `/Game/Hoops/%s/TimingV2/UL_Tala_AirSwitch.UL_Tala_AirSwitch` 107 | 106 |
| LoadingTips.cpp | `/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2` 46 | 46 |
| LongDriveTests.cpp | `/Game/Hoops/%s/%s.%s` 20 | 21 |
| Match.cpp | `/Game/Hoops/DT_Rules.DT_Rules` 111<br>`/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2` 112<br>`/Game/Hoops/Athlete/Swipe.Swipe` 148 | 79, 111-112 |
| Music.cpp | `/Game/Hoops/Audio/` 39, 188, 271<br>`/Game/Hoops/Audio/%s.%s` 117 | 39, 117, 188, 272, 274 |
| MusicPlayer.cpp | `/Game/Hoops/Audio/%s.%s` 124<br>`/Game/Hoops/Audio/MUS_Match_Gemini_C.MUS_Match_Gemini_C` 346 | 124, 346 |
| OrbitalFrontcourtTests.cpp | `/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2` 121 | 121 |
| PaintPair.cpp | `/Game/Hoops/%s/%s.%s` 162 | 163 |
| PivotTakesTests.cpp | `/Game/Hoops/%s/TimingV2/TT_K17_%s.TT_K17_%s` 56 | 57 |
| PostMotionTests.cpp | `/Game/Hoops/%s/%s.%s` 16 | 17 |
| PressureWaveTests.cpp | `/Engine/BasicShapes/Sphere.Sphere` 17 | 17 |
| QuickPlayTests.cpp | `/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2` 9 | 9 |
| ReactiveGoal.cpp | `/Game/Hoops/Goal/SK_Hoop.SK_Hoop` 16<br>`/Game/Hoops/Goal/SK_` 48<br>`/Game/Hoops/Goal/` 56 | 16, 48, 56 |
| RimStride.cpp | `/Game/Hoops/Stride/` 2350<br>`/Game/Hoops/` 2963 | 2352-2353, 2365-2366, 2372-2373, 2378, 2391-2392, 2401, 2456-2457, 2496, 2964 |
| Roster.cpp | `/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2` 117 | 117 |
| RulesBakeTests.cpp | `/Game/Hoops/DT_Rules.DT_Rules` 108<br>`/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2` 115 | 108, 115 |
| RulesTests.cpp | `/Game/Hoops/` 201, 391 | 202, 392 |
| ScreenContactTests.cpp | `/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2` 117 | 117 |
| SecondaryMotionTests.cpp | `/Game/Hoops/` 26, 110 | 27, 112, 117 |
| SigMovesTests.cpp | `/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2` 117 | 117 |
| SpinGestureTests.cpp | `/Game/Hoops/` 120<br>`/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2` 170 | 121, 170 |
| SpringReplay.cpp | runtime path | 50 |
| StarArchetypeTests.cpp | `/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2` 10 | 10 |
| StealPulse.cpp | `/Game/Hoops/M_StealPulse.M_StealPulse` 9 | 9 |
| StealPulseTests.cpp | `/Engine/BasicShapes/Sphere.Sphere` 18 | 18 |
| StepBackTests.cpp | `/Game/Hoops/DT_Rules.DT_Rules` 74<br>`/Game/Hoops/` 151 | 74, 152 |
| TakeoffRipple.cpp | `/Game/Hoops/M_PressureWave.M_PressureWave` 12<br>`/Game/Hoops/M_StealPulse.M_StealPulse` 55 | 12, 55 |
| TitleReveal.cpp | `/Game/Hoops/Brand/Reveal%d.Reveal%d` 58<br>`/Game/Hoops/Brand/Prompt.Prompt` 59 | 58-59 |
| TrioFlowTests.cpp | runtime path | 251 |
| TrioFrontTests.cpp | `/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2` 58, 131, 221<br>`/Game/Court_Exhibition?` 380 | 58, 131, 221 |
| TrioMotion.cpp | `/Game/Hoops` 168<br>`/Game/Hoops/{bind}/TimingV2/{clip}` 189 | 170-171 |
| TrioMotionTests.cpp | `/Game/Hoops/DT_Rules.DT_Rules` 23<br>`/Game/Hoops` 79 | 23, 81 |
| TrioSkillsTests.cpp | `/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2` 752 | 752 |
| UltimateFinishTests.cpp | `/Game/Hoops/DT_AbilitiesV2.DT_AbilitiesV2` 285 | 285 |
| ValCrisp.h | `/Game/Look/PP_ValSmooth.PP_ValSmooth` 70<br>`/Game/Look/PP_ValCrisp.PP_ValCrisp` 70<br>`/Game/Look/PP_ValDetail.PP_ValDetail` 78 | 69, 78 |

**Dynamic path rules.** OffenseView.h:6-16 selects the athlete clip folder or its TimingV2 subfolder. AthleteView.cpp:306,485,519,1486 and RimStride.cpp:2349-2401,2457,2496,2963-2964 resolve movement, guard, threat, paired contact and overlay sequences. HoopsData.cpp:398-409 uses Badge_ and Floor_ plus star suffix, with Lockdown -> Stopper. Hoops.cpp:295-315,495-562 adds portraits, results/mono, material slot instances and body layers. CourtEcho.cpp:13-36 also calls the optional TrenchWeather SetFrequency at 1.6x during the last ten seconds. Game/Content is absent.

### I asset values

| I line / section | Configured native asset values |
|---|---|
| 5 /Script/UnrealEd.ProjectPackagingSettings | 7 +MapsToCook=(FilePath="/Game/Court_Exhibition")<br>8 +DirectoriesToAlwaysCook=(Path="/Game/Hoops")<br>9 +DirectoriesToAlwaysCook=(Path="/Game/Cast6")<br>14 +DirectoriesToAlwaysCook=(Path="/Game/Look")<br>10 +DirectoriesToNeverCook=(Path="/Game/Hoops/V3")<br>11 +DirectoriesToNeverCook=(Path="/Game/Look/V3")<br>12 +DirectoriesToNeverCook=(Path="/Game/Look/Cards") |
| 30 UltimateBanners | 32 val_kovacs=OVERLOAD!<br>33 camille_laurent=SPLASHDOWN!<br>34 sina_taufa=QUAKE!<br>35 dani_reyes=GOT 'EM!<br>36 ji_yeon_park=POOF!<br>37 ishani_menon=SHOWTIME!<br>38 luana_ferraz=SAY CHEESE!<br>39 tala_dizon=GOODNIGHT!<br>40 amara_okafor=GROUNDED!<br>41 mina_takahashi=SNATCHED!<br>42 soraia_vance=SLICED!<br>43 freya_lindqvist=LOCKED OUT!<br>44 defne_aksoy=ECLIPSED!<br>45 nadege_pierre_louis=SWOOPED!<br>46 saran_batbayar=BOXED IN!<br>47 nour_el_sayed=PICKED OFF! |
| 49 ActionBanners | 51 BuzzerBeater=BUZZER BEATER!<br>52 LaidOut=LAID OUT!<br>53 BuzzerTag=AT THE HORN<br>55 AnkleVariant=Ankles<br>56 Ankles=ANKLES!<br>57 AnkleBreaker=ANKLE BREAKER! |
| 63 Athlete.val_kovacs | 64 Mesh=/Game/Cast6/Mesh/Val_v3/SK_Val_v3.SK_Val_v3<br>65 MaterialFolder=/Game/Cast6/Materials/Val_v3<br>66 Portrait=/Game/Cast6/Cards/Val_v3_Face.Val_v3_Face<br>68 LegendaryArt=LegendarySplash_val<br>74 Clips=/Game/Hoops/Forward |
| 76 Athlete.camille_laurent | 77 Mesh=/Game/Cast6/Mesh/Camille_v3/SK_Camille.SK_Camille<br>78 MaterialFolder=/Game/Cast6/Materials/Camille_v3<br>79 Portrait=/Game/Cast6/Cards/Camille_v3_Face.Camille_v3_Face<br>81 LegendaryArt=LegendarySplash_camille<br>87 Clips=/Game/Hoops/Forward |
| 89 Athlete.amara_okafor | 90 Mesh=/Game/Cast6/Mesh/Amara_v3/SK_Amara.SK_Amara<br>91 MaterialFolder=/Game/Cast6/Materials/Amara_v3<br>92 Portrait=/Game/Cast6/Cards/Amara_v3_Face.Amara_v3_Face<br>98 Clips=/Game/Hoops/Forward |
| 100 Athlete.freya_lindqvist | 101 Mesh=/Game/Cast6/Mesh/Freya_v3/SK_Freya.SK_Freya<br>102 MaterialFolder=/Game/Cast6/Materials/Freya_v3<br>103 Portrait=/Game/Cast6/Cards/Freya_v3_Face.Freya_v3_Face<br>109 Clips=/Game/Hoops/Forward |
| 111 Athlete.soraia_vance | 112 Mesh=/Game/Cast6/Mesh/Soraia_v3/SK_Soraia.SK_Soraia<br>113 MaterialFolder=/Game/Cast6/Materials/Soraia_v3<br>114 Portrait=/Game/Cast6/Cards/Soraia_v3_Face.Soraia_v3_Face<br>120 Clips=/Game/Hoops/Guard |
| 122 Athlete.mina_takahashi | 123 Mesh=/Game/Cast6/Mesh/Mina_v3/SK_Mina.SK_Mina<br>124 MaterialFolder=/Game/Cast6/Materials/Mina_v3<br>125 Portrait=/Game/Cast6/Cards/Mina_v3_Face.Mina_v3_Face<br>131 Clips=/Game/Hoops/Guard |
| 133 Athlete.ji_yeon_park | 134 Mesh=/Game/Cast6/Mesh/JiYeon_v3/SK_JiYeon.SK_JiYeon<br>135 MaterialFolder=/Game/Cast6/Materials/JiYeon_v3<br>136 Portrait=/Game/Cast6/Cards/JiYeon_v3_Face.JiYeon_v3_Face<br>142 Clips=/Game/Hoops/Guard |
| 144 Athlete.dani_reyes | 145 Mesh=/Game/Cast6/Mesh/Dani_v3/SK_Dani.SK_Dani<br>146 MaterialFolder=/Game/Cast6/Materials/Dani_v3<br>147 Portrait=/Game/Cast6/Cards/Dani_v3_Face.Dani_v3_Face<br>153 Clips=/Game/Hoops/Guard |
| 290 Athlete.james | 291 Mesh=/Game/Cast6/Mesh/James/SK_James.SK_James<br>292 MaterialFolder=/Game/Cast6/Materials/James<br>293 Portrait=/Game/Hoops/Results/james.james<br>297 Clips=/Game/Hoops/Forward |
| 299 Athlete.sina_taufa | 300 Mesh=/Game/Cast6/Mesh/Sina_v3/SK_Sina.SK_Sina<br>301 MaterialFolder=/Game/Cast6/Materials/Sina_v3<br>302 Portrait=/Game/Cast6/Cards/Sina_v3_Face.Sina_v3_Face<br>304 LegendaryArt=LegendarySplash_sina<br>310 Clips=/Game/Hoops/Forward |
| 312 Athlete.ishani_menon | 313 Mesh=/Game/Cast6/Mesh/Ish_v3/SK_Ish.SK_Ish<br>314 MaterialFolder=/Game/Cast6/Materials/Ish_v3<br>315 Portrait=/Game/Cast6/Cards/Ish_v3_Face.Ish_v3_Face<br>321 Clips=/Game/Hoops/Guard |
| 323 Athlete.luana_ferraz | 324 Mesh=/Game/Cast6/Mesh/Luana_v3/SK_Luana.SK_Luana<br>325 MaterialFolder=/Game/Cast6/Materials/Luana_v3<br>326 Portrait=/Game/Cast6/Cards/Luana_v3_Face.Luana_v3_Face<br>332 Clips=/Game/Hoops/Guard |
| 334 Athlete.tala_dizon | 335 Mesh=/Game/Cast6/Mesh/Tala_v3/SK_Tala.SK_Tala<br>336 MaterialFolder=/Game/Cast6/Materials/Tala_v3<br>337 Portrait=/Game/Cast6/Cards/Tala_v3_Face.Tala_v3_Face<br>343 Clips=/Game/Hoops/Guard |
| 345 Athlete.defne_aksoy | 346 Mesh=/Game/Cast6/Mesh/Defne_v3/SK_Defne.SK_Defne<br>347 MaterialFolder=/Game/Cast6/Materials/Defne_v3<br>348 Portrait=/Game/Cast6/Cards/Defne_v3_Face.Defne_v3_Face<br>354 Clips=/Game/Hoops/Forward |
| 356 Athlete.nadege_pierre_louis | 357 Mesh=/Game/Cast6/Mesh/Nadege_v3/SK_Nadege.SK_Nadege<br>358 MaterialFolder=/Game/Cast6/Materials/Nadege_v3<br>359 Portrait=/Game/Cast6/Cards/Nadege_v3_Face.Nadege_v3_Face<br>365 Clips=/Game/Hoops/Forward |
| 367 Athlete.saran_batbayar | 368 Mesh=/Game/Cast6/Mesh/Saran_v3/SK_Saran.SK_Saran<br>369 MaterialFolder=/Game/Cast6/Materials/Saran_v3<br>370 Portrait=/Game/Cast6/Cards/Saran_v3_Face.Saran_v3_Face<br>376 Clips=/Game/Hoops/Forward |
| 378 Athlete.nour_el_sayed | 379 Mesh=/Game/Cast6/Mesh/Nour_v3/SK_Nour.SK_Nour<br>380 MaterialFolder=/Game/Cast6/Materials/Nour_v3<br>381 Portrait=/Game/Cast6/Cards/Nour_v3_Face.Nour_v3_Face<br>387 Clips=/Game/Hoops/Guard |
| 405 QuickPlay | 406 +Arena=/Game/Solstice<br>407 +Arena=/Game/Rooftop<br>408 +Arena=/Game/Boardwalk<br>409 +Arena=/Game/RetroGym<br>410 +Arena=/Game/Finals<br>411 +Arena=/Game/Underground<br>412 +Arena=/Game/SakuraTemple<br>413 +Arena=/Game/TrenchLine<br>414 +Arena=/Game/StreetCourt |
| 524 Title | 525 Background=/Game/Hoops/Brand/T_TitleBG_Walk_end.T_TitleBG_Walk_end<br>526 Movie=Trailer_Open_Walk.mp4 |
| 762 Lockdown | 774 Def_Seal_L=Def_AngleShow_L<br>775 Def_Seal_R=Def_AngleShow_R<br>776 Def_Swing_L=Def_DropStep_L<br>777 Def_Swing_R=Def_DropStep_R<br>790 Cutoff_Decel_L=Cutoff_Decel_L<br>791 RetreatDribble_L=RetreatDribble_L<br>792 Redirect_R_Probe=Redirect_R_Probe<br>793 Redirect_L_Drive=Redirect_L_Drive<br>794 ShuffleBlend=BS_Def_Shuffle<br>842 Def_Stance_Idle=Def_Stance_Idle<br>843 Def_Shuffle_L=Def_Shuffle_L<br>844 Def_Shuffle_R=Def_Shuffle_R<br>845 Def_Closeout=Def_Closeout<br>846 Def_AngleShow_L=Def_AngleShow_L<br>847 Def_AngleShow_R=Def_AngleShow_R<br>848 Def_DropStep=Def_DropStep<br>849 Def_Retreat=Def_Retreat<br>850 Cutoff_Decel=Cutoff_Decel<br>851 BallProtect_L=BallProtect_L<br>852 BallProtect_R=BallProtect_R<br>853 RetreatDribble=RetreatDribble<br>854 Redirect_L=Redirect_L<br>855 Redirect_R=Redirect_R |

### Music and effects

**FIX (P1)** for each unmatched sound, music role and front-end event below. **DROP (UE5-Only / Doesn't Apply to Web 3D/2D Hybrid)** for the UE SoundWave packaging, raw UE mix objects and literal package bindings. Reuse or replace each audible role, including intentional variation, without requiring a one-to-one file conversion.

I:397-403,424-522 supplies the following exact track keys and marker values. Web has no equivalent playlist/history or buzzer alignment. S/audio/inventory.md:3-17 documents absent Lyria recordings and mono edits. S/audio/cues.ts:3-60 and Web/public/audio contain court, impact, crowd, special, arena and music banks. The 30 s bed and optional 10.666667 s demo loop are substitutes. S/audio/inventory.md:24-81 is the Web runtime source mapping. The much larger preserved catalog starting at line 83 is not the loaded mix.

| I section | Keys and values in file order |
|---|---|
| 397 ArenaMusic.Court_Exhibition | 398 Track=MUS_Match_Gemini_FinalBuzzer<br>399 BuzzerAtS=90.704 |
| 401 ArenaMusic.Court_Scale85_Test | 402 Track=MUS_Match_Gemini_FinalBuzzer<br>403 BuzzerAtS=90.704 |
| 424 MatchMusic | 425 CrossfadeS=2<br>426 +Hook=MUS_HookHotline_Lyria4<br>427 +Hook=MUS_HookHotline_Lyria35<br>428 +Hook=MUS_HookCrossover_Lyria4<br>429 +Hook=MUS_HookCrossover_Lyria35<br>430 +Hook=MUS_HookSwish_Lyria4<br>431 +Hook=MUS_HookSwish_Lyria35<br>432 +Hook=MUS_HookFullcourt_Lyria4<br>433 +Hook=MUS_HookFullcourt_Lyria35<br>434 +Hook=MUS_HookAlleyoop_Lyria4<br>435 +Hook=MUS_HookAlleyoop_Lyria35 |
| 439 MenuMusic | 443 +Opening=MUS_Match_Gemini_C<br>444 +Opening=MUS_Song_HindiCourt_Lyria4<br>445 +Rotation=MUS_MenuA_Lyria4<br>446 +Rotation=MUS_HookHotline_Lyria4<br>447 +Rotation=MUS_HookHotline_Lyria35<br>448 +Rotation=MUS_HookCrossover_Lyria4<br>449 +Rotation=MUS_HookCrossover_Lyria35<br>450 +Rotation=MUS_HookSwish_Lyria4<br>451 +Rotation=MUS_HookSwish_Lyria35<br>452 +Rotation=MUS_HookFullcourt_Lyria4<br>453 +Rotation=MUS_HookFullcourt_Lyria35<br>454 +Rotation=MUS_HookAlleyoop_Lyria4<br>455 +Rotation=MUS_HookAlleyoop_Lyria35<br>456 +Rotation=MUS_Overclock_Lyria4<br>457 +Rotation=MUS_Overclock_Lyria35<br>458 +Rotation=MUS_NeonPress_Lyria4<br>459 +Rotation=MUS_NeonPress_Lyria35<br>460 +Rotation=MUS_Ironworks_Lyria4<br>461 +Rotation=MUS_Ironworks_Lyria35<br>462 +Rotation=MUS_Afterburner_Lyria4<br>463 +Rotation=MUS_Afterburner_Lyria35 |
| 466 ArenaMusic.StreetCourt | 467 +Playlist=MUS_Overclock_Lyria4,80.74<br>468 +Playlist=MUS_Overclock_Lyria35,82.6387<br>469 +Playlist=MUS_NeonPress_Lyria4,80.156<br>470 +Playlist=MUS_NeonPress_Lyria35,80.3239<br>471 +Playlist=MUS_Ironworks_Lyria4,82.36<br>472 +Playlist=MUS_Ironworks_Lyria35,86.3303<br>473 +Playlist=MUS_Afterburner_Lyria4,80.128<br>474 +Playlist=MUS_Afterburner_Lyria35,80.8448 |
| 478 ArenaMusic.Solstice | 479 Track=MUS_Match_Gemini_FinalBuzzer<br>480 BuzzerAtS=90.704 |
| 482 ArenaMusic.Rooftop | 483 Track=MUS_Match_Gemini_FinalBuzzer<br>484 BuzzerAtS=90.704 |
| 486 ArenaMusic.Boardwalk | 487 Track=MUS_Match_Gemini_B<br>488 BuzzerAtS=91.9922 |
| 491 ArenaMusic.RetroGym | 492 +Playlist=MUS_Match_Gemini_B,91.9922<br>493 +Playlist=MUS_Boardwalk_Lyria4,90.69<br>494 +Playlist=MUS_Boardwalk_Lyria35,92.8662<br>495 +Playlist=MUS_Finals_Lyria4,90.786<br>496 +Playlist=MUS_Finals_Lyria35,93.1994<br>497 +Playlist=MUS_Rooftop_Lyria4,90.874<br>498 +Playlist=MUS_Rooftop_Lyria35,92.0021<br>499 +Playlist=MUS_SakuraTemple_Lyria4,90.724<br>500 +Playlist=MUS_SakuraTemple_Lyria35,90.5115<br>501 +Playlist=MUS_Solstice_Lyria4,91.114<br>502 +Playlist=MUS_Solstice_Lyria35,93.8619<br>503 +Playlist=MUS_TrenchLine_Lyria4,90.398<br>504 +Playlist=MUS_TrenchLine_Lyria35,92.3473<br>505 +Playlist=MUS_Underground_Lyria4,90.258<br>506 +Playlist=MUS_Underground_Lyria35,94.8517 |
| 508 ArenaMusic.Finals | 509 Track=MUS_Match_Gemini_B<br>510 BuzzerAtS=91.9922 |
| 512 ArenaMusic.Underground | 513 Track=MUS_Match_Gemini_FinalBuzzer<br>514 BuzzerAtS=90.704 |
| 516 ArenaMusic.SakuraTemple | 517 Track=MUS_Match_Gemini_B<br>518 BuzzerAtS=91.9922 |
| 520 ArenaMusic.TrenchLine | 521 Track=MUS_TrenchLine_Lyria4<br>522 BuzzerAtS=90.398 |

**SoundBank.inl:2-225** has 224 native take rows in 129 cue groups. 64 rows match a Web original-take name exactly and 160 do not. The comparison uses original stem names, without assuming equivalent duration, spatialization or routing. Every unmatched row is identified by native line and stem below. CourtSets.inl:3-11 chooses the venue crowd, floor, bounce, squeak and mix offset. Those per-map bindings are absent even for shared stems.

| G bank lines | Native cue | Web keys with a stem match | Missing native stems |
|---|---|---|---|
| 2-4 | SFX_Ball_Bounce | dribble | - |
| 5-8 | SFX_Ball_Bounce_SportCourt | - | 5 SFX_Ball_Bounce_SportCourt_01, 6 SFX_Ball_Bounce_SportCourt_02, 7 SFX_Ball_Bounce_SportCourt_03, 8 SFX_Ball_Bounce_SportCourt_04 |
| 9-12 | SFX_Ball_Bounce_WetPlanks | - | 9 SFX_Ball_Bounce_WetPlanks_01, 10 SFX_Ball_Bounce_WetPlanks_02, 11 SFX_Ball_Bounce_WetPlanks_03, 12 SFX_Ball_Bounce_WetPlanks_04 |
| 13-16 | SFX_Ball_Bounce_Concrete | - | 13 SFX_Ball_Bounce_Concrete_01, 14 SFX_Ball_Bounce_Concrete_02, 15 SFX_Ball_Bounce_Concrete_03, 16 SFX_Ball_Bounce_Concrete_04 |
| 17-20 | SFX_Ball_Bounce_TempleWood | - | 17 SFX_Ball_Bounce_TempleWood_01, 18 SFX_Ball_Bounce_TempleWood_02, 19 SFX_Ball_Bounce_TempleWood_03, 20 SFX_Ball_Bounce_TempleWood_04 |
| 21-24 | SFX_Ball_Bounce_MudBoards | - | 21 SFX_Ball_Bounce_MudBoards_01, 22 SFX_Ball_Bounce_MudBoards_02, 23 SFX_Ball_Bounce_MudBoards_03, 24 SFX_Ball_Bounce_MudBoards_04 |
| 25-32 | SFX_Shoe_Squeak | squeak | - |
| 33-37 | SFX_Shoe_Squeak_SportCourt | - | 33 SFX_Shoe_Squeak_SportCourt_01, 34 SFX_Shoe_Squeak_SportCourt_02, 35 SFX_Shoe_Squeak_SportCourt_03, 36 SFX_Shoe_Squeak_SportCourt_04, 37 SFX_Shoe_Squeak_SportCourt_05 |
| 38-42 | SFX_Shoe_Squeak_WetPlanks | - | 38 SFX_Shoe_Squeak_WetPlanks_01, 39 SFX_Shoe_Squeak_WetPlanks_02, 40 SFX_Shoe_Squeak_WetPlanks_03, 41 SFX_Shoe_Squeak_WetPlanks_04, 42 SFX_Shoe_Squeak_WetPlanks_05 |
| 43-47 | SFX_Shoe_Squeak_Concrete | - | 43 SFX_Shoe_Squeak_Concrete_01, 44 SFX_Shoe_Squeak_Concrete_02, 45 SFX_Shoe_Squeak_Concrete_03, 46 SFX_Shoe_Squeak_Concrete_04, 47 SFX_Shoe_Squeak_Concrete_05 |
| 48-52 | SFX_Shoe_Squeak_TempleWood | - | 48 SFX_Shoe_Squeak_TempleWood_01, 49 SFX_Shoe_Squeak_TempleWood_02, 50 SFX_Shoe_Squeak_TempleWood_03, 51 SFX_Shoe_Squeak_TempleWood_04, 52 SFX_Shoe_Squeak_TempleWood_05 |
| 53-57 | SFX_Shoe_Squeak_MudBoards | - | 53 SFX_Shoe_Squeak_MudBoards_01, 54 SFX_Shoe_Squeak_MudBoards_02, 55 SFX_Shoe_Squeak_MudBoards_03, 56 SFX_Shoe_Squeak_MudBoards_04, 57 SFX_Shoe_Squeak_MudBoards_05 |
| 58 | SFX_Foot_RunLoop | - | 58 SFX_Foot_RunLoop |
| 59 | SFX_Move_TurboStart | - | 59 SFX_Move_TurboStart |
| 60 | SFX_Pass_Chest | pass | - |
| 61 | SFX_Pass_Lob | lob | - |
| 62 | SFX_Ball_Catch | catch | - |
| 63 | SFX_Shot_JumperRelease | release | - |
| 64-65 | SFX_Shot_Swish | net | - |
| 66-67 | SFX_Rim_Clang | rim | - |
| 68 | SFX_Rim_BankThud | bank | - |
| 69-70 | SFX_Dunk_Slam | dunk | - |
| 71-72 | SFX_Def_BlockSwat | block | - |
| 73 | SFX_Def_StealPoke | poke | - |
| 74 | SFX_Def_Interception | intercept | - |
| 75 | SFX_Def_StealWhiff | whiff | - |
| 76 | SFX_Body_BlockCollision | contact | - |
| 77 | SFX_Body_ChargeStumble | - | 77 SFX_Body_ChargeStumble |
| 78-79 | SFX_Crossover_Dribble | cross | - |
| 80 | SFX_Crossover_Repeat_Risky | - | 80 SFX_Crossover_Repeat_Risky |
| 81 | SFX_AnkleBreak | - | 81 SFX_AnkleBreak |
| 82 | SFX_BoxOut_Seal | - | 82 SFX_BoxOut_Seal |
| 83 | SFX_PumpFake | fake | - |
| 84 | SFX_Layup_Kiss | - | 84 SFX_Layup_Kiss |
| 85 | SFX_Steal_Poke_Tell | - | 85 SFX_Steal_Poke_Tell |
| 86 | SFX_Skill_Activate | skill | - |
| 87 | SFX_Ult_OffenseTelegraph | tell | - |
| 88 | SFX_Ult_ReleaseImpact | ultimate | - |
| 89 | SFX_Ult_DefenseWall | wall | - |
| 90 | SFX_ThirdRail_Ignite | ignite | - |
| 91 | SFX_ThirdRail_ActiveLoop | - | 91 SFX_ThirdRail_ActiveLoop |
| 92 | SFX_ThirdRail_Extinguish | - | 92 SFX_ThirdRail_Extinguish |
| 93 | SFX_Game_Buzzer | horn | - |
| 94 | SFX_Game_ShotClockTick | tick | - |
| 95 | SFX_Game_Score2 | - | 95 SFX_Game_Score2 |
| 96 | SFX_Game_Score3 | - | 96 SFX_Game_Score3 |
| 97 | SFX_Game_SuddenDeath | ot | - |
| 98 | SFX_Game_TipoffHorn | tip | - |
| 99 | AMB_Crowd_ArenaLoop | arena | - |
| 100 | AMB_Crowd_Swell | - | 100 AMB_Crowd_Swell |
| 101 | AMB_Crowd_Groan | groan | - |
| 102-104 | SFX_Dunk_PowerSlam | power | - |
| 105-107 | SFX_Dunk_RimHangCreak | - | 105 SFX_Dunk_RimHangCreak_01, 106 SFX_Dunk_RimHangCreak_02, 107 SFX_Dunk_RimHangCreak_03 |
| 108-109 | SFX_Dunk_RimRelease | - | 108 SFX_Dunk_RimRelease_01, 109 SFX_Dunk_RimRelease_02 |
| 110-112 | SFX_Dunk_LandSkid | - | 110 SFX_Dunk_LandSkid_01, 111 SFX_Dunk_LandSkid_02, 112 SFX_Dunk_LandSkid_03 |
| 113-114 | SFX_Def_GlassPin | - | 113 SFX_Def_GlassPin_01, 114 SFX_Def_GlassPin_02 |
| 115-116 | SFX_Def_SpikeSwat | block | - |
| 117-118 | SFX_Def_StripSteal | steal | - |
| 119-120 | SFX_Def_DiveSlide | - | 119 SFX_Def_DiveSlide_01, 120 SFX_Def_DiveSlide_02 |
| 121-122 | SFX_Reb_HighPointGrab | rebound | - |
| 123 | SFX_Body_FloorFall_Light | - | 123 SFX_Body_FloorFall_Light |
| 124 | SFX_Body_FloorFall_Medium | fall | - |
| 125 | SFX_Body_FloorFall_Heavy | - | 125 SFX_Body_FloorFall_Heavy |
| 126-127 | SFX_Body_GetUpScuff | - | 126 SFX_Body_GetUpScuff_01, 127 SFX_Body_GetUpScuff_02 |
| 128 | SFX_Celeb_ChestBump | - | 128 SFX_Celeb_ChestBump |
| 129-130 | SFX_Celeb_HighFive | - | 129 SFX_Celeb_HighFive_01, 130 SFX_Celeb_HighFive_02 |
| 131-132 | AMB_Crowd_KnockdownOoh | ooh | 131 AMB_Crowd_KnockdownOoh_01 |
| 133-135 | AMB_Trench_ShellIncoming | - | 133 AMB_Trench_ShellIncoming_01, 134 AMB_Trench_ShellIncoming_02, 135 AMB_Trench_ShellIncoming_03 |
| 136-139 | AMB_Trench_ShellImpact | - | 136 AMB_Trench_ShellImpact_01, 137 AMB_Trench_ShellImpact_02, 138 AMB_Trench_ShellImpact_03, 139 AMB_Trench_ShellImpact_04 |
| 140 | AMB_Trench_Bed | - | 140 AMB_Trench_Bed |
| 141 | AMB_Sakura_Bed | - | 141 AMB_Sakura_Bed |
| 142 | AMB_Boardwalk_Bed | - | 142 AMB_Boardwalk_Bed |
| 143 | AMB_Crowd_Bed_FinalsLoop | - | 143 AMB_Crowd_Bed_FinalsLoop |
| 144 | AMB_Crowd_Bed_GymLoop | - | 144 AMB_Crowd_Bed_GymLoop |
| 145 | AMB_Crowd_Bed_OutdoorLoop | - | 145 AMB_Crowd_Bed_OutdoorLoop |
| 146 | AMB_Crowd_Bed_WarehouseLoop | - | 146 AMB_Crowd_Bed_WarehouseLoop |
| 147 | AMB_Crowd_Bed_TempleLoop | - | 147 AMB_Crowd_Bed_TempleLoop |
| 148 | AMB_Crowd_Bed_TrenchLoop | - | 148 AMB_Crowd_Bed_TrenchLoop |
| 149 | AMB_Crowd_Arena_Anticipate | - | 149 AMB_Crowd_Arena_Anticipate |
| 150 | AMB_Crowd_Gym_Anticipate | - | 150 AMB_Crowd_Gym_Anticipate |
| 151 | AMB_Crowd_Outdoor_Anticipate | - | 151 AMB_Crowd_Outdoor_Anticipate |
| 152 | AMB_Crowd_Warehouse_Anticipate | - | 152 AMB_Crowd_Warehouse_Anticipate |
| 153 | AMB_Crowd_Temple_Anticipate | - | 153 AMB_Crowd_Temple_Anticipate |
| 154 | AMB_Crowd_Trench_Anticipate | - | 154 AMB_Crowd_Trench_Anticipate |
| 155 | AMB_Crowd_Arena_Erupt | cheer | - |
| 156 | AMB_Crowd_Gym_Erupt | cheer | - |
| 157 | AMB_Crowd_Outdoor_Erupt | cheer | - |
| 158 | AMB_Crowd_Warehouse_Erupt | - | 158 AMB_Crowd_Warehouse_Erupt |
| 159 | AMB_Crowd_Temple_Erupt | - | 159 AMB_Crowd_Temple_Erupt |
| 160 | AMB_Crowd_Trench_Erupt | - | 160 AMB_Crowd_Trench_Erupt |
| 161 | AMB_Crowd_Arena_Ooh | ooh | - |
| 162 | AMB_Crowd_Gym_Ooh | - | 162 AMB_Crowd_Gym_Ooh |
| 163 | AMB_Crowd_Outdoor_Ooh | - | 163 AMB_Crowd_Outdoor_Ooh |
| 164 | AMB_Crowd_Warehouse_Ooh | - | 164 AMB_Crowd_Warehouse_Ooh |
| 165 | AMB_Crowd_Temple_Ooh | - | 165 AMB_Crowd_Temple_Ooh |
| 166 | AMB_Crowd_Trench_Ooh | - | 166 AMB_Crowd_Trench_Ooh |
| 167 | AMB_Crowd_Arena_Groan | groan | - |
| 168 | AMB_Crowd_Gym_Groan | - | 168 AMB_Crowd_Gym_Groan |
| 169 | AMB_Crowd_Outdoor_Groan | - | 169 AMB_Crowd_Outdoor_Groan |
| 170 | AMB_Crowd_Warehouse_Groan | - | 170 AMB_Crowd_Warehouse_Groan |
| 171 | AMB_Crowd_Temple_Groan | - | 171 AMB_Crowd_Temple_Groan |
| 172 | AMB_Crowd_Trench_Groan | - | 172 AMB_Crowd_Trench_Groan |
| 173 | AMB_Crowd_Arena_Pandemonium | finish | - |
| 174 | AMB_Crowd_Gym_Pandemonium | - | 174 AMB_Crowd_Gym_Pandemonium |
| 175 | AMB_Crowd_Outdoor_Pandemonium | - | 175 AMB_Crowd_Outdoor_Pandemonium |
| 176 | AMB_Crowd_Warehouse_Pandemonium | - | 176 AMB_Crowd_Warehouse_Pandemonium |
| 177 | AMB_Crowd_Temple_Pandemonium | - | 177 AMB_Crowd_Temple_Pandemonium |
| 178 | AMB_Crowd_Trench_Pandemonium | - | 178 AMB_Crowd_Trench_Pandemonium |
| 179 | AMB_Crowd_Chant_ArenaLoop | - | 179 AMB_Crowd_Chant_ArenaLoop |
| 180 | AMB_Crowd_Chant_GymLoop | - | 180 AMB_Crowd_Chant_GymLoop |
| 181 | AMB_Crowd_Chant_OutdoorLoop | - | 181 AMB_Crowd_Chant_OutdoorLoop |
| 182 | AMB_Crowd_Chant_WarehouseLoop | - | 182 AMB_Crowd_Chant_WarehouseLoop |
| 183 | AMB_Crowd_Chant_TempleLoop | - | 183 AMB_Crowd_Chant_TempleLoop |
| 184 | AMB_Crowd_Chant_TrenchLoop | - | 184 AMB_Crowd_Chant_TrenchLoop |
| 185-189 | SFX_Foot_Hardwood | - | 185 SFX_Foot_Hardwood_01, 186 SFX_Foot_Hardwood_02, 187 SFX_Foot_Hardwood_03, 188 SFX_Foot_Hardwood_04, 189 SFX_Foot_Hardwood_05 |
| 190-194 | SFX_Foot_SportCourt | - | 190 SFX_Foot_SportCourt_01, 191 SFX_Foot_SportCourt_02, 192 SFX_Foot_SportCourt_03, 193 SFX_Foot_SportCourt_04, 194 SFX_Foot_SportCourt_05 |
| 195-199 | SFX_Foot_WetPlanks | - | 195 SFX_Foot_WetPlanks_01, 196 SFX_Foot_WetPlanks_02, 197 SFX_Foot_WetPlanks_03, 198 SFX_Foot_WetPlanks_04, 199 SFX_Foot_WetPlanks_05 |
| 200-204 | SFX_Foot_Concrete | - | 200 SFX_Foot_Concrete_01, 201 SFX_Foot_Concrete_02, 202 SFX_Foot_Concrete_03, 203 SFX_Foot_Concrete_04, 204 SFX_Foot_Concrete_05 |
| 205-209 | SFX_Foot_TempleWood | - | 205 SFX_Foot_TempleWood_01, 206 SFX_Foot_TempleWood_02, 207 SFX_Foot_TempleWood_03, 208 SFX_Foot_TempleWood_04, 209 SFX_Foot_TempleWood_05 |
| 210-214 | SFX_Foot_MudBoards | - | 210 SFX_Foot_MudBoards_01, 211 SFX_Foot_MudBoards_02, 212 SFX_Foot_MudBoards_03, 213 SFX_Foot_MudBoards_04, 214 SFX_Foot_MudBoards_05 |
| 215 | SFX_Game_Whistle | whistle | - |
| 216 | SFX_Rim_Break | shatter | - |
| 217 | SFX_Hoop_Crash | crash | - |
| 218 | AMB_Underground_Bed | - | 218 AMB_Underground_Bed |
| 219 | AMB_Rooftop_Bed | - | 219 AMB_Rooftop_Bed |
| 220 | AMB_Crowd_Stomp | - | 220 AMB_Crowd_Stomp |
| 221 | AMB_Crowd_Clap | - | 221 AMB_Crowd_Clap |
| 222-224 | UI_PerfectRelease | perfect | 223 SFX_UI_PerfectRelease_ChaChing_02, 224 SFX_UI_PerfectRelease_ChaChing_03 |
| 225 | UI_UltimateSting | bass | - |

**FrontBank.inl:2-22** uses /Game/Hoops/Audio/Recorded/Front/. No native front-end event router is compiled. These are the event-to-stem bindings. A reused click does not implement the menu state machine.

* 2 UI.Navigate -> UI_Shard_Move_01
* 3 UI.Navigate -> UI_Shard_Move_02
* 4 UI.Navigate -> UI_Shard_Move_03
* 5 UI.Confirm -> UI_Shard_Select
* 6 UI.Back -> UI_Shard_Back
* 7 UI.Title.LogoAnim -> UI_Title_ShardSnap
* 8 UI.Title.PressStart -> UI_Title_PressStart
* 9 UI.Card.Flip -> UI_Card_Flip_01
* 10 UI.Card.Flip -> UI_Card_Flip_02
* 11 UI.Card.Flip -> UI_Card_Flip_03
* 12 UI.Card.Draw -> UI_Card_Draw_01
* 13 UI.Card.Draw -> UI_Card_Draw_02
* 14 UI.Deck.Shuffle -> UI_Card_Shuffle
* 15 UI.Pack.Open -> UI_Pack_Tear
* 16 UI.Card.Reveal.Common -> UI_Rarity_Common
* 17 UI.Card.Reveal.Rare -> UI_Rarity_Rare
* 18 UI.Card.Reveal.Epic -> UI_Rarity_Epic
* 19 UI.Card.Reveal.Legendary -> UI_Rarity_Legendary
* 20 UI.Card.Equip -> UI_Card_Equip
* 21 UI.RunMap.NodeSelect -> UI_Map_NodeSelect
* 22 UI.RunMap.Travel -> UI_Map_Travel

## Appendix D · Per-member transfer ledger

Of **181 FHooper members**, 18 are directly represented, 2 partially represented and 161 have no dedicated field. Of **250 FMatch members**, the corresponding counts are 27, 18 and 205. The counts describe interface coverage. Only missing behavior merits a fix.

Match.h:101-298 and 302-1014 compared with W/bridge.cpp:193-285,355-439,530-589 and S/sim/wasmClient.ts:103-218. The index groups non-static data declarations by their starting line in Match.h. Each nested record, array or delegate counts once. A member in the partial column contributes a derived number, subset, alias or conditional value. All others in the final column lack a dedicated public value. A FIX tag applies to the missing outcome for the indicated consumer. Do not expose private RNG state, raw planning internals, full rules, object layouts or delegate objects to the renderer. Internal bookkeeping is retained in C++ and is not a transfer loss.

| Struct and lines | Disposition for omissions | Directly represented | Partial / projected | No dedicated live field |
|---|---|---|---|---|
| FHooper 101-115 | **FIX (P0)** | P, Face, Velocity, Planted | - | GuardState, Response, Bowl, Stride, Fallen, Wind, Chasing, PriorSide, CatchJumper, RearClaw, BlockPeakS, BlockLiftM |
| FHooper 116-124 | **FIX (P0)** / **FIX (P1)** | Down, Fuel, Lock, Air, Hold, Reach, Stun | Meter | Stationary, Pinch, Buff, Slow, ReadTimer, Arm, Near, Passive, Hook, FloatShot, CatchFloater, Feed, Rest, Immune, Caught, Help, Step, Plant, Shield, Exposed, Delay, Whiff, Retreat, Cut, Sparks, PoseTime, Landing, LandingSpan, Used, Awards, Victim, Contact, LongLanding, Comet, Rush, Cross, Slide, Passing, SkillHands |
| FHooper 125-159 | **FIX (P0)** | - | Pose | MoveClip, SigMove, LastSig, SigId, StickCross, DoubleSide, LayContest, ReadMove, ReadTurbo, GuardRead, PlainRolledAt, EarnedBite |
| FHooper 160-179 | **FIX (P0)** | - | - | MoveLedger, SigSerial, SigBuffered, Bite, Read, ScreenWindow, CurtainChain, ForwardRig |
| FHooper 180-194 | **FIX (P0)** / **FIX (P2)** | - | - | DeadDribble, StrongLeft, StepBackCard, CardHopActive, StepButtonS, StepBonusS, CardDistanceM, CardWindowS, CardGapM, SpinClearanceM, Link, LastFumble, SelfLosses, CurtainChains |
| FHooper 195-205 | **FIX (P0)** / **FIX (P1)** | Lay, Palm, Stance, CrossAge, Sprinting | - | Prev, Lean, Destination, Finish, Route, PressD, LastCross, Idle, TravelM, Extra, Swipe, Seal, Lost, Rank, Takeoff, Leading, Still, RouteTime, Covered, Overplay, Call, Clear, CallWait, Cool, Side, Mark, Rival, TargetMark, Turnovers, Repeat, CleanChain, Sealed, Deck, Brace, Broken, Left, Committed, Post |
| FHooper 206-222 | **FIX (P0)** | - | - | PassHandS, JumpPassAge, JumpPassLandS, JumpPassLift, JumpPassDir, JumpPassFacing, JumpPassLeft, Throw |
| FHooper 254-266 | **FIX (P0)** / **FIX (P1)** | Chain | - | Blocks, LobLay, AlleyLift, LayReleaseLift, LayFollowSpan, NormalJump, JumpBlocked |
| FHooper 267-298 | **FIX (P0)** | Hot | - | FinishClip, FinishAge, FinishLift, FinishLand, FinishOrigin, FinishAxis, Roof, Margin, Pending, RimPress, LayTake, LayLeft, MidDrive, LeadM, LeadS, CutAtM, CutSideM, RunIn, LayButton, LayAim, GroundRate, LaySpan, LayElapsed |
| FMatch 302-337 | Retained | TeamSize | - | - |
| FMatch 338-353 | **FIX (P1)** | - | Caller | Action, StopLeft, StopZ, Stopper, Stopped, StopBall, ControlAt, Takeaway, Grace, Repair, BoardAt, Victims, Falls, Guarded, Violations, BrokenEnd, FeedSpot, Hex, HexStart, HexDuration, Passives, HexTeam |
| FMatch 354-371 | **FIX (P1)** | - | - | Harness, Audit, Samples, Plans, NextRead, Transition, Outlet, Evading, FloaterFlightS, MaxPace, OnBallSpeedScale, OffBallSpeedScale, SlowMps2, BrakeMps2, SkillAirS, SkillSpeedMps, Legs |
| FMatch 372-436 | **FIX (P1)** | - | - | OnBlockJump, OnScreenCall, OnUltimateActivated, OnUltimateResolved, UltimateReached, OnLegendaryUltimate, PowerSpent, UI_AnkleBreaker, UI_LaidOut, UI_BuzzerBeater, UI_InputDenied, SpecialGrants, StepDepth, HornAttempt, OnContainmentStarted, OnContainmentEnded, OnLockdownStarted, OnLockdownEnded |
| FMatch 437-455 | **FIX (P0)** / **FIX (P1)** | - | - | ThreatRules, ThreatState, ThreatRolls, DefenseRules, BowlRules, HeldHandler, HeldDefender |
| FMatch 456-496 | **FIX (P0)** / **FIX (P1)** | - | LegendaryLeft | LegendaryDurationS, LegendaryBufferS, LegendaryActor, LateActions |
| FMatch 497-594 | **FIX (P1)** | - | T, Economy | - |
| FMatch 595-617 | **FIX (P0)** / **FIX (P1)** | - | Data, A | BlockReactionS, BlockClose, BlockGatherAt, BlockReleaseAt, Swat, PendingBlock, SwipeStart, LayTiming, LayRolls, DunkLimits |
| FMatch 618-664 | **FIX (P0)** | - | Alley | AlleyRules, LayFeed, AlleyAttempts, CatchRolls, AlleyCaught, AlleyScreened, AlleyProbe, MissedLob, Underthrown, LayLob |
| FMatch 665-681 | **FIX (P0)** | - | DunkRolls, LastDunk, DunkIndex | LastLayTake, FinishHistory, LayVisualRolls, DunkActor, DunkStart, DunkDir, DunkRunRate, DunkEntrySpeed, Rand, HandleRolls, BiteRolls, ReadRolls, DribbleBeat, HandleBeat, Dribbling, GatheringLoose, LooseMove, LooseVelocityZ |
| FMatch 682-694 | **FIX (P0)** / **FIX (P1)** | Score, Team, Owner, Selected, Human, Time, Clock, Elapsed, Duration, Live, Flash, Pop, OT, Made, RimHit, BlockedAttempt, Sky, Perfect, Phase, Ball, Message, Banner | BoxScore, Freeze, Z | Opening, Points, Last, Star, Actor, RegulationResidual, LiveResidual, Shake, Notice, TickCue, Distance, Origin, Goal, Reason |
| FMatch 695-734 | **FIX (P1)** | - | - | Id, Passer, PassReceiver, RelayReceiver, PossessionReceiver, Initiator, CatchBoundaryUntil, InboundHandler |
| FMatch 735-769 | **FIX (P0)** / **FIX (P1)** | ReboundSpot, Ultimate, Paused | - | TeamReach, RejectTime, Attempt, After, ShotRating, DeepPenalty, Ghost, Floater, BounceFlight, LobFlight, PoweredPass, Bank, MadeBackcourt, MadePossession, HookFlight, UltimateWaitAt |
| FMatch 770-824 | **FIX (P0)** / **FIX (P1)** | Oop | HoldFrame, ChancePct | Basics, SuperPop, OopFinish, Put, Fading, Scoop, Contested, ScreenHit, Leader, Reserved, NextReceiver, Odds, PickU, BlockGap, ScreenWait, Draw, Carom, PassRate, LooseZ |
| FMatch 825-839 | **FIX (P2)** | - | - | Script, Cpu, LocalTeams, RBSkills |
| FMatch 840-876 | **FIX (P0)** / **FIX (P2)** | - | - | ShotSocketOffset, ReleasedSkill, Gestures, SigEquip, SigEquipped |
| FMatch 877-904 | **FIX (P0)** | - | - | PostRules, PassFacing, ReleaseLane, PassRolls, Spill, ScreenFlight, JumpFlight, JumpReleaseLift |
| FMatch 905-966 | **FIX (P2)** | - | CourtScale, ThreeRadiusM | CornerThreeM |
| FMatch 967-985 | **FIX (P1)** | - | - | CrewTime, PickupS, ResetS, Restitution, ResetAge, FallSpeed, RollSpeed, Resetting, ScoredReset, BoundaryReset, Formation |
| FMatch 986-1014 | **FIX (P0)** / **FIX (P1)** | - | PosterLocked | PosterAge, PosterMarginPct, PosterReachM, PosterDunker, PosterDefender, Posters, PosterMonster, PosterVariant, PosterDirection, PosterElapsed, PosterStart, PosterRecovery, PosterSlamAt |

**FIX (P0)** G/H should carry action outputs from nested Response, GuardRead, EarnedBite, Bite, Read, Link and Throw (Match.h:104-110,137-159,164-192,217-222), including their phase and participant data. **FIX (P1)** K/L should turn delegates, contact, result and readiness state into ordered events or compact reads. Rebind instance delegates after Start, preserve silent forecast copies and the existing GMatch filter on the static shot delegate (Match.h:374-436, W/bridge.cpp:187,312-315,457-464). **FIX (P2)** T/V/X/Y need validated setup and command routing only. Never copy native seat or save objects into JS.
