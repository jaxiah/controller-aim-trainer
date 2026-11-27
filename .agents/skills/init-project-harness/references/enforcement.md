# Optional Project Enforcement

Start with a real constraint and a way to judge it. Documentation tells the agent what to respect; checks verify a property; automatic triggers and required gates enforce only their configured paths.

## Structural constraints

Where justified, use the language or build system to restrict invalid dependencies or states: module visibility, package export boundaries, dependency rules, or validated representations. Reuse established boundaries; confirm consequential new constraints outside delegated authority. Use structural tests or linters where direct restrictions are insufficient.

## Hooks and CI

Reuse existing hook/CI setup. Fast local checks support iteration; required CI checks protect shared delivery paths. Verify native lifecycle events and blocking semantics before relying on a hook. Do not run full builds after every edit or force every task through a complete development workflow.

When adding a mechanical check, observe valid input passing, the target violation failing, and restoration passing. Preserve user changes. For CI gates, verify the failing job actually blocks the intended delivery path and whether administrators must configure required checks separately. A new CI file alone does not establish branch protection.

## Context recovery

Start with task pointers, persistent state, and native recovery behavior. Add lifecycle automation only for an observed gap and supported platform. A Markdown instruction alone does not guarantee recovery or enforce a rule.

The toolkit provides this guidance; concrete hooks, CI jobs, and structural checks are created in the target project only when useful and authorized.
