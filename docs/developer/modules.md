# 模块职责与数据流

这一页讲“谁调用谁、数据怎么流”。C++ 路径相对于 `Plugins/PrincipledNPR/Source/`。

## 1. 模块职责

| 模块 | 负责 | 不负责 |
| --- | --- | --- |
| NPR 调制窗口（`NPROutlineEditorUI` 等） | 角色选择、导航、共享预览、隔离、原材质对比 | 不复制任何着色算法 |
| 各效果编辑页（`NPRToonEditorUI`、`NPRRimEditorUI`、`NPRMatCapEditorUI`、`NPRFaceEditorUI`、`NPREyeEditorUI`、`NPRHairEditorUI`） | 逐槽草稿、预览 MID、应用、风格读写 | 不直接改关卡材质，应用后才写绑定 |
| 材质派生（`NPRRimMaterialBuilder`、`NPRMatCapMaterialBuilder`、`NPREyeMaterialBuilder`、`NPRHairMaterialBuilder`、`NPRToonBackend`） | 复制兼容原图，接入效果函数，保留原表面 | 不分析任意材质图；复杂根节点给诊断 |
| 风格与参数（`NPRStyleProfile`、`FNPR*Parameters`） | 类型、默认值、`Validate`、稀疏覆写解析 | 不知道具体角色和槽 |
| 角色绑定（`UNPRStyleBindingComponent`） | 保存目标网格和槽、注册时恢复、创建 MID、恢复原材质 | 不覆盖别的系统后来换上的材质 |
| 描边（`NPROutlineActorComponent`、`NPROutlineComponent`） | 角色 → 组件 → 槽 → Section 的设置解析、辅助网格、Stencil 分组 | 不管表面材质 |
| Face 烘焙（`NPRFaceBakeLibrary`、`NPRFaceMeshBake`、`NPRFaceDistanceTransform`） | 网格姿态 / 手绘图 → R16F 距离图集 | 只在编辑器运行；运行时只读图集 |
| Surface 组合（`NPRSurfaceRecipe`、Composer） | 在家族里选兼容 Recipe、校验参数归属 | 不改网格，`ApplyPackage` 才换材质 |

## 2. 一次“应用”发生了什么

以逐槽效果为例：

```mermaid
flowchart LR
    A["编辑页<br/>逐槽草稿"] --> B["材质派生<br/>复制原图 + 效果函数"]
    B --> C["角色绑定组件<br/>记录网格、槽、配置"]
    C --> D["创建 MID<br/>写入解析后的参数"]
    D --> E["网格材质槽"]
    F["Style Profile"] --> G["解析：默认 → 风格 → 槽位覆写"]
    A --> G
    G --> D
```

1. 编辑页把当前槽的草稿交给派生器，派生器从**效果应用前的源材质**生成新图（已存在就复用）。
2. 绑定组件记下目标网格、槽号和配置，随关卡保存。
3. 解析参数、校验，全部通过后才换材质并写 MID；任一失败整体回退。
4. 关卡重开时，绑定组件在注册阶段（`ApplyConfiguredToon / Rim / MatCap / Eye / Hair / Face`）恢复材质和参数。

普通调参只更新同一个 MID，不重建材质；换模型、换着色模型或换图结构才需要重新派生和编译。

## 3. 槽位所有权

- 通用效果可以先叠在同一个槽上（Toon → Rim → MatCap），再让头发从它派生。
- 面部、眼睛、头发互斥：Eye 检查槽上有没有 Face 和 Hair，Hair 检查 Face 和 Eye，Face 拒绝已被其他表面效果接管的槽。
- 恢复时只还原仍归本组件管的材质；外部系统换上的材质保留并给出诊断。
- 保存关卡前，编辑器会暂时把 Eye、Hair、Face 和（非 Cook 时）MatCap 的运行时材质换回原材质，保存后再恢复，避免把临时 MID 写进关卡。

## 4. 描边和工作区的调用关系

```mermaid
flowchart TD
    A["NPROutlineEditorUI.cpp<br/>总览、导航和共享预览"] --> B["NPROutlineEditorLibrary.cpp<br/>描边服务与旧入口"]
    B --> C["NPROutlineActorComponent.cpp<br/>解析角色和局部设置"]
    C --> D["Content/Outline<br/>反向壳或屏幕空间"]
    A --> R["NPRRimEditorUI.cpp<br/>槽位调参与保存"]
    R --> E["NPRRimMaterialBuilder.cpp<br/>复制原图并追加 MF_RimLight"]
    E --> F["NPRStyleBindingComponent.cpp<br/>创建可调实例"]
    R --> H["SetRimParameters<br/>校验并转换四项参数"]
    H --> F
    D --> I["UE 输出最终画面"]
    F --> I
```

工作区预览复用描边的视口实现。总览清单来自 `NPRModulationEditorLibrary`，按 Mesh 和槽列出实际登记的绑定，并提供跳转到各编辑页的入口。

## 5. 数据流中的三份数据

| 数据 | 类型 | 生命周期 |
| --- | --- | --- |
| 风格 | `UNPRStyleProfile`、`UNPROutlinePreset`、Toon 后端预设 | 资产，跨角色 |
| 绑定 | `UNPRStyleBindingComponent`、`UNPROutlineActorComponent` 上的配置 | 随关卡 |
| 渲染资源 | 派生材质、`UNPRBackendStylePackage`、`UNPRFaceDistanceAtlas` | 资产，被绑定引用 |
| 临时 | MID、辅助网格、预览副本、隔离状态 | 只在运行或编辑会话中 |

渲染细节见[渲染管线](shader-pipeline.md)，参数规则见[参数契约与校验](parameter-schema.md)。
