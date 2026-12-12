# 各功能实现状态与验证范围

这页回答一个问题：**现在到底能不能用？** 四个状态的意思：

| 状态 | 意思 |
| --- | --- |
| 已实现并验证 | 在注明的环境和夹具里，构建、自动化和真实画面都通过 |
| 已实现但待验证 | 代码和资产已就位，还缺对应的图像验收 |
| 开发中 | 部分链路接通，主要验收项还没完成 |
| 规划中 | 还没有可用链路 |

“已验证”只对记录里的环境、资产和场景成立，不代表所有平台、角色和引擎版本都通过。

## 通用效果

| 功能 | 状态 | 证据与边界 |
| --- | --- | --- |
| 描边基础后端、角色分组、旧单槽流程 | 已实现并验证 | 2026-10-17，UE 5.8.3 / DX12 / SM6；67 项时间稳定性检查与角色、单槽回归。[原始记录](/generated/source/Documentation/Outline/Temporal/Acceptance.json) |
| 描边材质槽界面 | 已实现并验证 | 2026-10-20：隔离、参数展开、对比与窄窗口。[记录](/generated/source/Documentation/Outline/MaterialSlotUI.md.txt) |
| 描边分层宽度、UV0 遮罩 | 已实现但待验证 | 有 Editor/Game 构建和资产编译记录，新增图像回归未运行。[实现记录](/generated/source/Documentation/Outline/WidthLayers/Implementation.json) |
| Surface 母材质与 Recipe 组合 | 已实现并验证 | 2026-10-22：两项自动化、90 项资产检查、17 张球体捕获；底色和法线保持、HDR 贡献相加、Toon + Rim、两种描边共存。未覆盖角色、Cook、性能。[Surface](../features/surface-material.md) |
| 统一颜色控制 | 规划中 | 没有完整可用链路 |
| Toon 明暗 Generic 后端与编辑页 | 已实现并验证 | 2026-10-28 至 29，RTX 4060 / DX12 SM6：构建、13 项自动化、23 张 HDR 捕获、Cook、独立 Game 两项绑定。高光是参考近似，完整 S58、动画、多 LOD、冷 PSO 未验收。[Toon 验证](toon-validation.md) |
| Rim 独立材质、参数契约、C++ / MID 调参 | 已实现并验证 | 2026-10-22：八张球体图像、八项门禁、34 项资产只读检查、双槽读回与失败保持原值。[图像记录](/generated/source/Documentation/RimLight/BindingValidation/ImageMetrics.json) · [动态调参](/generated/source/Documentation/RimLight/RuntimeBinding.md.txt) |
| Rim 原材质派生与逐槽操作 | 已实现并验证 | 2026-10-26：13 项自动化、原表面与 Rim 归零最大通道差 0、多槽保存与重开。复杂层、透明、动画、Cook、性能未验收。[检查记录](/generated/source/Documentation/RimLight/OriginalSurface-2026-10-26.md.txt) |
| Rim 完整工作流 | 开发中 | 日常操作已按槽启用；完整 Principled 解析和任意角色自动转换未完成 |
| MatCap 光泽 | 已实现并验证 | 2026-11-14 UE 5.8.4 与 2026-12-03 UE 5.8.3：GPU 投影、线性混合、Toon/Rim 叠加、陈千语双槽、Win64 打包与恢复。[MatCap 验证](matcap-validation.md) |

## 特化效果

| 功能 | 状态 | 证据与边界 |
| --- | --- | --- |
| Face 面部 | 开发中 | 距离图集、三路阴影、双姿态、逐槽材质和工作区已接通；验收关卡 Win64 打包与 `NPR.Face.RestoredMap` 通过。表情样本、散射画质、全项目 Cook 待处理。[Face 验收记录](face-validation.md) |
| Eye 眼睛 | 已实现并验证 | Windows UE 5.8.3 DX12：五种配置、原角色适配、工作区读回、独立 Game 重开。[编辑器与打包验收](eye-integration.md) |
| Hair Texture / Kajiya–Kay / Marschner / Yan Fur | 已实现并验证 | 2026-12-10：编辑器用例、GPU 读数与计算值对照、Win64 打包和四种模型的打包后恢复。[头发](../features/hair.md) |
| Hair 颜色、透射与覆盖 | 已实现并验证 | 2026-12-10：背光、厚度、色素、刘海透显和独立发影的 HDR 读数与 Shader 统计。[颜色、透射与覆盖](../features/hair-integration.md) |

## 工作区与参数

| 功能 | 状态 | 证据与边界 |
| --- | --- | --- |
| NPR 统一工作区、隔离与原材质对比 | 已实现并验证 | 2026-10-26：构建、10 项自动化、30 张 GPU 导出。[工作区实机记录](workspace-validation.md) |
| 通用 / 特化导航 | 已实现并验证 | 2026-11-26：原生界面切换、角色材质槽跳转和六项既有自动化。[导航验证](workspace-validation.md#navigation-2026-11-26) |
| 完整 Principled 参数链路 | 开发中 | 契约仍是 Draft / Uncalibrated；Toon 五项、Rim 四项、MatCap 权重已走通，专用模块的统一 Resolver 未完成 |

机器可读清单是 `docs/feature-status.json`。构建会检查状态值、对应页面和证据文件是否存在，但不会判断画面对不对，也不会把“文件存在”当成“测试通过”。测试环境和复现命令见[测试配置与复现入口](validation.md)。
