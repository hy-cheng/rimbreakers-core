# Contributing to Core

Start with the [standalone build](README.md) and [architecture guide](docs/architecture.md). For changes spanning products, identify the owner in the repository map (local `private-docs/REPOSITORIES.md`) before editing.

1. Describe the rule or defect in terms of an observable outcome. Include a seed and tick range for a match issue.
2. Use the shared `staging` branch for routine contributions. For potentially disruptive experiments, branch from `staging` in isolation, verify the change, merge back and retire the temporary branch. Reserve `main` for releases.
3. Write the smallest regression case that demonstrates the difference. Use the [test matrix](docs/testing.md) to select portable and host checks.
4. Keep visual assets, credentials, machine paths, build outputs and scratch captures out of the patch. Explain units, thresholds and unusual decisions where they are defined.
5. Review the staged diff and run `git diff --cached --check`. Submit the change with a summary, verification results and any host dependencies.

Review behavior at the boundary as well as the happy path. Explain disagreements with a reproducible example. For agent-assisted changes use the [assignment guide](docs/agents.md).
