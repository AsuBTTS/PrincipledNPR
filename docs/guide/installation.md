# 安装与环境

五分钟把工程跑起来。

## 你需要

| 项目 | 要求 |
| --- | --- |
| 引擎 | UE 5.8。最近一次验证用 UE 5.8.3（CL 58210709）、Win64、DX12 / SM6 |
| 编译工具 | UE 5.8 对应的 Windows C++ 工具链（Visual Studio 组件） |
| 资源 | Git LFS。关卡、材质和贴图都存在 LFS 里 |
| 文档站（可选） | Node.js 20 或更新版本 |

## 安装步骤

1. **拉代码和资源。** 克隆仓库后运行 `git lfs pull`。打开任意 `.uasset` 看一眼：如果是几行文本指针，说明 LFS 还没下载完。
2. **编译 Editor。** 在工程根目录运行：

   ```powershell
   ./Tools/Build-PrincipledNPR.ps1 -EngineRoot 'UE 5.8 安装目录' -Target Editor
   ```

3. **打开工程。** 双击 `PrincipledNPR.uproject`，在菜单 **窗口 → NPR 调制** 打开工作区。
4. **检查一个项目设置。** 屏幕空间描边依赖 CustomDepth with Stencil，本工程已设 `r.CustomDepth=3`。把插件搬到别的工程时，记得同步这项设置。

## 几个默认场景

- 编辑器启动场景：`L_TwoStyle_CharacterProbe`。
- 游戏默认场景：`L_S58_ToonProbe`，主要用于 Toon 探针。
- 练习整角色描边：打开 `/Game/NPR/Maps/L_Outline_MultiScope_v1`，选中 `Outline_TexturedCharacter`。

探索性调整前，先把场景另存一份副本。正常使用现有资产不需要运行任何 Python 重建脚本。编辑器开着的时候如果新增了 C++ 类型，要重开工程才能加载。

## 想改文档

```powershell
npm ci
npm run docs:dev
```

改完运行 `npm run docs:build`，它会检查参数页、链接和状态清单。更多见[文档开发](../reference/documentation.md)。
