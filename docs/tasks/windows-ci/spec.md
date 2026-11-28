# Windows CI

- Use the standard GitHub-hosted Windows x64 runner and its preinstalled MSVC toolchain, CMake and Ninja. Install a fixed Vulkan SDK version with SDL3 and call the existing `scripts/build.ps1 -Verify` entry point.
- Run on pushes to `master`, pull requests targeting `master`, and manual dispatch. Attach the Windows executable, SDL3 DLL, compiled shaders, and project license to successful runs. Keep the actual Vulkan window and controller smoke checks local.
- Build, tests, and artifact upload must report failure if they cannot finish. Local acceptance covers workflow syntax, the existing verification command, and package contents. Hosted acceptance requires the first run after the owner pushes the workflow.
- The owner manages GitHub writes. The remote license commit has been fast-forwarded locally before adding CI.

## Nightly release

- Publish the tested Windows x64 bundle to a single rolling `nightly` prerelease after successful pushes to `master`. Keep a stable ZIP name and record the exact build commit. The `nightly` tag follows the published build so GitHub's source archives match it.
- Keep CI artifacts and verification available for pushes, pull requests, and manual runs. Only the push-triggered publish job can write release contents. A failed build or test leaves the previous Nightly available.
- Serialize push runs and skip release publication when the built commit no longer matches the tip of `master`. This also keeps reruns of older commits from replacing Nightly.
- The owner pushes the updated workflow. GitHub Actions publishes with its built-in token. Verify the publication gate, ZIP layout, and first publish/update paths locally, then confirm the hosted publish after the owner pushes.

## Verification

- The workflow schema, event targets, action pins, and PowerShell syntax were checked locally. The installer location and SHA-256 use the [LunarG SDK download API](https://vulkan.lunarg.com/content/view/latest-sdk-version-api) and [Windows SDK download listing](https://vulkan.lunarg.com/sdk/home/). Installed SDK metadata identifies `com.lunarg.vulkan.sdl2` as the component containing both SDL versions.
- An isolated source export ran the exact build and packaging steps with local SDK 1.4.363.1. Release compiled, CTest passed, and all seven artifact files matched the expected layout. A wrong installer checksum and a missing shader each stopped their step in isolated checks.
- [Windows CI run #1](https://github.com/jaxiah/controller-aim-trainer/actions/runs/46138291228) passed the hosted SDK installation, build, core tests, and artifact upload.
- Nightly checks passed locally for workflow structure, shell syntax, ZIP contents, and simulated create, update, stale push, and upload failure paths. `./scripts/build.ps1 -Verify` passed. The first hosted publish and update await pushes to GitHub.
