<!-- Generated from Documentation/Editor/NPRWorkspace.md. Edit the original, then run npm run docs:generate. -->

# 工作区实机记录

这里存放统一工作区（NPR 调制总览、通用 / 特化导航、共享预览、隔离与原材质对比）的实机截图和验证记录。日常操作已经并入[总体介绍](../guide/overview.md)。

**状态：已实现并验证**，限于本页记录的编译、受控自动化与真实 GPU 捕获；不同角色资产仍需单独检查。

## 1. 总览与效果执行位置

![UE 5.8.3 最终总览：顶部三个入口，分类位于页面内](/generated/source/Documentation/Editor/WorkspaceEvidence/Final/Overview.jpg)

来源：2026-10-26，Windows 11 / UE 5.8.3 实机窗口，902×725。之后新增的 Toon、MatCap 和特化入口另行验证。

| 效果 | 实际执行位置 | 隔离时怎样查看 |
| --- | --- | --- |
| Rim Light | `MF_RimLight` 的贡献，默认追加到原材质副本的自发光 | 显示选定槽的当前 Rim 参数，移除预览中的第二份附加贡献 |
| Surface | Surface 母材质的底色、法线、自发光输入 | 预览中关闭 Rim 与描边 |
| 反向壳描边 | 描边控制器建立并绘制外扩网格 | 只保留反向壳区域 |
| 屏幕空间描边 | 描边控制器登记的屏幕后处理 | 只保留屏幕空间区域 |

所有隔离只作用于临时预览副本，不改源网格、关卡可见性或关卡材质参数。预览缓存按“Mesh + 槽位”分别保存，只在源参数变化时同步。原材质对比读取绑定前保留的材质；其他系统已替换这个槽时，保留外部修改。

## 2. 源码与 2026-10-26 验证

本次原材质派生和精简入口的检查单独记录在[原材质 Rim 检查](/generated/source/Documentation/RimLight/OriginalSurface-2026-10-26.md.txt)。下文图片与工作区报告是同日较早版本的历史证据，图片中的 Source Surface 和统一应用按钮已被本次流程取代。

主要入口为 `NPROutlineEditorUI.cpp` 的工作区和共享视口、`NPRRimEditorUI.cpp` 的 Rim 编辑器，以及 `NPRModulationEditorLibrary` 的只读效果清单。旧的 `NPROutlineEditorLibrary::OpenEditor` 和 Outline 导出接口继续打开旧描边编辑路径；新的 `OpenWorkspace` 打开总览。

| 源码入口（相对于 `Plugins/PrincipledNPR/Source/`） | 负责什么 |
| --- | --- |
| `NPREditor/Private/NPROutlineEditorUI.cpp` | 顶部导航、总览分类、共享相机与预览副本 |
| `NPREditor/Private/NPRCharacterPreview.h` | 角色预览、隔离、过滤与导出接口 |
| `NPREditor/Private/NPRRimEditorUI.cpp` | 槽位卡片、交互更新、重置、Undo 与保存 |
| `NPREditor/Public/NPRModulationEditorLibrary.h` | 总览、编辑跳转和实际绑定清单的脚本入口 |
| `NPRRuntime/Private/NPRStyleBindingComponent.cpp` | 同槽 MID 调参与材质所有权检查 |
| `NPREditor/Private/Tests/NPRRimPreviewRenderTests.cpp` | 预览 MID 的多槽读回与真实 GPU 颜色/强度回归 |

2026-10-26，UE 5.8.3 / CL58210709、Windows 11、DX12 SM6：Editor/Game 构建及 10 项 Rim、Surface、编辑器自动化通过。新增预览材质测试导出 5 张真实 GPU 图像：红/绿色变化、强度提高、归零均通过，归零与初始画面的最大像素差为 0；多槽预览实例、Undo、外部材质保护和隔离均有独立用例。GPU 捕获直接使用共享预览返回的 MID，在独立球体场景中渲染，不冒充编辑器窗口截图。

编译、自动化、真实视口和图像的最终结果分别记录在 [工作区验证](/generated/source/Documentation/Editor/WorkspaceValidation.json)，对应源码/DLL 和原始图像的哈希见 [最终汇总](/generated/source/Documentation/Editor/WorkspaceEvidence/Final/Summary.json)。此前修复后的 [导航调整前记录](/generated/source/Documentation/Editor/WorkspaceEvidence/Summary.json) 与合并版本的 [HUA 联调基线](/generated/source/Documentation/RimLight/Integration-2026-10-26.md.txt) 分别保留，不覆盖此前通过或失败的记录。

同日最终原生窗口检查覆盖 902×725 布局、NPR 调制 16 号字与两个较小的 12 号字入口、总览内部分类、Rim 分类跳转及 Outline 入口。完整角色采用参考姿势，最终 Rim 页见下图。

![UE 5.8.3 最终 Rim 页面：较小的效果入口和完整角色](/generated/source/Documentation/Editor/WorkspaceEvidence/Final/RimNavigation.jpg)

来源：2026-10-26，隔离测试工程、Qianyu 11 槽骨骼网格。本图尚未给当前槽应用 Rim，用于展示实际布局与构图。同日早些时候的[脸部槽实时改色与隔离截图](/generated/source/Documentation/Editor/WorkspaceEvidence/RimCardsIsolatedGreen.jpg)显示绿色 Rim、强度 1.8；该图的分类位置属于导航修改前的版本，只作为隔离与颜色变化证据。

参考姿势、静态球体和受控绑定不代表动画、阴影、多 LOD、透明裁切、任意原材质迁移、Cook 或性能已经验收。完整语义 Resolver 和自动角色转换仍未完成。

## 3. 通用与特化导航验证（2026-11-26） {#navigation-2026-11-26}

2026-11-26 在 Windows、UE 5.8.3 和 DX12 SM6 上完成 Editor 构建并打开 `L_Outline_MultiScope_v1`。使用已有角色 `Outline_TexturedCharacter`，总览读出 11 个材质槽。

- 在原生窗口检查两组入口、当时通用组的三个编辑面板和特化组导航和 Face/Hair 页面切换。回到总览后，从已登记的材质槽点击“编辑描边”，进入 通用 的 Outline 面板，读出已有角色配置。
- 使用编辑器脚本检查原有页面、Surface/Hull/Screen 筛选和 Rim/Toon/Outline 的材质槽编辑跳转。既有槽位预览参数、Rim Profile 绑定、Surface Composer 以及 Toon Adapter、保存和运行时绑定共六项自动化通过。Toon 保存和运行时绑定用例使用 Adapter 本轮生成的测试资产，测试产物不随本次变更交付。
