---
name: align-task
description: Capture a lightweight spec before non-trivial feature implementation, preserve design agreements, and recover requirements across context changes. Use for features with meaningful behavioral constraints, consequential design discussions, multi-stage work, or task resumption; simple clear edits can proceed directly.
---

# Preserve Task Intent

Keep requirements the user has already expressed effective during execution. Capture clear requirements directly rather than restarting an interview. Respect the requested phase: a request for discussion or a specification does not authorize implementation.

## When to write and who owns it

The agent decides whether a durable spec is warranted and owns creating, updating, and checking it; do not wait for the user to request a document or remember this skill.

- Before implementing ordinary features with meaningful behavioral constraints or consequential decisions, and work spanning milestones or sessions, create or update a lightweight spec. Small, clear edits can proceed directly with proportionate verification.
- During design discussion, capture a draft as useful decisions emerge. Mark open questions and suggestions accurately; resolve consequential questions outside delegated authority before dependent implementation. Implementation details need not all be settled first.
- Once intent is clear enough for the authorized work, ensure the record is current before implementing. Recording already explicit requirements needs no separate approval; new consequential choices outside delegated authority still require the user's decision.

## Establish the design basis

- Investigate relevant project facts and existing documentation first. Ask only unresolved questions affecting goals, behavior, compatibility, cost, or consequential design; explain consequences and give a recommendation.
- Stop clarifying when remaining choices can reasonably be delegated. Resolve difficult unknowns through focused research or a cheap prototype with a question and stopping condition, rather than exhausting every possible future branch.
- Reuse the project's spec/issue conventions or suitable platform-native persistent state. When persistence adds value and no convention exists, use `docs/tasks/<task>/spec.md`. Adapt the necessary parts of [assets/task.md](assets/task.md); omit empty sections.
- Preserve concrete behavior, boundaries, exceptions, and decision reasons. Record explicit user requirements and actual agreements directly. Label agent suggestions and assumptions accurately; writing them down does not make them agreed.
- Resolve consequential assumptions with the user when they exceed delegated authority. Record and proceed with authorized choices and low-risk, reversible implementation assumptions; ordinary internal choices do not all require design approval.
- Make the record sufficient to resume the task without mandatory long user stories, glossaries, ADRs, trackers, or testing-boundary approvals. Retain valuable original wording and evidence references where summarization could lose qualifications.

## Keep the record discoverable and current

Leave a stable pointer using the existing task index or tracker. Only when no entry point exists, add one concise active-task pointer to the project's agent entry point. Use a small index for multiple active tasks; do not duplicate specs there.

Update affected requirements when new instructions or agreements arrive, preserving important reasons. New user instructions take precedence over stale records. Surface conflicts when it is unclear whether a new request supersedes an old requirement; continue independent authorized work.

Before implementation, after context recovery or compaction, and before a new milestone or direction, read the entry point and relevant spec, constraints, and state. Automatic compaction does not guarantee complete intent preservation: reload authoritative records on recovery. State records implementation progress; it must not rewrite requirements to fit completed code.

## Long tasks

Read [references/long-running.md](references/long-running.md) only for work spanning phases or sessions; use [assets/state.md](assets/state.md) as needed. Prefer native execution without mandatory multi-agent, worktree, or ticket infrastructure.

## Completion

For each acceptance criterion, supply executed checks, observed outcomes, or artifact locations. Add task-specific checks when the existing suite cannot establish a new requirement; performance claims need reproducible measurements and relevant budgets. Distinguish implemented, missing, and unverified items. Address necessary departures from agreed decisions when discovered, rather than explaining them only after delivery.

Move only durable decisions into existing project knowledge. Close or archive task records using project conventions; preserve user records unless their removal is requested.
