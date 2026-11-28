# Windows CI

- Use the standard GitHub-hosted Windows x64 runner and its preinstalled MSVC toolchain, CMake and Ninja. Install a fixed Vulkan SDK version with SDL3 and call the existing `scripts/build.ps1 -Verify` entry point.
- Run on pushes to `master`, pull requests targeting `master`, and manual dispatch. Attach the Windows executable, SDL3 DLL, compiled shaders, and project license to successful runs. Keep the actual Vulkan window and controller smoke checks local.
- Build, tests, and artifact upload must report failure if they cannot finish. Local acceptance covers workflow syntax, the existing verification command, and package contents. Hosted acceptance requires the first run after the owner pushes the workflow.
- The owner manages GitHub writes. The remote license commit has been fast-forwarded locally before adding CI.

## Verification

- The workflow schema, event targets, action pins, and PowerShell syntax were checked locally. The installer location and SHA-256 use the [LunarG SDK download API](https://vulkan.lunarg.com/content/view/latest-sdk-version-api) and [Windows SDK download listing](https://vulkan.lunarg.com/sdk/home/). Installed SDK metadata identifies `com.lunarg.vulkan.sdl2` as the component containing both SDL versions.
- An isolated source export ran the exact build and packaging steps with local SDK 1.4.363.1. Release compiled, CTest passed, and all seven artifact files matched the expected layout. A wrong installer checksum and a missing shader each stopped their step in isolated checks.
- The GitHub runner's SDK download, unattended installation, and artifact upload await the first hosted run.
