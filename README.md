# Controller Aim Trainer

**Practice flicks and tracking with the controller you already use.**

A lightweight Windows aim trainer with four drills, adjustable stick response, and local scores. You can also play with a mouse.

![Scripted gameplay showing Gridshot, Sixshot, Glide Track, and Strafe Recover](docs/media/gameplay.webp)

[Download the 16-second gameplay demo (MP4)](docs/media/gameplay.mp4?raw=true) · Captured in the app with scripted inputs.

## Four drills

| Drill | What you practice |
| --- | --- |
| **Gridshot** | Move quickly between three large targets. |
| **Sixshot** | Land precise shots on six small targets. |
| **Glide Track** | Stay on a small target as it glides sideways and changes height. |
| **Strafe Recover** | Follow fast left-right reversals and recover when you lose the target. |

Targets respawn on hit in Gridshot and Sixshot. In the tracking drills, just keep the crosshair on the ball. It lights up when you're on target, and your score comes from how long you stay there. The default round is 60 seconds.

## Make it feel right

- Set horizontal and vertical turn speed, deadzone, field of view, target size, and round length.
- Pick from five stick curves and three crosshairs. The live monitor shows what your stick sends and how the curve changes it.
- See actual camera speed in degrees per second while you aim. Practice without aim assist, then review your scores locally.

<details>
<summary>See the settings screen</summary>

![Settings screen with stick input monitor, response curve graph, and crosshair preview](docs/media/settings.png)

</details>

## Build and play

Download the [Windows Nightly ZIP](https://github.com/jaxiah/controller-aim-trainer/releases/download/nightly/controller-aim-trainer-windows-x64.zip) from the [Nightly prerelease](https://github.com/jaxiah/controller-aim-trainer/releases/tag/nightly), then unzip it and open `joystick.exe`. You need Windows x64 and a Vulkan-capable graphics driver. Install the [x64 Visual C++ Redistributable](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist) if Windows reports a missing MSVC runtime DLL.

To build from source on **Windows x64**, install the MSVC C++ tools and Windows SDK, CMake 3.24 or newer, Ninja, and the Vulkan SDK with the **SDL libraries and headers** component. Then run this from the project folder in PowerShell.

```powershell
./scripts/build.ps1
./run.cmd
```

The app is built in `build/bin`. Keep `joystick.exe`, `SDL3.dll`, and the `shaders` folder together. The build script also accepts `-SdkRoot` to select a Vulkan SDK installation.

| Action | Controller | Keyboard and mouse |
| --- | --- | --- |
| Navigate | D-pad or left stick | Arrow keys or click |
| Select | A | Enter or Space |
| Aim | Right stick | Mouse |
| Shoot in Gridshot or Sixshot | RT | Left click |
| Pause or go back | Menu or B | Esc |
| Restart | X | R |

Press **Alt+Enter** or **F11** for native-resolution fullscreen. Settings offers 720p, 1080p, and 1440p window sizes. Settings, scores, and F12 screenshots are stored in `%APPDATA%/Joystick/Joystick/`.

## Development

Built with C++20, SDL3, and the SDL GPU Vulkan backend. The [training core](src/training.cpp) runs without SDL.

- `./scripts/build.ps1 -Verify` builds and runs the core tests.
- `./scripts/build.ps1 -Smoke` also checks real Vulkan rendering and virtual controller input. Logs and screenshots go to `build/qa`.
- Run `./build/bin/joystick.exe --profile --data-dir ./build/qa-latency-local` to compare frame scheduling and CPU time from input sampling to GPU submission.

[Windows CI](.github/workflows/windows-ci.yml) runs `-Verify` when you push to `master` or open a pull request targeting it. A successful push build at the tip of `master` updates Nightly. Run `-Smoke` locally when changing rendering or controller input.

See the design notes for [tracking and scoring](docs/tasks/tracking/spec.md), [response curves](docs/tasks/response-curves/spec.md), [camera speed](docs/tasks/angular-velocity/spec.md), and [input latency](docs/tasks/input-latency/spec.md).
