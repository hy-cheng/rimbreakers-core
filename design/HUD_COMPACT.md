# RIMBREAKERS | Compact match HUD (approved 17 Dec)

**Owner: studio director. Approved by the studio head ("Okay, good... let's get this in the game").** Reference mock-ups (pixel targets, live HTML) are in `ui\mock_hud_compact\`: A2.png, A2_close.png, Rings_Turbo.png, and hud_compact.html (`?opt=A2`). This replaces the six large athlete cards. 3v3 first; it uses the same component for any team size. The player rings under each athlete's feet are specified in HUD_RINGS.md.

## Removed
Athlete cards with "CPU", ability names, OFF/DEF, numeric values (e.g. 55/100), the team-skill diamonds, and any panel or team-colour underline behind the chip groups.

## Player chips (top corners)
* **One chip per athlete:** home on the top-left, away on the top-right. They float over the game with a soft drop shadow and no panel. Each group stretches inward until it is about 16–24 px from the centre scoreboard, with chips scaled up to match (A2.png).
* **Portrait:** the hero's FULL card portrait (head, hair, some shoulders) in a rounded-rectangle chip at the portrait's own proportions. Never a tight eye crop.
* **Team frame:** home orange, away blue, from the single `TeamPalette(Team)` lookup that the rings also use.
* **Ultimate charge:** the frame fills clockwise from the top in team colour as Ultimate charge builds, read from G4's charge accessors.
  * **Ultimate ready:** the frame turns gold and gains a diamond glyph, and the gold glow **pulses slowly** (about a 1.35 s cycle, eased fade in and out, never a hard flash).
* **Ultimate button hint (studio head):** when an athlete on **the human's team** has their Ultimate ready, show the activation button **under that hero's chip** (below the turbo bar). It's the device glyph for the Ultimate button: **LB** on Xbox, **L1** on PlayStation, **[T]** on keyboard, from the same glyph lookup as the POWER hint. It's full brightness and pulses in time with the gold frame on the controlled player; on an AI teammate who's ready it's shown at about 60% (you switch to them to fire it). There's no hint on the opposing team's chips.
* **Skill ready:** a small lime pip at the top-right corner of the chip, shown when that athlete can fire their skill now.
* **Turbo:** a clearly readable bar directly **under each chip, the full chip width**, about 6–8 px tall at 1080p (studio head: "read it really fast"). Lime when healthy, **amber** below the turbo-action threshold (about 20), and a dim outline when empty. It mirrors the turbo band on that athlete's court ring (same colours, same value).
* **Your player:** a **thicker white outline with a soft glow**, the strongest frame on screen.
* **Lockdown:** a red tint over the portrait with a red outline, labelled **LOCKDOWN** wherever a label is used.

## Team POWER bar (bottom corners)
* **Placement:** home's bar is at the bottom-left, about 420×22 px and 36 px from the screen edges. Away's is mirrored at the bottom-right and fills right to left. No panel, with the same drop shadow as the chips.
* **Segments:** 3 slanted segments in team colour that fill smoothly as the TEAM earns charge. A partly filled segment is a dimmer team colour; a full one is solid with a white edge and a gentle steady glow.
* **Label:** a lightning glyph plus "POWER", with a **button hint** beside it: an "RB" bumper pill on gamepad, "[R]" on keyboard, switching with the active device. The hint lights up in team colour when at least one segment is full, and dims to about 40% otherwise.
* **Spending:** pressing RB to fire a skill spends exactly ONE segment, the outermost full one. That segment **blinks white twice (about 0.15 s), then shatters** into 6–10 glass shards in team colour that fly out, spin, fall and fade (about 0.4 s). The others stay intact. The effect stays within the bar area: no screen flash, no shake.

### Economy change behind the bar (director decision)
* **Team meter:** the signature economy becomes a team-shared POWER meter of 3 segments. Each segment costs the current signature charge (50).
* **Earning:** every teammate's earned actions fill it, using the same award table, CHARGE.json, with one definition.
* **Spending:** any teammate whose skill is legal can spend a full segment.
* **Refills:** the bar refills during the game, replacing the old fixed "3 signatures per team per game" cap, the same as Ultimates, which are uncapped.
* **Tuning target:** about 3–5 signatures per team per game, with direct special points under about 20%.
* **Unchanged:** Ultimates stay per-athlete on each chip's frame.

## Scoreboard (top-centre)
Unchanged content: ball/shot clock, HOME score, game clock, AWAY score. It's re-centred so the chip groups can reach it evenly.

## Rules
No flashes or camera shake. Readable at 1080p from a couch, in both cameras. One chip component and one bar component, used for every athlete and team, with all sizes, colours and timings in data from UI_STYLE.md. Close duplication-audit rows D28–D31 in the process.

## Notice banners: allow-list only (18 Dec)

Text banners are only for big moments: **BUCKET / SLAM / SPLASH / POSTER, BLOCK!, STEAL, ULTIMATE (name), LAID OUT!, ANKLE BREAK, ALLEY-OOP, and game state (HALFTIME, FINAL, OVERTIME)**. Everything else, including pass types (CHEST, BOUNCE, LOB), REBOUND, SCOOP, TAKEOFF, RECOVERY, REACH MISSED, TIPOFF and other move labels, stays out of the banner. Those events still go to the Scout log and the input display. The filter is an allow-list, not a block-list, so new event labels are hidden by default.

Name tags: only the newly controlled player's name, for about 1.5 s after a switch. Never more than one at a time per human player.

## Ultimate "ready" means usable now (18 Dec)

* The gold pulse and the bright LB/L1/[T] hint show only when the Ultimate can **fire right now**: charged AND its situation requirement is met. This uses the same check gameplay uses.
* Charged but not currently legal: the chip shows steady gold with no pulse, and a dimmed hint with a short reason, e.g. "LB · needs ball" or "LB · on defense".
* Pressing LB always gives either the Ultimate or a visible reason, with a red chip blink, a deny sound and the reason on the input display.

* **AUTO Ultimates:** the chip shows an AUTO tag instead of the LB hint. It still pulses gold when charged and usable, and the Ultimate banner plays when it fires.

## Hero names in UI (18 Dec, studio head)

All menus and UI refer to a hero only by their **card name**: first name or nickname (Val, Dani, Ish, Ji-Yeon…). **Never the last name or full name** (results, MVP, Team Select, HUD, banners, pause, tips). There's one `DisplayName` source in the roster data. Full names live in data for credits and bios only.
