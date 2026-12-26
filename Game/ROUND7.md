> **Historical reference.** These notes describe earlier studio builds. Commands, branches and asset locations are archival. Use the [3v3 build guide](../README.md) and [current contribution policy](../CONTRIBUTING.md).

# RIMBREAKERS round 7 Quick Play

The Windows Shipping snapshot is b5d34b55f2757c700f5a150728bc869841070f16. Run Play90.cmd (studio reference `../Demo/round7/Play90.cmd`) or Watch90.cmd (studio reference `../Demo/round7/Watch90.cmd`). The campaign stays disabled. The release report (studio reference `../Demo/round7/RIMBREAKERS.md`), metrics (studio reference `../Demo/round7/Review/Balance.md`), court fixtures (studio reference `../Demo/round7/Review/ShippingCourts.csv`) and known issues (studio reference `../Demo/round7/KNOWN_ISSUES.md`) accompany the snapshot.

## Verification

- Pipeline 052347-273 passed 53 tests, the 60-second starter and 90-second mixed simulations, and Shipping Solstice seed 119. This includes legal Ultimate use for every athlete, protected knockdown recovery, poster contact, sudden death and rematch reset.
- Shipping 052622-800 ran all eight courts with all 16 athletes represented across the fixtures. Every game finished at 90 seconds. No camera displacement, HUD swaps, movement snaps or recovery violations were recorded. Seven games missed the four-second Ultimate median. Boardwalk also missed the score margin. Keep the aggregate failure visible.
- The paced Underground game (studio reference `../Demo/round7/Review/Paced90.log`) reached the horn at 89.985 seconds. The last playback callback was 59 ms before the hit marker. The recording played out at 96.633 seconds. Only player pause stops regulation. Results wait for input unless a Watch user explicitly enables continuation.
- The three-dunk review (studio reference `../Demo/round7/RIMBREAKERS-R7-RimRock-Three.mp4`) measured 13.66, 20.50 and 24.40 cm of hinge deflection with five, six and eight cycles. The clip uses post-match staged poses and a separate recorded cue mix. Camera pitch, height and lens stay fixed.
- The Shipping index includes all 237 approved match recordings and excludes the retired generated packages. Gemini C is reserved for the front end.

## Balance

| Six mixed simulations | 60 s | 90 s |
|---|---:|---:|
| Within six points | 6/6 | 6/6 |
| Both met basket floor | 4/6 | 6/6 |
| Median full-to-fire | 1.683 s | 4.167 s |
| Athletes firing | 6/16 | 12/16 |
| Posterizers | 2 | 4 |
| All gates passed | 1/6 | 4/6 |

The 90-second game uses a 0.56-second return pass. The one-minute game retains the authored pass after the shorter trial diverged between editor and Shipping. Both use the quicker 0.66-second collection threshold and 0.10-second pickup. Meter awards and acceptance gates are unchanged. The short-format and full-format logs are 051710-847 and 051324-584 respectively. The interactive draft still enforces roles. Exhaustive lineup and physical four-controller coverage remain unverified.
