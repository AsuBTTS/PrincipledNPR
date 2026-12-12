<!-- Generated from Documentation/Face/Acceptance.md. Edit the original, then run npm run docs:generate. -->

# Face 验收状态

[最新 dev 的 Win64 构建、打包回归和矩阵图集](../features/face-validation-gallery.md)补充了下表的历史结果。Face 验收关卡打包通过，全项目 Cook 仍有引擎访问冲突。

我们在 2026-12-10 对照 [Face Issue #6](https://github.com/AsuBTTS/PrincipledNPR/issues/6) 重新核查了 `codex/face-specialization` 分支，基线是 `dev` 的 `b6090bb`。**Issue 尚未全部完成。** 画面来自 Windows、UE 5.8.3、DX12 SM6 和 RTX 4060 Laptop GPU。两天的完整过程、图集和待决定问题见 [Face 工作记录](face-worklog.md)。

| Issue 验收项 | 状态 | 已有证据 | 还缺什么 |
| --- | --- | --- | --- |
| 五项功能可独立启用、组合和连续调节 | 大部分完成 | 陈千语跑过 32 种开关组合；四种法线来源分别在漫反射和高光上实拍。[角色实测](/generated/source/Documentation/Face/Validation/CharacterResults.json) · [法线图集](/generated/source/Documentation/Face/Validation/2026-12-10/NormalModes.png) | 每项功能单独扫权重的端点记录 |
| Single-SDF、Multi-SDF 和自动烘焙 | 部分完成 | 手绘与网格烘焙生成 R16F 图集；第二种脸型 Wanderer 生成 45 层图集并实拍；Single 背向和极点回退一致。[Wanderer](/generated/source/Documentation/Face/Validation/2026-12-10/WandererFace.png) · [Single 扫角](/generated/source/Documentation/Face/Validation/2026-12-10/SingleThreshold.png) | 真实角色的独立右侧阈值图；方向接缝和极点的连续扫角；有效的表情样本（本轮下颌只移动 0.014 cm） |
| 风格化与原生皮肤散射 | 部分完成 | Native、Burley 在同一后端只改散射权重时差异明显，重复噪声 ≤0.05。[散射图集](/generated/source/Documentation/Face/Validation/2026-12-10/ScatterComparison.png) | Burley 关闭画面的灰色方块、开启后的颗粒感；目标平台回退复测 |
| 统一 Principled 参数并完成材质映射 | 大部分完成 | 强类型参数、范围检查、共享风格与稀疏覆盖；接收阴影和独立自发光已接入材质并实测。[参数契约](/generated/source/Documentation/Face/FaceParameters.v1.json) · [光照控制](/generated/source/Documentation/Face/Validation/2026-12-10/LightingControls.png) | 法线明暗下限 `0.72` 是写死的常量，需要决定是否参数化；接收阴影依赖全局距离场 |
| 材质、编辑器、运行时链路 | 大部分完成 | 多角色、多槽隔离；显式 0、恢复继承、缺图集回退；双姿态配置跨进程重开；Win64 打包运行通过。[隔离记录](/generated/source/Documentation/Face/Validation/2026-12-10/RoleIsolation.json) · [重开记录](/generated/source/Documentation/Face/Validation/2026-12-10/DualPoseReopen.json) | 全项目 Cook 引擎访问冲突待定位。最新 dev 的 Editor/Game 构建与 Face 验收关卡打包已通过 |
| 选槽、隔离与实时编辑体验 | 大部分完成 | Face 页、六种预设、四种调试视图、双姿态烘焙入口；切换关卡崩溃已修复；界面文字已精简。[工作区截图](/generated/source/Documentation/Face/Validation/2026-12-10/WorkspaceDualPose.png) | 属性面板字段中文化；与 Toon、Rim、MatCap 同槽叠加的支持或明确拒绝 |
| 实际 GPU、回归、技术文档与云端 Wiki | 大部分完成 | GPU 成本测量；六个模块 29 项回归 28 项通过；Face 与头发同屏实拍。[回归结果](/generated/source/Documentation/Face/Validation/2026-12-10/Regression.json) · [GPU 计时](/generated/source/Documentation/Face/Validation/2026-12-10/GpuBudgetTiming.json) · [Face × Hair](/generated/source/Documentation/Face/Validation/2026-12-10/FaceHairMatrix.png) | 头发在脸上的投影。最新 dev 的定向回归中 `NPR.Toon.WidgetRender` 已通过 |
| Face 主功能合并 | 已合并 | Face 功能通过 PR #15 进入 `dev` | 新版验收图集随独立文档分支更新 |

## 兼容性与测试边界

- **回归**：Face、Eye、Toon、Rim、MatCap、Surface 在同一编辑器进程连续运行，29 项中 28 项通过。失败的 `NPR.Toon.WidgetRender` 在恢复原版界面文字后仍然失败，属于既有问题。
- **区分临时资源和验收证据**：Rim 和 Surface 的截图改写到 `Saved/Automation/`；Face 双姿态测试固定写到 `/Game/NPR/Validation/FaceDualPose`。早先运行留在 `Content/NPR/Face` 和 `Content/NPR/Validation` 的临时图集与地图还没有清理。
- **接收阴影**：材质沿全局距离场追踪。项目未启用全局距离场时没有效果；骨骼网格的头发一般不在距离场里，所以刘海不会投到脸上。
- **同槽叠加**：Face 使用自己的主材质。其他模块接管同一个槽时会报告冲突，叠加尚未实现。

## 下次核验入口

- [Face 工作记录](face-worklog.md)：图集、数据和待决定问题。
- [OpenSpec 实施清单](/generated/source/openspec/changes/add-face-specialization/tasks.md.txt)：逐项完成情况。
- [Face 运行时绑定](/generated/source/Plugins/PrincipledNPR/Source/NPRRuntime/Private/NPRStyleBindingFace.cpp.txt)、[UE 主材质构建](/generated/source/Tools/Face/build_face_material.py.txt)、[Face 光照计算](/generated/source/Tools/Face/FaceLighting.hlsl.txt)：参数映射、覆盖和回退。
- 网站使用 VitePress。运行 `npm run docs:generate` 同步原文和证据，再运行 `npm run docs:check` 和 `npm run docs:build`。合并到 `dev` 后由 GitHub Actions 部署到 GitHub Pages。
