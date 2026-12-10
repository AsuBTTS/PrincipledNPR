<!-- Generated from Documentation/NPR调制插件使用说明.md. Edit the original, then run npm run docs:generate. -->

# NPR调制插件使用说明

更新日期：2026-11-14。我们用统一工作区选择角色、按后处理/非后处理分类查看效果，并调整描边、Rim Light、Toon Light 和 MatCap。操作入口见[统一效果工作区](npr-workspace.md)。

## 1. 先分清哪些入口能用

| 想做的事 | 当前入口 | 当前状态 |
| --- | --- | --- |
| 给整角色或某个材质槽加描边 | 窗口 → NPR 调制 → General NPR → Outline | 已有设置、预览、预设和保存流程 |
| 查看每个 Mesh 已应用的效果 | NPR 调制 → 角色效果总览 | 按 Mesh/材质槽列出本插件登记的效果，支持单效果与网格隔离 |
| 在窗口中调整 Rim | 顶部 Rim Light；或总览中的非后处理 → Rim Light | Profile、角色槽位、实时角色视口、原材质对比和隔离；完整角色观感仍需按资产验收 |
| 按区域调整 Toon 光照 | 窗口 → NPR 调制 → General NPR → Toon Shading | 模型选择、五参数、小曲线/放大窗口、Section 点选、私有预览和不可变风格包；每个材质槽行可单独隔离预览 |
| 按材质槽调整光泽 | 窗口 → NPR 调制 → General NPR → MatCap · 材质光泽 | 选择贴图、调权重、隔离、比较并应用，最后保存关卡。见 [MatCap](../features/matcap.md) |
| 调整角色眼睛 | 窗口 → NPR 调制 → Specialized NPR → Eye | 选择材质槽、调整眼部空间/虹膜/瞳孔/角膜/高光参数，预览或应用；每个材质槽行可单独隔离预览 |
| 实际观察 Rim | 内容浏览器中的预览材质实例 | 可用，见 [Rim 介绍](../rim/rim_light_introduction.md) |
| 同时保留贴图、法线、自发光并加 Rim | Surface 母材质与预览实例 | Surface 是底层组合能力；Rim 卡片默认保留原图和贴图 |
| 一键把任意角色变为完整 Toon 风格 | 尚无完整入口 | 仍在开发 |

Outline 的“转换”只建立描边所需绑定，不会自动把整个人物变成 Toon，也不会自动接入 Surface 母材质。

## 2. 第一次打开工程

获取工程时确认 Git LFS 资源已下载，`.uasset` 和 `.umap` 不是文本指针。需要编译时按[安装与环境](../guide/installation.md)操作，然后打开 `PrincipledNPR.uproject`。

当前编辑器启动场景是 `L_TwoStyle_CharacterProbe`；运行游戏的默认场景是 `L_S58_ToonProbe`，两者用途不同。练习整角色描边可打开 `/Game/NPR/Maps/L_Outline_MultiScope_v1`，选择 `Outline_TexturedCharacter`。先保存自己的场景副本，再进行探索性调整。

正常使用现有资产和窗口不需要运行 Python 重建脚本。打开旧编辑器进程后新增了 C++ 类型时，需要重开工程才能加载新类型。

## 3. 打开 NPR 调制并载入角色

1. 在关卡大纲中选中一个角色 Actor，也就是关卡里的角色对象。
2. 点击工具栏或 **窗口 → NPR 调制**，先在角色效果总览查看绑定，再进入 **General NPR → Outline · 描边**。
3. 点击 **使用关卡选中角色 / Use Selection**。
4. 点击 **创建 / 打开角色级配置**。
5. 确认预览和 `Meshes` 列表对应这个角色。

`Meshes` 表示角色包含的网格组件；材质槽是其中一部分表面使用材质的位置。预览里点击模型不会自动替换关卡大纲的选中对象。

顶部有 NPR 调制、General NPR 和 Specialized NPR。General NPR 下可切换 Outline、Rim Light、Toon Shading 和 MatCap；Specialized NPR 下可打开 Eye 和 Hair 专用编辑器，Face、Skin、Cloth 和 Metal 仍为占位页面。

![2026-10-20 Outline 材质槽操作的历史实机截图](/generated/source/Documentation/Outline/MaterialSlotUI/NPRModulation-Outline-UE5.8.3.jpg)

来源：2026-10-20，UE 5.8.3 实机截图。它说明当时的 Outline 界面和材质槽操作；2026-10-26 的统一入口、Rim 角色预览与分类导航见[工作区说明](npr-workspace.md)。

## 4. 调整基础描边

先从两种方式选一种。**反向壳**是在模型外画一层外壳，宽度用厘米；**屏幕空间**是在最终画面附近扩张轮廓，宽度用像素。计算方式和限制先读 [Outline 算法](../outline/outline_introduction.md)。

从默认细线开始：屏幕宽度 1.25 px，壳宽度 0.1 cm。调整颜色，再小幅改变对应宽度，旋转观察正面、侧面和遮挡位置。

要让整个人物只有统一外轮廓，选择 Screen Space 和 UnifiedSilhouette（统一外轮廓）。需要头发、衣服使用不同参数时，选择 IndependentRegions（独立区域）。统一外轮廓目前不支持反向壳。

## 5. 调整局部材质槽

在 `Meshes` 中展开一个组件，找到对应材质槽卡片：

- **描边**：决定这个槽是否参与描边。
- **隔离**：只在临时预览中显示这个槽，便于检查；不改变关卡或源模型。
- **编辑参数 / 收起参数**：展开或折叠本槽的局部设置。
- **恢复继承**：删除本槽覆写，重新使用上一级设置。

修改局部参数时先勾选对应覆写项，再修改值。只填写数值但不勾选，仍会继承父级。最深层勾选的值生效，区域倍率不会沿着各层反复相乘。

这套父子级继承只描述 Outline。Rim 卡片使用“重置参数”，恢复所选 Profile 的默认参数；Rim 没有全局或角色级继承链。两种效果的重置名称和保存方式不要混用。

检查完成后取消隔离，或点击“显示全部材质”，再看整个角色。隔离时看到的轮廓不等于全角色最终效果。

## 6. 对比与导出

“聚焦当前角色”帮助把角色放回观察范围。“原材质对比”打开后会显示原材质与描边两侧画面；相机和预览灯光共享。Studio、Warm、Raking 是预览灯光，不修改关卡灯光。

点击“导出双视口 PNG”后，每次会建立独立时间目录，再用“打开上次导出目录”查看。默认导出位置在 `Saved/NPR/Outline/Previews/`。图片记录画面，不能代替保存角色设置。

## 7. 保存、套用预设与重开

1. 在预设保存路径填写自己的资产路径，例如 `/Game/NPR/Outline/Presets/OP_MyStyle`。
2. 点击 **保存基础预设与当前关卡**。已有同名同类预设会被更新，使用前确认目标。
3. 需要套用风格时，在“选择并应用基础风格预设”中选择资产。
4. 想再次应用同一个预设时，点击“重新应用所选预设”。
5. 保存后重新打开关卡，选中原角色，载入配置检查。

预设保存基础描边参数；角色选择、组件和局部覆写随关卡保存。给同伴分享完整配置时，需要相关关卡、角色和引用资产。预设不会自动把一个角色的材质槽安排复制到另一角色。

整角色的关闭按钮保留配置，之后可以重新启用。旧单槽模式的“恢复原材质”是另一种操作，说明见 [Outline 单槽补充](../outline/outline_introduction.md)。

## 8. Rim 与 Surface 当前怎样使用

在内容浏览器开启插件内容显示，打开 `Principled NPR Content / RimLight / MI_RimLight_Preview`，通过材质实例查看四项 Rim 控制。要保留原有表面并组合效果，优先阅读 [Surface 使用说明](../features/surface-material.md)，从 `Surface / MI_NPRSurface_Preview` 了解基础输入。

Rim 页按 Mesh 分组显示具名材质槽，在卡片内启用和调整边缘光。工具默认复制原图并追加 Rim，保留贴图、法线和原有自发光；不要求输入 Index 或显式指定 Recipe。新槽柔和度默认 12°，可调至 90°。顶部只保留读取与保存；Style Profile 可选。也能在角色视口隔离 Mesh、材质槽或 Rim 效果，并打开原材质对比。详见[统一效果工作区](npr-workspace.md)与[配置与角色绑定](/generated/source/Documentation/RimLight/EditorWorkflow.md.txt)。程序和蓝图调参继续使用既有绑定接口，见 [Rim 介绍](../rim/rim_light_introduction.md)。

### Toon Light 的操作

打开 **General NPR → Toon Shading**，读取角色后在模型或右侧 Section 列表选择区域。材质槽列表每行的 **隔离** 复选框仅控制双视口预览副本；取消勾选或点击“显示全部材质”会恢复所有槽。左侧调整参数与曲线；保存风格保留艺术参数与后端高级设置，应用才写入角色材质槽，之后还需保存关卡。多个 Section 共用一个槽时一起变化。

## 9. 没有变化时先检查什么

| 现象 | 优先检查 |
| --- | --- |
| 看不到角色 | 大纲是否只选中一个角色；是否点击使用选择和聚焦；是否还在隔离某个槽 |
| Outline 改了局部数值但没变化 | 是否勾选本层覆写；是否有更深一层设置替换了它 |
| Screen 没有描边 | 方法和总开关、区域开关、项目 CustomDepth/Stencil 配置及界面诊断 |
| 线条过粗或很细 | 当前是厘米还是像素；基础宽度与区域倍率是否合适 |
| 套用预设后局部仍不同 | 预设只更改基础值，关卡内局部覆写仍然生效 |
| Rim 没有亮边 | 查看页顶错误提示：是否提示当前材质图尚未适配；强度是否为 0、颜色是否为黑；Shader 是否准备完成；是否隔离到了另一个槽 |
| 导出成功但重开设置丢失 | 是否真正保存了关卡，而不是只导出图片 |

## 10. 使用范围与维护

当前主要支持普通不透明静态网格和骨骼网格。透明、裁切、复杂动画、多 LOD 区域控制、打包与性能需要分别确认。预览使用参考姿势，不能证明角色运动时没有问题。

相关界面和渲染验证各有日期与范围，见[状态记录](../reference/status.md)。窗口、菜单或保存方式改变时，要同步更新本文；若后续功能状态变化，应同步修改入口说明与验证范围。

### Hair 头发特化

在 **Specialized NPR → Hair · 头发** 选择材质槽后开启 Texture 模型。可独立调整两层绘制高光、根梢染色和发束遮蔽。风格可通过 Style Profile 读取与保存。也可选 Kajiya–Kay 编辑多层方向高光，或选 Marschner 调整反射、透射和吸收。[Texture 操作](../features/hair-texture.md) · [Kajiya–Kay 操作](../features/hair-kajiya-kay.md) · [Marschner 操作](../features/hair-marschner.md) · [Yan Fur 操作](../features/hair-yan-fur.md)

### Eye 眼睛特化

在 **Specialized NPR → Eye · 眼睛** 选择角色槽位；右侧材质槽列表每行的 **隔离** 复选框只影响临时预览副本，取消勾选或点击“显示全部材质”恢复整个角色。填写区域 UV 与眼部空间后调整深度、高光和眼睑遮罩；用 **近看**、侧视和预览灯检查虹膜内陷与外层光斑，再应用并保存关卡。**隔离当前槽** 与行复选框同步。[Eye 操作与后端要求](../features/eye.md)
