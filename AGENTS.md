# Controller Aim Trainer Agent Instructions

## Project Entry Point

- This is a Windows C++20/SDL3 gamepad aim trainer with Gridshot, Sixshot, Glide Track and Strafe Recover, using SDL GPU's Vulkan backend. See [README.md](README.md) for controls, settings, data locations, and source navigation.
- Use `controller-aim-trainer` as the GitHub repository name. The owner authorizes `git fetch` and `git pull`. GitHub access is read-only for the agent, and the owner handles pushes and other remote writes.
- Active task: [display settings revision](docs/tasks/display-settings/spec.md). Previous features: [crosshair and text clarity](docs/tasks/crosshair-text/spec.md), [input latency investigation](docs/tasks/input-latency/spec.md), [response curves](docs/tasks/response-curves/spec.md), [angular velocity](docs/tasks/angular-velocity/spec.md). Product baseline: [aim trainer spec](docs/tasks/aim-trainer/spec.md).
- Active feature: [tracking modes](docs/tasks/tracking/spec.md).
- Mouse settings: [CPI and cm/360](docs/tasks/mouse-sensitivity/spec.md).
- Round history: [per-drill leaderboards and score history](docs/tasks/round-history/spec.md).
- CI: [Windows workflow and verification status](docs/tasks/windows-ci/spec.md). GitHub Actions reuses `./scripts/build.ps1 -Verify`; keep `-Smoke` available for real Vulkan window and input checks.
- Engineering reference: [docs/engineering-guide.md](docs/engineering-guide.md). Read it when establishing or changing the development method, or when a method question is not covered by these agreements and the relevant skill. It is not a required read for every small edit.
- Task records: reuse any established convention; otherwise create `docs/tasks/<task>/spec.md` only when needed. Keep a discoverable pointer to active work, with optional state for long tasks.
- Build: `./scripts/build.ps1`; run: `./run.cmd` or `build/bin/aim-trainer.exe`.
- Quick verification: `./scripts/build.ps1 -Verify` (core behavior tests). Full current verification: `./scripts/build.ps1 -Smoke` (also actual GPU rendering/screenshots, input state transitions and SDL virtual gamepad checks). Failures return nonzero; full-check logs and screenshots are in `build/qa`.
- Prerequisites: Windows x64, MSVC C++/Windows SDK, CMake 3.24+, Ninja on PATH, the SDL3 Visual C++ development package, and glslang. Use `-Sdl3Dir` and `-Glslang` to select extracted packages, or set `SDL3_DIR` and put glslang on PATH. The script locates MSVC with vswhere and CMake on PATH or in Program Files. Local builds use existing installations and make no global configuration changes.
- Keep training behavior and deterministic tests independent of SDL in `src/training.*`. Actual physical controller feel, audible feedback, and physical unplug/reconnect require manual verification; virtual input checks are separate evidence.
- Tracking uses `Session::tick` with the camera directions before and after the update. It scores elapsed overlap time with one persistent sphere. The active clock drives movement and scoring. `history.csv` stores completed rounds by mode. History and settings use `%APPDATA%/Controller Aim Trainer/`, and `--data-dir` isolates diagnostic runs.
- Continuous camera rotation goes through `Camera::turn` / `rotateDegrees`; their actual applied displacement feeds the live H/V deg/s HUD after pitch limits and before yaw wrapping. Apply input curves before this path; direct angle assignment is for resets/test positioning.
- `responseStick` is the shared radial deadzone + response curve mapping for training and the settings monitor; the graph calls its scalar `curveValue` on effective-input axes with equal scales. Slow/quick start are true circular arcs. Keep direction intact; strength changes the shape, while full deflection still maps to maximum speed. See the [response curve design](docs/tasks/response-curves/spec.md) for formulas and parameter semantics.
- Resolution stores the preferred 720p/1080p/1440p window size and render target. Borderless fullscreen renders at current window physical pixels (desktop native), disables the resolution row and preserves the window preference for exit. `syncRenderResolution` runs before drawing to follow fullscreen pixel-size changes. Display settings, Alt+Enter and F11 share `changeDisplay`/`applyDisplay`; keep persisted state and native window state consistent. Windowed presentation uses letterboxing; normal screenshots capture the actual render target. The letterbox smoke screenshot reads an intermediate presentation composition texture; swapchain textures are write-only.
- Wait for presentation capacity before polling input in the normal loop; use one GPU frame in flight. `--profile --data-dir <directory>` compares scheduling with isolated data and CPU timings only; physical input-to-photon latency remains a separate measurement.
- `drawCrosshair` draws both the settings preview and center HUD from persisted `Config::crosshair`. System font glyphs at 40/96/192 px share an atlas; `fontFor` selects by logical size times render scale. Keep text measurement and rendering on the same font, and extend raster sizes if future text exceeds 192 physical pixels. Smoke screenshots 21–32 cover crosshair shapes and large text at 1080p/1440p.

## Project Skills

- [align-task](.agents/skills/align-task/SKILL.md): capture requirements and consequential decisions before non-trivial implementation, and recover ongoing work.
- [init-project-harness](.agents/skills/init-project-harness/SKILL.md): update this project's navigation, knowledge, constraints, and actual verification entry points as the project develops.
- [improve-harness](.agents/skills/improve-harness/SKILL.md): diagnose demonstrated development failures and make the smallest useful environment improvement.

## Engineering Agreements

- After editing C++ code, run `clang-format` with the repository's `.clang-format`. Format the changed lines in existing files and format new files in full.
- Read the project's entry point, relevant documentation, and established architecture constraints. Investigate available facts before asking the user.
- Own the decision to write a spec. Before implementing features with meaningful behavioral constraints or consequential decisions, or work spanning stages/sessions, create or update a lightweight task record without waiting for a user reminder. Small clear edits can proceed directly.
- Preserve explicit requirements, exceptions, and decision reasons; distinguish agreements, suggestions, and assumptions. Capture clear requirements without repeating an interview. Ask about consequential choices outside delegated authority, not ordinary implementation details.
- Keep a stable pointer to active work. Before implementation, after context recovery, and before changing direction, reread the relevant spec, constraints, and progress. New user instructions take precedence over stale records; update them promptly.
- Plan and execute autonomously within the agreed scope. Preserve existing behavior and compatibility unless the task changes them; avoid unrelated edits and speculative abstractions. Prefer native agent capabilities.
- Prefer test-first for new behavior and bug fixes. Test observable behavior with independently grounded expectations. Establish a reproduction signal for reported bugs and disclose evidence gaps.
- Reuse project checks and add task-specific verification when acceptance requires it. Performance claims need reproducible measurements against established budgets. Fix failures without weakening tests, constraints, or acceptance criteria; review changes as risk warrants.
- Before declaring completion, compare results with acceptance criteria and report evidence, failures, skipped/unavailable checks, and material risks. For long tasks, keep minimal progress, open issues, resource agreements, and exit conditions in the task record.
- Persist state and escalate conflicting requirements, consequential decisions outside authority, unauthorized irreversible actions, unreliable verification, or exhausted budgets. Continue independent authorized work where possible.
- Improve project knowledge or checks when actual failures justify it. Repair existing mechanisms first; correct isolated mistakes without automatically adding permanent rules. Project integration does not authorize global configuration changes or external publishing.
