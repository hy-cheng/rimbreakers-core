# Men's roster expansion

Each player has 430 base points across seven ratings, ten more than the original 16 public players. Frame adjustments still apply in play. The five offensive Ultimates score two points each. The four defensive Ultimates cover different threats.

| Player | Archetype | Pace | Handle | Finish | Range | Steal | Block | Power | Ultimate |
|---|---|---:|---:|---:|---:|---:|---:|---:|---|
| #20 Kai Mori | Playmaker | 84 | 92 | 55 | 65 | 59 | 34 | 41 | Bank Statement |
| #50 Malik Brooks | Rim Protector | 47 | 36 | 73 | 28 | 59 | 94 | 93 | High Security |
| #27 Dante Rios | Sharpshooter | 66 | 73 | 51 | 92 | 54 | 45 | 49 | Velvet Fade |
| #4 Rio Alves | Highflyer | 88 | 57 | 91 | 40 | 51 | 52 | 51 | Skyline |
| #40 Bo Chen | Lockdown | 68 | 42 | 53 | 34 | 85 | 64 | 84 | Lockbox |
| #6 Kenzo Diop | Playmaker | 80 | 86 | 39 | 54 | 83 | 45 | 43 | Read Ahead |
| #31 Ari Rao | Scorer | 78 | 77 | 82 | 74 | 46 | 34 | 39 | Mirage |
| #41 Teo Tui | Rim Protector | 42 | 42 | 82 | 31 | 51 | 88 | 94 | Hard Stop |
| #26 Zane Ward | Highflyer | 79 | 52 | 93 | 39 | 41 | 58 | 68 | Redline |

## Offensive Ultimates

- **Kai, Bank Statement** banks a lob off the glass. Deny the cutter or intercept the setup.
- **Dante, Velvet Fade** spins into a right-shoulder fade from 3.6 to 5.5 m. Crowd the elbow and force him inside.
- **Rio, Skyline** finishes with a partner. Deny the setup early or challenge with a rim defense Ultimate.
- **Ari, Mirage** mirrors the double spin over his left shoulder from 2.5 to 4.5 m. Keep him away from the paint.
- **Zane, Redline** explodes straight up for a dunk. Deny the catch or poke during the tell.

Both fadeaways reuse Luana's timing. The defender can poke 0.30 to 0.55 seconds into the move. The two launch bands apply even in human 3v3.

## Defensive Ultimates

- **Malik, High Security** catches close shots and dunks near the rim. Pull him away with a screen.
- **Bo, Lockbox** traps an exposed dribbler. Pass before the trap closes.
- **Kenzo, Read Ahead** intercepts a passing lane and starts a break. Use short passes or drive.
- **Teo, Hard Stop** swats a shot while facing the shooter. Cut behind his stance.

Ratings and ability data live in [ABILITIES_V2.json](ABILITIES_V2.json). Body frames and move loadouts live in [DefaultGame.ini](../Game/Config/DefaultGame.ini).

## Initial balance check

Each preset faced all six league teams at home and away in the Web league simulator. Seeds 5000000 through 5000005 correspond to opponent order, with the same seed for both sides.

| Preset | Wins in 12 | Points for | Points against |
|---|---:|---:|---:|
| Kai, Malik, Dante | 4 | 200 | 206 |
| Rio, Bo, Kenzo | 8 | 214 | 167 |
| Ari, Teo, Zane | 8 | 212 | 212 |

The newcomers won 20 of 36 games. All nine recorded 12 or 13 ultimate uses each. Watch Rio's scoring alongside two defensive ultimates in larger samples. These games test full trios and cannot isolate individual strength.

In separate 300-second AI matches, Ari started Mirage at 4.21 m on seed 119 and Dante started Velvet Fade at 5.38 m on seed 7. Both entered the shot phase 44 ticks later.
