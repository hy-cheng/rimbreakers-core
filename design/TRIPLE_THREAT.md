# RIMBREAKERS | Triple threat after the catch

**Owner: studio director (17 Dec, studio head request; motion reference: youtube.com/shorts/hrLisfo0oo4).** Applies to 2v2 and 3v3. **AI-only behaviour (studio head): there are no human inputs or bindings for it.** Human defenders can still get bitten by it.

## When
* **On a perimeter catch** (outside about 5.5 m) **before the first dribble**, the receiver can settle into **triple threat**: ball on the hip, knees bent, pivot foot set.
* **If they're open, they skip it and attack** (shoot or drive, per the Advantage rule).
* Triple threat is for when they're guarded. **High-Handle players** (about 75 and up) use it often; low-Handle players rarely, with smaller effects.

## Moves (AI only)
| Move | Effect |
|---|---|
| **Jab step** | A hard jab with the free foot. It can make the defender **bite**: a crossover-style off-balance lean, using the existing bite reactions |
| **Pump fake** | The existing pump fake, extended into triple threat. Ball up to the shooting pocket. It can make the defender **jump or lunge** on the closeout |
| **Blow-by** | Turbo first step past the defender, usually right after a bite. After a bite it's an **advantage**, so attack the rim |
| **Rip-through / shot** | A normal shot or drive from triple threat |

* Jab, pump fake and blow-by can chain (jab → pump → go), like Ji-Yeon's dribble chains. Each extra fake against the same defender works a bit less well.

## Bite math (in data, one definition shared with the dribble-move bites)
* Bite chance = handler Handle (and the fake's quality: timing and a real shooting threat for pump fakes) against defender Guard, discipline and fatigue.
* **Range matters for the pump fake:** a defender only bites hard if the shooter is a real threat from there. Shooters get bigger pump-fake bites; non-shooters get almost none.
* A defender who bites gets a reaction window (lean or jump) of about 0.35–0.6 s. A blow-by inside that window wins cleanly; after it, the defender recovers.
* No charges: if the handler drives into a recovered, set defender, the bowl-through rule applies.

## Read and outcome (studio head)
* **Take whatever works, immediately** (within about 0.2 s): pump-fake bite → drive or the STANDARD jump shot (no step-in, studio head); jab bite → blow-by; defender sags off the jab → shoot. No extra fakes once one has worked.
* **It doesn't work every time.** A disciplined defender stays home, and the handler **dribbles back out** (reset or retreat) to re-attack or pass. Bite rates are about 35–55% for elite handlers against average defenders, and much lower against high-Guard defenders.

## AI
* AI receivers with high Handle use triple threat when guarded on the catch: jab and pump to create a bite, then blow-by and attack, or kick it on if help comes.
* AI defenders bite according to the same math. Disciplined, high-Guard defenders bite less.

## Ownership
* **Gameplay 7:** the triple-threat state, moves and bite resolution.
* **Animator 13:** the triple-threat motion set from the reference.
* **AI and 3v3 AI:** usage.
* **HUD:** none beyond the existing ANKLES! banner on a big bite.
