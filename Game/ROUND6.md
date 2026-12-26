> **Historical reference.** These notes describe earlier studio builds. Commands, branches and asset locations are archival. Use the [3v3 build guide](../README.md) and [current contribution policy](../CONTRIBUTING.md).

# RIMBREAKERS round 6

## Play

Use Play90.cmd for Quick Play or Watch90.cmd to watch the default 90-second game. Test1Min.cmd and Watch1Min.cmd run 60 seconds. Autotest.cmd plays the four starters with seed 119. Keep the Windows directory intact. This is a Windows Shipping build.

Choose the side, both pairs and the arena with the direction controls, then confirm. R or RB spends 30 turbo on a Signature once per possession. T or LB spends 100 personal meter. Unused meter carries over. With the right positioning, answer a scoring tell with a defensive Ultimate or time a poke for 0.30 to 0.55 seconds after the tell starts. Scoring calls launch at 0.75 seconds. Leave the danger circle before a shattering dunk. After a fall, both teams must wait until everyone is standing plus one live second before another scoring call.

## Accepted for round 7

- The six mixed games at 90 seconds spent 31 of 40 full charges with a median delay of 7.450 s against a 4 s goal. Every athlete fired at least once across this set. Of 24 individual appearances, 22 recorded one or two activations.
- The 60 s fixtures give some athletes only one appearance. Camille reached 99 meter in the mixed starter game. She can fire in a minute, but she and several other athletes did not do so in the mixed sample. Some games end with very low scores. A failed AI gate remains a failed gate in the logs.
- Unused-charge reasons include a missing pass or close shot, role, recovery lock and the clock expiring. The AI logs record zero skipped legal windows. Opening those windows sooner remains the main gameplay issue.

## Implementation decisions

- The fixed broadcast height, angle and field of view take priority over cinematic shot lists. High arcs can exceed the screen. A direction marker follows the ball. The hoop absorbs impacts. The camera gets no added impact movement.
- The revised v2.1 card text and rules take priority over older move names on art sheets. Camille has Orbital Three. Sina has Landslide. Quick Play shows base ratings with passives. The -tier=0 through -tier=3 options evaluate progression explicitly.
- The wardrobe uses spring-driven follower bones and two coat morphs. Thirteen exports have follower rigs. Three have only the main mesh. Bind-space angular limits reduce shoulder penetration. They do not simulate cloth collisions. Spot checks do not establish clearance for every clip.
- Shot staging uses hand sockets and a bounded correction at the rim. This is approximate contact. The cinematic effects use timed mesh trails, animated doubles and keyed ball paths. The build does not reproduce every individually specified effect or sound. Glass uses 72 cosmetic shards and a pooled replacement. The crew recovery budget is 1.65 s inside the 1.8 s physical replacement. Only a downed receiving pair member extends the dead-ball recovery.
- Menu A (Lyria 4) loops through arena loading. A 1.5 s crossfade begins with live play. Measured accent times minus regulation length give the starting offsets. FinalBuzzer plays on Solstice, Rooftop and Underground. B plays on Boardwalk, Finals and Sakura Temple. C plays on Trench Line. Retro Gym draws from fourteen Lyria tracks from the seven other courts plus Gemini B. Each song has its own local attack marker between 90 and 95 s. The previous choice is excluded using the saved arena history. B and C sustain a beat past the target, so the sync marks use local onsets near 90 seconds. Procedural music has been removed. The Ultimate sting lasts 2.9 s at reduced gain. Victory and defeat use 7.8 and 5.9 s cuts including fades. Sudden death loops 99.31 s from a correlated region. Third Rail retains its effects. The checks validate the game clock and chosen seek point, without measuring physical speaker latency.
- Each balance run fixes the same six seeds and four-athlete fixtures. StarterRegression.csv instead uses the four originals in every game. The seed 97 starter regression and seed 97 mixed roster have different players. The report lists each separately. No automatic meter top-up or easier validation thresholds were used.
- Screenshots are live gameplay from round 6 development runs. HUD colors, venue lighting and AI settings evolved between captures. Captures contains 1600 by 900 frames from the first Shipping verification. Final holds the regression frames from the last cook at 960 by 540.


## Verification

The editor ran 29 tests and all passed. The Shipping captures sampled the running game 14 times and found zero TCP listeners or UDP sockets. The automated runs check clock markers. They do not audition the menu transition.

The cook produced no missing-asset warnings. The engine still warned about a Fab plugin dependency and the disabled online subsystem. The audio bank holds only the studio MP3 conversions. All sixteen athletes loaded on each court. The six 60 s games used 37 of 39 reachable skills. At 90 s the count was 49 of 51. Five of six games met the score target at each duration.

| Solstice starters | HUD frames | Whole HUD swaps | Camera offset (cm) | Score | Median (s) | Failed gates |
|---|---|---|---|---|---|---|
| 97 | 4663 | 0 | 0.00000 | 6-3 | 4.212 | ultimate,median |
| 119 | 4589 | 0 | 0.00000 | 6-3 | 3.181 | none |

## Shipping at 60 s

| Seed | Score | RB used / reachable | Ultimates A / B | Median seconds | Goals missed |
|---|---|---|---|---|---|
| 119 | 6-3 | 7/7 | 3/1 | 3.181 | none |
| 13 | 2-6 | 6/6 | 0/0 | NA | ultimate |
| 404 | 0-3 | 4/4 | 1/2 | 6.867 | score, median |
| 42 | 6-4 | 6/6 | 1/0 | 1.000 | ultimate |
| 73 | 2-6 | 9/11 | 1/2 | 7.990 | median |
| 97 | 3-4 | 5/5 | 0/1 | 3.867 | ultimate |

12 of 21 full charges spent. Across all fired charges, the median was 4.4475 seconds. 14/14 breakaways completed, 1 fall and 0 knockdown violations. 0 movement snaps, 0 drives into set defenders, 0 low-value shots, 0 late exceptions, 0 hopeless threes and 0 skipped legal Ultimate windows.

## Editor at 90 s

| Seed | Score | RB used / reachable | Ultimates A / B | Median seconds | Goals missed |
|---|---|---|---|---|---|
| 119 | 8-9 | 10/10 | 3/2 | 5.028 | median |
| 13 | 5-8 | 5/5 | 2/2 | 12.866 | median |
| 404 | 2-3 | 6/6 | 2/3 | 6.867 | median |
| 42 | 6-6 | 9/9 | 2/3 | 8.528 | median |
| 73 | 2-10 | 12/14 | 2/4 | 8.985 | score, median |
| 97 | 3-6 | 7/7 | 3/3 | 3.167 | none |

31 of 40 full charges spent. Across all fired charges, the median was 7.4500 seconds. 18/18 breakaways completed, 3 falls and 0 knockdown violations. 0 movement snaps, 0 drives into set defenders, 0 low-value shots, 0 late exceptions, 0 hopeless threes and 0 skipped legal Ultimate windows.

## Ultimate coverage

Each fraction shows activations over earned charges. A 0/0 means no charge filled. Timings exclude unspent charges. The CSV files also record unspent hold time.

| Athlete | 60 s | 90 s | Unspent 60 s charges |
|---|---|---|---|
| Valerie "Val" Kovacs | 4/4 | 5/5 | - |
| Camille Laurent | 0/0 | 1/1 | - |
| Daniela "Dani" Reyes | 0/0 | 1/1 | - |
| Ji-Yeon Park | 0/1 | 3/4 | clock |
| Amara Okafor | 1/1 | 1/1 | - |
| Mina Takahashi | 2/2 | 3/3 | - |
| Soraia Vance | 0/1 | 2/2 | longPass |
| Freya Lindqvist | 0/2 | 2/2 | plantedCloseAttempt, plantedCloseAttempt |
| Sina Taufa | 0/1 | 1/2 | offRole |
| Ishani “Ish” Menon | 0/1 | 2/2 | locked |
| Luana Ferraz | 2/2 | 2/3 | - |
| Tala Dizon | 1/1 | 2/2 | - |
| Defne Aksoy | 0/1 | 1/3 | locked |
| Nadège Pierre-Louis | 1/1 | 1/2 | - |
| Saran Batbayar | 1/1 | 1/2 | - |
| Nour El-Sayed | 0/2 | 3/5 | needsFeed, needsFeed |

## Starter regression at 60 s

| Seed | Score | RB used / reachable | Ultimates A / B | Median seconds | Goals missed |
|---|---|---|---|---|---|
| 119 | 6-3 | 7/7 | 3/1 | 3.181 | none |
| 13 | 4-3 | 4/6 | 2/0 | 3.447 | skills, ultimate |
| 404 | 4-6 | 3/5 | 2/2 | 10.258 | skills, median |
| 42 | 8-5 | 9/10 | 1/0 | 11.745 | ultimate, median |
| 73 | 12-3 | 6/7 | 3/0 | 6.667 | ultimate, score, median |
| 97 | 6-3 | 5/6 | 2/0 | 4.212 | ultimate, median |

16 of 23 full charges spent. Across all fired charges, the median was 5.8060 seconds. 11/11 breakaways completed, 0 falls and 0 knockdown violations. 0 movement snaps, 0 drives into set defenders, 0 low-value shots, 0 late exceptions, 0 hopeless threes and 0 skipped legal Ultimate windows.

## Music checks

| Game | Selection and timing |
|---|---|
| Autotest (Solstice) | track=MUS_Match_Gemini_FinalBuzzer offset=30.704 marker=90.704 live=60.000 |
| Seed13 (Boardwalk) | track=MUS_Match_Gemini_B offset=31.992 marker=91.992 live=60.000 |
| Seed404 (RetroGym) | track=MUS_Rooftop_Lyria4 offset=30.874 marker=90.874 live=60.000 |
| Seed42 (Finals) | track=MUS_Match_Gemini_B offset=31.992 marker=91.992 live=60.000 |
| Seed73 (Rooftop) | track=MUS_Match_Gemini_FinalBuzzer offset=30.704 marker=90.704 live=60.000 |
| Seed97 (Underground) | track=MUS_Match_Gemini_FinalBuzzer offset=30.704 marker=90.704 live=60.000 |
| Retro90Autotest (RetroGym) | track=MUS_SakuraTemple_Lyria4 offset=0.724 marker=90.724 live=90.000 |
| CourtsAutotest (SakuraTemple) | track=MUS_Match_Gemini_B offset=31.992 marker=91.992 live=60.000 |
| CourtsSeed97 (TrenchLine) | track=MUS_Match_Gemini_C offset=30.280 marker=90.280 live=60.000 |

## Local history

See Commits.txt in the demo for the complete game change list.
