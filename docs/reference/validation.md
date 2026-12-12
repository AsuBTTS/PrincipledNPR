# 测试配置、原始数据与复现入口

想复查某个结论？这里按功能列出验证记录、原始数据和复现命令。

## 通用环境

| 项目 | 最近记录 |
| --- | --- |
| 引擎 | UE 5.8.3（CL 58210709）；MatCap 早期一轮使用 UE 5.8.4 |
| 平台 | Windows 11、Win64、DX12 / SM6 |
| GPU | RTX 4060 Laptop；Surface 一轮使用 Intel UHD Graphics；MatCap 早期一轮使用 RTX 4070 Laptop |
| 自动化 | 在编辑器控制台运行 `Automation RunTests <用例>`；截图和读数默认写到 `Saved/` |

图像证据都是 UE 场景捕获或编辑器截图，保留来源和哈希，不生成、不重绘。测试在独立场景或测试关卡副本里运行，不往用户关卡加临时对象。

## 按功能

| 功能 | 记录 | 复现入口 |
| --- | --- | --- |
| 描边 | [时间稳定性](/generated/source/Documentation/Outline/Temporal/Acceptance.json) · [宽度矩阵](/generated/source/Documentation/Outline/Guide/OutlineWidthMatrix.json) | `Tools/verify_outline_width_gallery.py` |
| Surface | [汇总门禁](/generated/source/Documentation/Surface/ImplementationValidation.json) · [GPU 指标](/generated/source/Documentation/Surface/Validation/GpuMetrics.json) | `NPR.Surface`（截图写到 `Saved/Automation/SurfaceValidation`） |
| Toon | [Toon 验证报告](toon-validation.md) | `NPR.Toon.Contract / Adapter / EditorWorkflow / Persistence / Render / RuntimeBinding / WidgetRender` |
| Rim | [执行记录](/generated/source/Documentation/RimLight/ImplementationValidation.json) · [原表面检查](/generated/source/Documentation/RimLight/OriginalSurface-2026-10-26.md.txt) | `NPR.Rim`（截图写到 `Saved/Automation/RimBindingValidation`） |
| MatCap | [MatCap 验证](matcap-validation.md) · [MF_MatCap 验证](matcap-material-function.md) | `NPR.MatCap.ProjectionGPU+NPR.MatCap.OutlineGPU`，打包后 `NPR.MatCap.RestoredMap` |
| Face | [验收记录](face-validation.md) · [2026-12-11 复拍归档](face-dev-validation.md) · [2026-12-10 工作记录](face-worklog.md) | `NPR.Face.*`；打包后 `NPR.Face.RestoredMap`；角色实测脚本在 `Tools/Face/` |
| Eye | [GPU 光路原型](eye-optics.md) · [关卡实测](eye-demo.md) · [编辑器与打包](eye-integration.md) | `NPR.Eye.*` |
| Hair | 各模型页末尾的“验证”一节 | `NPR.Hair.EditorWorkflow`、`TextureGPU`、`KajiyaGPU`、`MarschnerGPU`、`YanFurGPU`、`ColorTransmissionCoverageGPU`；打包后 `NPR.Hair.Restored*Map` |
| 工作区 | [工作区实机记录](workspace-validation.md) | 工作区自动化与原生窗口检查 |
| 角色图集 | 基础颜色与 Toon 的陈千语侧视矩阵 | `NPR.Docs.CharacterGallery`，输出在 `Saved/FeatureCharacterGallery` |

## 文档自身

```powershell
npm run docs:generate   # 同步原文、参数页、离线证据
npm run docs:check      # 原文与网页一致、链接、状态清单
npm run docs:build      # 再加 VitePress 构建与静态链接检查
```

文档检查不运行 UE，不能代替任何渲染验收。
