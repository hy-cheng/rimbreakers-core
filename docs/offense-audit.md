# How 3v3 decides whether to post up

A backdown starts when the engine accepts the move. A seal away from the ball, a catch with a defender behind the receiver and a hook off the catch are different events. Follow a possession from the delayed court view through the chosen command to the action that actually starts.

## Why guards used to back down centers

On Core `74b6047`, [the early post read](../Game/Source/T3Hoops/Strategy.cpp) checked for a matchup advantage. A second call to [the interior planner](../Game/Source/T3Hoops/AIHandle.cpp) later in the same decision could start a backdown on the strength of Finish alone, a favorable label in the move picker, or simply facing away. That fallback accounted for 58 of 85 starts in 48 games, including all 46 that failed the priority check. Nineteen of those 46 had zero ordinary push against the planned defender.

* In seed 145017 at tick 3963, Kat had 81 Finish but only 36 Power against Defne’s 76, with a ten-inch height deficit. She started the backdown and made a hook.
* In 145033 at 510, Kira’s back was turned to the basket. She initiated against Kai despite a negative post edge, then passed.
* In 145013 at 1037, Dash was stronger than Luz by 12 points but had 42 Power and 52 Finish. The mismatch label got him into the post.

In an isolated check, replacing representative heights with actual inches and removing the body model from the picker still admitted all six starts by players 72 inches or shorter. A shared rule at the point of entry is what prevents the fallback from undoing the first decision.

## What earns a backdown

[AIHandle.h](../Game/Source/T3Hoops/AIHandle.h) separates three decisions.

* `CanBackDown` gives priority to an edge of at least 10 with Power ≥75 or Finish ≥80. A high seal also qualifies with six inches of height, at least equal Power, Inside Shot ≥70 and Contact ≥60.
* `CanStartPost` admits those matchups as well as a strong player against an even opponent. This second route needs a nonnegative edge and either Power ≥75 or a three-inch advantage with Inside Shot ≥70 and Contact ≥60. Both fresh entries need a live defender in the way and time to operate. Position alone never decides the play.
* `SeekPost` makes a player leave the perimeter for a mismatch only with the priority read and either three inches of height or both Power and Inside Shot ≥75.

An actual bump can buy another beat. Each new 10 cm of progress must come with contact. When a defender vacates the lane, the player can release the seal and face up to attack. The [shot forecast](../Game/Source/T3Hoops/ShotSelection.cpp) and [post execution](../Game/Source/T3Hoops/PostUp.cpp) use the same [hook or turn release](../Game/Source/T3Hoops/PostShot.h).

A double already felt and seen on entry can replace a new backdown with a safe pass. During the post, a defender predicted to arrive later cannot by itself cancel the move. Check the containment pair, the delayed view and the actual flight lane separately. [DeliveryTo](../Game/Source/T3Hoops/Offense.cpp) prices the overhead pass after releasing the seal, just as the passer does. The receiver, timing, clearance and interception checks still apply.

## Paired results

Run `node src/qa/postBacktest.mjs [path/to/rimbreakers_sim.mjs]` from the Live repository for each engine with the same roster. Seeds 145000–145047 cover all 16 clubs at both ends, with opponent offsets 1, 4 and 7. Use 300 seconds, 60-second overtime, normal starting stamina, realtime Live CPU control and every 60 Hz tick. Count from tick 1. Each output line includes the six slots, full snapshot digest and first outcomes. Power and height comparisons with the nearest defender describe spacing at the start. A switch can give the planner a different mark.

| All 48 games, including overtime | Before | After |
| --- | ---: | ---: |
| Backdowns | 85 | 42 |
| Started by a player 72 inches or shorter | 6 | 0 |
| Shot released before passing | 49 | 30 |
| First shot made | 23 | 16 |
| Pass attempted | 34 | 10 |
| Pass within 30 ticks | 14 | 4 |
| Clean reception before a loose ball | 31 | 9 |
| Interrupted before a pass or release | 2 | 2 |
| Starts with at least six inches over the nearest defender | 22 | 19 |
| Shots released from those starts | 12 | 13 |

The paired Web engines were `243ea3d6` and `3ae7bec1`. Diagnostic and uninstrumented runs matched across 877,324 and 910,743 ticks respectively. The earliest change was Rhea’s off-ball movement in 145013 at tick 202. Luz scored three ticks sooner in 145038, at 444. Combined regulation scoring averaged 36.96 and 37.19 points. The sample does not establish a scoring gain. Three games went to overtime before the change and seven afterward.

The diagnostic build also checked the actual defender pair before court observation. All four quick passes had a double by the first tick after entry. Nine of ten passes saw two defenders at some point, including brief help. Seven catches left over two metres to the nearest defender. A teammate recovering a loose ball does not count as a completed pass.

| Live seed and tick | What to check |
| --- | --- |
| 145024 at 2784 | Amara starts near Luana. Teo and Luana complete the double at 2832. Kai catches at 2858 with 5.75 m of room, releases a scoop at 2950 and scores at 2984. |
| 145007 at 1853 | Amara passes under pressure. Paz intercepts at 1898. An acceptable lane still carries risk. |
| 145011 at 5434 and 145022 at 6684 | Freya and Koa respectively stop Val and Malik during floater gathers. Neither attempt reaches release. |
| 145010 at 13188 | Freya leaves the post against Koa and passes after 81 ticks. No double was recorded. |

## Other offensive decisions and remaining size rules

* [Clock and shot selection](../Game/Source/T3Hoops/Offense.cpp) preserve a reachable tying three, check for a safe lead hold and budget a moving gather once. [Triple threat](../Game/Source/T3Hoops/AITripleThreat.cpp) respects the same last-possession read.
* [Pass history](../Game/Source/T3Hoops/AIAdvantage.cpp) follows the accepted receiver. A rejected dribble cannot use a move or start the pause before the next one.
* [Spacing](../Game/Source/T3Hoops/TeamPlay.cpp) respects a called roll or pop. A pop behind a cutter leaves the lane available. A retained inbound clears stale routes and the cut cooldown. [Outlet choice](../Game/Source/T3Hoops/InboundMotion.cpp) compares both catches and the flight path while preserving human selection.
* [Court height](../Game/Source/T3Hoops/HoopsData.h) supplies actual inch differences for offensive matchup reads. Missing measurements give no advantage. Weak-side spacing uses shooting and interior skill before height. A weak finisher needs an open approach and sufficient jump reach to dunk.

The physical size system still uses [tiers](../Game/Source/T3Hoops/HeightGroups.h). Keep post force and screen impacts paired with Power when testing a continuous curve. Compare the same players at 72/73 and 79/80 inches as well as across wider gaps. Check same-tier contest neutrality, block timing, ball protection, reach, passing clearance and defensive assignments separately. Retain the controls for an athletic guard outjumping a center and for a genuine one-on-one mismatch in either direction.
