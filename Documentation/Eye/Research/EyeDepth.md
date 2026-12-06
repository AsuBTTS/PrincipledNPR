# Principled NPR Eye 深度方案

我们希望外侧角膜保有高光和连续轮廓，内侧虹膜和瞳孔在转动相机或眼球时产生可控的相对位移。本页是扩展设计，参考资产的结果见 [EndfieldRender 眼睛材质](Reference.md)。平面求交与近似折射的独立 GPU 结果见 [深度实验](Validation.md)。

## 空间与成像

绑定数据按眼声明眼球中心、朝外轴、左右与上下轴、虹膜半径 R（cm）、UV 中心和朝向、左右眼镜像规则、LOD 对应及可选眼皮遮罩。眼局部 X 向右、Y 向上、Z 向外，整体跟随眼骨；投影到 V 向下的 UV 时，局部 Y 反号。视线 V 从角膜入口 P 指向相机，透视相机逐像素求 V，入射方向 I=-V。整个虹膜共用同一眼局部基底，眼球曲面各点的切线随位置变化。

内陷深度比 d 乘虹膜半径 R 得厘米深度 h。入口平面 z=0，内层平面 z=-h，射线 D 的交点 Q=P+tD，t=(-h-P.z)/D.z。投影 Q.xy 到虹膜 UV。入口为平面且 D=-V 时，ΔQ.xy=-h V.xy/V.z，屏幕上纹理特征相对外层朝反方向移动。R=0.55 cm、d=0.30、观察角 35° 时，偏移约 0.116 cm，即虹膜半径的 21% 或直径 UV 的 0.105。平面角膜折射率 1.376 把 35° 改成约 24.6°，偏移约 0.076 cm。曲面再按局部法线改变位移和放大率。

虹膜与瞳孔共用内层求交。碗形可写成 h(r)=h_edge+h_bowl·(1-saturate(r/R)^2)，瞳孔半径定义内层颜色或开口。需要明显的第二级真实内陷时，用几何定义瞳孔开口及内壁，避免两套独立 UV 在边界撕裂。高光用外层 P 和角膜法线 N_c。固定灯光时，转相机仍会改变半角向量 H=normalize(L+V)；固定相机后转真实灯光，可以判别高光是否受光。眼皮几何、深度或角色专用遮罩负责闭眼。

角膜拱高可先由 c·R 表达，其中 c 是 CorneaCurvature。一个便于做节点原型的凸面为 z_c(x,y)=cR·(1-(x²+y²)/R²)，仅在角膜孔径内使用。将其梯度写成 N_c=normalize((2cx/R,2cy/R,1))；真实网格直接取角膜交点和法线，使用平面载体时可先用这个法线做折射对照。虹膜投影可写作 UV_i=Center+Scale·(Q.x,-Q.y)/(2R)，Scale 是角色提供的局部图集宽度。相机为透视、角色资产有不统一缩放或左右眼 UV 镜像时，使用明确的空间变换，避免以世界厘米直接乘图集像素。
## 后端比较

| 路径 | 算法与视觉收益 | 适用条件 |
| --- | --- | --- |
| 分层几何 | 虹膜盆、瞳孔内层和角膜壳共用眼骨。内层不透明写深度，外壳使用薄透光高光或兼容光学材质。投影自然产生遮挡、内陷与侧视位移。只显示外壳高光时，内部光线按直线传播 | 作为特写几何基准。检查壳排序、眼睑交叉、透明、蒙皮、LOD；无透射的不透明外壳会盖住虹膜 |
| 单槽平面视差 | 显式求交，偏移虹膜 RGB 和瞳孔遮罩的共享 UV。眼白、眼皮与高光保留各自坐标。外表面仍决定轮廓与 GPU 深度 | 首轮材质原型。使用节点实现，明确投影尺度、越界策略及掠射角过渡。[UE Bump Offset](https://dev.epicgames.com/documentation/unreal-engine/using-bump-offset-in-unreal-engine) |
| 高度场 POM | 沿射线搜索与高度场首次相交并插值，复用该交点采样虹膜。能表现非平碗形及内部遮挡，高度场只覆盖单值深度 | 先验证采样开销、LOD、闪烁和边缘；循环内使用一致梯度或显式 Mip。首轮不改变整颗眼球的像素深度。[Tatarchuk I3D 论文](https://doi.org/10.1145/1111411.1111423) |
| 单槽近似折射 | D=refract(-V,N_c,n_air/n_cornea)，再与解析平面或碗求交。曲率引起偏移和放大率变化，直接读取眼睛纹理 | 特写扩展。先验证单界面，真实厚度、第二界面和多介质另行研究。UE 的场景 Refraction pin 走不同采样链路。[HLSL refract](https://learn.microsoft.com/en-us/windows/win32/direct3dhlsl/dx-graphics-hlsl-refract) |

折射可用节点表达。η=n_air/n_cornea，c=-dot(N_c,I)，k=1-η²(1-c²)，D=ηI+(ηc-sqrt(k))N_c。当 k<0、D.z 接近 0、t<0 或交点离开有效区域，先算有效性遮罩，再柔和混入眼白或原始采样；近切线用角度和最大 UV 位移双重过渡。先判断越界再夹紧 UV，贴图图集留边。d=0 使用原 UV，IOR=1 回到直线；这两项都作为验证控制。角膜法线独立于虹膜细纹。

角膜外层优先用受光材质的介电高光与粗糙度。额外风格光斑可用 MatCap 或 K·smoothstep(T-w,T+w,dot(N_c,H))，K 为线性强度，w 为过渡宽度。需要角度权重时用 Schlick 公式 F=F0+(1-F0)(1-saturate(dot(N_c,V)))^5，其中 F0=((n_cornea-1)/(n_cornea+1))²，IOR 1.376 得 F0≈0.025。只保留一个主镜面来源。眼皮暗化可按遮罩独立调色并跟随眨眼，真实主光阴影由所选光照后端验证。UE 原生 Eye 可作额外基准，须实际核对兼容几何、UV、Iris Mask/Iris Distance 与当前 Substrate 后端。[Epic Eye 着色模型](https://dev.epicgames.com/documentation/unreal-engine/shading-models-in-unreal-engine?lang=en-US) · [Epic 材质输入](https://dev.epicgames.com/documentation/en-us/unreal-engine/material-inputs-in-unreal-engine)

## 候选参数与映射

下表是原型参数。普通参数按眼睛槽绑定，双眼可共享风格；坐标、半径、纹理和遮罩由角色绑定提供。Reset 删除本层值，0 是有效覆盖。旧角色无 Eye 绑定时继续使用原材质。语义 ID 通过后端映射写入实际材质或几何输入。

| 候选语义 ID | 单位与硬域 | 默认／推荐 | 依赖 |
| --- | --- | --- | --- |
| Eye.DepthMode | Inherit / Flat / Parallax / Refracted / Geometry | Inherit／Parallax | 显式选择可用后端，模式切换与标量热更新分别处理 |
| Eye.IrisDepth | 虹膜半径比 [0,1] | 0.30／0.15–0.45 | h=R·d；几何路径映射到内层形态或位置 |
| Eye.IrisConcavity | 虹膜半径比 [0,0.5] | 0／0–0.15 | 解析碗、POM 或几何；平面后端报告非零不受支持 |
| Eye.PupilRadius | 虹膜半径比 [0,1] | 0.32／0.20–0.50 | 要求独立瞳孔遮罩，烘在 RGB 的瞳孔保留静态外观 |
| Eye.CorneaCurvature | 拱高/R，[0,1] | 0.20／0.10–0.35 | 曲面几何或解析法线，直接读取网格法线的后端无此控制 |
| Eye.CorneaIOR | 无量纲 [1,1.6] | 1.376／1.30–1.45 | 折射后端专用 |
| Eye.CorneaRoughness | UE 粗糙度 [0,1] | 0.12／0.05–0.30 | 受光外层光斑，MatCap 有自己的来源和强度 |
| Eye.HighlightStrength | 线性增益 [0,8] | 1／0–2 | 支持关停，分别声明受光或艺术光斑能力 |
| Eye.MatCapStrength | 线性增益 [0,4] | 0／0–1 | 依赖外法线与指定纹理，保留 HDR 颜色 |
| Eye.LidShadowStrength | 混合权重 [0,1] | 0／0–0.65 | 依赖眼睑遮罩、眼睑运动信息或独立覆盖槽 |
| Eye.ParallaxMaxOffset | 虹膜直径 UV [0,0.5] | 0.22／0.10–0.28 | 单槽保护参数，可由后端 LOD 预设调节 |

资源侧声明眼白与虹膜 sRGB 纹理、线性遮罩、可选高度、MatCap 和每眼 UV 变换。保持 Principled Parameters → Parameter Mapping → Shader / Rendering Implementation。先用节点构建共享 UV 求交 Material Function，再由显式 Eye Recipe 决定受光和合成，保留基础色、基础自发光与 Rim 独立贡献。只有解析迭代或 POM 难以用节点维护时再评估复用 HLSL。三个路径都能先用材质与普通网格验证。

## 原型验收

1. 固定外层标记和眼皮孔径，测深度 0、0.15、0.30、0.45，以及正面、±20°、±40°、±60°和俯仰视角。计量瞳孔相对外层的位移方向、大小、镜像与遮挡。
2. 固定相机和眼球，改变主光；固定主光，移动相机。分别关停眼皮暗化、MatCap 和角膜高光，核对各自响应。
3. 让同一眼骨转动并眨眼，检查角膜、虹膜边缘、眼皮和透明队列。测试小屏幕面积、LOD、TAA/TSR、图集和掠射角。记录 GPU 时间、Shader 指令和采样规模。
4. 先用几何作眼睑遮挡基准，再用单槽平面求交验证调参手感和预算，然后测试解析折射的曲率收益。只有可见的深度场细节或内部自遮挡有明确收益时才增加 POM。
