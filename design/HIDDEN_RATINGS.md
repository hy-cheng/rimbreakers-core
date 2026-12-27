# Hidden ability ratings and league results

Every player carries a `Hidden` block on their row in [ABILITIES_V2.json](../examples/roster/players.json). Hidden means hidden from the UI. `CourtInches` in the same block is the height used on court. These hand-tuned values are design inputs. They are separate from public ratings and from preferences such as how often a player wants to drive. Each key is an integer from 0 to 100. The common adjustment is centered on 50. Ordinary pass delivery is calibrated at 65. The match uses shared rules for all players. Existing special abilities, passive effects and authored move packages still have dedicated rules.

| Attribute | Game effect |
| --- | --- |
| Close | Layups, hooks, putbacks and ordinary shots within the close threshold. Dunks keep dedicated rules. |
| Mid | Floaters and two-point jumpers outside close range, including pull-ups and fades. |
| Long | Three-point shots, including the shorter corner line. |
| Deep | Scales the accuracy penalty per metre beyond the radial arc. A 50 retains the standard penalty. A 100 pays 45% and a 0 pays 155%. |
| CatchShoot | Up to ±5 rating points on catch jumpers. At 90 the AI can prioritize a clean relocation pass. |
| PullUp | Up to ±4 points on other perimeter jumpers and floaters. Also qualifies the matching fade package at 90. |
| Contact | Up to ±7 points scaled by interior contest. No bonus on an open layup. |
| Security | Pressure errors and protection against the second steal in a trap. |
| Accuracy | Ordinary pass velocity, interception exposure, pressured throw and lob error. |
| Vision | How much the AI values an available pass, with less benefit as risk rises. |
| Screening | Pick contact and preference for screen setters at 90. |
| Navigation | Resistance to screen contact. |
| Rebounding | Pursuit time, reach, position ranking and jump eligibility. |
| RimHelp | At 90 the AI treats a defender as a paint anchor. |
| Transition | At 95 the AI can send a runner ahead toward the rim. |
| Composure | Up to ±3 rating points with three seconds or less on the shot clock. |

Edit the numbers on the row. Nothing needs regenerating. `python tests/roster.py` checks roster coverage, bounds and fields.

The rows here are Core's test sample. Live and Circuit each own a `roster/` folder with the same two files, so balance a shipping player there. In Live, run `node Web/scripts/hidden-ratings.mjs --sync-roster` from the root afterwards to regenerate `Web/src/leagueTeams.json`. Normal builds reject drift without rewriting that file.

## Scoring profiles

These are base ratings, not make percentages. A change in public Finish from its roster value carries into Close. A change in public Range carries into Mid and Long. Deep only affects additional distance. Ordinary jumpers then receive catch or pull-up modifiers. Contests, timing and late-clock composure still apply. The same zone lookup drives the release window, AI timing and shot grade. The AI uses Long for screen targets and perimeter coverage, compares Close and Long for rolls, and can move a wing toward the elbow when Mid is at least 15 points better than Long and exceeds Close. Tendencies remain in HeroStyle.

### Dunk preference

Set `Style.Dunk` on a product roster row to an integer from 0 to 100. Omission means 100 and preserves the original eligibility checks. Zero rules out ordinary dunks, including alley-oop dunk catches, even at maximum Finish and Close. Scripted Ultimate finishes keep their own rules.

A value of 40 allows the player to consider a dunk on roughly 40% of possessions. Match seed, possession and player slot fix the decision for human controls, AI and previews. A favorable decision still requires a legal takeoff. The preference changes neither layup accuracy nor shot timing.

| Profile | Close | Mid | Long | Deep |
| --- | ---: | ---: | ---: | ---: |
| val_kovacs | 95 | 52 | 30 | 15 |
| ishani_menon | 60 | 72 | 78 | 65 |
| mina_takahashi | 42 | 40 | 30 | 18 |
| camille_laurent | 42 | 78 | 99 | 96 |
| sina_taufa | 98 | 37 | 15 | 9 |
| amara_okafor | 88 | 45 | 18 | 10 |
| dani_reyes | 65 | 85 | 94 | 88 |
| tala_dizon | 76 | 99 | 62 | 35 |
| freya_lindqvist | 89 | 33 | 12 | 8 |
| ji_yeon_park | 68 | 75 | 49 | 31 |
| luana_ferraz | 91 | 69 | 57 | 41 |
| soraia_vance | 38 | 54 | 68 | 38 |
| kira | 57 | 88 | 84 | 75 |
| nour_el_sayed | 57 | 60 | 48 | 33 |
| defne_aksoy | 52 | 78 | 45 | 27 |
| roxy | 81 | 82 | 66 | 48 |
| nadege_pierre_louis | 93 | 34 | 16 | 9 |
| saran_batbayar | 55 | 39 | 24 | 12 |
| kai | 60 | 72 | 58 | 44 |
| malik | 86 | 31 | 10 | 5 |
| dante | 47 | 96 | 87 | 82 |
| rio | 97 | 48 | 25 | 12 |
| bo | 61 | 40 | 20 | 13 |
| kenzo | 40 | 53 | 46 | 28 |
| ari | 85 | 91 | 68 | 52 |
| teo | 95 | 43 | 14 | 7 |
| zane | 98 | 41 | 23 | 14 |

## Zone scoring comparison

The comparison uses the previous 144-game result and repeats the same schedule on each of two 16-attribute builds. Each run covers 36 league matchups across four seeds per pairing, alternating the home team, for 32 games per player. All games finished and all team scores reconciled with their individual box scores. The 27 league players participated. Player results for each build (studio reference `scoring-season.csv`) include Ultimates.

| Combined per five minutes | 12 ratings | Initial 16 | Final 16 |
| --- | ---: | ---: | ---: |
| Points | 33.95 | 35.55 | 36.96 |
| Assists | 8.90 | 9.66 | 9.97 |
| Turnovers | 5.10 | 5.35 | 4.77 |
| Dunks | 4.15 | 3.70 | 4.17 |
| Three-point attempts | 4.94 | 5.50 | 5.31 |
| Three-point percentage | 44.3% | 48.6% | 52.5% |

The first build exposed a mismatch. Shooters could use Long to qualify for a three while some defenses and play calls still used public Range. The second pass updated those reads and encouraged pass-first creators to probe before taking early self-created threes. Ish went from 0.19 to 4.06 to 3.69 three-point attempts per game. Her final accuracy was 53.4%. The increase in league three-point accuracy remains a balance concern. This aggregate includes Ultimate shots and cannot isolate the effect of open looks, contest pressure or any one rating. The fixed rosters also limit how much a player's scoring can tell us about her own abilities.

The 16-attribute replay suite keeps the 15 original seeds and adds a screen roll and an alley-oop. It checks 17 snapshot histories in total. Old build scores can change because shot choices and outcomes change.

## Earlier 12-attribute benchmark

The following results predate zone scoring. See the scoring comparison (studio reference `scoring-season.csv`) for the follow-up.

### What changed after the first 144 games

- A forward body type slowed delivery and enlarged interception reach by 15 cm on top of existing player weaknesses. Ordinary passes now use accuracy for both. Amara went from 1.97 turnovers per game before the changes to 1.91 in the first pass and 1.00 after correction.
- Rebound pursuit and jump selection could exclude the leading big. Skilled rebounders can now jump as leaders and react earlier in close races. Amara, Malik and Teo went from 0.94, 1.00 and 0.72 boards to 1.69, 1.34 and 1.19. Position and box-outs still matter.

### Five-minute AI 3v3

Each build played all 36 league matchups four times, twice per side. Seeds 721000–721143 and teams matched across builds. Each player appeared 32 times with fixed teammates. All 432 games finished and the individual scoring totals matched every team score. See the player breakdown (studio reference `ability-season.csv`) for all three runs. A blank three-point percentage means zero attempts.

| Both teams combined | Previous | First pass | Final |
| --- | ---: | ---: | ---: |
| Points per game | 32.77 | 33.36 | 33.95 |
| Assists per game | 8.24 | 8.58 | 8.90 |
| Turnovers per game | 5.63 | 5.56 | 5.10 |
| Rebounds per game | 8.15 | 8.39 | 8.44 |
| FG% | 64.5 | 64.5 | 64.8 |
| 3P% | 45.7 | 45.4 | 44.3 |
| Dunks per game | 3.97 | 4.05 | 4.15 |

The scoring increase came mainly from 112 extra attempts across the schedule. The paired mean change was +1.18 points with an approximate 95% margin of ±1.18. This sample gives limited evidence of a lasting scoring increase. Team roles and opponent mix affect player averages.

Camille hit 55 of 77 triples. A replay audit found 31 makes on 31 attempts within three seconds of her Ultimate tell or execution, leaving 24 of 46 (52.2%) outside that window. This is a timing classification. Soraia took 4.47 triples per game, down from 4.75, as a corner option alongside Camille and Rio. Saran had 10.1 screens per game and only 1.31 points. A screen counts a new ScreenSet action, including attempts without contact. Her 1.75 turnovers still warrant attention. No individual scoring overrides were added to compensate for lineup effects.

In the private workspace, reproduce a schedule from Web with `node scripts/ability-season.mjs public/sim results.json 4 8`. Archive each simulation pair before comparing builds. The old and new replay outcomes differ. The 12-attribute build checked deterministic playback against 15 fixtures, including roll and lob sequences.

### Simulation cost

In Node, alternating the previous and final WebAssembly modules over 18 paired 5,000-tick runs after two warm-ups, median time per tick increased from 0.238 to 0.251 ms (+5.5%). Mean time rose from 0.233 to 0.259 ms. A shorter default-lineup test during build activity was noisier at 0.201 vs 0.247 ms median. Each version plays different possessions, so this includes differences in action mix. These numbers exclude rendering, audio, browser overhead and network traffic.
