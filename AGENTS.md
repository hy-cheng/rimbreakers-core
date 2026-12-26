# Working on Core

Core owns the shared 3v3 C++ match, AI, portable host, data, analytics and fixtures. Read the [build guide](README.md), [architecture](docs/architecture.md), [test matrix](docs/testing.md) and [assignment guide](docs/agents.md). The [design index](design/README.md) distinguishes runtime inputs from design history.

1. Check branch, pending changes and overlapping ownership before editing. Use one shared `staging` branch per repository. Everyone has standing permission to commit and push their own work to staging. Isolate risky experiments on a temporary branch from staging, verify and merge back. Reserve `main` for authorized releases.
2. Reproduce the issue with a recorded seed, six slots, engine, config and tick range. State the expected behavior. Keep changes scoped and preserve other contributors' work.
3. Build with `cmake -S . -B build -DCMAKE_BUILD_TYPE=Release` and `cmake --build build --config Release --parallel 4`. Run `ctest --test-dir build -C Release --output-on-failure --no-tests=error`. Compare the same fixtures before and after a rule change.
4. Stage named paths only. Run `git diff --cached --check`, review the diff and report the exact checks, first changed outcome and untested scope. Never force-push, reset a shared checkout, deploy or change visibility as part of review.

For studio work also follow the [workspace rules](STUDIO.md) and [repository guide](REPOSITORIES.md). The bundled movement skill requires private art and the playable client. It does not apply to standalone simulations.
