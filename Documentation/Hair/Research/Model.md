# Hair 特化设计草案

我们希望发束轮廓在弱光时仍可读，主高光会随灯和视线穿过连续发束，副高光可以有独立的形状和颜色。静态图案负责造型识别，方向性叶瓣负责运动中的光泽，MatCap 补低幅度的视角信息。每项可单独预览和关闭。

## 与现有技术的比较

| 方案 | 主要输入与适用范围 | 我们拟吸收的部分 |
| --- | --- | --- |
| EndfieldRender 实际资产 | 网格分束、D/HN/P、手绘 shift、几何法线、相机和一盏大气灯。Unlit 输出从 Emissive 获得大部分外观。眼眉可见性依靠抖动遮罩，面部发影由独立屏幕覆盖几何实现。擅长固定美术风格；UV、通道和层约定与角色资源绑定。 | 保留遮罩、Ramp、MatCap 与计算高光独立的合成思路。把颜色、方向、强度和覆盖单独暴露。位置光、世界高度裁切、乘色默认值均按各自语义选择。 |
| lilToon 固定提交 e698a2f791bd28dd1aabf227c74f14bedeca3587 | Tangent Map 解包后通过 TBN 转世界，再相对 N 正交；重建 B。ScaleMask.R 调各向异性；在各向异性分支，以 r×(1±a) 设置 T/B 方向粗糙度，并给两叶瓣不同的切向/副切向宽度、噪声偏移、各自强度。GGX 分布项组合后做可见性、N·L 和衰减，最后可 Toon 阈值化。两套 MatCap 各可使用修正法线、UV1 混合、旋转补偿、显式 LOD 和颜色/遮罩。Backlight 以反视向聚光与法线门控叠加，不需要纤维吸收。 | 学习方向图转空间、两套中层参数和灯/影门控。根梢染色可借鉴通用纹理叠层，但应新增共享的根梢坐标语义。其透背光方法可作快速美术预览。 |
| UE 原生 Hair / Substrate Hair | 运行时以沿发丝指根的轴向向量计算入射/出射角和方位投影。UE 5.8.3 的 HairShading 常规分支按 R（外反射）、TT（穿透）、TRT（内反射后穿出）计算各自的纵向宽度/偏移、方位项、Fresnel/吸收，并使用透射与阴影数据。常规代码的粗糙度下限 1/255，常量 Shift=0.035 生成三路默认纵向偏移。Groom 和 Hair cards 的光照及遮蔽数据接入条件不同。 | 在要求物理一致、多灯和 Groom 遮蔽时评估原生路径。艺术带宽/位置/色/层数无一一对应的原生入口，应通过独立的造型层或自定义后端表达。 |

lilToon 核对的入口为 [方向图与正交化](https://github.com/lilxyzw/lilToon/blob/e698a2f791bd28dd1aabf227c74f14bedeca3587/Assets/lilToon/Shader/Includes/lil_common_frag.hlsl#L603-L633)、[双叶瓣与 Toon](https://github.com/lilxyzw/lilToon/blob/e698a2f791bd28dd1aabf227c74f14bedeca3587/Assets/lilToon/Shader/Includes/lil_common_frag.hlsl#L1315-L1420)、[双 MatCap](https://github.com/lilxyzw/lilToon/blob/e698a2f791bd28dd1aabf227c74f14bedeca3587/Assets/lilToon/Shader/Includes/lil_common_frag.hlsl#L1516-L1637)、[投影函数](https://github.com/lilxyzw/lilToon/blob/e698a2f791bd28dd1aabf227c74f14bedeca3587/Assets/lilToon/Shader/Includes/lil_common_functions.hlsl#L550-L585)、[背光近似](https://github.com/lilxyzw/lilToon/blob/e698a2f791bd28dd1aabf227c74f14bedeca3587/Assets/lilToon/Shader/Includes/lil_common_frag.hlsl#L1231-L1265)、[通用 Main2nd 纹理层](https://github.com/lilxyzw/lilToon/blob/e698a2f791bd28dd1aabf227c74f14bedeca3587/Assets/lilToon/Shader/Includes/lil_common_frag.hlsl#L724-L810)。

UE 5.8.3 本机源码入口是 Engine/Shaders/Private/HairBsdf.ush 的 HairShading（277 起）、ShadingModels.ush 的 HairBxDF（111 起）、Substrate/SubstrateEvaluation.ush 的 Hair 评估（1174 附近）。R/TT/TRT 与实测双高光的背景见 [Marschner 等人原论文](https://graphics.stanford.edu/papers/hair/) · [Epic Photorealistic Character Hair](https://dev.epicgames.com/documentation/en-us/unreal-engine/photorealistic-character?application_version=4.27) · [Epic Hair/Groom 入口](https://dev.epicgames.com/documentation/unreal-engine/hair-simulation-and-rendering-quick-start-guide-in-unreal-engine)。

## 方向、叶瓣和组合

1. **同一空间。** N 是世界空间法线，T 是单位发轴，朝根或朝梢必须按导入契约统一。优先使用随骨骼变形的美术发轴和独立根梢标量 u。也可使用非 sRGB RG 方向图，解码 d=2×RG−1，通过带镜像符号的 UV 切线基转换，再用 T=normalize(Traw−N×dot(Traw,N)) 正交化。流向无效时回退到明确配置的每岛纵向轴；三维短毛或卷发优先随几何的发轴，跨卡片不复用绝对 UV。镜像保留右手/左手标记；用于形状的无符号轴与有向偏移、根梢坐标分开存。接缝需要对齐两侧根梢符号。同一基础发轴给各高光层，按层选择微法线影响，避免一张 HN 同时改基础阴影和高光。
2. **角域推导。** V、L 分别从表面指向相机与灯。H=normalize(V+L)，近反向时用退化门控淡出反射。第 i 层沿 N 偏移角 θ，Tᵢ=T cosθᵢ+N sinθᵢ。令 aᵢ=asin(clamp(Tᵢ·H,−1,1))。因 sin²a+cos²a=1，参考的开方幂在单位向量条件下对应 cosⁿ(a)。半高角 w 满足 n=log(0.5)/log(cos w)，例如 w=5° 时 n≈182，w=10° 时 n≈45。用角度设宽比用指数容易比较发型。高光能沿各发束连续移动，最亮处形成横过发丝的带；卡片纹理可进一步叠出顺发丝的明暗细条。
3. **形状与柔和度。** z=abs(aᵢ)/wᵢ。柔边版本可用 B=1−smoothstep(1−e,1+e,z)，e=max(SoftEdge,0.75×fwidth(z))。独立偏移噪声应先减到零均值，θᵢ=Shiftᵢ+NoiseAngleᵢ×(2r−1)，再钳到硬域。Ramp 可替代 B 或调 RGB；使用一维采样时约定 x 从峰心到外侧，非对称带用带符号 a/w 或 2D（角域、根梢）。需要抑制远景亚像素闪烁。若目标改为抛光固体块的椭圆微表面高光，可换两轴 GGX 后端，角带宽语义通过拟合转换。
4. **颜色和遮蔽。** Cbase=D×lerp(RootTint,TipTint,smoothstep(start,end,u))；没有 u 时用中性 tint。逐束遮蔽 A 可由烘焙灰度、顶点色或引擎阴影提供。AO 在底色和间接光上使用；动态主光高光另乘光照可见性。每层贡献为 Bᵢ×LayerMaskᵢ×Gainᵢ×Colorᵢ×DirectGate×Visibility。计算要保留独立通道，避免同一 P 遮罩覆盖所有分支造成无法诊断。
5. **MatCap、透射和面部覆盖。** Ca 为根梢/纹理坐标上的绘制层，Cmc 为视空间投影、可选自定义法线及遮罩后的低幅度补光。MatCap 坐标以相机基底为优先，近平行时切换备用轴，边缘有可控 fade。快速透射用 Tback=Gain×ThicknessMask×smoothstep(b0,b1,−N·L)×max(−V·L,0)^p×exp(−σ×d)×Visibility。d 为相对厚度，σ 是每单位相对厚度的 RGB 吸收系数。这个近似能独立控制逆光暖色，未复现光沿圆柱纤维折射的方位分布。原生 Hair 路径借其 TT；不能同时再全量添加 Tback。面部发影要可选择接收标记，使用面部局部坐标或既有面部遮罩；刘海透显则是覆盖率和时间稳定性问题，独立于透射。
6. **合成。** 先线性空间合成 Cbase 的明暗/遮蔽，再加 Ca、方向高光、Cmc 和 Tback，最后交给现有曝光和 tonemap。建议动态高光、绘制和 MatCap 各设能量上限，避免三路同时把深色头发推至饱和。若后端无法采到真实主光及 Shadow，固定主光做预览并显式标注。不可把关节跟随的灯向或相机偏移解释成实际多灯。

## 初拟语义参数

下面是研究合同，语义 ID 尚未登记。硬域由各参数校验，UI 范围是建议值。颜色使用线性 RGB，遮罩是无单位 0–1；覆盖里的 0 是有效关闭，Reset 删除当前层值。新 Hair 未启用时，旧材质保持原语义；示例起步配置的强度是启用特化后的建议，原有材质参数与高级输入保留。

| 语义 / 粒度 | 数学与艺术含义 | 默认 / 硬域 / 推荐 | 后端依赖 |
| --- | --- | --- | --- |
| Hair.DirectionSource / 槽 | 网格发轴、RG 流向或明确的 UV 轴。指定 UV 集、解码与镜像符号。 | MeshFlow（无数据用显式 UV 轴回退）；枚举、UV 集有效 | 标准材质节点 + 顶点/贴图输入，Groom 用轴输入 |
| Hair.RootTip / 槽 | u=0 发根，u=1 发梢，起止控制染色区域。 | Start 0、End 1；[0,1]，End 至少大于 Start 0.001；常用 0.2–0.85 | 独立 UV、顶点或纹理通道 |
| Hair.RootTint, Hair.TipTint / 槽 | 染色两端的线性 RGB 乘色。 | (1,1,1)；各 [0,4]；常用 [0.25,1.5] | 同上，无 u 时保持中性 |
| Hair.OcclusionWeight / 槽 | lerp(1,AO,w)，控制发束暗缝。 | 0.5；[0,1]；0.25–0.8 | 烘焙灰度或顶点色，可独立接间接项 |
| Hair.HighlightLayerCount / 槽 | 活跃动态叶瓣数，0 关闭整组。 | 2；整数 0–4，常用 1–2 | 桌面材质函数或静态排列，低端可固定 1 层 |
| Hair.BandShiftDeg / 层 | θᵢ，移动亮带峰值。 | 主 −10°、副 +9°；[−60°,60°]；[−20°,20°] | 正交发轴 + N，原生 Hair 不逐层等价 |
| Hair.BandWidthDeg / 层 | wᵢ，半宽或功率版半高角。 | 主 7°、副 4°；[0.5°,60°]；[3°,18°] | 角域或拟合至双轴粗糙度 |
| Hair.BandSoftness、Hair.BandProfile / 层 | e 的美术下限、形状枚举和可选 Ramp。 | 主 0.24、副 0.45；[0,1]；[0.1,0.6]，默认软带 | 桌面导数保护，移动端固定最小宽度 |
| Hair.BandColor、Hair.BandGain / 层 | 叶瓣线性 RGB 与无单位倍率，颜色与峰值独立。 | 白；RGB 各 [0,4]；增益主 0.24、副 0.12，硬域 [0,8]，常用 [0,1] | 任何可加色后端，高增益需查看 HDR clipping |
| Hair.BandNoiseDeg、Hair.BandMask / 层 | 控制角度抖动最大振幅及局部覆盖。 | 0°、白；[0°,30°]、[0,1]；0–8° | 单独 R 噪声及遮罩，需 Mip 稳定 |
| Hair.ArtHighlightGain、Hair.MatCapGain / 槽 | 绘制层与视角补光的各自线性增益。 | 0、0；[0,4]，常用 0.05–0.3 | 前者 UV/根梢空间，后者镜头空间和选定法线，可用现有 MatCap 映射 |
| Hair.TransmissionGain、Hair.TransmissionDirectivity / 槽 | 透射强度、逆光对准指数 p。 | 0、4；[0,4] 与 [0.25,32]；0–0.35 与 2–8 | 近似需 V、L、厚度和可见性；原生 Hair 另映射 |
| Hair.AbsorptionRgb、Hair.Thickness / 槽 | σ 与相对 d 控制光程着色；d=0 表示零吸收距离。 | (0.45,1.2,2.2)、1；各 σ [0,16]、d [0,8]；σ 0–4、d 0.2–2 | 预览可用节点 Exp，物理模式由后端处理 |
| Hair.BangsCoverage、Hair.FaceShadowStrength / 槽或接收区 | 刘海覆盖率、独立发影权重。 | 1、0；[0,1] | 前者需要 Masked 与时间稳定性，后者要求面部接收域；均独立于 BSDF |

## 实现顺序与门槛

先用 UE 材质节点封装方向解码、单峰、遮罩和合成，再将重复叶瓣抽成 Material Function。参数解析遵循 Principled Parameters → Parameter Mapping → Shader / Rendering Implementation。视空间投影复用 MatCap 的既有输入约定，继续允许高级参数编辑。只有图难以表达的角域导数保护或稳定基底才考虑复用 HLSL。独立 Pass 仅在确实需要跨物体的接收标记或深度/灯资源、且现有材质和渲染接口无法供应时评估。

下一轮实机验证使用至少短发、长直发、卷发三套独立资产，覆盖 UV 翻转、岛旋转、三角形退化、镜像和骨骼动画，分别检查原生 Hair 与风格化后端。加太阳角与镜头角的正交扫角、滚转、LOD 切换、TAA/TSR 前后抖动、前后灯对比，以及发影接收域和侧视眼眉遮挡。当前设计是研究草案，无生产 Hair 参数或后端接入。
