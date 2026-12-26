# Defensive contact: hand-checks and cutter jams

**Owner: studio director. Requested by the studio head, 18 Dec 2026.** Rules: Gameplay 5 (owns `Contact`). Animation: Animator 21. One code path for 2v2 and 3v3. The same rule drives human-controlled, AI-teammate and AI-rival defenders.

Defenders should look physical. A defender close to her player keeps a hand on her now and then. When that player tries to blow by or go backdoor, the defender gets both hands into her and tries to knock her off her line.

**This is automatic contact, not a shove.** There is still no shove input and no take-charge input (CONTROLS.md). There are still no fouls of any kind (BASKETBALL_FIRST.md: no charges, ever). Contact only ever happens through the two contextual actions below.

## 1. Hand-check (one hand, mostly feel)

* **When:** the defender is guarding a player (on-ball or off-ball) and is within **1.0 m** of her, roughly facing her (within ±70°), and on her feet. She isn't jumping, poking, contesting with a raised hand, stumbling or beaten.
* **How often:** "sometimes", not constantly. Once the conditions have held for **0.3 s**, engage with about a **60%** chance. Hold the check for **0.6–1.4 s**, then release, with a **1.0–2.5 s** cooldown before the next one. Values go in data.
* **What it looks like:** an upper-body **additive layer** on top of the current locomotion (stance, slide or backpedal). The near arm reaches out, and the palm or forearm rests on the opponent's hip or lower back. Use hand IK to an attach socket on the opponent's hip, so the contact stays planted while both players move. Blend in over about 0.12 s and out over about 0.15 s. Break off at once if the distance goes over **1.25 m** or any other action starts.
* **Effect:** cosmetic. No speed, steal or shot change.

## 2. Two-hand jam (the push on a blow-by or cut)

* **When:** the player being guarded makes an explosive move past the defender, contained or not, and the defender is still in her path. That means within **1.2 m**, roughly between the attacker and where she's going (dot ≥ 0.3), and not already beaten. Two triggers:
  * **On-ball:** any turbo drive past her: a containment blow-by, or a downhill turbo start from outside containment.
  * **Off-ball:** a cut toward the rim, i.e. a backdoor or basket cut (the existing TeamPlay cuts) where the cutter accelerates past her defender.
* **The move:** the defender squares her hips, gets both hands into the attacker's chest or side, and drives through with her legs. The attacker gets a paired **jolt reaction**: her torso rocks back, she loses a step, and her line bends away.
* **Who wins:** reuse the existing contest, not a new formula.
  * On-ball, contained handler: the containment blow-by result already decides it. A set defender with more turbo stays attached. If the defender wins, play the full jam. If she loses, play a **late reach**: one or two hands slide off, then a turn-and-run. Beaten stays beaten.
  * On-ball, any other turbo drive past a defender who is in the path (the usual case; most blow-bys start outside containment): use the same shared comparison as the off-ball jam below.
  * Off-ball: run the same comparison `ResolveScreen` uses, the cutter's Power plus committed turbo against the defender's Guard/Power plus turbo. Same helper, called with the cutter in the screener's slot. If it can't be reused cleanly, extract the comparison into a shared function and call it from both places.
* **Effect when the defender wins (data):** cutter speed **×0.6 for 0.30 s**, and the cut path deflected **15–25°** away from the rim. The defender pays a **0.15 s** recovery and **6 turbo** (the same as a hard closeout).
* **Effect when the defender loses:** the attacker goes by at full speed and the existing bowl-through rules apply if they collide.
* **Cooldown:** one jam per matchup every **2.0 s**. A cutter who gets jammed can still re-cut.

## AI

No new AI decisions. Both actions fire from the defender's movement and contact layer, so AI defenders get them for free. The AI never steers into contact to trigger a jam. Its cutting logic doesn't change. Cutters already pick lanes, and a jammed cut just plays out slower.

## Animation (Animator 21)

* **Inventory first** (Reviews\Anim\ANIM_INVENTORY.md). Candidates to reuse: body-up and seal contact poses from containment, Trio_ScreenBump, the DefenderReact stumbles for the attacker's jolt.
* **Trace what's missing from reference video** with Tools\VideoMocap: hand-check reach layers (L and R), the two-hand jam (L and R approach), a late-reach whiff, and the attacker's jolt reaction (front and side). Find good footage of off-ball hand-checking and of jamming a backdoor cutter. @kaka_animator is the preferred source, with real game footage as backup. Footage stays local in Game\Saved\RefCache.
* Paired timing: the defender's hand contact frame lines up with the jolt start frame (±1 frame).
* Reference-vs-ours side-by-sides go to studio laptop by default (never committed or shipped).

## Done when

* Unit tests cover both triggers: the hand-check timing and cooldown, the on-ball jam reusing the blow-by result, and the off-ball jam reusing the shared contest. Both formats are covered.
* Light sim check only: units plus up to about 6 fast-forward seeds. The contact-drive gate stays at **≤0.25**. Report how many hand-checks and jams fire per possession; aim for a hand-check in most half-court possessions and a jam about once every 2–3 possessions.
* A short QA capture of a hand-check, an off-ball backdoor jam and an on-ball blow-by jam, filed through the QA Batcher inbox.
