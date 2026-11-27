# 操控延迟排查

## 需求与事实

- 用户反馈操控不跟手，感觉比其他游戏延迟，希望检查原因。
- 首次检查的用户设置为 Linear、deadzone=0、VSync=1、2560×1440 全屏；后来读取时显示设置已为 1920×1080 窗口。不修改用户灵敏度、曲线、正常配置文件或设备驱动设置，基准使用隔离目录中的配置。
- 用户补充“鼠标没有拖滞感”，随后明确这是在窗口模式下测出的。尚无同显示模式下鼠标/手柄的主观对照，不能据此认定是手柄独有的问题。
- 现有循环先采集输入和更新相机，再构建场景并在 renderer.render 内等待交换链；SDL 默认允许两帧在途。帧等待可能使已采集的输入变旧，需测量，不能直接声称是全部端到端延迟来源。

## 范围与方案

- 新增可复现的短时诊断入口，使用实际 SDL/Vulkan 场景测量帧时间、交换链等待、CPU 编码、输入采集至 GPU 提交的时间；对比原路径、限制一帧在途、以及等待前移到输入采集之前。测量数据只写诊断目录，不写正常成绩或改用户设置。
- 若结构问题得到确认，日常路径将帧等待前移并限制一帧在途；保留 VSync 开关及已有显示行为。VSync OFF 使用现有 immediate/mailbox 回退策略，记录实际模式，不擅自修改用户保存的 VSync。
- 所有指标均为软件 CPU 时间；不冒充手柄物理动作到屏幕发光的端到端测量，也不承诺未经测量的毫秒改善。
- 实际手感需要用户复验；已询问鼠标是否同样延迟，以及 G7 Pro 有线/无线连接，答案不阻塞软件路径调查。
- 查阅 SDL 文档时发现交换链纹理是只写资源，旧 QA 的直接交换链读回违反 API 约定。改用仅在该 QA 截图时创建的呈现合成纹理读回，再写入交换链，保留黑边像素检查，不增加日常路径的额外目标。

## 验收

- [x] 对比诊断实际执行并保存原始 CSV/汇总，说明指标边界和本机环境。
- [x] 日常输入路径在主要帧等待之后采样，在途帧限制生效，VSync 选择得到保留且实际模式可查。
- [x] 既有核心、输入、曲线、显示及 GPU 验证通过；黑边截图使用合法 GPU 资源路径。
- [x] README 给出诊断、软件侧修正及用户试用建议，记录未测的硬件/显示链路。

## 技术依据

- https://wiki.libsdl.org/SDL3/SDL_SetGPUAllowedFramesInFlight
- https://wiki.libsdl.org/SDL3/SDL_WaitForGPUSwapchain
- https://wiki.libsdl.org/SDL3/SDL_WaitAndAcquireGPUSwapchainTexture
- 实际使用的 SDK 头文件 SDL_gpu.h（SDL 3.4.16）也提供上述接口；本地头文件说明与网页在 WaitFor 的概述措辞上有差异，实际基准测试用于验证等待位置效果。
- SDL 3.4.16 的[事件维护](https://github.com/libsdl-org/SDL/blob/release-3.4.16/src/events/SDL_events.c)会更新手柄；[XInput 后端](https://github.com/libsdl-org/SDL/blob/release-3.4.16/src/joystick/windows/SDL_xinputjoystick.c)更新时查询当前状态，[Raw Input 后端](https://github.com/libsdl-org/SDL/blob/release-3.4.16/src/joystick/windows/SDL_rawinputjoystick.c)将轴消息送入状态。没有证据表明需要通过额外轮询线程修复固定的手柄采样延迟，因此未强制切换后端或线程配置。

## 测量证据

2026-11-27，Release / SDL 3.4.16 / Vulkan / RTX 4060 Ti / 显示模式 143.910 Hz。每组固定 Sixshot 种子，预热 60 帧、采集 240 帧；旧安排在同一构建内显式重现。这里的“采集至提交”从 input() 完成到 SDL_SubmitGPUCommandBuffer 返回，仅为 CPU 时间。

VSync 开启，中位数（ms）：

| 隔离配置 | 原安排：两帧在途、晚等待 | 仅限制一帧、晚等待 | 一帧在途、先等待后采集 | 修正后的帧时间 |
| --- | ---: | ---: | ---: | ---: |
| 1920×1080 窗口 | 6.927 | 6.927 | 0.251 | 6.938 |
| 2560×1440 全屏 | 6.918 | 6.932 | 0.268 | 6.932 |
| 2560×1440 窗口 | 6.930 | 6.923 | 0.264 | 6.937 |

- 相同 1440p 下两种显示模式均复现这处 CPU 等待。原安排的交换链获取等待中位数约 6.6 ms，修正后约 0.014–0.015 ms，证明主要等待移到了采集之前；单独减少在途帧数不能消除这段等待。
- 1440p 全屏修正后的采集至提交 p95=0.461 ms，窗口 p95=0.391 ms。帧时间中位数仍约 6.93 ms，未声称 FPS 或帧时间稳定性改善。
- VSync OFF 在本机实际为 immediate；1440p 全屏采集至提交中位数 0.684→0.210 ms，窗口 0.697→0.206 ms。这些数据不证明画面无撕裂或端到端延迟等于该值。
- 原始 CSV 和每组汇总日志分别为 `build/qa-latency/{frame-profile.csv,joystick.log}`、`build/qa-latency-1440p/{frame-profile.csv,joystick.log}`、`build/qa-latency-1440p-window/{frame-profile.csv,joystick.log}`。
- 这是一组短时本机测量，运行次序固定；没有随机化、光电测量、GPU 完成时间或物理输入时间戳。不能由两种显示模式相近的 CPU 数值推断它们的实际显示链路延迟相同。

## 验证与剩余边界

- `./scripts/build.ps1 -Smoke`：Release 编译无警告，核心 12,270 项断言通过；INPUT / INPUT RESPONSE / GAMEPAD / VELOCITY / CURVE / DISPLAY / SMOKE PASS，GPU_errors=0。证据 `build/qa/joystick.log` 及 20 张 BMP。
- 新增真实 SDL 虚拟手柄阶跃检查，特意不调用测试辅助函数中的 SDL_UpdateJoysticks，只走正常 input() 事件循环；32767→0→−32768→0 均在当前 update 得到预期速度和角位移，没有跨帧残留。它不经过物理设备驱动链路。
- 普通截图保留原路径；20 号图仅在 QA 时创建中间合成目标并读取，再写入只写交换链，黑边像素断言仍通过。
- 额外枚举物理手柄时 SDL 返回 0 个连接设备；本轮没有取得 G7 Pro 的真实动作延迟证据。连接方式问题已询问，尚待用户回复。
- 用户需重启新构建，保持分辨率、VSync、灵敏度和连接方式相同，分别复测窗口与全屏下的鼠标/手柄。主观问题尚不能宣称完全解决；无证据的驱动、线程、灵敏度调整未执行。

## 状态

- 软件侧调查、可复现诊断和针对性修正已完成；真实手感及其余设备/显示链路待用户同条件复测。用户随后要求提交，将显示设置与本次延迟修正一并纳入本地 Git 提交。
