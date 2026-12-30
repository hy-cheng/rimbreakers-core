# From lineup to result

[Core](../README.md) runs one shared basketball implementation. [The source manifest](../sim/sources.json) selects C++ translation units for CMake, the optional Node/WASM host, and the Live and Circuit builds. The former application, editor and asset import pipeline are retired.

1. [The CLI](../sim/__main__.py) resolves six distinct league slots by jersey, selects the seed, validates overrides and records the effective tuning. A fresh child process owns each game. This isolates mutable global state across parallel workers.
2. [The data host](../sim/host.h) loads the roster, configuration, timing and policy. The [reader generator](../sim/gen_data_loader.py) reads plain struct declarations from [HoopsData.h](../Game/Source/T3Hoops/HoopsData.h), [HeroStyle.h](../Game/Source/T3Hoops/HeroStyle.h) and [HiddenRatings.h](../Game/Source/T3Hoops/HiddenRatings.h). Keep serialized members as individual declarations. The [portable headers](../sim/ue_shim/) supply the original math, random stream, containers and table interfaces in C++20. No engine SDK is involved.
3. [The runner](../sim/runner.cpp) configures CPU quick match, stamina and overtime. [FMatch](../Game/Source/T3Hoops/Match.cpp) advances in 1/60 second steps. Start with [offense](../Game/Source/T3Hoops/Offense.cpp), [defense](../Game/Source/T3Hoops/Defense.cpp), [set plays](../Game/Source/T3Hoops/SetPlay.cpp) or [steering](../Game/Source/T3Hoops/Steering.cpp) to follow a decision.
4. [Analytics](../sim/analytics.py) aggregates the event log and final player boxes. [The inspector](../sim/inspector.py) embeds the original trace in an offline page. Playback changes the displayed tick only.

The [3v3 offense audit](offense-audit.md) follows a choice from the delayed court view to the move the match accepts. It includes replay cases for investigating conflicting rules before changing player size or scoring.

## AI Turbo effort

Each athlete has independent `Style.OffensiveEffort` and `Style.DefensiveEffort` ratings from 0 to 100. Omitted values default to 70. The host can set `TurboFocus[side]` to `ETurboFocus::Offense` or `ETurboFocus::Defense` after starting a game. Both teams start balanced.

At 70, routine AI running can spend two thirds of a full tank on either end when balanced. A focused team can spend the whole tank on its chosen end and only the top third on the other end. The allowance scales with effort divided by 70, capped at full capacity or one third on the non-priority end. Zero effort saves routine sprint fuel. An on-ball defender, shot closeout or emergency rim rotation can still sprint, as can an accepted receiver or a player attacking a scoring opportunity.

[AI Turbo](../Game/Source/T3Hoops/AITurbo.h) checks the full one-second start cost including First Step, then checks each extra stride. A possession change does not refill the tank or cancel an accepted burst. Manual controls, moves, stamina and regeneration keep their own rules.

## Integration boundary

Core plays without gimmicks, Ultimates, skills or passives, and its rules name no players. Products add those through [match plugins](plugins.md). The [example roster](../examples/roster/roster.h) is the one Core tests with.

For products with Ultimates, the AI chooses inbound roles, passes, shots, runs and defensive assignments from the basketball situation. Equipping or charging a card must leave those choices unchanged. The activation step can use a legal opportunity after the ordinary commands are ready. Players can react to an opponent's visible windup or an active move. The gameplay tests compare identical positions with empty and full meters and check activation separately.

[Rule and timing data](../design/README.md) belongs to Core. Each product owns its players in its own `roster/` folder. Live adds input, WASM exports and production presentation. Circuit links those gameplay objects with campaign roster and progression overrides. Each product owns its branding and packaging. Fastbreak is a separate prototype. Studio setup (local `private-docs/REPOSITORIES.md`) is optional.

Replays require matching source, inputs, binary, seed and lineup. A tiny floating-point difference near a pass threshold can lead to an entirely different possession. Native and WASM results can differ. Use the same backend throughout an experiment, compare release and scoring ticks and find the first changed target before interpreting end scores.
