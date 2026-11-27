---
name: init-project-harness
description: Onboard or improve a code project's agent environment by connecting navigation, knowledge, architecture constraints, and existing build/test feedback. Use for project harness setup; without a target project, provide an onboarding plan rather than inventing project structure.
---

# Onboard a Project Harness

Use real project documentation, code, and execution evidence. Technology preferences are not universal project constraints. Respect existing authorization: review-only requests produce findings and recommendations; onboarding requests allow the corresponding scoped edits and verification.

## Discover

- Identify the target repository and existing workspace changes. Read applicable project instructions, relevant documents, and constraints.
- Follow project-specific navigation and indexing rules before exploring code. Reuse existing tools instead of introducing an index or navigation framework by default.
- Find build/run commands, package managers and lockfiles, tests, benchmarks, static/structural checks, CI, diagnostics, and task-state conventions. Prefer an existing umbrella check before adding a wrapper.
- Distinguish verified facts, documented conventions, and proposals. An incidental implementation pattern is not automatically a lasting invariant.

## Minimum useful result

1. **Navigation:** Incrementally improve the existing entry point, preserving user rules and scoped instructions. Include project purpose/modules, important document locations, actual build/run/check commands, constraints, and active-task discovery. Avoid duplicate rules when the current agent already recognizes an entry point. Adapt only evidence-backed parts of [assets/project-agents.md](assets/project-agents.md).
2. **Knowledge and constraints:** Preserve domain facts and decision reasons that code cannot easily recover. Create invariant records, glossaries, or ADRs only when real content exists, using established locations. Label candidate constraints with evidence and unresolved decisions. Confirm consequential new constraints outside delegated authority before recording or enforcing them as established invariants.
3. **Feedback:** Connect existing commands, with quick/full scopes where useful. Reuse an adequate `check`, `verify`, or equivalent entry point without another wrapper. Read [references/verification.md](references/verification.md) when verification needs improvement; describe or build only the target project's missing mechanism, using its native tools.
4. **Task state and gaps:** Make active task records or suitable native persistent state discoverable, without duplicating their contents. Check whether effective general/project instructions already tell the agent to initiate a lightweight spec before non-trivial feature implementation or multi-stage/session work, without a user reminder. If absent, add one concise rule to the project entry point; if present, keep only project-specific locations and recovery pointers there. Report missing build prerequisites, access, tests, benchmarks, or diagnostics. For performance-sensitive work, identify reproducible baselines and established budgets; disclose remaining verification gaps.

Avoid empty tests/benchmarks/docs directories, example business modules, and invented performance budgets. Without a concrete target, deliver these onboarding steps and reference assets rather than modifying another repository. Documentation, tests, scripts, and CI belong to the target project when actually needed; the toolkit does not pre-create them.

## Verify and deliver

- Run actual entry points within the authorized scope and known side effects. Report commands, coverage, results, and omissions; identify missing prerequisites precisely.
- Prove new mechanical checks with an isolated sample or reversible temporary change: valid input passes, the target violation fails, restoration passes. Preserve user changes instead of resetting the entire repository.
- Check that navigation reaches relevant knowledge, constraints, and active tasks. Repeated onboarding should fill gaps rather than append duplicate rules, directories, or scripts.
- Deliver changed files, usable commands, gaps, and the next most valuable improvement. Add hooks/CI only for demonstrated needs within authorization; see [references/enforcement.md](references/enforcement.md).
