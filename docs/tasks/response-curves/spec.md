# 响应曲线与设置页可视化

## 已确认需求与阶段

- 用户要求在 Settings 界面画出响应曲线，并保留现有 Input Monitor。
- 用户在讨论后明确授权实现 Linear、慢起步、快起步、S、反 S 五种曲线，并为非线性曲线提供一个控制参数。
- 暂不考虑加速度、平滑、外圈额外速度；不实现 Dual-Zone，也不承诺复刻某款游戏。
- 现有线性输入和实时 H/V 角速度功能继续作为基础，见相邻任务记录。

## 调研依据

- Fortnite 官方说明区分 Linear 和 Exponential：后者降低小幅输入的影响；另列 Turning Boost、Boost Ramp Time、Look Dampening Time，不能将这些时间相关机制混作单条静态响应曲线。
  https://www.fortnite.com/news/aim-high-test-your-skills-in-the-combine
- Activision 的 Modern Warfare（2019）官方指南列 Standard、Linear、Dynamic，并将 Dynamic 描述为 reverse S-curve mapping；该页没有给出精确公式，不能把任意自定义反 S 曲线声称为游戏的精确复刻。
  https://blog.activision.com/pt/call-of-duty/2019-10/Getting-Started-in-Modern-Warfare-Controls-and-Settings
- Overwatch 官方历史补丁列 Linear Ramp、Exponential Ramp、Dual-Zone；2016 年双区说明是内区较低灵敏度、外侧 10% 使用较高灵敏度。此为已公开的设计例子，不声称所有当前版本和游戏沿用相同阈值。
  https://overwatch.blizzard.com/en-us/news/patch-notes/live/2017/04/
  https://overwatch.blizzard.com/en-us/news/patch-notes/live/2016/10/

## 实现选择（可逆的工程默认值）

- 设置项为 Response curve 与 Curve strength；强度 s 为 0–1（界面 0–100%，步长 5%，默认 50%）。默认类型保持 Linear，旧设置文件继续保持原有行为；线性下强度不生效，切换曲线时保留强度。
- 当前方案：令 x 为死区处理后的幅度，s 为强度，p=1+3s。Linear=x；S=x^p/(x^p+(1−x)^p)，Reverse S=x^(1/p)/(x^(1/p)+(1−x)^(1/p))，保持此前实现。
- 用户明确慢/快起步为经过 (0,0)/(1,1) 的圆弧。100% 时 Quick 圆心 (1,0)，Slow 圆心 (0,1)，半径均为 1；强度降低时圆心沿端点弦的垂直平分线远离弦、半径增大；0% 为直线。具体工程参数化为圆心角 θ=s*π/2，s>0 时 c=(1+cot(θ/2))/2，半径 R=√(c²+(1−c)²)：Slow 圆心 (1−c,c)，Quick 圆心 (c,1−c)。Slow(x)=c−√(R²−(x−1+c)²)，Quick(x)=1−c+√(R²−(x−c)²)。实现使用代数等价的数值稳定形式，避免近零强度的大圆心减法抵消。
- 所有曲线保持端点、范围、连续单调和满幅速度。圆弧凸性固定，各自关于斜线 y=1−x 对称；两条圆弧互为反函数，并互为中心对称。用户原文“强度越大而弧度越小”与指定最大圆心存在措辞歧义，按明确坐标及“小强度半径更大”解释为强度越大半径越小、弯曲越明显，已在沟通中说明。
- 曲线图改为横纵等比例，避免真实圆弧被显示为扁椭圆。最大强度的 Quick 在原点有竖直切线，这是用户指定四分之一圆弧的固有性质；低于 100% 时起点斜率有限。S/反 S 不随此次圆弧调整改变。
- 用户反馈原 S/反 S 在 100% 时弯曲不明显；原三次函数的最大偏离仅约 9.62 个百分点。此次将上限扩展为 p=4 的归一化幂函数，并保留相同类型、0–100% 控件、死区与最大速度。原有 S/反 S 的相同强度会产生更强效果；其他三种曲线保持原有映射。
- 保持径向映射：死区处理后对幅度应用曲线、保留方向；不擅自切换到逐轴曲线。
- 图表横轴改为死区处理后的径向幅度 0–100%，纵轴为输出速度比例 0–100%，横纵等比例，圆弧不会被死区压缩或非等比坐标变形。图调用与训练一致的 `curveValue`；显示线性参考、实时点、RAW/IN/OUT 和死区百分比，Input Monitor 仍保留死区环。
- 因横/纵最大速度不同，比例曲线共用一张图，另列当前输入映射预测的 H/V deg/s；明确它与训练 HUD 的实际应用速度不同（后者包含俯仰限位、鼠标等因素）。
- Input Monitor 的原始输入与最终处理后输入继续可见；可重排布局，不能为曲线图删除监视器。
- 设置自动保存，强度和类型立即影响手柄瞄准；鼠标、实际相机角速度测量和训练规则继续沿用。

## 验收

- [x] 五种曲线的端点、范围、单调性、已知采样值、强度为零和强度变化通过核心测试。圆弧另在 1/25/50/75/100% 强度各采样 101 个点验证圆方程、斜轴对称、端点弦两侧关系；已知值验证 100% 单位圆、50% 的 45° 圆弧。保留 S 家族的强度范围、中点斜率和互为反函数回归检查。
- [x] 径向死区、方向、饱和保留；旧配置保持线性，新配置类型与强度往返保存，非法配置安全回退。核心检查包含 3:4 方向、斜向饱和、旧配置缺字段、非法枚举及 NaN 强度。
- [x] 设置页可用手柄、键盘和鼠标修改类型和强度；线性时强度不生效，恢复默认值正确。应用输入检查验证修改、磁盘保存、恢复默认和 11 项菜单循环导航；虚拟手柄验证 D-pad 调整。
- [x] 图表使用训练 `responseStick` 内的同一 `curveValue`，监视器和训练仍使用同一 `responseStick`。图为等比有效输入坐标，显示死区百分比、线性参考、实时点与 RAW/IN/OUT；EXPECTED H/V 标注为 deg/s / before camera limits。
- [x] SDL 虚拟手柄验证五种曲线通过实际输入路径产生正确转速；既有速度与训练检查通过。有效幅度约 0.25、100% 强度、最大横速 360 时，实测分别约 90、11.431499、238.117618、4.390244、155.43545 deg/s；斜向慢起步实测 H≈28.938513、V≈−25.723122。
- [x] 实际 GPU 截图检查五种曲线与缩放后的设置布局，README 说明参数与公式。截图 `10-curve-linear.bmp` 至 `14-curve-reverse-s.bmp`，以及 `15-resized-settings.bmp`；已查看原尺寸图和六图缩略图，未发现裁切或重叠。

## 状态

- 当前已完成：用户用具体圆心和端点明确圆弧要求，此要求覆盖此前待澄清的口头对称描述。慢/快起步改为真实圆弧，强度对应 0–90° 圆心角，图表改为等比有效输入坐标。
- 圆弧回归先在原幂函数实现上失败（`strongest slow start follows unit circle centered at zero one`）；实现后 `./scripts/build.ps1 -Smoke` 通过：核心 12,256 项断言，Release 无警告，INPUT / GAMEPAD / VELOCITY / CURVE / SMOKE PASS，GPU_errors=0。已查看最新 `11-curve-slow-start.png`、`12-curve-quick-start.png` 和 `15-resized-settings.png`，圆弧形状正确、图例和读数无重叠；真实手柄主观手感未人工验收。
- 未修改运行时曲线公式。此前已为成对中心对称添加回归并在旧实现上失败；用户更正后撤回这批尚未适用的测试，保留原先已验证行为，避免按撤回的方案继续实现。原 Quick 在 p=4 时 1% 输入输出约 31.62% 的现象已通过数值计算重现。

- 当前已完成：根据用户反馈增强 S/反 S 强度。原 100% 强度的三次函数距线性最多约 9.62 个百分点；新 S 在有效幅度 25% 时输出约 1.22%（原 15.625%），新反 S 输出约 43.18%（原 34.375%），中点斜率为 4 / 0.25。已有 S/反 S 设置的同强度手感会增强，其余三种曲线不变。
- 增强回归先在原实现上失败（`full S strength produces clearly reduced quarter-travel output`），修正后 `./scripts/build.ps1 -Smoke` 通过。核心 9,736 项断言，INPUT / GAMEPAD / VELOCITY / CURVE / SMOKE PASS，GPU_errors=0，Release 无警告。已查看更新后的 `13-curve-s.png`、`14-curve-reverse-s.png`，100% 图形明显弯曲且布局正常。修改前 BMP 保存在同目录 `*-before-strengthening.bmp`。实际 G7 Pro 主观手感仍由用户试用确认。

- 2026-11-27：调研官方公开说明，记录用户明确需求与候选方案。没有修改应用行为，没有执行构建或测试。
- 2026-11-27：用户授权实现五种曲线和单参数控制，进入实现；上述函数与参数范围为工程选择，未增加时间相关效果。
- 已完成。先添加核心测试确认缺少接口而失败，再实现；`./scripts/build.ps1 -Smoke` 通过，Release 编译无警告，核心 9,709 项断言通过，日志包含 INPUT / GAMEPAD / VELOCITY / CURVE / SMOKE PASS，GPU_errors=0（RTX 4060 Ti Vulkan）。本轮实际 G7 Pro 手感未人工验证，自动输入证据使用 SDL 进程内虚拟设备。
- 首次链接被正在运行的本项目旧 EXE 占用（LNK1104）；按实际进程路径确认后用正常窗口关闭流程退出，随后构建通过，没有强制结束进程或修改全局配置。当前未留下应用运行窗口；用 `run.cmd` 启动新版本。
