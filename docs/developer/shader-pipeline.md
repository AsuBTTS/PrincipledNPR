# 渲染管线

这一页回答：**每个效果在 GPU 上是怎么算出来的？用了材质节点、材质函数、Custom HLSL，还是独立 Pass？**

先剧透：本插件目前**没有独立的 Shader Pass**，也没有 `Shaders/` 源码目录。所有效果都是 UE 材质（节点 + 材质函数 + 少量 Custom 节点），屏幕描边是后处理材质。

## 1. 原则：材质节点优先

UE 的材质节点图本身就是 Shader 的一种写法——引擎会把它编译成 HLSL。所以我们的判断顺序是：

1. **节点能写清楚，就用节点。** 底色、颜色调整、遮罩混合都从这里开始。
2. **节点网络重复或难读，先整理成 Material Function。**
3. **确实缺节点、图读不懂，或者一段数学要跨材质共用维护，才抽成 HLSL**（Custom 节点，或 Custom 引用的 `.ush`）。Epic 提醒过，Custom 节点会挡住引擎的常量折叠，指令数可能比等价节点多，别为了“源码看起来独立”去改写。[Custom 节点说明](https://dev.epicgames.com/documentation/en-us/unreal-engine/custom-material-expressions-in-unreal-engine)
4. **需要材质给不了的渲染阶段或资源**（独立屏幕图像、计算着色器），才考虑 `.usf` + 独立 Pass。`.usf` 不会自己运行，还要 C++ 注册、传参，并通过 RDG 排进渲染流程。[Global Shader](https://dev.epicgames.com/documentation/en-us/unreal-engine/adding-global-shaders-to-unreal-engine) · [RDG](https://dev.epicgames.com/documentation/en-us/unreal-engine/render-dependency-graph-in-unreal-engine)

`.ush` 只是被 Custom 节点引用的函数库，属于材质 Shader 的一部分，不会多出渲染阶段。

## 2. 总览

| 效果 | 实现方式 | 资产 / 构造来源 | HLSL |
| --- | --- | --- | --- |
| 描边 · 反向壳 | 辅助网格 + WPO 外扩材质 | `M_OutlineHull`，`Tools/create_outline_backend_assets.py` | 无 |
| 描边 · 屏幕空间 | CustomDepth/Stencil + 后处理材质 | `M_OutlineScreen`、`M_OutlineMask` | Custom 节点（采样环） |
| Surface | 材质函数组合 | `MF_NPRSurfaceInputs` 等，`Tools/create_surface_master_assets.py` | 无 |
| Toon | CPU 生成原生曲线 + Substrate Toon BSDF | `NPRToonBackend.cpp` | 无 |
| Rim | 材质函数 | `MF_RimLight`，`Tools/create_rim_light_assets.py` | 无 |
| MatCap | 材质函数 | `MF_MatCap`，`Tools/create_matcap_function.py` | 无 |
| Face | 材质函数 + 主材质 | `MF_NPRFaceShadow`、`MF_NPRFaceSDFResponse`、三份主材质，`Tools/Face/*.py` | `FaceNormal.hlsl`、`FaceLighting.hlsl`（Custom） |
| Eye | 材质函数 | `MF_NPREyeAppearance`、`MF_NPREyeOptics`，`Tools/Eye/create_eye_appearance.py` | `EyeOptics.hlsl`（Custom，求交与步进） |
| Hair | 派生材质 + 共用函数 | `NPRHairMaterialBuilder.cpp`、`MF_NPRHairDirection` | 小段 Custom（方向退化、消光、角域散射） |

## 3. 通用效果

### 描边

```text
角色基础设置 / 预设 → Mesh / 槽 / Section 覆写 → ResolveRegions → 校验
  → 按 Mesh、槽、样式整理区域 → 辅助网格 + MID
  → 反向壳：WPO 沿顶点法线外扩，只画背面
  → 屏幕空间：辅助网格写 CustomDepth/Stencil → 后处理采样画线
```

屏幕描边插在**景深之后、时间抗锯齿之前**。TAA / TSR 会用前后帧信息，如果在它们之后才画硬边，深度采样的逐帧抖动会直接变成闪烁；放在前面，描边就能一起进入时域处理。跨引擎升级时重点核对这个插入点、SceneTexture 编号和缓冲尺寸、预曝光（材质已自动处理时别再手乘）。→ [描边](../outline/outline_introduction.md)

### Surface

`MF_NPRSurfaceInputs`（底色、切线法线、原有自发光）+ `MF_RimLight` + `MF_NPRAdditiveColor` → `MF_NPRComposeEmissive` 三份相加。Default Lit 和原生 Toon 两个家族复用同一套函数。Recipe 只描述能力，Composer 只选兼容家族，`ApplyPackage` 才换材质。→ [Surface 与基础颜色](../features/surface-material.md)

### Toon

```text
NPRStyleProfile::ResolveToonParameters → FNPRToonParameters
  → NPRToonBackend::BuildPreview / UpdateProfile → Substrate Toon BSDF
```

C++ 在 CPU 上生成原生 RichCurve，材质仍是 UE 节点；原 BaseColor、Normal、Emission、WPO、遮罩和支持的实例参数保留。选 Default Lit 时换成原生 Shading Models 根节点。调参输入按 30 Hz 合并，只重建实际变化的 Ramp。`Bake` 保存独立的 Profile、材质、MIC 和后端包，运行时只绑定不可变资源。CPU 参考、FP16 / 双线性采样参考和真实 HDR 输出分别检查，默认 64 分辨率不保证转折点逐点相同。→ [Toon 明暗](../features/toon-shading.md)

### Rim

```text
MI_RimLight_Preview → M_RimLight → MF_RimLight → Emissive
```

`MF_RimLight` 归一化法线和视线，用点积、Arcsine、像素导数和三次平滑算亮边，几何法线另做正面门控。全部是节点，重复的 Band 网络封装在函数里。

原材质派生：`NPRRimMaterialBuilder.cpp` 复制原图和实例有效参数，在原自发光后追加 `MF_RimLight`。Material Attributes 用 Get/Set 只覆盖自发光；直接 Substrate Toon、Slab、Shading Models 加到 BSDF 的 EmissiveColor。只在首次启用或切换着色模型时编译，四项参数只写 MID。复杂 Substrate 函数根和层组合暂时拒绝自动派生。

运行时入口 `UNPRStyleBindingComponent::SetRimParameters` 先对全部已绑定槽预检查，通过后把弧度换成度数，写三个 Scalar 和一个 Vector；任一槽失败就都不写。→ [Rim 边缘光](../rim/rim_light_introduction.md)

### MatCap

`NPRMatCapGraph.cpp` 从普通表面或直接连接的 Substrate BSDF 取法线，转到相机空间后调用 `MF_MatCap`（UV、采样、颜色、混合都是原生节点）。`NPRMatCapMaterialBuilder` 把 `Contribution` 加到 Emissive，或把 `BlendedColor` 接到兼容表面的颜色输入。→ [MatCap](../features/matcap.md)

## 4. 特化效果

### Face

- `Tools/Face/build_face_shadow_function.py` 构造 `MF_NPRFaceShadow`：用原生 Lerp 按基础、Single、Multi 的顺序混合明暗权重。
- `MF_NPRFaceSDFResponse`：节点计算 Single 的左右明暗、Multi 的方向和姿态距离插值，再调用 `MF_NPRFaceShadow`。
- 主材质：UE 节点做 UV 变换、采样、权重插值和 BSDF 输出。只有成组维护的法线投影、漫反射和镜面计算放进 `FaceNormal.hlsl`、`FaceLighting.hlsl`，由生成器放进 Custom 节点。
- 三份主材质分别接 Substrate Unlit（方向光 / Wrap）、Slab Diffusion（Native）、带 Burley Profile 的 Slab。
- 自动烘焙只在编辑器运行，生成的有符号 R16F 纹理数组由运行时数据资产 `UNPRFaceDistanceAtlas` 描述。

→ [面部](../features/face.md)

### Eye

母图调用 `MF_NPREyeAppearance`，在像素阶段通过 `MF_NPREyeOptics` 求出虹膜和瞳孔的共享采样坐标。射线求交、高度场步进和越界保护放在 Custom 节点里，方便在一处维护交点有效性。整个计算在现有表面阶段内完成。→ [眼睛](../features/eye.md) · [参数和资源契约](eye-parameters.md) · [GPU 原型](../reference/eye-optics.md)

### Hair

- 四个模型都调用 `MF_NPRHairDirection` 解码共用发轴，色素和逐束色差作用在底色上。
- **Texture**：在底色与自发光引脚上组合根梢染色和两层绘制高光；节点负责采样、乘色和插值，小段 HLSL 负责方向退化、UV 变换和混合枚举。
- **Kajiya–Kay**：最多四层角域高光加到自发光。预览灯方向写进临时 MID，关卡主光读 Atmosphere Sun Light 0。
- **Marschner**：纵向 / 方位分布、Fresnel 和 Beer–Lambert 吸收算 R、TT、TRT，保留源着色模型。
- **Yan Fur**：复用外层纤维的角度和 Fresnel，加入髓质消光和两条宽散射路径；髓质半径为 0 时只算外层三路。
- Texture 和 Kajiya–Kay 的 Custom 节点另算单灯背光和透射。Masked 槽在源裁切上接 DitherTemporalAA；独立半透明发影槽保留原图的自发光和透明度。

→ [头发](../features/hair.md)

## 5. 构建与验证边界

- 材质脚本只操作带本项目归属标记的资产。改了脚本，要用现有工具更新实际 `.uasset`，确认编译完成，再做画面回归。文本代码改了不等于材质已更新；文档构建也不会执行这些脚本。
- 工作区的隔离和单效果过滤只在预览副本上调现有参数，不新增材质图或 Pass，也不改关卡 MID。
- 新增实现时更新本页：写清选择理由、材质调用关系和验证情况。
