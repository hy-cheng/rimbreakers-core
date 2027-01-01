# Working on Core

Core owns the shared 3v3 C++ match, AI, portable host, data, analytics and fixtures. Read the [build guide](README.md), [architecture](docs/architecture.md), [test matrix](docs/testing.md) and [assignment guide](docs/agents.md). The [design index](design/README.md) distinguishes runtime inputs from design history.

1. Check branch, pending changes and overlapping ownership before editing. Use one shared `staging` branch per repository. Commit your own work locally. Push only when the owner says to. Isolate risky experiments on a temporary branch from staging, verify and merge back. Reserve `main` for authorized releases.
2. Reproduce the issue with a recorded seed, six slots, engine, config and tick range. State the expected behavior. Keep changes scoped and preserve other contributors' work.
3. Build with `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release` and `cmake --build build --config Release --parallel 4`. Run `ctest --test-dir build -C Release --output-on-failure --no-tests=error`. Compare the same fixtures before and after a rule change.
4. Stage named paths only. Run `git diff --cached --check`, review the diff and report the exact checks, first changed outcome and untested scope. Never force-push, reset a shared checkout, deploy or change visibility as part of review.

Core is clean basketball. Team, player, court and Ultimate gimmicks belong in product repositories as [plugins](docs/plugins.md).

For studio work also follow the workspace rules (local `private-docs/STUDIO.md`) and repository guide (local `private-docs/REPOSITORIES.md`). The bundled movement skill requires private art and the playable client. It does not apply to standalone simulations.

## Shared 3v3 gameplay

Implement shared 3v3 gameplay and AI rules once in Core for Live, Circuit and localhost Quickplay by default. Scope a rule change to one mode only when the user explicitly requests it. Reproduce an issue in the mode where it was reported.

**Live and Quickplay intentionally have different rosters and balance. Do not compare them or override their data to make them match.** Verify each mode independently at 60 Hz through its normal entry point with its own roster, tuning, equipment, modifiers and timing. For regression tests, replay the same inputs against that mode's own baseline. Keep product features and release workflows separate.

## Game clock

Use 60 Hz only for game logging, gameplay tests, animation QA and replay regression tests. Record each simulation tick. Derive slow motion from that recording.

## Cleanup for all tasks

Every lead and delegated agent must follow this rule on every machine, including cloud VMs. Include it in every assignment. Each agent removes its own temporary files, scratch directories, intermediate renders and disposable QA outputs as soon as they are no longer needed. Use unique temporary directories and verify cleanup, including after failure or interruption. The lead checks for leftovers at handoff and resumes unfinished cleanup after a restart.

Once the user has seen a visual preview, remove any remaining preview-only files on their next prompt without waiting for a reminder. Preserve original assets, captured references, approved deliverables, reproducible inputs and necessary evidence. Verify ownership and paths before deleting anything. Report any leftovers that could not be removed safely.

## Animation storage

For every animation research video you download, immediately label it in the shared reference manifest at `../RimBreakers-References/Manifest.md` with its source, saved path and the specific movement or question it was collected for. Follow the studio rules below for reuse and review.

Every animation lead, artist, reviewer and delegated worker on every machine must follow animation cleanup (local `private-docs/STUDIO.md#animation-qa-storage`). Include it in each assignment. Generate intermediate frames and test takes in unique OS temporary storage outside Art. Keep final review videos and necessary evidence. Clean up intermediate renders when review ends and remove superseded test recordings after verifying replacements and references. Report storage used, removed and left behind after substantial QA runs.
