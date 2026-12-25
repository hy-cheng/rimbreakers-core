# Assigning work to agents

Give each task one owner, a bounded set of files and a reproducible acceptance check. Start with [AGENTS.md](../AGENTS.md). These assignments work with a local coding assistant or a human contributor. CI runs tests only. It has no agent or deployment credentials.

| Assignment | Owns | Deliverable |
| --- | --- | --- |
| Investigator | Read-only trace of a specific possession | First divergent tick, relevant state and a minimal repro |
| Simulation engineer | Named rule files and their tests | Small change, failing baseline and passing candidate |
| Data maintainer | Named design inputs and generated tables | Regeneration command and field-level comparison |
| Independent reviewer | Read-only review of the candidate revision | Boundary case, result and unresolved risks |
| Integrator | Cross-repository revision selection and build | Matched versions and test results for affected products |

## Example assignment

> Investigate a launch that spends different fuel at different update rates. Own only FirstStep.h and the launch case in tests/rules.cpp. Compare one second with the same time split at the plateau and taper boundaries. Preserve the rearm threshold. Return the failing case, patch and test output. Leave the host and renderer untouched.

## Handoff

1. Coordinate ownership on one shared `staging` per repository. Isolate risky experiments on a temporary branch from `staging` and merge back after verification. Share the baseline revision and test inputs.
2. Parallelize independent investigations. Give one writer responsibility for each generated output and each shared build. Coordinate changes to common headers before linking.
3. Ask a reviewer to challenge the result using the exact candidate revision. Record skipped checks and why. Follow the additional art review instructions for visual work.
4. The integrator reruns affected checks after combining changes. A review assignment grants no permission to publish, change repository visibility or deploy a product.
