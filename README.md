# Controller Aim Trainer

**Practice flicks and tracking with the controller you already use.**

A lightweight Windows aim trainer with six drills, adjustable stick response, and local scores. You can also play with a mouse.

![Scripted gameplay showing Gridshot, Sixshot, Glide Track, Strafe Recover, Small Snake, and Large Snake](media/gameplay.webp)

[Download the 24-second gameplay demo (MP4)](media/gameplay.mp4?raw=true) · Captured in the app with scripted inputs.

## Controller settings

![Settings showing separate horizontal and vertical turn speeds, radial deadzone, an S response curve, live stick input, and the crosshair preview](media/settings.png)

- Set horizontal and vertical turn speed independently, with a default of 300 deg/s on each axis, and adjust the radial deadzone.
- Choose from five stick response curves. The live monitor shows raw stick input, the curve's output, and the expected turn speed.
- Set field of view, target size, and round length, and choose one of three crosshairs. Practice without aim assist, see actual camera speed while you aim, and review scores locally.
- Set mouse CPI and cm/360 at the bottom of Settings. Defaults are 400 CPI and 40 cm/360. Use Left and Right to adjust, or hold Shift for finer steps.

## Six drills

| Drill | What you practice |
| --- | --- |
| **Gridshot** | Move quickly between three large targets. |
| **Sixshot** | Land precise shots on six small targets. |
| **Glide Track** | Stay on a small target as it glides sideways and changes height. |
| **Strafe Recover** | Follow fast left-right reversals and recover when you lose the target. |
| **Small Snake** | Follow the highlighted tail with short aim corrections between small targets. |
| **Large Snake** | Follow the highlighted tail between Gridshot-sized targets on a wider grid. |

Targets respawn on hit in Gridshot and Sixshot. In both Snake drills, hit the highlighted tail to move the eight-ball snake one grid step along its hidden route. The route includes horizontal, vertical, and diagonal steps, with at most five balls in a row in any direction. A body hit counts as a miss. The snake waits for a tail hit before moving. In the tracking drills, keep the crosshair on the ball. It lights up when you're on target, and your score comes from how long you stay there. The default round is 60 seconds.

## Build and play

Choose a Nightly build from [GitHub Releases](https://github.com/jaxiah/controller-aim-trainer/releases), download its Windows x64 ZIP from **Assets**, then unzip it and open `aim-trainer.exe`. The release names show the build date and short commit ID so you can pick an earlier build. You need Windows x64 and a Vulkan-capable graphics driver. Install the [x64 Visual C++ Redistributable](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist) if Windows reports a missing MSVC runtime DLL.

To build from source on **Windows x64**, install the MSVC C++ tools and Windows SDK, CMake 3.24 or newer, and Ninja. Extract the [SDL3 Visual C++ development ZIP](https://github.com/libsdl-org/SDL/releases/tag/release-3.4.20) (`SDL3-devel-*-VC.zip`) and the [glslang Windows x64 release ZIP](https://github.com/KhronosGroup/glslang/releases/tag/16.6.0). Run this from the project folder in PowerShell with the paths to those packages.

```powershell
./scripts/build.ps1 -Sdl3Dir 'C:/path/to/SDL3-3.4.20/cmake' -Glslang 'C:/path/to/glslang/bin/glslang.exe'
./run.cmd
```

You can also set `SDL3_DIR` in your environment and put `glslang.exe` on `PATH`. The build compiles the GLSL shaders from source. Keep `aim-trainer.exe`, `SDL3.dll`, and the `shaders` folder together in `build/bin`.

| Action | Controller | Keyboard and mouse |
| --- | --- | --- |
| Navigate | D-pad or left stick | Arrow keys or click |
| Select | A | Enter or Space |
| Aim | Right stick | Mouse |
| Shoot in Gridshot, Sixshot, Small Snake, or Large Snake | RT | Left click |
| Pause or go back | Menu or B | Esc |
| Restart | X | R |

RT fires once when it reaches 30% travel. Release it to 25% or less to fire again.

Press **Alt+Enter** or **F11** for native-resolution fullscreen. Settings offers 720p, 1080p, and 1440p window sizes. The app restores your preferred window size when you leave fullscreen. Settings, scores (`history.csv`), and F12 screenshots are stored in `%APPDATA%/Controller Aim Trainer/`.

After each round, see that drill's leaderboard and score over time. Gridshot, Sixshot, and both Snake drills rank by targets hit and report `ms/hit`, the active training time divided by hits. Previous Snake scores appear on the Small Snake leaderboard. Tracking drills rank by on-target percentage. Strafe Recover also shows how much of the first half-second after each reversal you spent on target. The time column shows when each round finished in local time. Browse eight results per page with Left/Right on the controller or keyboard, the mouse wheel, or the page buttons.

## Development

Built with C++20, SDL3, and the SDL GPU Vulkan backend. The [training core](src/training.cpp) runs without SDL.

- `./scripts/build.ps1 -Verify` builds and runs the core tests.
- `./scripts/build.ps1 -Smoke` also checks real Vulkan rendering and virtual controller input. Logs and screenshots go to `build/qa`.
- Run `./build/bin/aim-trainer.exe --profile --data-dir ./build/qa-latency-local` to compare frame scheduling and CPU time from input sampling to GPU submission. Measuring physical input-to-display latency requires separate hardware testing.

[Windows CI](.github/workflows/windows-ci.yml) runs `-Verify` when you push to `master` or open a pull request targeting it. Successful push builds publish separate Nightly prereleases tagged `nightly-YYYY-MM-DD-<short-sha>` using the workflow run's UTC date. Run `-Smoke` locally when changing rendering or controller input.

Format changed C++ lines with the repository's `.clang-format`. Keep training rules and deterministic tests independent of SDL.

- Training and the settings graph share the same radial deadzone and response curves. Slow Start and Quick Start use circular arcs that become straight at 0% strength and quarter-circles at 100%. Full stick deflection maps to the configured maximum speed.
- The camera speed HUD measures applied rotation after the pitch clamp and before yaw wrapping.
- The game waits for presentation capacity before polling input and keeps one GPU frame in flight.
