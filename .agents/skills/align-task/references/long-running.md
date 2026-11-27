# Long Tasks and Recovery

The spec holds goals and agreements; state holds actual progress and evidence. Keep them in one document for small tasks and split only when maintenance benefits.

- Use independently demonstrable or verifiable milestones with real dependencies. Prefer vertical slices when appropriate. Repository-wide migrations may use compatible expansion, batched migration, and removal; every batch need not be a complete product feature.
- Give milestones completion signals. The agent chooses implementation steps autonomously and checks newly discovered work against the agreed scope.
- Identify success conditions, required feedback, and existing resource agreements. Do not invent numeric budgets the user never set. Raise concrete tradeoffs before an expected substantial increase in time, resources, or cost.
- For optimization, keep the baseline, input/workload, environment, measurement method, and established performance/resource budgets. Re-measure relevant changes; functional correctness alone cannot establish latency, memory, or throughput requirements.
- Update state at milestone completion, direction changes, handoffs, or before anticipated compaction. When automatic compaction cannot be predicted, recover using the durable entry point and saved state.
- On recovery, actually read the latest spec, state, and relevant constraints; inspect current workspace changes. Reassess previous passing results after relevant code changes rather than blindly inheriting verified status.
- Handoffs carry file/issue pointers, important unsaved facts, and next steps rather than copied documents. Record controlled locations of secrets, not their values.
- Once the goal is clear, keep implementing, verifying, and fixing without repeat approval for ordinary plans, milestone completion, or normal test results.
- Report specific blockers and required input for consequential unresolved design, conflicting constraints, unauthorized high-risk actions, unreliable verification, or insufficient budget. Continue independent authorized work where possible.
- Declare completion only when acceptance is satisfied. If blocked, leave actual state, attempted approaches, and gaps; effort expended does not establish completion.
