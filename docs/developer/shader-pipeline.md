# 渲染管线

## Hair Texture

`NPRHairMaterialBuilder` 在派生材质的底色与自发光引脚上组合根梢染色和两层绘制高光。材质节点负责纹理采样、乘色和插值，小段 HLSL 负责方向退化、UV 变换和混合枚举。通用光泽继续使用独立的 MatCap。[Hair Texture](../features/hair-texture.md)

Kajiya–Kay 使用同一发丝方向与颜色输入，派生独立的材质图，将最多四层角域高光加到自发光。预览灯方向写入临时 MID，关卡主光从 UE Atmosphere Sun Light 0 读取。[Hair Kajiya–Kay](../features/hair-kajiya-kay.md)

Marschner 使用同一发丝方向，并通过纵向和方位分布、Fresnel 和 Beer–Lambert 吸收计算 R、TT、TRT。派生图使用独立的材质标记和 MID 参数，保留源着色模型。[Hair Marschner](../features/hair-marschner.md)

Yan Fur 复用外层纤维散射的角度与 Fresnel 计算，在自己的派生图中加入髓质的消光与两条较宽的散射路径。髓质半径为零时只计算原三条外层光路。[Hair Yan Fur](../features/hair-yan-fur.md)

Hair 从网格切线平面解码共用发轴，将色素和逐束色差应用到四个模型的底色。Texture 和 Kajiya–Kay 的材质自定义节点分别计算单灯背光与 Beer–Lambert 透射。Masked 槽在源裁切上接入引擎 DitherTemporalAA，独立半透明发影槽保留原图的自发光和透明度输入。普通不透明发束没有刘海遮罩采样。[颜色、透射与覆盖](../features/hair-integration.md)

## Face 三路阴影合成

`Tools/Face/build_face_shadow_function.py` 构造 `MF_NPRFaceShadow`。我们用原生 Lerp 节点按基础法线、Single-SDF、Multi-SDF 的顺序混合统一明暗权重，方便在主材质复用。验证材质接 `Substrate Unlit BSDF → Front Material`，把单个明暗权重读回成线性数值。`MF_NPRFaceSDFResponse` 用节点计算 Single 的左右明暗，以及 Multi 的方向和姿态距离插值，再调用 `MF_NPRFaceShadow`。两份函数都随材质图执行。自动烘焙属于编辑器，生成的有符号纹理数组由 Runtime 数据资产描述。[Face 算法与验证范围](../features/face.md)

### Face 主材质

`UNPRStyleBindingComponent` 解析 Style Profile 和本槽覆盖，写入方向、角键和分支参数。Face 主材质用 UE 原生节点做 UV 变换、纹理采样、权重插值和 BSDF 输出。我们只把需要成组维护的法线投影、漫反射和镜面计算放到 `FaceNormal.hlsl` 和 `FaceLighting.hlsl`。生成器把两段代码放入材质 Custom 节点，和其他节点一起执行。三份主材质分别连接 Substrate Unlit、Slab Diffusion 和带 Burley Profile 的 Slab。[源码与验证](../features/face.md)

## MatCap

`NPREditor/Private/NPRMatCapGraph.cpp` 从普通表面或直接连接的 Substrate BSDF 取得法线，转到相机空间后调用插件资产 `MF_MatCap`。复用函数使用 UE 原生节点计算 UV、纹理采样、颜色与混合。`NPRMatCapMaterialBuilder` 把函数的 `Contribution` 输出加到传统或兼容 Substrate 根节点的 Emissive，也可将 `BlendedColor` 接到兼容表面的颜色输入。着色运行在 Surface 材质内，`NPRRuntime` 加载并校验每槽的材质与持久化参数，同时支持从 Style Profile 重新应用风格。[函数接口与 GPU 验证](../features/matcap-material-function.md)

本插件当前没有独立的 `Shaders/` 源码目录。Outline 通过 UE 材质资产实现；`Tools/create_outline_backend_assets.py` 是其可读构造来源，Screen HLSL 写在材质 Custom 节点中。HLSL 是 GPU 执行的着色程序语言；Custom 节点允许把一段 HLSL 放入材质图。

## Outline 数据流

这个功能从角色设置进入区域解析，再交给现有的两种描边材质路径：

角色基础设置与预设 → 读取 Mesh / Material / Section 覆写 → `ResolveRegions` 按层应用已勾选的参数 → 检查参数、目标和后端。检查失败时停止刷新并显示错误；通过后按 Mesh、材质槽和样式整理区域，并创建辅助网格与材质实例（MID）。最后按描边方法分流：Inverted Hull 用反向壳材质沿顶点法线外扩；Screen Space 让辅助网格写入 CustomDepth 和 Stencil，再由屏幕后处理材质采样场景边缘。两条路径都由 UE 显示最终描边。

图中的 MID 是运行中可调参数的材质实例。Screen Space 的屏幕后处理材质仍属于 UE 材质资产；当前插件没有独立的 `.usf` 渲染 Pass。

WPO 是 World Position Offset，即移动顶点的位置。Hull 用它沿法线外扩，然后显示壳的背面。Screen 则借 CustomDepth/Stencil 保存角色区域的深度和编号，再向区域外采样画线。Stencil 可理解为“给区域写一个整数标签”。二者的宽度单位与算法不同，详见[Outline](../features/outline.md)。

Screen 放在景深之后、时间抗锯齿之前。TSR 是时间超分辨率，TAA 是时间抗锯齿，都使用前后帧信息；若在它们之后才画硬边，深度采样的逐帧偏移可能直接变成闪动。既有修复保留正常 jitter（采样微偏移），让描边一起进入时域处理。

## Rim Light 数据流

我们把四项控制实现为独立的角度外观层：`MI_RimLight_Preview → M_RimLight → MF_RimLight → Emissive`。材质实例用度数编辑亮边宽度与边缘柔和度，在调用前转为弧度；颜色与强度分别作为 RGB 和线性倍率输入。基础材质强度为 0，预览实例覆盖为 1。

`MF_RimLight` 对世界法线与视线归一化，使用点积、Arcsine、像素导数和三次平滑过渡计算亮边；几何法线另外提供正面门控。整个网络使用材质节点，重复 Band 网络封装在同一函数内。计算不需要材质以外的资源或阶段，因此没有新增 Custom HLSL、`.ush` 或独立 Pass。这个函数可接到普通表面材质或 Substrate BSDF 的 Emissive，不引用 ToonProfile。

构造来源是 `Tools/create_rim_light_assets.py`，实际资产位于 `Plugins/PrincipledNPR/Content/RimLight`。四项绑定来自 `Documentation/RimLight/MaterialParameters.v1.json`；`FNPRRimParameters` 提供校验与弧度转材质度数。颜色 `RimColor` 通过独立 RGB 覆盖表保存，旧标量表继续兼容。实例参数编辑、函数调用与完整 Runtime Resolver 是不同接入范围。

第②步保留原节点算法和已有二进制资产，新增参数契约与交接工具。2026-10-22 在 UE 5.8.3 / Windows 独立 NullRHI 进程对实际保存资产完成 34 项参数检查，确认三个 Scalar、一个 Vector、默认值、滑杆、各自函数输入与 Emissive 连接；不保存资产，也不代表新画面验收。源码/JSON 校验与 C++ 执行范围见[参数交接](/generated/source/Documentation/RimLight/ParameterHandoff.md.txt)。

第③步增加运行时入口 `UNPRStyleBindingComponent::SetRimParameters`：对统一数据和全部已绑定材质槽进行预检查，通过后把弧度换成材质度数，再写入三个 Scalar 与一个 Vector。计算继续走原有 `MID → M_RimLight（或已接函数的角色材质）→ MF_RimLight → Emissive`，没有改变节点算法或增加 Shader Pass。任何槽失败时都不写入；外部换掉材质的槽不会被继续调参或恢复覆盖。

2026-10-22 Game 和完整 Editor 构建通过，UE 5.8.3 / Windows / DX12 SM6 通过三项 C++ 用例、八项图像/自动化门禁及当前编辑器十项反射检查。真实图像使用 `NPREditor/Private/Tests/NPRRimRenderTests.cpp` 的独立 `FPreviewScene`，跨帧等待资源就绪，再重复更新同一个 MID；不在用户关卡添加测试角色。范围与指标见[动态调参](/generated/source/Documentation/RimLight/RuntimeBinding.md.txt)。

默认策略是独立自发光贡献，不自动获得原生灯光方向和阴影可见度。函数仅能在像素阶段使用，不能接顶点位移。创建、编译与图像验证范围见[记录](/generated/source/Documentation/RimLight/MaterialCreation.json)和[功能页](../features/rim-light.md)；仅编译成功仍归为已实现但待验证。

## Surface 家族与组合入口

新增 Surface 家族使用 `MF_NPRSurfaceInputs` 保留基础颜色、切线法线和原有自发光，直接调用已有 `MF_RimLight`，并用 `MF_NPRAdditiveColor` 表达第二份独立贡献。`MF_NPRComposeEmissive` 将三份贡献相加，Default Lit 输出与原生 Toon BSDF 接口复用相同函数。这些计算可以由材质节点清楚表达，没有引入 HLSL 文件或独立 Pass。

`UNPRSurfaceRecipe` 描述预制材质的效果、依赖、全局参数类型和归属，Composer 只选兼容家族并生成旧绑定包，再由 `ApplyPackage` 与 `SetRimParameters` 执行。当前选择器不生成任意材质图，不替代统一 Style Resolver。Outline 的 Post Process 与 Geometry 控制器不接入 Surface Master。操作、算法与验证边界见 [Surface 材质组合](../features/surface-material.md)。

## 后续实现原则：材质节点优先

2026-10-26 的工作区只增加编辑器侧共享视口与预览过滤。`NPROutlineEditorUI.cpp` 复制角色网格到临时世界；Rim/Surface 过滤通过独立预览 MID 的现有强度参数完成，几何/屏幕描边通过预览规则与原控制器完成。不新增材质图、HLSL 文件、渲染资源阶段或独立 Pass，也不改写关卡 MID 来实现隔离。构建、自动化和实际视口证据见[工作区验证](/generated/source/Documentation/Editor/WorkspaceValidation.json)。

我们把 UE 材质节点图看作 Shader 的一种写法。UE 会把节点组合编译成 HLSL，再生成显卡可执行的程序；所以用材质节点实现，也是我们在写 Shader。[Epic 的材质说明](https://dev.epicgames.com/documentation/unreal-engine/essential-unreal-engine-material-concepts?lang=en-US)介绍了这个过程。

我们先选能让效果容易看懂、方便美术调节的实现：简单计算用节点；一段节点网络要在多处使用时，优先整理成 Material Function（材质函数，一组可重复使用的节点）。Base Color、颜色调整和常见的遮罩混合都适合从这里开始。

只有遇到明确需要时，我们才把计算写成 HLSL。比如所需计算没有合适的材质节点，节点连线已经难以读懂，或者某段数学算法需要在多种材质间共用并单独维护。Custom 节点可以直接写 HLSL，也能引用外部 Shader 文件；但 Epic 提醒，Custom 节点可能挡住引擎对常量的简化，导致指令数高于等价的内置节点，因此不能只为“源码看起来独立”而改写。[Custom 节点说明](https://dev.epicgames.com/documentation/en-us/unreal-engine/custom-material-expressions-in-unreal-engine)

`.ush` 可以按本项目约定存放共用 HLSL 函数，再由材质 Custom 节点引用；它仍然属于材质 Shader 的一部分，自己不会新增渲染阶段。若效果需要材质之外的屏幕图像、计算着色器或独立绘制阶段，才考虑 `.usf` 和独立 Shader Pass。`.usf` 文件本身也不会自动运行：UE 还需要 C++ 注册 Shader、传入参数和资源，并把工作加入渲染流程。RDG（渲染依赖图）是 UE 用来登记和安排这些渲染工作及资源的接口。[Global Shader 说明](https://dev.epicgames.com/documentation/en-us/unreal-engine/adding-global-shaders-to-unreal-engine)和[RDG 指南](https://dev.epicgames.com/documentation/en-us/unreal-engine/render-dependency-graph-in-unreal-engine)有相应的接入示例。

对我们来说，判断顺序是：材质节点能清楚表达，就保留节点实现；节点图重复或难读，先看材质函数是否合适；确有算法复用或表达能力需求，再抽出 HLSL；效果需要材质无法提供的渲染阶段和资源时，才研究独立 Pass。当前 Outline 继续使用已有材质资产和 Custom 节点。未来若抽出其中的计算，应逐段验证编译结果与画面，不因建立独立源码目录而重写整套实现。

## 构建与验证边界

材质脚本只操作带本项目归属标记的资产。修改脚本后应按现有工具更新实际 `.uasset`，确认编译完成，再做画面回归；不能仅因文本代码改变就宣布材质已更新。普通文档构建不会执行该脚本。

跨引擎版本升级时重点核对后处理插入位置、SceneTexture 编号/缓冲尺寸、预曝光和时间上采样顺序。预曝光是引擎为控制亮度数值采用的缩放，不应在材质已自动处理时再次手工乘。

S58 Toon Light 已实现五参数解析、曲线生成与材质包构造；角域高光仍为有条件参考近似，Face/Hair 专用能力与跨所有模块的统一 Resolver 仍待完成。不可把 Outline Pass 说明套到表面 Toon Lighting。

## Toon Light：语义参数到原生材质

`NPRStyleProfile::ResolveToonParameters → FNPRToonParameters → NPRToonBackend::BuildPreview / UpdateProfile → Substrate Toon BSDF` 是本轮新增链路。C++ 在 CPU 生成原生 RichCurve，材质仍使用 UE 节点；原 BaseColor、Normal、Emission、WPO、遮罩与支持的实例参数保留。选择 Default Lit 时改为原生 Shading Models 根节点；已有 Outline 和 Rim 函数继续执行各自阶段，没有新增项目 HLSL 文件或独立 Shader Pass。

普通曲线调参只更新编辑器拥有的临时 Profile。输入按 30Hz 合并，仅重建实际变化的 Ramp；线性与 Hermite 通常每通道不超过 5 个键。原生引擎负责图集重建，其全局更新成本与首次材质编译分别记录。`Bake` 保存独立 Profile、材质、MIC 与后端包；`ApplyConfiguredToon` 在运行时只绑定不可变资源。

CPU 参考、原生 FP16/双线性采样参考和真实 HDR GPU 输出分别检查；默认 64 分辨率不能保证转折点与数学函数逐点相同。参数、操作、原始高级入口与当前验证范围见 [Toon Light](../features/toon-shading.md)。

2026-10-28 的 [Toon GPU 调研](../research/toon-bsdf-gpu.md)使用独立工程和临时材质节点，直接连接原生 Toon BSDF；Profile 曲线在测试开始前生成，运行中使用 MID 参数或预制材质切换。Rim/Outline 对照复用既有函数和控制器，没有新增 HLSL 文件或独立渲染 Pass。73 张捕获验证指定静态场景的原生响应与组合，记录了自影对负阈值的限制，不代替完整语义后端或生产验收。

[实时 Profile 研究](../research/toon-profile-mechanism.md)追踪到 CPU 曲线 → FP16 缓冲 → native atlas compute → View 采样的路径。109 次动态更新没有新增 Shader 编译，但通知会使当前全局图集失效并重建所有层。夹具使用原生材质节点和资源更新入口，两段无参数 RDG 命令只用于 GPU 时间戳；没有新增着色算法、HLSL 或生产渲染阶段。Editor 和游戏 Runtime 能力边界分别记录，生产模块未接入该实验。


## Rim 的原表面派生

`NPRRimMaterialBuilder.cpp` 在编辑器复制原材质图和实例有效参数，在副本的原自发光后添加 `MF_RimLight`。传统 Material Attributes 使用 Get/Set Material Attributes 只覆盖自发光；直接 Substrate Toon、Slab、Shading Models 将贡献加到 BSDF 的 EmissiveColor。优先复用节点与现有函数，未新增 HLSL 或独立 Shader Pass。原 Normal 图不改动，Rim 继续使用顶点世界法线。

新图仅在首次启用或着色模型切换时编译，保存后运行时绑定已生成材质。四项角度/颜色/强度修改只写 MID。复杂 Substrate 函数根与层组合暂时拒绝自动派生。Subsurface 是明确切换光照模型，不是新 Rim 公式；源图映射、兼容字段和本次检查见[槽位说明](/generated/source/Documentation/RimLight/EditorWorkflow.md.txt)与[检查记录](/generated/source/Documentation/RimLight/OriginalSurface-2026-10-26.md.txt)。

## Eye 眼睛内外层

Eye 派生兼容的源图，保留源资源以支持禁用与恢复。运行时按材质槽映射最外层设置、每眼区域、骨骼方向和外观数值。材质母图调用 MF_NPREyeAppearance，在像素阶段通过 MF_NPREyeOptics 取得虹膜和瞳孔的共享采样坐标。纹理资源、采样节点与材质合成围绕共享函数组织。规则的射线求交、高度场采样循环与过界防护使用自定义材质节点，便于在一个位置维护交点有效性。整个计算在现有表面阶段内运行。

[Eye 操作与实现](../features/eye.md) · [参数和资源契约](eye-parameters.md) · [平面 UE GPU 原型](../reference/eye-optics.md)
