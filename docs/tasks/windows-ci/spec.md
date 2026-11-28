# Windows CI

- Use the standard GitHub-hosted Windows x64 runner and its preinstalled MSVC toolchain, CMake and Ninja. Download pinned official SDL3 Visual C++ and glslang ZIPs, verify their published SHA-256 hashes, and call `scripts/build.ps1 -Verify`.
- Run on pushes to `master`, pull requests targeting `master`, and manual dispatch. Attach the Windows executable, SDL3 DLL, compiled shaders, and project license to successful runs. Keep the actual Vulkan window and controller smoke checks local.
- Build, tests, and artifact upload must report failure if they cannot finish. Local acceptance covers workflow syntax, the existing verification command, and package contents. Hosted acceptance requires the first run after the owner pushes the workflow.
- The owner manages GitHub writes. The remote license commit has been fast-forwarded locally before adding CI.

## Standalone build dependencies and executable name

- Build and package without installing the Vulkan SDK, using the official SDL3 Visual C++ development package. SDL3 still provides the Vulkan runtime backend.
- The user chose `aim-trainer.exe` for the main executable. Use that name in the launcher, smoke checks, Actions artifacts, Nightly, and the README. Preserve compatibility with existing settings and scores.
- Build all four SPIR-V files from the checked-in GLSL with Khronos's standalone Windows `glslang` executable. The toolchain stays MSVC end to end and does not require MSYS2. Keep only source shaders in version control.
- Verify a clean build, GPU smoke tests and release archive contents with the standalone packages. Hosted verification follows the owner's push.

## Nightly release

- Publish a separate prerelease for each successful push build on `master`. Name the tag and ZIP with `nightly-YYYY-MM-DD-<12-character SHA>`, using the UTC date when the workflow run was created. Target the full built commit and record it in the release notes.
- Keep CI artifacts and verification available for pushes, pull requests, and manual runs. Only the push-triggered publish job can write release contents. A failed build or test leaves the previous Nightly available.
- Keep published releases and their assets so users can roll back after a regression. A rerun skips an already published tag and can finish a draft left by an interrupted upload. Builds for different commits can publish independently.
- The owner pushes the updated workflow. GitHub Actions publishes with its built-in token. Verify the publication gate, ZIP layout, distinct releases, and rerun behavior locally, then confirm hosted publishing after the owner pushes.

## Verification

- The workflow schema, event targets, action pins, and PowerShell syntax were checked locally. The installer location and SHA-256 use the [LunarG SDK download API](https://vulkan.lunarg.com/content/view/latest-sdk-version-api) and [Windows SDK download listing](https://vulkan.lunarg.com/sdk/home/). Installed SDK metadata identifies `com.lunarg.vulkan.sdl2` as the component containing both SDL versions.
- An isolated source export ran the exact build and packaging steps with local SDK 1.4.363.1. Release compiled, CTest passed, and all seven artifact files matched the expected layout. A wrong installer checksum and a missing shader each stopped their step in isolated checks.
- [Windows CI run #1](https://github.com/jaxiah/controller-aim-trainer/actions/runs/46138291228) passed the hosted SDK installation, build, core tests, and artifact upload.
- The original rolling Nightly passed local checks for workflow structure, shell syntax, ZIP contents, and simulated publishing and upload failures. `./scripts/build.ps1 -Verify` passed.
- The standalone workflow steps passed in a clean source copy with spaces in its path. The dependency step used the two official archives by checksum, and the test removed Vulkan SDK and MSYS2 paths from the environment. MSVC built `aim-trainer.exe` and glslang compiled all four shaders from GLSL. Core tests and `-Smoke` passed with `GPU_errors=0`.
- Verified the CI bundle and Nightly ZIP contain the renamed executable, the official SDL3 DLL, four SPIR-V files, and the project license. The first hosted run of this dependency configuration awaits the owner's push.
- Versioned Nightly passed local checks for two different same-day releases, preserved historical ZIP bytes, an already published rerun, draft recovery after an upload failure, missing date metadata, and package integrity. Hosted publishing of a versioned Nightly awaits the owner's push.
