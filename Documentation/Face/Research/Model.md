# Face 计算模型与 Principled 参数草案

我们希望角色脸部保持可辨的结构和色块，光源转动时阴影连续移动，转头后仍服从角色自己的方向，表情变化时嘴角和眼窝的形状能随几何更新。先把阴影形状、颜色、局部细节、面部遮蔽与皮肤光泽解耦，再让不同计算模型复用同一组艺术参数。

## 三个参考后端

| 方案 | 数学与资源 | 控制、成本和边界 |
| --- | --- | --- |
| EndfieldRender 实际脸 | UV 纹理/固定颜色混合，加顶点法线视向 rim 和局部 MatCap。Unlit 主合成，没有消费目录中的 SDF 或 Skin Profile。第二块半透明网格以屏幕色做发影。 | 图案、颜色和输出亮度易控。工作量集中在贴图、网格槽位与覆盖层。灯不能驱动纹理边界；附加发影有独立绘制、屏幕读取和透明排序成本。 |
| lilToon 固定提交 e698a2f791bd28dd1aabf227c74f14bedeca3587 | Common Frag 先算每层的 dot(L,N_i) 和方向遮罩。ShadowMaskType=2 时用模型对象矩阵的 −X 作脸右轴、+Z 作前轴；按世界 XZ 投影的侧向点积符号，从同一次采样的 R/G 选择一通道，不在此处镜像 UV。faceF 与 L 的 Y 都乘 ShadowFlatBlur 后归一化，构造 sat(0.5×dot(F′,L′)+0.5×sdf+0.25)，B 混回法线着色，A 作阴影强度权重。随后处理实际灯衰减、分层边界、Blur/Border Mask 和颜色，SDF 入口把通用 AA 权重置 0。 | 一个 RGBA 可携带左右、法线回退与强度，方案比多角度图集省取样。对象变换要能代表头部方向，骨骼驱动而对象不动时需要额外绑定；接近分界时左右贴图须校准。另有 ShadowMaskType=1 的对象固定代理法线和 FakeShadow 顶点沿灯向位移路径，可供独立发影参考。 |
| UE 原生材质系统 | Default Lit 使用材质法线、光源和引擎可见性；皮肤可用 Subsurface/Preintegrated Skin/Subsurface Profile 或有相应支持的 Substrate 路径。Subsurface Profile 在屏幕空间处理散射，Burley 是其可用方式之一。 | 支持多灯、遮挡和对几何/法线的响应，贴图、参数、Profile、后处理与 RHI 依赖各不相同。默认材质系统并不提供角色脸方向图与自定义阴影曲线的同义控件。需要可控形状时可在用户材质定义阈值，或由支持光数据的后端在明暗阶段合成。实际 GPU 帧耗本次未测。 |

[lilToon SDF 与灯衰减](https://github.com/lilxyzw/lilToon/blob/e698a2f791bd28dd1aabf227c74f14bedeca3587/Assets/lilToon/Shader/Includes/lil_common_frag.hlsl#L917-L981) · [lilToon 阴影边界、AO 与代理法线](https://github.com/lilxyzw/lilToon/blob/e698a2f791bd28dd1aabf227c74f14bedeca3587/Assets/lilToon/Shader/Includes/lil_common_frag.hlsl#L982-L1075) · [lilToon FakeShadow](https://github.com/lilxyzw/lilToon/blob/e698a2f791bd28dd1aabf227c74f14bedeca3587/Assets/lilToon/Shader/Includes/lil_pass_forward_fakeshadow.hlsl#L38-L78) · [Epic 着色模型](https://dev.epicgames.com/documentation/unreal-engine/shading-models-in-unreal-engine) · [Epic Subsurface Profile](https://dev.epicgames.com/documentation/unreal-engine/subsurface-profile-shading-model-in-unreal-engine)

Disney Principled 的参数启发是用少量可解释的颜色、粗糙度和层权重作为共有控制，让不同计算模型各自映射并提供少量特化参数。这里借用的是艺术控制和可插值性。Disney 2012 的 Subsurface 控制漫反射角分布近似，UE Profile 可以有不同的散射半径和屏幕实现。 [Brent Burley，Physically-Based Shading at Disney](https://www.disneyanimation.com/publications/physically-based-shading-at-disney/)

## 统一输入与数学

1. **头部局部轴。** 绑定可配置骨骼/Socket 及旋转校准。约定单位右、上、前轴 R、U、F，去掉父级缩放及剪切，校验正交、长度和手性。将世界空间从着色点指向灯的单位向量 L 投至 l=(L·R,L·U,L·F)。α=atan2(l.x,l.z)，β=atan2(l.y,length(l.xz))。例如头向右转 32°、世界灯方位 54°时，只有 yaw 旋转条件下相对方位是 22°。完整运行时使用矩阵；不能以世界 yaw 减法代替任意俯仰和滚转。方向灯按组件轴反向拿入射方向；点、聚光在角色头部中心或每像素取 L=normalize(灯位置−着色位置)，由后端声明。无灯或无骨骼时使用指定预览光和对象校准轴，向艺术家显示回退状态。
2. **Texture-Based。** 将静态手绘图限制在 UV 岛内。令 T 为 0–1 的已校准明度掩码，P 为鼻梁、眼窝、颊、唇等分组遮罩。固定着色用 t=T；局部覆盖可以用 t′=lerp(t,t_local,P×detailWeight)。手绘模式易保留风格，在背光下仍可单独启用弱色层。多个角色需要通道契约、UV 集索引和跨岛安全边界。
3. **Normal-Based。** 球代理的 Np=normalize(P_local−C)。对半轴 a,b,c 的椭球，F(P)=((x−cx)/a)²+((y−cy)/b)²+((z−cz)/c)²−1，其梯度方向 Np=normalize(((x−cx)/a²,(y−cy)/b²,(z−cz)/c²))。例如 P−C=(3,2,5) cm、半轴 (6,8,5) cm，未单位化的梯度方向约 (0.0833,0.0313,0.2) cm⁻¹。将 Np 转世界后与真实法线混合再归一化，权重可按部位遮罩。Diffuse 用重映射的 N·L，Specular 保留几何/微表面法线份额。脸型细节先用校准中心/半轴和贴图保留，极窄/非人脸也可用头部代理网格烘焙法线或软分区。
4. **SDF-Based。** 分开支持两种资产合同。单图方向阈值 T± 表示每个 texel 首次落入阴影的归一化角域阈值，标量 u 的语义取决于导出定义，例如 u=1−abs(α)/π，t=smoothstep(o−w,o+w,u−T±)。它要求明暗集合随角度单调。真实的有符号 UV 距离 D 则来自某个固定灯向的二值照明区域，正值为亮侧，以 UV 比例或像素为单位。定义 t=smoothstep(o−w,o+w,D)，正的 o 扩大阴影。Softness 的单位随合同改变，两个合同各有单独范围。左右纹理要同一光向采样、同一 UV 裁切和同一阈值标定。以 UV1 显式标记左右可验证对称关系；仅当岛和结构对应时使用 1−u 取对侧。分界可在有符号值上窄带混合，先检查同向端点一致性；混合可减跳变，不能修好本来错位的鼻部阴影。
5. **Multi-SDF。** 在方位、俯仰网格存单向真实 UV 距离图。用相邻四帧的 d 按角度双线性插值，然后门控及阈值化；先混二值遮罩会出现双边和大片灰影。可用角度非均匀采样集中在常亮区域；方位环回须共用端点或在后方以明确的暗端解决。abs(cos β) 低于极点阈值时用上/下方独立图或走代理法线平滑回退，避免 atan2 在水平投影近零时任意跳边。距离域抗锯齿用 max(用户半软宽,0.75×fwidth(D),平台最小宽)，纹理用线性数据/Clamp，Mip 由距场重采样并重定心，普通纹理平均值可能移走零等值线。
6. **Hybrid。** 定义形状 Tface=lerp(Tsdf,Tnormal,Wnormal×区域遮罩)，而发影/场景遮蔽单独作为接收权重。基色 Cshade=mix(Cbase×ShadowTint,Cbase×LitTint,Tface)。若 Vscene 是引擎的直接光可见性，可对光侧贡献乘 lerp(1,Vscene,ReceiveCastShadow)；手绘暗侧不要再无条件乘一次。AO 作用于环境、间接或局部塑形，头发覆盖可做深度匹配的贴花/几何、接收者专用缓冲，或复用可见性。只有当既有材质与渲染接口无法给出接收域或灯资源时才考虑独立 Pass。
7. **皮肤与染色。** 腮红、嘴唇及局部渐变使用有界遮罩；高光按线性颜色、粗糙度和脸部结构遮罩控制，油脂可作低占比独立 lobes。可选 Wrap 漫反射和逆光暖色近似，例 d=clamp((N·L+w)/(1+w),0,1)，w=0.3 在 N·L=−0.1 时 d≈0.154。它提供柔和暗侧，Profile 则依赖皮肤散射数据、光照和渲染路径。开启实际散射时衰减同方向的暖色近似，避免重复提亮眼眉和唇线。把直光、发影、自发光、皮肤厚度和妆容分别送验。

## 阴影图生成及适配

| 生成路径 | 约定、检查及用途 |
| --- | --- |
| 手绘 | 在 UV 模板上画左右共用正面、侧向、俯仰关键阴影。审核鼻梁、眼窝和唇部轮廓。艺术家标“永远亮/暗”或保留真实细节的区域。方向阈值图从阴影 sweep 提取每像素首次角度，检查单调，异常位置移入 Multi-SDF。 |
| 栅格距离 | 先输出二值亮域 M，d=(EDT(M)−EDT(¬M))/纹理边长（方图），中心和符号固定。不切割 UV 岛外更新，补至少覆盖最大动态偏移和 Mip footprint 的边缘；非方图按像素对应的 UV 轴步长计算。检查正负范围、裁剪是否吞没软边、离岛采样。 |
| 多方向插值 | 采多角度后逐图算 d，以符号距离对相邻角内插，横竖连续比较固定像素和边界面积。若分支出现拓扑断开/新阴影，添加关键帧或单独的结构权重，而不是靠宽模糊遮盖；跨脸型及表情用同一组方位规范，但各自从 UV 和几何生成。 |
| 自动烘焙 | 在参考姿态从头部校准轴布置灯，使用面部代理几何或生产拓扑做可见性、几何遮蔽和可选 N·L 阈值，UV 栅格化并记录无遮挡条件。鼻梁、眼窝和唇压可分开用高低模选择。导出遮罩、d、灯角、骨架比例、UV 版本和姿态，人工修线后回烘。 |
| 表情 | 中性/开口/皱眉关键表情可独立烘焙，可靠的骨骼/表情曲线驱动形变权重。几何形变前后的 UV 要保持相同 semantic 岛。闭唇→张口这类拓扑改变可用部位 Mask 通向真实阴影或表情 Atlas；只靠拉伸中性纹理会错位。探针提供了中性图与开口匹配图的误差对比。 |

探针的样本是程序生成的面部浮雕。我们用沿灯方向的高度检测与法向阈值生成二值亮区，用欧氏距离变换构造正负图。这个生成先例不代表真实角色烘焙已可用。源代码与独立可复跑数据见 [生成器](generate_sdf.py) · [生成 Atlas 缩略图](Evidence/GeneratedNeutralAtlas.png) · [数值数组](Evidence/FaceSDFAtlas.npz)。

## 参数空间草案

启用 Face 模型前旧材质无需迁移。以下语义 ID 可作为提案输入，数据契约尚未登记。向量颜色用线性 RGB，覆盖中 0 有效，Reset 删除本层值。禁用模型仍可保留其参数和旧实例高级值。模型切换时只展示其消费参数及资源缺失诊断，避免重解释同一个 ID。

| 类型 / 参数 | 数学和艺术语义 | 默认值、硬域、建议 | 依赖与映射 |
| --- | --- | --- | --- |
| 共享 Face.Model | 选择 Texture、Normal、SDF、MultiSDF、Hybrid、SkinLit 计算路径 | 默认 Texture（需显式启用 Face）；枚举 | 解析器选择后端，编辑器按后端能力展示。缺资源回退 Texture/Normal，记录原因 |
| 共享 BaseTint / LitTint / ShadowTint | 线性 RGB 乘色 | (1,1,1) / (1,1,1) / (0.58,0.48,0.55)，各 [0,4]，常用 0.25–1.5 | 映射到材质颜色，不能隐式替旧 BaseColor |
| 共享 ShapeBias / EdgeSoftness / ShadowWeight | 无量纲的边界位置、边缘软度和色层强度。按后端转换到 N·L 或合理的距离单位 | 0 / 0.15 / 1；[−1,1]、[0,1]、[0,1]，常用 −0.2–0.2、0.05–0.35 | 偏移正值扩大暗部，映射使用每个资源的距离标尺。硬件 AA 下限独立于 Softness |
| 共享 LocalStructure / AOMix / BlushWeight | 部位阴影覆盖、间接遮蔽、染色权重 | 0.4 / 0.5 / 0；[0,1]，常用 0.1–0.8 | 来自独立贴图/顶点色；遮罩缺失用中性，不循环读取其他层参数 |
| 共享 Roughness / SkinGloss / ReceiveCastShadow | 控漫反射之上的油光宽度、增益、对投影的接收 | 0.55 / 0.2 / 0.75；[0.04,1]、[0,2]、[0,1] | 原生皮肤走 Roughness/Spec，风格化走高光门控。无光可见性时 ReceiveCastShadow 标为不可用 |
| 共用 HeadBinding / LightSource | 骨骼或 Socket、校准旋转、主光模式 | 无硬编码骨名；单位旋转；实际主灯优先，预览灯回退 | 每角色，MID/MPC 的具体传参由后端选择。多角色不可用同一个全局头轴覆盖 |
| Texture.ShapeAtlas / UVSet | 正面 UV 的固定阴影/结构图，采样坐标集 | 白、UV0；整数有效索引 | 1 次蒙版取样，通道元数据要存 sRGB、符号和 Mip 契约 |
| Normal.ProxyCenter / ProxyRadii / RedirectWeight | 头部空间中心与半轴（cm），代理法线混合量 | (0,0,0) / (6,8,5) / 0.5；半轴每分量 [0.1,100] cm，混合 [0,1] | 默认仅为示意，应由形体拟合；代理/真实法线同空间。约 1 套梯度、正交与可选 normal map |
| SDF.AtlasContract / DistanceScale / LeftRightBlendDeg | 阈值或真距资源编码、UV 尺度、左右交界混合角 | 必须显式合同；0.1 UV/[0.001,0.5]；±4° 半宽/[0°,30°] | R/G 打包或镜像 1–2 取样。阈值合同把尺度映射到归一化角域，不作厘米解释 |
| MultiSDF.YawPitchGrid / PitchPoleBlend / PoseBlend | 角采样坐标、极点回退权重及表情权重 | 样例 7×3，角中心单调；极点水平长度范围 0.035–0.23；表情 0/[0,1] | 普通采 4 层，两个表情最多 8 层。可节省低端采样或用预插值烘焙。160²×21×R16F 约 1.03 MiB/表情，未计 Mip 和平台对齐 |
| Hybrid.NormalBlend / HairShadowWeight | 真实细节对方向图权重、发影独立的接收 | 0.2 / 0；[0,1]，常用 0.1–0.5 | 多一张控制遮罩可降低法线干预。发影需真实可见性或独立局部覆盖 |
| Skin.SubsurfaceWeight / ScatterDistanceMm / Wrap | 皮肤散射混合、物理光程输入、漫反射包裹 | 0 / 1.2 mm / 0.3；[0,1]、[0,20] mm、[0,1] | 距离换到 UE 后端当前单位及 Profile。Wrap 走材质近似，原生 Profile 另验，实机成本受分辨率、光源与路径影响 |

实现顺序沿用 Hair 的分层思路。**Principled Parameters → Parameter Mapping → Shader / Rendering Implementation**。先用材质节点和 Material Function 做坐标正交、手绘遮罩、单层 SDF 和可拆的颜色合成；动态 UI 从模型/资源/后端声明派生。复杂 Atlas 插值、导数组合或批量资产生成优先封装为独立研究工具，只有现有节点与材质函数不足时才增加共享 HLSL。多灯、引擎可见性、原生 SSS 及面部接收域在目标平台逐项测材质指令、纹理带宽、透明覆盖面积和 GPU 帧耗，当前成本表是数据和取样估算。
