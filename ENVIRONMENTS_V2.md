> **Historical reference.** These notes describe earlier studio builds. Commands, branches and asset locations are archival. Use the [3v3 build guide](README.md) and [current contribution policy](CONTRIBUTING.md).

﻿# RIMBREAKERS venues

Open **Quick Play → Arena**, cycle left or right and start a match. The eight root maps are listed in `[QuickPlay]` in Game/Config/DefaultGame.ini. R6Run packages root maps and leaves the review maps and sequences out of the rotation.

| Arena | Map | Fixed-step fps | Venue details |
|---|---|---:|---|
| Solstice | /Game/Solstice | 122.8 | Crowd, aisle lights, tunnel trim and ribbon around the dark bowl |
| Rooftop | /Game/Rooftop | 131.6 | Fenced acrylic deck, skyline and strings of bulbs |
| Finals | /Game/Finals | 140.7 | Horizontal RIMBREAKERS logo ribbon, tiered crowd cards, phones, flags, trophy, haze and confetti |
| Boardwalk | /Game/Boardwalk | 151.6 | Weathered planks, moving fronds and sunset on the ocean |
| Retro Gym | /Game/RetroGym | 142.6 | Varsity banners, varnished maple, trusses and bleachers |
| Underground | /Game/Underground | 139.4 | Patched concrete, industrial lights and split paint |
| Sakura Temple | /Game/SakuraTemple | 138.4 | Curved eaves, lantern reflections and GPU-animated petal quads |
| Trench Line | /Game/TrenchLine | 129.9 | Floodlit duckboards, snow-dusted mud banks, camo nets, corrugated steel, tarps, brush and shell impacts |

## Performance and checks

Run `python Game/FloorReview.py --benchmark` followed by `python Game/MeasureCourts.py`. Each row measures frames from tipoff to final divided by wall time for a one-minute autoplay match with seed 119. UE 5.9 Editor ran offscreen at 1280 × 720 with Lumen, VSync off, a 30 Hz fixed simulation step and four screenshot requests on a Ryzen 7 5700X and RTX 4070. The checks reserve the Build, Content and Render queues. A separately launched game still competes for GPU time. Seven runs logged 2,332 frames each. Trench Line ran on a later build with 2,516 frames. Its first completed isolated pass dropped to 30.9 fps with a long mid-match stall. The repeat averaged 129.9 fps. The cause is unconfirmed. These throughput samples leave the 140 fps real-time shipping target unverified. Earlier real-time editor samples before lighting revisions measured 74 fps for Finals and 65 for Boardwalk. The eight comparison sheets and sixteen full-size stills were sent to studio laptop as Finish_* files.

All eight maps passed VerifyVenues.py for registration, lighting, floor, lines and goal positions. The 24 × 14 m court uses 6 m arcs, 5 × 4 m paint, goals at ±10.5 m and a 3.05 m rim. Gameplay replaces preview baskets with SK_Hoop. The cord is masked, lit and non-emissive. The check verifies the five breakable parts and 72 shards. The team captured a Solstice shatter in round six. The other maps did not get a forced shatter test.

Boardwalk uses the Water plugin ocean material offshore and a lightweight wave mesh with Fresnel, glints and foam by the pier. TrenchAtmosphere is a standalone cosmetic plugin. TrenchWeather pools Niagara bursts, reuses instanced debris and smoke and pulses a light behind the trenches every 4–12 seconds without camera shake. Gameplay calls `SetFrequency` for the final ten seconds. The audio integration now resolves recorded incoming and impact sounds. Both AMB_Trench_ShellIncoming and AMB_Trench_ShellImpact appeared in the test log. The benchmark runs with sound disabled, so it verifies timing only.

## Rebuild and review

- Use Blender 5.3 with `-b -P ArtSource/Environments/Shared/Venues/model.py -- Finals Boardwalk RetroGym Underground SakuraTemple TrenchLine`. The per-court folders hold source and FBX. See the CC0 texture list (studio reference `ArtSource/Environments/THIRD_PARTY.md`).
- Rebuild the stage source with `.\Game\RenderCourts.ps1 -Stages`, adding `-Roof` if its kit changed. Then run `python Game/FloorReview.py --finish` to restore the court finish and reflection settings. This command uses the existing editor binaries and the R6Run queue. A space-separated FINISH_COURTS environment variable limits a pass to named maps.
- The varnish layer varies with the packed roughness texture and board position. Boardwalk suppresses the reflected sun toward the key. The water and player materials do not share that adjustment. Trench Line varies clearcoat coverage over a rough base. The stage volumes use Lumen reflection quality 1.5 except for Trench Line at 1.0.
- Compare the eight sheets (studio reference `art/EnvironmentsV2/FloorComparisons`) and full-size frames (studio reference `art/EnvironmentsV2`). The top row compares identical Sequencer frames. The bottom uses the fixed gameplay lens and seed 119. Player positions and camera tracking changed between gameplay builds. The earlier Finals image predates the logo, and the earlier Trench Line broadcast predates the dressing pass.
- For new stills, keep the earlier broadcast images in Game/Saved/FloorBefore and the earlier MRQ sequences in Game/Saved/CourtsMRQ. Run `python Game/FloorReview.py --render HEAD` with a committed scene, then `python Game/FloorReview.py` after the benchmark. The render job requests three frames per court in a private copy of the project.
- Court and signature sequences remain under Game/Content/VenueReel as future trailer sources. The Sina and Luana takes use Signatures_v3b and the animated ik_hand_gun attachment. Their Sequencer grip samples land at (1050, 0, 305) cm. The sizzle was retired before these two takes were rendered. Earlier captures of the two dunks are obsolete.
