# EndfieldRender 面部实际实现

2026-12-08 在 UE 5.8.3（CL 58210709）读取保存资产。我们以根输出、表达式输入边、函数属性对应关系、实例覆写、关卡材质槽和 Asset Registry 实际引用为判断依据。

## 绑定与最终输出

| 资产 | 有效属性、继承与关卡验证 |
| --- | --- |
| M_Common_Face | Surface、Opaque、Unlit、单面，启用 Tangent Space Normal。Material Attribute Layers 的底图只覆写 Base Color、Metallic、Specular、Roughness、Emissive、Opacity、Normal。层栈只有默认透传层；Opacity 接常数 1.3，在 Opaque 下不提供半透明。 |
| MI_Chen_Face | 直接继承母图和 Unlit。T_Base_Color=T_Face，T_Face_M=共用 cm_M，MatCap=hair_s00。Map_Main 的 BP_Render_Show_C 实例 SkeletalMeshActor_1 中，SKM_Face 槽 6（M_actor_chen_face_01_002）使用它。 |
| MI_Chen_Face_Inst | 继承 MI_Chen_Face，把 T_Base_Color 换成 T_actor_chen_body_01_D，把 BaseColor 改为 (0.442708,0.410427,0.410427,0)。SKM_Base 槽 1（M_actor_chen_body_01_002）绑定此实例。不要只凭父实例的纹理推断最终场景脸部像素。 |
| MI_Chen_Face_Inst1 | 同样继承 MI_Chen_Face，仅将 BaseColor 改为 (0.369792,0.369792,0.369792,1) 并保存通用覆写，无有效独立纹理或着色改写。当前关卡与注册表未找到使用者。 |
| SP_Common_Skin | 母图及实例保存了 Subsurface Profile 数据，Burley 开启，MeanFreePathDistance 字段 0.1、WorldUnitScale 0.1。实际 Unlit 路径不执行该 Profile。 |
| MI_Hair_Shadow | M_Shadow 的 Translucent、Unlit 实例，绑定 SKM_Base 槽 10 M_hairshadow_common_03_001，独立于槽 1 和 SKM_Face 槽 6。 |

[资产与槽位回读](Evidence/Assets.json) · [包引用和 Profile 回读](Evidence/References.json) · [母图节点](Evidence/M_Common_Face.txt) · [父实例](Evidence/MI_Chen_Face.txt) · [子实例](Evidence/MI_Chen_Face_Inst.txt) · [备用子实例](Evidence/MI_Chen_Face_Inst1.txt)

## 纹理与通道

| 资源 | 实际用途 |
| --- | --- |
| T_Face、T_actor_chen_body_01_D | 1024² / 512²，sRGB、Wrap。实例链上的 T_Base_Color，节点按默认线性白图配置 Linear Color，实例纹理的 sRGB 标记单独保存。底色 RGB 用 u=saturate(UV0×Base_UV.rg+Base_UV.ba) 采样。前、背面采样 Alpha 的 min 另作为 AO 输入。 |
| T_actor_common_female_face_01_cm_M | 256²、BC7、线性，UV0 默认采样、资产寻址 Wrap。**R** 给 SeColor 局部调色；**G** 给固定 ShadowColor 混合；**B** 在根可达图中未消费；**A** 给描边式高光遮罩。各通道的可见形状和全图统计见证据。 |
| T_actor_common_female_face_01_SDF | 1024²、sRGB=True、Wrap。R/G/B 的源图是左右半脸不同的连续灰度，A 大多为白。注册表没有发现硬/软包引用，已审计根图不存在对应采样。**不能从像素形状确定 R/G 左右定义、阈值、是否为距离单位或是否反转。** |
| T_actor_common_female_face_01_ST | 128²、BC7、线性。R/B 可见眼窝和岛遮罩，G 为鼻口区域亮图。没有包引用和根消费，不能把 G 定义为当前鼻梁正常纹或光泽。 |
| T_actor_common_face_01_RD | 256×1、sRGB，源图渐变。当前根图没有 Ramp 读取，注册表无该纹理引用。 |
| T_actor_chen_face_01_D | 1024²，脸色备选源图。已审计的 Base Color 覆写是 T_Face 或 body D，此资产没有接到对应槽的材质链。 |
| T_Backface_Color | 保留在母图，默认引擎线性白纹理。bUse_TwoSide_Tex 默认关且未被覆写，所以它不提供背面颜色；其 A 仍通过 min 进入 AO。 |
| hair_s、hair_s00 | 256²，sRGB、Clamp。母图和实际实例的 MatCap；不是法线贴图。普通采样由像素导数决定 Mip，未指定采样层级。 |

这条链中没有 Normal Map 参数、Normal sampler、纹理法线解码、椭球梯度或用于投影光向的头部矩阵。现有法线来自网格与两条调整支路。 [UE 导出通道缩略图](Evidence/TextureChannels.jpg) · [源编码通道统计及哈希](Evidence/TextureChannels.json)

## 数学与材质函数

令 sat(x) 为限制到 [0,1]，Remap(x,s,o,w)=lerp(1,sat(x/s−o),w)。这里 Smooth 是比例除数，Offset 是归一化掩码偏移，Strengh 控制向重映射输出插值；0 会回到 1，**不能通用地以 strength=0 作为该色层的关闭**。MF_Color_Blend(C,K,a,m)=lerp(C,lerp(C×K,K,a),m)。因此中性颜色是白 RGB、A=0，A=0 选择乘色。下面 R/G/A 是 T_Face_M 的三个通道。

1. **底色。** 用变换后 UV 采样前面 D，乘 BaseColor.rgb。母图另外准备按 TwoSidedSign 切换前/背纹理的静态分支，当前不启用。MF_Tonemap 的 Film 反变换与原色按 TonemapInverse 混合；实际实例值 0。没有采到原生 SDF、静态光照图或预计算遮蔽缓存。
2. **局部色与 AO。** Remap(R,0.8,−0.224,1) 混 SeColor，实例为暖色乘色 (0.87,0.751055,0.666094,0)。AO 输入 a=min(Afront,Aback)。令 H 为下述高光遮罩，AO 混合权重为 1−Remap(a,AO_Smooth,AO_Offset,1−H)，AOColor=(0.515625,0.429687,0.429687,0.130435)。这是底色/Alpha 的局部塑形，未连引擎 AO 属性或 SSAO 缓冲。
3. **静态阴影色。** 之后用 Remap(G,1,0,1) 混 ShadowColor=(0.557292,0.516656,0.516656,0)。该图按 UV0 贴住几何；没有 L、阈值随角度移动、左右分支或镜像 UV。白 RGB、A=0 可以准确消融这一步。这里的“静态”指 UV 色遮罩，区别于 UE 静态光照 Lightmap。
4. **边缘高光。** H=Remap(A,0.5,0,1) × sat(100×UV0.u−50) × (1−Remap(dot(V,Ng),1,0,1))。V 朝相机，Ng 为 VertexNormalWS。取局部 UV 半区、顶点法线视向和打包遮罩限制高光。先把上一步 C 乘 MSRE.a=1.2，再用 HighLightColor=(2,2,2,0) 按 H 混；相当于按 H 向两倍亮度过渡，无粗糙度或灯半角向量。Nose/Lip 局部视觉轮廓可来自这些纹理/网格，没有以鼻、眼窝或嘴唇单独求光照项。
5. **MatCap。** 正交投影基 X=normalize(Vh×Zworld)、Y=normalize(Vh×X)，Vh 由相机位置与像素位置的 **XY 差** 投影到水平面后归一化。以单位顶点法线投影到 X/Y，乘 Matcap_Transform.rg=(3,3)，加 ba=(0.46,0.755264)。纹理采样 RGB × Matcap_Color.rgb=(0.161458,0.161458,0.161458) × Remap(1−VertexColor.r,Lip_Mask_Smooth,Lip_Mask_Offset,1)，加在高光之后。读取的是顶点色空间权重；它没有动态判断嘴唇几何部位。相机与点的 XY 向量接近零时无备用基底。
6. **输出和法线重定向。** Base Color 为步骤 3 后做 EyeAdaptationInverse，Emissive 为步骤 4 和 5 合成后再做 EyeAdaptationInverse，当前 Alpha 参数 1 用于抵消引擎曝光因子。MSRE.rgb=(0,1,1) 仍接金属度、高光系数和粗糙度。输出 Normal 通过 World→Tangent 变换 VertexNormalWS、V、SkyAtmosphereLightDirection（索引 0），用 FlattenNormal 将 V 和 L 分别以 0.502911、0.5 权重从 (0,0,1) 拉向输入，先用 BlendAngleCorrectedNormals 合并二者再叠到转入切线空间的顶点法线。属于视线/大气灯向量重定向支路。根 Emissive 中的 dot 使用 VertexNormalWS 独立节点；**有效 Unlit 没有把已接的 Normal 用于面部光照**。
7. **独立发影。** SM6 的 M_Shadow 采当前屏幕 SceneColor，RGB→HSV×BackHSV→RGB，再乘 Color.rgb 输出到 Emissive。Opacity 是 OpacityParam × (1−sat(SceneDepth/Depth)) × lerp(Remap(1−UV0.g,…),1,Texcoord_Strengh)。发影实例分别为 OpacityParam=0.528、Depth=3325.75、Texcoord_Strengh=1，所以当前 UV 渐变不起调制作用。硬件栅格覆盖与深度测试限定实际区域；没有以面为起点向灯追踪发束可见性。低 Feature Level 的 OpacityEm 回退在实例为 0。 [发影节点](Evidence/MI_Hair_Shadow.txt)

## 骨骼、灯光和判定

SKM_Base、SKM_Face 与 SKM_Outline 共同在 BP_Render_Show_C 实例。SKM_Face 和 SKM_Outline 读取 SKM_Base 的 Leader Pose，后者加载 160 帧 SKM_Qianyu_Anim。骨架有 Bip001_Neck → Bip001_Head，并含 jawJoint、唇、颊和眉眼关节，以及 Head_Bone01/02/03。贴图随骨骼形变后的网格移动，顶点法线也随网格变化。图里未发现以骨骼或 Socket 绑定的头部朝向参数，材质法线支路使用大气太阳方向。Map_Main 中 DirectionalLight_0 的 Atmosphere Sun Light=真、索引 0、强度 6、可移动。MPC_Render 保存 PointLight_Location 与 CharacterLoaction，但 Face 根图无 CollectionParameter；UE 对象回读确认 BP_Render_Show 和 BP_PointLight 的 Construction Script 各有一个 Collection 调用节点。Blueprint 引脚的连线和值未成功反射；材质无 CollectionParameter 的结论来自实际图的消费端，并结合关卡绑定。

| 检查项 | 结论 |
| --- | --- |
| SDF、Light Map、左右切换 | 有未连入的命名 SDF 资源，有 G 通道静态着色图。当前脸无方向查图、镜像切换或原生 Lightmap；不能用旋转光源来验证一个未接入的 SDF。 |
| 法线、代理几何 | 网格法线和相机/灯向的调整支路可达 Normal 输出。无正常绑定的法线纹理、球/椭球代理或骨骼矩阵投影。 |
| 阴影位置、边缘、局部结构 | 通过 UV 图案、Smooth/Offset 的重映射与颜色定边；固定通道表现鼻唇或脸缘形状。没有独立眼窝半影或物理鼻梁投影求解。 |
| 环境遮蔽、光泽、SSS | Alpha 派生 AO、视向 rim、MatCap 确实存在；看不到活动的油层 BRDF、皮肤透射或 Profile 散射。 |
| 染色 | D 底色、R 的 SeColor、G 的 ShadowColor、AOColor 独立调色。腮红可以画进现有输入，母图没有具名腮红渐变和方向。 |
| 发影、头部运动和表情 | 独立附加几何读取屏幕底色。头动和表情能改变网格法线和贴图位置；没有随表情重选 SDF、根据头部轴投影光向或重新求局部阴影的链。 |
