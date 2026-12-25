# RIMBREAKERS | Screens: caught or laid out

**Owner: studio director (17 Dec, studio head request; motion reference: youtube.com/shorts/7infb3DdIvk).** Applies to 2v2 and 3v3.

## When a screen comes
* **AI teammates come to screen often** when their handler is guarded closely: within about 1.5 m, contained, or locked down. In 3v3 the big or roller comes first; in 2v2 the partner does.
* **Humans call one** with **B (Call a pick)**, which sends the nearest teammate. With an AI handler, the human can still set screens by running into the on-ball defender's path.
* Screens are always legal (no charges, no moving-screen fouls).

## Blind screens in 3v3
* The defender needs to see the screener within 60° of their own facing direction to anticipate the pick. Only a personal read enables early navigation or a planned switch. The AI uses its delayed view for decisions and the current facing at contact.
* A teammate's warning is cosmetic. That teammate can still step up to help based on what they see. A real pass, drive or screen hit can still trigger a rotation.
* A direct hit on a planted blind screen always causes a bump or a knockdown. Slow approaches, glancing contact and moving screens can slide past without an impact.

## How a 3v3 screen resolves
The screener's Power and Screening compete with the defender's Power, Steal and Navigation. At the current settings, the defender's base resistance is 40% Power and 60% Steal. Seeing the screen adds 8 resistance. A hard screen costs 15 Turbo and adds 16 to the screener's edge. Fighting through costs 10 Turbo and subtracts 12. Repeated contact during the same encounter cannot charge either player twice.

When a defender sees a screen and the edge is at most −12, they can navigate it without a stun. Otherwise the game uses the size difference to determine the impact. Small players are up to 6′0″, medium players are 6′1″ through 6′6″ and large players are 6′7″ or taller.

* Each tier the defender has over the setter subtracts 8 from the impact and lowers the minimum bump time by 20% of its base. A small player can slow a large defender but cannot flatten them.
* A large player hitting a small defender on the blind side adds 2 impact, or 8 for a hard screen. The usual costs and resistance still apply.

| Result | Effect on the defender |
|---|---|
| Over or under | No stun. The 0.34 s navigation interval keeps the route stable. |
| Caught | The stun scales up to 0.90 s. The minimum is 0.50 s, 0.40 s against a setter one tier smaller and 0.30 s against a setter two tiers smaller. |
| Laid out | At 45 impact the stun is 1.20 s. It reaches the 1.60 s cap at 60 impact. |

* "Laid out" should be a highlight, roughly 10–20% of contested screens, not routine.
* A **LAID OUT!** comic banner fires on a laid-out screen, in the same style as ANKLES!.
* After a laid-out screen the handler has an open lane. The AI reads it with the same functions it uses for blow-bys.

## Ownership
* **G5:** the screen-contact resolution, extending the existing `Contact` rules (one definition with the bowl-through).
* **M1:** motion hooks.
* **Animator:** the laid-out knockdown, the get-up and the screener's hit, from the reference.
* **AI and 3v3 AI:** when to send a screener, and reading the result.
* **HUD:** the banner.
