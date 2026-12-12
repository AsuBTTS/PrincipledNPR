<!-- Generated from Documentation/Face/WorkLog-2026-12-10.md. Edit the original, then run npm run docs:generate. -->

# Face 开发工作记录（2026-12-09 至 12-10）

这是 2026-12-10 的历史归档。[后续验收](face-validation.md)按功能汇总。

这份记录说明 Face 特化材质（[Issue #6](https://github.com/AsuBTTS/PrincipledNPR/issues/6)）在 `codex/face-specialization` 分支上做了什么、怎样验证、还剩什么。我们把两天的工作分成两段：codex 完成了 UE 实现和大部分实测，之后我们在同一工作区修复了测试和界面问题、整理证据并准备合并。所有画面都是 UE 5.8.3 的真实渲染或界面截图，拼图只做排版和标注。

- 环境：Windows、UE 5.8.3（CL 58210709）、DX12 SM6、RTX 4060 Laptop GPU。
- 基线：`dev` 的 `b6090bb`。
- 记录时状态：**开发中**。功能链路已经打通，部分验收项仍未完成，详见文末和 [验收状态](face-validation.md)。

## 1. 我们做了什么

### 1.1 Face 功能本体（codex，12-09 至 12-10）

| 部分 | 内容 | 入口 |
| --- | --- | --- |
| 参数 | 五项功能（纹理、法线、Single-SDF、Multi-SDF、皮肤）各有开关和 0–1 权重；共享风格与逐槽稀疏覆盖；参数契约与范围校验 | [参数契约](/generated/source/Documentation/Face/FaceParameters.v1.json) · `NPRFaceParameters.h` |
| 材质 | 方向光、Native（Substrate 扩散）、Burley 三个主材质，阴影合成与 SDF 响应两个材质函数 | `Plugins/PrincipledNPR/Content/Face` · `Tools/Face/build_face_material.py` |
| 运行时 | 逐槽绑定、头骨与主灯方向、图集层选择、双姿态插值、接收阴影与独立自发光 | `NPRStyleBindingFace.cpp` |
| 烘焙 | 欧氏距离变换、手绘遮罩与网格姿态两条烘焙路径、圆顺影形、双姿态图集 | `NPRFaceBakeLibrary` · `NPRFaceMeshBake` |
| 编辑器 | “特化 → 面部”页面：读取角色、选槽、隔离、六个预设、四种调试视图、烘焙入口 | `NPRFaceEditorUI.cpp` |
| 测试 | `NPR.Face.DistanceGrid / DistanceTransform / StyleParameters / DualPoseWorkspace / RestoredMap` | `Source/*/Private/Tests` |

### 1.2 修复与整理（12-10 晚）

**两个会影响实际使用的问题**

- **切换关卡时编辑器崩溃。** Face 面板的选项对象强引用关卡里的“第二姿态角色”和“主灯”。只要在面板里选过它们再切换关卡，UE 会报 *World Memory Leaks* 并退出。现在关卡卸载前，面板会主动放开这些引用。
- **测试互相干扰。** `NPR.Eye.Workspace` 会把预览场景里的临时角色留在编辑器选择集里，后面的测试一清空选择就触发引擎断言（*Element type ID '0' has not been registered*），`NPR.Face.DualPoseWorkspace` 因此在整套运行时失败。现在 Eye 测试会在销毁场景前清空选择。

**测试不再改写项目内容**

- `NPR.Face.DualPoseWorkspace` 原来每跑一次都在 `Content/NPR/Face` 里新建一个 GUID 命名的图集，并在 `Content/NPR/Validation` 新建一张地图。现在固定写到 `/Game/NPR/Validation/FaceDualPose`，开始前清理上一次的图集。
- `NPR.Rim.RenderBinding` 和 `NPR.Surface.RenderComposition` 原来会把截图直接写进 `Documentation/RimLight/BindingValidation` 和 `Documentation/Surface/Validation`，覆盖已提交的历史验收证据。现在改写到 `Saved/Automation/`，被覆盖的 26 个证据文件已经按 `b6090bb` 的版本恢复（逐个核对过 SHA-256）。

**界面精简**

我们只改文字和分组，不改布局与逻辑：

- 顶栏从 `General NPR · NPR 通用 / Specialized NPR · NPR 特化` 改为“通用 / 特化”。子页改为“Toon 光照、描边、Rim 边缘光、MatCap”和“面部、头发、眼睛、皮肤、布料、金属”。
- 灯光按钮从“标准 / Studio”改为“标准光 / 暖光 / 侧光”；预览区上方原来两行说明压缩为一行。
- Face 页顶栏分成“烘焙 / 预览 / 预设”三组；槽位列表从截断的 `SkeletalMeshCompon...` 改为“槽号 + 材质槽名”。
- 约 70 条提示和状态文字缩短，例如“已应用，请保存关卡。”

![精简后的 Face 页，测试自动保存的真实界面截图](/generated/source/Documentation/Face/Validation/2026-12-10/WorkspaceDualPose.png)

这张截图由 `NPR.Face.DualPoseWorkspace` 在双姿态烘焙后直接从 Slate 窗口读取。左侧搜索框过滤到“第二姿态”，中间预览显示距离场调试视图，底部状态是保存的图集路径。属性面板里的英文字段名（Head Socket、Key Light 等）来自 C++ 反射属性，这一轮没有改。

## 2. 实测图集

### 第二种脸型：Wanderer

![Wanderer 面部槽在不同灯向下的 UE 渲染](/generated/source/Documentation/Face/Validation/2026-12-10/WandererFace.png)

我们用另一套拓扑和 UV 的角色验证网格烘焙与运行时绑定：头骨 `B_132`，45 层图集，Multi-SDF 权重 0.7。左右灯向的平均差约 9.6 个 8 位色阶，高低灯向约 11.1。画面只显示面部槽，便于观察影形。[数据](/generated/source/Documentation/Face/Validation/2026-12-10/WandererResults.json)

### Single-SDF：左右过渡、背向和极点

![Single-SDF 在八个灯向下的阴影权重视图](/generated/source/Documentation/Face/Validation/2026-12-10/SingleThreshold.png)

第一行使用参考资产 `T_actor_common_female_face_01_cm_M` 的 G 通道作为左侧阈值图并镜像到右侧。第二行给右侧单独指定一张左右两块平色的测试图，用来确认右侧确实单独采样；它不是角色资源，所以 +55° 那一列与镜像差别很大（平均 125.8），这是预期结果。背向 180° 和正上、正下三列在三种设置之间差为 0，说明超出角度范围时回退到基础明暗。**真实角色的独立右侧阈值图还没有验证。** [指标](/generated/source/Documentation/Face/Validation/2026-12-10/SingleThresholdMetrics.json) · [逐张记录](/generated/source/Documentation/Face/Validation/2026-12-10/SingleThresholdResults.json)

### 法线修正：四种来源

![四种法线来源在 50% 和 100% 权重下的法线视图与最终着色](/generated/source/Documentation/Face/Validation/2026-12-10/NormalModes.png)

前两行用 RGB 显示漫反射法线，后三行是最终着色。漫反射和高光分别使用自己的法线权重；最后一行只改高光法线。自定义法线这一列使用插件自带的测试法线贴图，不是面部专用资源。[逐张记录](/generated/source/Documentation/Face/Validation/2026-12-10/NormalModesResults.json)

### 接收阴影与独立自发光

![接收阴影 0/0.5/1、自发光与恢复原材质](/generated/source/Documentation/Face/Validation/2026-12-10/LightingControls.png)

在灯前 120 cm 放一块 60 cm 宽的遮挡板。接收阴影从 0 到 1，脸部红通道均值从 186 降到 27，0.5 时为 143。自发光独立于光照叠加，被遮挡时仍然可见。全部效果关闭后，槽位恢复原材质（168），与原始参考一致。

这条路径在材质里沿全局距离场向主灯追踪。**项目没有准备全局距离场时它不起作用**：同一测试在默认设置下 0 和 1 几乎一样（186.2 对 186.1），见 [未准备距离场的记录](/generated/source/Documentation/Face/Validation/2026-12-10/LightingControlsWithoutDistanceField.json)。[通过的记录](/generated/source/Documentation/Face/Validation/2026-12-10/LightingControlsResults.json)

### 与头发同时显示

![Face 与 Hair 开关的四种组合](/generated/source/Documentation/Face/Validation/2026-12-10/FaceHairMatrix.png)

Face 和头发材质可以同时显示，全图平均差约 13.5（头发开关）和 1.8（头发显示时 Face 开关）。图中也能看到：**开启 Face 后，刘海没有在额头上投影**。参考材质的发影来自单独的半透明发影槽；Face 的接收阴影走全局距离场，骨骼网格的头发通常不会写进距离场。这一项需要另行设计。[数据](/generated/source/Documentation/Face/Validation/2026-12-10/FaceHairResults.json) · [指标](/generated/source/Documentation/Face/Validation/2026-12-10/FaceHairMetrics.json)

### 双姿态烘焙与动画抽帧

![双姿态图集在测试动画 0–0.8 秒的效果与距离场](/generated/source/Documentation/Face/Validation/2026-12-10/DualPoseAnimation.png)

我们用同一动画的 0 秒和 0.8 秒两个姿态烘焙双姿态图集，再按时间插值姿态权重。相邻帧平均差 1.4–4.0（效果）和 2.1–5.4（距离场），没有出现跳变。**这次的张嘴验证不可信**：脚本请求下颌下移 1.4 cm，实际测得的下颌局部位移只有 0.014 cm，画面变化主要来自动画本身，不能当作表情插值的证据。[数据](/generated/source/Documentation/Face/Validation/2026-12-10/DualPoseAnimationResults.json) · [指标](/generated/source/Documentation/Face/Validation/2026-12-10/DualPoseAnimationMetrics.json)

### 皮肤散射

![Native 与 Burley 在 8 mm 和 30 mm 散射距离下的开关对照](/generated/source/Documentation/Face/Validation/2026-12-10/ScatterComparison.png)

同一材质后端只改散射权重时，Native 与 Burley 都有明显变化（8 mm：14.7 和 43.9；30 mm：24.2 和 16.3），重复拍摄噪声只有 0.01–0.05。散射权重为 0 时与关闭散射的画面一致（差 0.03–0.04），说明零权重确实退出了计算。

**仍有两个画面问题**：Burley 8 mm 的“关闭”画面出现灰色方块；开启后画面颗粒感明显。这次测试使用 Substrate 自适应 GBuffer 和散射棋盘格设置，可能与此有关，需要单独排查。[对照指标](/generated/source/Documentation/Face/Validation/2026-12-10/ScatterComparisonMetrics.json) · [隔离测试](/generated/source/Documentation/Face/Validation/2026-12-10/ScatterIsolationMetrics.json)

### GPU 成本

| 后端 | Base Pass 中位数（两次） | 散射 Pass 中位数 |
| --- | --- | --- |
| 原材质 | 0.27 / 0.18 ms | 0.11 / 0.10 ms |
| Wrap（方向光） | 0.39 / 0.19 ms | 0.10 / 0.10 ms |
| Native | 0.41 / 0.19 ms | 0.12 / 0.12 ms |
| Burley | 0.37 / 0.19 ms | 0.13 / 0.13 ms |

每组 120 帧，编辑器内测量。两次运行之间差距接近一倍，第二次四种材质几乎相同，所以只能说明 Face 没有引入数量级上的额外开销，不能用来比较后端快慢。[计时](/generated/source/Documentation/Face/Validation/2026-12-10/GpuBudgetTiming.json)

### 多角色隔离、保存和打包

- 两个角色、两个槽同时使用 Face，互不影响；显式写 0 恢复原材质，“恢复继承”恢复共享权重，图集缺失时安全回退到原材质。[记录](/generated/source/Documentation/Face/Validation/2026-12-10/RoleIsolation.json)
- 双姿态配置保存后在新编辑器进程重开，姿态混合 0.5 和图集引用都在。[记录](/generated/source/Documentation/Face/Validation/2026-12-10/DualPoseReopen.json)
- Win64 打包与 Cook 成功，打包版运行 `NPR.Face.RestoredMap` 通过。

## 3. 回归测试

在同一个编辑器进程里连续运行 Face、Eye、Toon、Rim、MatCap、Surface 共 29 项自动化测试，**28 项通过**。[结果](/generated/source/Documentation/Face/Validation/2026-12-10/Regression.json)

唯一失败的是 `NPR.Toon.WidgetRender`：窄窗口下曲线宽度检查。我们把 Toon 页文字恢复成原版后它仍然失败，所以判断为既有问题，这一轮没有处理。

本轮 C++ 改动通过编辑器内的 Live Coding 编译。**完整的 Win64 Editor / Game 构建与 Cook 没有在这些改动之后重新运行**，合并后需要补跑一次。

## 4. 需要决定的设计问题

这三项会改变画面或参数含义，我们先列出来，不擅自修改：

1. **法线对明暗的影响被写死。** `FaceLighting.hlsl` 里 `diffuseFloor = 0.72`，法线最多只影响 28% 的明暗，暗面最低保持 72% 亮度。这个值没有对应的 Principled 参数，也和研究模型的 `smoothstep(-0.10, 0.35, N·L)` 不同。可选方案：做成参数（例如“法线明暗强度”）；或者回到研究模型；或者保持现状、只写进文档。
2. **头发投影。** 全局距离场拿不到骨骼网格的头发。可选方案：沿用参考材质的独立发影槽；用自定义深度或屏幕空间阴影；或者只接受静态环境的遮挡。
3. **表情验证。** 需要能真正驱动下颌或表情变形的测试资源（变形目标或有效的骨骼动画），否则双姿态插值只能证明“插值连续”，不能证明“表情匹配”。

## 5. 剩余工作

- 真实角色的独立左右阈值图、方向接缝和极点的连续扫角。
- 皮肤散射的方块与颗粒问题；目标平台上的回退复测。
- 头发投影方案（见第 4 节）；与 Toon、Rim、MatCap 同槽叠加的支持或明确拒绝。
- 修复 `NPR.Toon.WidgetRender`；补跑完整 Win64 构建与 Cook。
- 属性面板字段名中文化（需要完整重新编译）。

## 6. 复跑方式

1. 打开 `PrincipledNPR.uproject`，等待插件编译完成。
2. 在控制台运行 `Automation RunTests NPR.Face+NPR.Eye+NPR.Toon+NPR.Rim+NPR.MatCap+NPR.Surface`。截图写到 `Saved/Automation/` 和 `Saved/FaceDualPoseWorkspace/`，不会改动 `Documentation/`。
3. 角色级实测脚本在 `Tools/Face/`（例如 `verify_face_character.py`、`verify_face_lighting_controls.py`、`verify_face_normal_gpu.py`），用编辑器的 Python 控制台运行。接收阴影测试需要先在项目设置里启用全局距离场。
