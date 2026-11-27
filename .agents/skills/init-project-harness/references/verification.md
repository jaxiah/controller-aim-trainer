# Project Verification

Discover the target project's build, tests, static/architecture checks, benchmarks, and CI. Reuse an adequate existing entry point. A documented command is enough when another wrapper would add no value.

If an actual gap warrants a unified entry point, use the smallest script in the project's existing language/tooling:

```text
quick = existing inexpensive iteration checks
full  = quick + checks required for the relevant delivery scope
```

- Run in the documented environment with actual prerequisites and reproducible inputs.
- Return nonzero when a required check fails or cannot run. Distinguish passed, failed, skipped, and unavailable checks; never report unexecuted checks as successful.
- Keep failure diagnostics actionable and indicate subsequent checks that were not run.
- Include build, behavioral/regression tests, static/architecture checks, and performance measurements only as relevant. Do not impose a test framework or runtime just to standardize the interface.
- Acceptance may require task-specific evidence beyond the umbrella command. Functional tests do not establish latency, throughput, memory, or resource budgets; use reproducible benchmarks and established budgets where needed.
- When no complete automated verification exists, retain the useful existing checks and report gaps. Missing fixtures, datasets, permissions, or services are unavailable evidence, not passing checks.

These are design requirements for project-native verification, not a bundled verification engine. Create project scripts or tests only when the target and authorized task justify them.
