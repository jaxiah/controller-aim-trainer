# Coding Agent Engineering Guide

## 1. Objective

Establish a lightweight, controllable, and autonomous AI-assisted software engineering system. The goal is to reduce token consumption, repetitive workflow overhead, and unnecessary human intervention without losing control over requirements, architecture, or delivery quality.

This is not merely an exercise in curating a skill set. The system consists of four complementary parts:

| Component                              | Responsibility                                                       | Lifecycle                          |
| -------------------------------------- | -------------------------------------------------------------------- | ---------------------------------- |
| Task-specific workflow                 | Intent clarification, specifications, and acceptance criteria        | Per task                           |
| General SWE instructions               | Shared engineering expectations and practices                        | Global, relatively stable          |
| Project harness                        | Project knowledge, invariants, tools, feedback, and persistent state | Per project, continuously improved |
| Automated verification and enforcement | Executable checks and mandatory delivery gates where justified       | Per project, introduced as needed  |

Existing third-party skills may be reused, simplified, or replaced. They are implementation material, not the architectural foundation of this system. The resulting system must be self-contained and should not depend on any particular model, skill repository, or external workflow documentation.

## 2. Core Principles

- **Intent over process.** Specify goals, constraints, consequential design decisions, and acceptance criteria. Avoid prescribing implementation steps unnecessarily.
- **Autonomy with boundaries.** Delegate planning and execution to the agent, while retaining human authority over consequential decisions that have not already been delegated.
- **Model capability first.** Do not repeatedly teach a capable model standard software engineering methods. Knowing a practice, however, does not guarantee that the agent will follow it.
- **Verification over instruction.** Prefer objective feedback and executable checks to repeated natural-language reminders.
- **Minimal workflow.** Match process complexity to ambiguity, risk, reversibility, and task size. Do not impose a full development lifecycle on every change.
- **Incremental harness engineering.** Improve the environment in response to observed failures. Avoid building speculative automation or a custom agent framework.

## 3. System Architecture

Distinguish the **agent-level harness**, supplied by the coding-agent platform, from the **project-level harness**, maintained by the engineering team. The former manages the model's execution loop, tool calls, context, permissions, and scheduling. The latter supplies the knowledge, capabilities, constraints, and feedback needed to work reliably in a particular repository.

```mermaid
flowchart TD
    H[Human intent and decisions] --> S[Task-specific workflow]
    S --> T[Task specification and acceptance criteria]
    T --> A[Coding agent]
    G[Global SWE instructions] --> A
    subgraph Platform[Agent-level harness]
        A <--> M[Model]
        A <--> L[Execution loop, tools and context]
    end
    subgraph Project[Project-level harness]
        K[Project knowledge and invariants]
        P[Persistent task state]
        C[Codebase and executable tools]
        V[Tests, benchmarks and architecture checks]
        E[Hooks and CI gates]
    end
    K --> A
    P <--> A
    L <--> C
    C --> V
    V -->|Feedback| A
    V --> E
    E -->|Required checks pass| D[Delivery]
    A -->|Consequential unresolved decision| H
```

Use the platform's native agent capabilities wherever possible. Invest primarily in the project-specific environment rather than reproducing the platform's orchestration machinery.

## 4. Task-specific Workflow and Skills

Retain or create reusable capabilities for activities that require information specific to the current task:

- **Intent clarification:** resolve ambiguity, expose trade-offs, identify constraints and non-goals, and settle decisions that the agent cannot reasonably make alone.
- **Specification:** persist the agreed intent and acceptance criteria when the task warrants it.
- **Task decomposition:** define milestones and dependencies for work spanning multiple sessions, agents, or substantial deliverables.

Clarification should stop once the remaining decisions can reasonably be delegated. Do not require exhaustive interviews, formal specifications, or human approval of detailed implementation plans for routine work.

### 4.1 Choose the appropriate workflow

| Task                       | Recommended workflow                                          |
| -------------------------- | ------------------------------------------------------------- |
| Simple, unambiguous change | Implement -> Verify                                           |
| Ordinary feature           | Lightweight Spec -> Implement -> Verify                       |
| Design-intensive change    | Clarify -> Spec -> Implement -> Verify -> Review as warranted |
| Large development task     | Spec -> Milestones -> Autonomous loop                         |
| Measurable optimization    | Goal + Benchmark -> Autonomous loop                           |

```mermaid
flowchart TD
    T[New task] --> Q{Consequential decisions unresolved?}
    Q -->|Yes| C[Clarify with human]
    C --> Q
    Q -->|No| S{Persistent specification needed?}
    S -->|Yes| P[Record lightweight spec]
    S -->|No| I[Autonomous implementation]
    P --> M{Large or multi-session task?}
    M -->|Yes| L[Define milestones and dependencies]
    M -->|No| I
    L --> I
    I --> V[Verify against acceptance criteria]
    V -->|Fail| I
    V -->|Pass| R{Independent review warranted?}
    R -->|Yes| W[Review]
    W -->|Issues found| I
    W -->|Accepted| D[Deliver]
    R -->|No| D
```

### 4.2 Lightweight specification

A normal feature specification may be only a few lines. Use the following structure when persistence adds value:

```markdown
## Goal

What observable outcome is required?

## Constraints

What must be preserved or respected, including agreed design decisions?

## Non-goals

What is explicitly outside the scope of this task?

## Acceptance Criteria

What evidence demonstrates that the task is complete?
```

Describe required behavior and consequential design choices, not an exhaustive sequence of edits. For larger tasks, add milestones, dependencies, progress, and unresolved issues.

### 4.3 Adapt existing skills

Audit existing skills according to the problem they solve, not their names or length:

| Action      | Criterion                                                                                   |
| ----------- | ------------------------------------------------------------------------------------------- |
| Keep        | Provides valuable task-specific capabilities or a genuinely useful execution mechanism      |
| Simplify    | Valuable but overly prescriptive, verbose, or approval-heavy                                |
| Merge       | Substantial overlap with another capability                                                 |
| Promote     | Short, reusable engineering expectations belong in global instructions                      |
| Externalize | Project knowledge or verification belongs in the project harness                            |
| Remove      | Redundant with model knowledge, native platform capabilities, or another retained mechanism |

Planning, TDD, debugging, refactoring, code review, and Git workflows are generally model capabilities. Express the desired engineering practices concisely. Retain a dedicated skill only when it adds meaningful value beyond a short instruction. Avoid unnecessary mandatory skill chains and intermediate artifacts.

## 5. Global SWE Instructions

Maintain one concise, globally reusable instruction file, loaded through the coding agent's native instruction mechanism. Do not duplicate these rules in every project or skill. Project-specific instructions belong in the repository.

Recommended baseline:

```markdown
## Development Principles

- Read relevant project documentation and architecture invariants.
- Clarify consequential design decisions before implementation.
- Plan non-trivial changes autonomously.
- Prefer TDD for new observable behavior and bug fixes.
- Test observable behavior rather than implementation details.
- Preserve existing behavior unless explicitly requested otherwise.
- Avoid unrelated changes and unnecessary complexity.
- Verify acceptance criteria before declaring completion.
- Never weaken tests or constraints merely to make checks pass.
- Report unresolved failures and unverified assumptions.
```

Expand these instructions only when a recurring failure demonstrates the need for more specific guidance. Do not confuse brevity with enforceability: critical requirements may need executable checks regardless of how clearly they are stated.

## 6. Project Harness

The project harness is the reusable engineering environment of a repository. It includes documentation, executable tools, feedback mechanisms, and enforcement where necessary. A well-engineered conventional repository may already provide much of this infrastructure.

### 6.1 Reference repository structure

```text
Repository/
├── AGENTS.md           # Project navigation and local engineering rules
├── INVARIANTS.md       # Durable architecture and behavior constraints
├── docs/
│   ├── architecture/   # System design and module boundaries
│   ├── decisions/      # Architecture decision records (ADRs)
│   └── specs/          # Persistent task specifications, when needed
├── tests/              # Behavioral and regression verification
├── benchmarks/         # Reproducible performance baselines, when relevant
└── scripts/
    └── verify          # Unified verification entry point
```

This is a logical reference structure, not a mandatory directory layout. Reuse existing documentation, build systems, test frameworks, and commands. Do not create empty directories or duplicate established conventions merely to conform to the example.

### 6.2 AGENTS.md: project entry point

Keep `AGENTS.md` concise and navigational. It should tell an agent how to work in this repository:

- Project purpose and module overview.
- Locations of relevant documentation and architecture invariants.
- Build, run, test, and verification commands.
- Project-specific development rules and delivery requirements.
- Any relevant environment prerequisites or known limitations.

Use links to deeper documentation rather than placing the entire project knowledge base in the entry point. Use the platform's equivalent instruction-file mechanism where `AGENTS.md` is not loaded natively.

### 6.3 INVARIANTS.md: durable constraints

Record requirements that must survive feature development and refactoring. Examples of candidate categories include:

- Module ownership and allowed dependency directions.
- Public interfaces and compatibility guarantees.
- Data ownership, lifetimes, and resource management.
- Concurrency and synchronization requirements.
- Performance and resource budgets.

Only record genuine, established constraints. Distinguish confirmed invariants from proposed design decisions; do not infer a mandatory rule merely because the current implementation happens to follow it. Obtain human confirmation for consequential new constraints.

Translate important, mechanically checkable invariants into structural tests, linters, build-system restrictions, or other executable checks over time.

### 6.4 Project knowledge

Maintain architecture documentation, ADRs, and a glossary where useful. Focus on information that is difficult to recover reliably from source code: design rationale, domain terminology, system boundaries, and rejected alternatives. Update this knowledge incrementally as decisions are made; avoid speculative documentation and unnecessary duplication.

### 6.5 Persistent task state

For tasks that span sessions or require sustained autonomous execution, persist the goal, constraints, acceptance criteria, milestones, progress, and unresolved issues. Use existing issue trackers, task files, or platform-native persistent state when suitable.

After completion, promote durable decisions into project documentation and archive or close temporary task records. Do not accumulate permanent documentation for every minor edit.

### 6.6 Tools and feedback

Provide agents with low-friction, repeatable access to build and run commands, behavioral and regression tests, integration or end-to-end tests where relevant, benchmarks, logs, diagnostics, and architecture checks.

Prefer tests that assert externally observable behavior rather than incidental implementation details. For performance-sensitive systems, establish reproducible baselines and explicit budgets; a successful functional test does not prove that latency, memory, or throughput constraints have been preserved.

```mermaid
flowchart TD
    A[AGENTS.md: entry point] --> K[Architecture docs and ADRs]
    A --> I[INVARIANTS.md]
    A --> T[Build, run and verify commands]
    S[Task spec and persistent state] --> C[Coding agent]
    K --> C
    I --> C
    T --> C
    C --> R[Code changes]
    R --> V[Unified verification]
    I -.->|Encode where practical| V
    V --> F[Tests, linters and benchmarks]
    F -->|Actionable feedback| C
    F -->|Required checks pass| D[Delivery gate]
```

## 7. Unified Verification

Provide a discoverable verification entry point where it reduces friction. For example:

```bash
./scripts/verify --quick
./scripts/verify --full
```

The actual interface should follow the project's language, platform, and build conventions. A documented existing command may be sufficient; do not introduce a wrapper merely for uniformity.

The quick mode should provide inexpensive feedback during iteration. The full mode should run the checks required for the relevant delivery scope. Depending on the project, these may include builds, tests, static analysis, architecture checks, and performance regression checks.

Verification must:

- Return meaningful exit codes and actionable failure diagnostics.
- Distinguish passed, failed, skipped, and unavailable checks.
- Be reproducible within a documented environment.
- Avoid reporting unexecuted checks as successful.
- Provide feedback the agent can use to diagnose and fix problems.

Acceptance criteria may require task-specific checks beyond the unified entry point. Passing the existing suite alone is not sufficient evidence that a new requirement was implemented.

## 8. Automated Enforcement

Distinguish guidance, verification, and enforcement:

| Mechanism                      | Function                                                               | Limitation                                 |
| ------------------------------ | ---------------------------------------------------------------------- | ------------------------------------------ |
| Documentation and instructions | Tell the agent what to respect                                         | Depends on model compliance                |
| Executable checks              | Determine whether a property holds                                     | May be skipped if invoked only voluntarily |
| Hooks                          | Automatically trigger checks or block supported operations             | Platform-specific semantics and overhead   |
| CI and protected merge gates   | Enforce required checks at delivery boundaries                         | Protect only the configured delivery path  |
| Structural constraints         | Make invalid states or dependencies difficult or impossible to express | May require architectural investment       |

```mermaid
flowchart LR
    A[Documented constraint] --> B[Executable check]
    B --> C[Automatic trigger]
    C --> D[Required delivery gate]
    A -.-> E[Structural design constraint]
```

Escalate enforcement only when warranted. Examples include checking module dependencies, protecting sensitive or generated files, preventing delivery with failed required tests, or restoring relevant task state after context compaction.

Hooks are optional. Use native mechanisms and verify their event and blocking semantics before relying on them. Do not run an expensive full build after every edit or force every task through PRD, planning, TDD, and review stages using hooks. Prefer CI for shared delivery requirements and fast local feedback for iteration.

## 9. Autonomous and Long-running Execution

Once the goal, boundaries, and acceptance criteria are clear, the agent should manage its own planning, implementation, debugging, testing, and review as appropriate. A long-running task is an expanded execution loop, not an expansion of unauthorized decision-making authority.

```mermaid
flowchart TD
    S[Persistent goal, constraints and acceptance criteria] --> P[Plan autonomously]
    P --> I[Implement or optimize]
    I --> V[Verify and measure]
    V --> Q{Acceptance criteria satisfied?}
    Q -->|Yes| R[Review and report evidence]
    R -->|Accepted| D[Deliver]
    R -->|Issues found| B{Blocked or budget exhausted?}
    Q -->|No| B
    I -->|Consequential unresolved decision| H[Persist state and request human decision]
    B -->|No| P
    B -->|Yes| H
    H -->|Decision or authorization received| P
    H -->|Cannot proceed| X[Report blocker and stop]
```

Prerequisites for sustained autonomous work:

- A durable goal and explicit completion criteria.
- Resolved consequential design decisions, or clear delegation boundaries.
- Adequate tools, environment access, and reliable feedback signals.
- Persistent progress for recovery across sessions or compaction.
- A suitable resource budget and exit conditions.

Escalate when requirements conflict, a consequential decision exceeds delegated authority, an unapproved irreversible operation is needed, validation cannot be performed reliably, or the agreed resource budget is exhausted. Record the current state and evidence rather than continuing indefinitely or claiming success.

Tasks with objective feedback, such as numerical kernel optimization or behavior-preserving migrations, are particularly suitable for long-running loops. Open-ended architectural decisions generally require greater human involvement.

## 10. Incremental Harness Improvement

Treat harness engineering as part of everyday software engineering, not a separate large infrastructure project. Improve the lowest-cost mechanism that addresses an observed failure.

| Failure mode                                     | Preferred improvement                                        |
| ------------------------------------------------ | ------------------------------------------------------------ |
| Misunderstood intent                             | Better clarification or specification                        |
| Omitted requirement                              | Explicit acceptance criterion and corresponding verification |
| Missing project knowledge                        | Focused documentation, glossary, or ADR                      |
| Broken existing behavior                         | Regression test                                              |
| Architecture violation                           | Confirmed invariant and structural check                     |
| Performance regression                           | Reproducible benchmark and appropriate budget                |
| Skipped mandatory verification                   | Verification hook or required CI gate                        |
| Goal drift across sessions                       | Persistent specification and task state                      |
| Poor execution of a general engineering practice | Targeted instruction or focused skill                        |

```mermaid
flowchart TD
    D[Normal development] --> F{Observed failure?}
    F -->|No| D
    F -->|Yes| R[Identify root cause]
    R --> A{Type of failure}
    A -->|Intent or knowledge| K[Improve spec or documentation]
    A -->|Missing feedback| V[Add test, benchmark or tool]
    A -->|Repeated constraint violation| E[Add executable check or enforcement]
    A -->|General practice weakness| S[Add targeted instruction or skill]
    A -->|Isolated mistake| C[Correct the current task]
    K --> D
    V --> D
    E --> D
    S --> D
    C --> D
```

Do not automatically escalate every mistake into a permanent rule. Keep instructions focused and avoid stale constraints. As models and native agent capabilities improve, remove redundant procedural guidance without discarding the project's goals, invariants, or verification requirements.

## 11. Implementation Brief for the Local Agent

Use this section as the task brief when adapting an existing skill collection and establishing the broader engineering system. **The deliverables must include more than a revised skill set.** Reuse any previously completed skill audit or simplification work where appropriate.

### A. Skills and task-specific workflow

- Inspect the available skill collection and identify useful task-specific capabilities.
- Retain, simplify, merge, or remove skills using Section 4.3.
- Provide the actual revised skill files and a concise explanation of their invocation conditions.
- Avoid unnecessary automatic skill chains, repeated procedural teaching, or mandatory human approvals.

### B. Global instructions

- Produce a concise, reusable global SWE instruction file based on Section 5.
- Explain how to load it using the target coding agent's supported mechanism.
- Separate global engineering expectations from project-specific rules and avoid duplicating them across skills.

### C. Project harness initialization and maintenance

Create a reusable project-harness initialization capability, such as an `init-project-harness` skill or an equivalent documented procedure. It should:

1. Inspect the repository, existing guidance, architecture documentation, build system, tests, benchmarks, and CI.
2. Identify missing or duplicated project knowledge, constraints, and feedback mechanisms.
3. Create or improve `AGENTS.md` (or its equivalent) as a concise project entry point.
4. Identify and document established architecture invariants; flag uncertain or proposed rules for human confirmation.
5. Organize project knowledge and task-state locations using existing conventions where possible.
6. Discover and document existing verification commands; establish a unified entry point if beneficial.
7. Identify the most important gaps in verification or enforcement and recommend incremental improvements.

```mermaid
flowchart TD
    R[Existing repository] --> A[Inspect existing assets and conventions]
    A --> K[Identify knowledge and documented decisions]
    A --> I[Identify established and candidate invariants]
    A --> T[Discover build, tests, benchmarks and CI]
    K --> N[Create or improve AGENTS.md and knowledge navigation]
    I --> Q{Consequential invariant uncertain?}
    Q -->|Yes| H[Request human confirmation]
    Q -->|No| C[Document confirmed invariants]
    H -->|Confirmed| C
    T --> V[Document or unify verification]
    N --> D[Project harness baseline]
    C --> D
    V --> D
    D --> G[Prioritized improvement recommendations]
```

Do not invent project constraints, overwrite existing documents blindly, or create empty directory trees. If a target project is available and changes are authorized, apply the initialization to that project. Otherwise, deliver a reusable initialization procedure and templates with explicit placeholders, not a fabricated project harness. Do not treat missing project access as a reason to omit this deliverable.

### D. Verification and enforcement

- Provide a reusable design or implementation reference for unified verification, including quick/full modes when appropriate.
- When working on a target project, reuse its actual tools and validate the resulting commands where possible.
- Explain how and when to introduce hooks, structural checks, and required CI gates using native platform capabilities.
- Do not install speculative automation or claim that a gate is enforced when it has not been configured and verified.

### E. Usage and handoff

Provide a short usage guide covering:

- Initializing a new or existing repository.
- Executing routine changes and design-intensive tasks.
- Starting and recovering long-running tasks.
- Improving the harness after an observed failure.

Deliver the actual reusable assets, not just an audit or a proposal. Report what was created or modified, how to use it, what was verified, and what remains project-dependent or unverified. Seek human decisions for consequential ambiguities or changes outside the authorized scope, not for routine implementation details.

## 12. Success Criteria

The resulting system should satisfy the following:

- Simple tasks can still be executed from a direct, one-line request.
- Complex tasks receive sufficient, but not excessive, clarification.
- Consequential decisions remain within explicit delegation boundaries.
- General engineering expectations are concise and reusable.
- Project knowledge and architecture constraints accumulate across tasks.
- Delivery is supported by objective, reproducible verification.
- Long-running work can recover state and terminate under clear conditions.
- Skills, instructions, project tools, and enforcement mechanisms have distinct responsibilities.
- The system does not introduce unnecessary workflow or infrastructure complexity.
- Reusable assets are self-contained; their use does not require external skill documentation.

**Final principle:** Let the model reason, documentation preserve knowledge, programs verify, the harness close the loop, and humans make consequential decisions.
