# 安装与环境

- **引擎与平台**：使用项目对应的 UE 5.8 安装。最近一次项目验证使用 UE 5.8.3、Win64、DX12 / SM6。
- **源码与资产**：获取仓库并运行 `git lfs pull`，下载关卡、材质和贴图。安装 UE 所需的 Windows C++ 工具链。
- **编译 Editor**：在工程根目录运行 `./Tools/Build-PrincipledNPR.ps1 -EngineRoot 'UE 5.8 安装目录' -Target Editor`。
- **打开工程**：打开 `PrincipledNPR.uproject`，在 **窗口 → NPR 调制** 进入工作区。
- **项目设置**：屏幕空间描边用到 CustomDepth with Stencil。本工程已设 `r.CustomDepth=3`。迁移到其他工程时同步此设置。
- **维护文档站**：使用 Node.js 20+。本地命令见[文档开发](../reference/documentation.md)。
