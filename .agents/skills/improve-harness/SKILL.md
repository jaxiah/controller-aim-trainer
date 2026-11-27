---
name: improve-harness
description: Improve project knowledge, navigation, tools, or verification in response to a demonstrated development failure, recurring friction, or requested retrospective. Use for evidence-based environment improvements, not routine feature work or speculative harness redesign.
---

# Improve the Environment from Evidence

Identify a concrete incident: the user requirement, observed behavior, existing design basis, and information/feedback available to the agent. Ground findings in files, logs, command results, or user reports; distinguish demonstrated causes from hypotheses. Default to the current task when no session is specified, rather than scanning unrelated history.

Choose the lowest-cost improvement that addresses the actual gap:

| Observed problem                                  | First place to look                                                              |
| ------------------------------------------------- | -------------------------------------------------------------------------------- |
| Explicit requirements were lost                   | Agent-owned spec initiation, fidelity, entry-point discovery, and recovery reads |
| Real ambiguity changed the outcome                | Targeted clarification and acceptance examples                                   |
| Domain knowledge or decision reasons were missing | Existing project documentation and its evidence                                  |
| Known mechanical constraints were violated        | Existing check discovery and wiring; structural constraints when justified       |
| Behavior or performance regressed                 | A regression test or reproducible benchmark with relevant established budgets    |
| Checks existed but were skipped                   | Discovery/execution entry points and, if justified, existing CI                  |
| General practice repeatedly failed                | One targeted short instruction, followed by observation                          |

First check whether a mechanism already exists but is undiscovered, disconnected, or broken. Repair it rather than duplicating it. Longer prompts do not repair broken checks; a one-off preference does not warrant a universal rule.

Correct an isolated task mistake without adding permanent infrastructure when that is sufficient. Remove obsolete or redundant procedural guidance as capabilities improve, while preserving valid goals, invariants, and verification requirements.

For a review-only request, deliver findings, evidence, and recommendations ordered by impact. When asked to fix the environment, implement the smallest authorized change. Invoking this skill does not grant extra authority over global instructions, external services, or tool installation.

Prove a new mechanical check rejects the target violation and passes after restoration. For an existing check, reproduce its failing path and verify the repair. For documentation, check discovery, consistency, and requirement preservation; this establishes content inspection, while actual compliance needs observation in subsequent work.

Report the original failure, supported cause, change, verification result, and what still needs real-task observation. Preserve hypotheses where evidence is insufficient; do not change the environment merely to produce retrospective output.
