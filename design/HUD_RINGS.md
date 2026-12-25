# RIMBREAKERS | Player rings (on-court HUD)

**Owner: studio director (17 Dec, studio head feedback).** "I can't tell who's on my team. The name tags are long and they blink. The current logos are too bright." This replaces floating name tags as the main way to read players in both cameras and both formats.

## The ring
* **Every athlete gets one ring on the court, under their feet.** It's drawn as a ground decal that follows the feet and sits under the body. Semi-transparent, about 35–45% opacity, so it reads clearly but never glows.
* **Colour by side, from the human's point of view:** your team is always **orange**, the opponents are always **blue**. In Watch (AI vs AI), home is orange and away is blue.
* **The controlled player** has the same team-colour ring (home orange, away blue), thicker, with a soft glow and no facing notch (studio head: everyone can see which way they face). No extra floating marker.
* **Muted palette.** Use desaturated, slightly darker orange and blue tuned for the court surface, readable on every court (wood, asphalt, temple stone, the trench boards). No bloom or emissive glow.

## The dial (Ultimate charge)
* The ring's outer edge is a **charge dial**: a thin arc that fills clockwise from 12 o'clock as Ultimate charge builds. It reads the existing charge accessors and computes nothing itself.
* **Ultimate ready:** the arc closes into a full circle and gains a small Ultimate glyph on the ring (semi-transparent, same team colour). It gives one gentle pulse when it becomes ready, then stays steady.
* Signature readiness shows as a small pip on the ring, not a separate bar.

## Turbo on the ring (studio head: "very visually obvious")
* Every ring carries a **turbo band**: a thick inner arc, inside the team-colour ring and the Ultimate dial, that **drains and refills live** with the athlete's turbo. It's full when turbo is full and empties clockwise as it's spent.
* Use the same lime as the HUD turbo bars so it reads as "turbo" everywhere. It's brighter and more opaque than the rest of the ring (about 75–85%), because this is the one value players must read at a glance.
* **Low turbo** (below the cost of a turbo action, about 20) turns the band amber. At **empty**, the band is a dim grey outline that slowly flickers once on reaching empty, then stays calm. Never flash.
* While **sprinting or spending turbo**, the band gets a subtle moving shimmer in the direction of drain, so you can see it being used.
* The Ultimate dial stays the thin outer arc, and the team colour stays the base ring, so the three layers read in order outer → inner: Ultimate, team, turbo.

## States
* **Locked down or contained:** the ring **pulses softly red**, a slow tint toward red at about 1–1.5 Hz and low amplitude. It's a gentle blink, never a flash. It stops when the lockdown ends.
* **Ball handler:** a small ball glyph on their ring.
* **Hot or Third Rail, if active:** a tint or glyph on the ring, not a floating label.

## Names
* **Remove the always-on floating name tags.** No blinking labels over players.
* Show a short name (first name only, max about 8 characters) for **1.5 s on the newly controlled player after a switch**, and on the receiver preview, then fade it out. That's the only name text over the court.
* Existing callouts like ANKLES!, BUZZER BEATER! and the Ultimate banners stay as they are.

## Rules
* No screen flashes. Red pulses are soft tints.
* Works in Broadcast and Behind the Play, in 2v2 and 3v3. Rings never hide the ball or shadow cues.
* One widget or decal component for every athlete. Size, colours, opacity and pulse are data, read from the existing HUD theme (UI_STYLE.md), with no new copies.
