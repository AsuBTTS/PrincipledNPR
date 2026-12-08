# EndfieldRender 实际材质与节点

2026-12-08 用 UE 5.8.3 打开保存的资产，由项目已有的反射审计读取材质、层、函数、参数、图输入及输出索引。这里的“参考”指项目中的 EndfieldRender 资产。

## 材质与绑定

| 资产 | 保存的实现与关卡绑定 |
| --- | --- |
| M_Common_Hair | Surface、Opaque、Unlit 母图。根端 MaterialAttributeLayers_0 接收 SetMaterialAttributes_0，其输入是 Base Color、Metallic、Specular、Roughness、Emissive、Normal、WPO。无 Hair BSDF、Anisotropy 或 Tangent 属性连接。 |
| MI_Chen_Hair | 以母图作父项，显式覆写为 Unlit、Masked、单面，继承 0.001 遮罩裁切值，层栈 ML_None → ML_VertexMask。Map_Main 的 SKM_Qianyu / SKM_Base 槽 9 M_actor_chen_hair_01_001。 |
| MI_Chen_Hair_Inst | 继承前者的纹理、全局参数和有效着色模型。Masked，层栈改为 ML_None → ML_Mask。关卡另一个陈千语 SkeletalMeshActor_4 / SkeletalMeshComponent0 槽 9。在 GPU 隔离比较中，临时将它用到同一 SKM_Base 槽，消除姿态和位置差异。 |
| MI_Hair_Shadow | 父项 M_Shadow，Surface、Translucent、Unlit。SKM_Base 槽 10 M_hairshadow_common_03_001 与头发主槽 9 各有独立几何。 |

[资产回读](Evidence/Assets.json) · [实例有效属性枚举](Evidence/UEExtra/Captures.json) · [母图](Evidence/M_Common_Hair.txt) · [实例](Evidence/MI_Chen_Hair.txt) · [子实例](Evidence/MI_Chen_Hair_Inst.txt) · [层图](Evidence/Layers.txt) · [阴影图](Evidence/MI_Hair_Shadow.txt)

## 采样与通道

D 和 MatCap 纹理的 sRGB 为 True，Alpha 不做 sRGB 转换。D 所在采样节点以默认线性白纹理配置 Linear Color，实例纹理的 sRGB 标记与节点的 sampler type 分开保存；导入新材质时需核对两者是否一致。HN、P、ST 和发际线用线性数据。普通采样由导数选 Mip，寻址来自纹理资产。PNG 统计是导入时的源编码，GPU 的 BC7、Mip 与 sRGB 解码会改变数值。

| 资源 | 样式与实际消费 |
| --- | --- |
| T_actor_chen_hair_01_D | 2048²、BC7、Wrap。覆盖 T_Base_Color，采 UV0，RGB 进底色。A 接 BaseOpacity 重映射，但该中继在母图输出与实例层没有下游。 |
| T_actor_chen_hair_01_HN | 2048²、BC7、Wrap。覆盖 T_Normal_HN，UV0，Linear Color sampler。图将 (B,-A) 和 (R,-G) 分别作为底色和高光法线的 XY，再用 DeriveNormalZ 补正 Z。没有显式 2x−1。源图均值约 128/255，迁移时需明确是否保留这套非居中编码。 |
| T_actor_chen_hair_01_P | 2048²、BC7、Wrap，UV0。R 取反作 Font_Mask 门控两种光泽；G 经 HighLight_Smooth/Offset，再各自取幂；B 重映射为 AO_Mask，影响底色与位置光；A 重映射为 Spe_Mask，乘入两种光泽。 |
| T_actor_chen_hair_01_ST | 512²、BC7、Wrap。源图灰度范围 0–255，均值 208.56，58.60% 为 255。母图和两个实例均未把它接到 ShiftTex。 |
| T_actor_common_hairst_01_ST | 512×256、Clamp。实际 ShiftTex，在 UV0 × KK_Shift_UV 采样，仅用 R。源 R 范围 68–192、均值 126.32。 |
| HairG / hair_s | 256²。MatCap 实例用前者（Wrap、sRGB），母图默认后者（Clamp、sRGB）。同名 Matcap_Color 另有独立向量参数。目录中其他候选纹理在这条链上没有绑定证据。 |
| CB_KK_Spe_Ramp / CL_Render | 曲线与 256×2 HDR 线性图集。Clamp、双线性、无 Mip。曲线 0 为黑，0.5 约为 (0.051,0.049,0.058)，1.0 约为 (0.223,0.271,0.510)，窄峰顶端偏蓝。 |
| T_actor_common_hairline_03_M | 512²、线性 BC7。R 采自 UV0 × HairLine_UV.rg + HairLine_UV.ba，旁支 Saturate 未接回采样。用于发际线局部染色。 |

[真实源图通道缩略图](Evidence/TextureChannels.jpg) · [通道统计与源导出哈希](Evidence/TextureChannels.json)

## 节点公式

设 sat 为钳制到 [0,1]。MF_MaskRemapped 对应 R(x,s,o,w)=lerp(1,sat(x/s−o),w)，下文省略的 w 为 1。Smooth 是除数，0 会遇到除零。颜色函数 MF_Color_Blend(C,K,a,m)=lerp(C,lerp(C×K,K,a),m)。颜色 A 为 0 时取乘色端，RGB 同时为白才能使该分支中性。

- **底色与法线。** D 乘 lerp(ShadowColor,BaseColor,R(dot(L,n_mix),Lam_Smooth,Lam_Offset))。MF_Tonemap 的反 Film 曲线由 TonemapInverse 混入，再做 sat(pow(color,BaseColor_Power))。实例的反变换权重 0，幂 1.5。AO 将结果在乘 AO_Color 与原色之间插值。Normal 用 BlendAngleCorrectedNormals 合并 HN 底法线与已经转到切线空间的视向、大气灯向量。三路先用 FlattenNormal 混到 (0,0,1)，平坦度是 1−strength；实例分别为 0.3、1、0 的 strength。Lam 支路的 Transform_1 保存为 World→Tangent，却吃了 HN 切线重建结果，再和 PixelNormalWS 插值（权重 0.403458）。迁移时需要把两项统一到同一空间。
- **MatCap。** V=normalize(CameraPositionWS−WorldPosition)，X=normalize(V×Zworld)，Y=normalize(V×X)。用 MatcaoNormalMode 在顶点法线与转世界后的 HN 高光法线间插值并归一化为 Nmc。UV=(X·Nmc,Y·Nmc)×MatcapTransorm.rg+MatcapTransorm.ba。实例选顶点法线，缩放和偏移均为 0.5。HairG 的 RGB 乘 0.03、(1−P.r)、Spe 重映射和高光重映射的 3.4876 次幂，随后加到底色。垂直俯视时 V×Zworld 退化，图无备用基底。
- **各向异性高光。** 用视角 rim 将 HN 的高光法线与转入切线空间的顶点法线混为 n。T0=KK_Dirction×n，Tws=TS→WS(T0+n×ShiftTex.r×R(V·Ng,Shift_RimSmooth,Shift_RimOffset))。主点积使用未单独单位化的 Tws。H′=normalize(V+KK_Spe_Camera_Offset+KK_Spe_Direction×L)，L 来自 SkyAtmosphereLightDirection。令 s=dot(Tws,H′)，峰值项是 sat(pow(sqrt(1−s²),KK_Spe_power))。这是单峰 Kajiya–Kay 型正弦幂近似，开方前图中没有显式保护。另取 Tlim=TS→WS(T0+n×KK_Spe_Upper_Limit)，以 smoothstep(0.01,0.05,Tlim·V) 截带，再乘 P 遮罩、视角强度遮罩，送进 Ramp，最终 RampRGB×KK_Strengh 加到颜色。实例指数 300.125519，强度 0.416，相机偏移 (0,0,0.512)，KK_Spe_Direction=0，默认峰依靠视向。KK_Spe_Normal_Mode 的参数节点没有接进该链。
- **最终合成。** Base Color 依次经过 D 与 AO、加 MatCap、混入发际线 tint、加 KK/Ramp、混合 rim 阴影与 rim 高光。两者的实例 A 都是 0，rim 阴影 RGB 约 0.865，仍可乘暗。Emissive 为这一路径乘 MSRE.a=5，再加 PL_Color × R(SphereMask(Pworld,MPC_Render.PointLight_Location,r,h)×AO_Mask,…)，位置光半径 59.21 cm。MSRE.rgb 接 Metallic、Specular、Roughness，其实例值 (0,1,1)。WPO=(CameraPosition−WorldPosition)×Offset，全局实例 Offset=0。
- **两种刘海裁切。** ML_None 传入属性。ML_VertexMask 仅覆写 Opacity Mask，为 DitherTemporalAA(R(VertexColor.b,1.075448,0.260486),2.839498)。层里的深度差支路没接出。子实例 ML_Mask 输入改为 R(WorldPosition.z/100,1,0.615168)，Random=0.923620，抖动输出减 0.472。它受世界高度影响。覆盖变化能让后方眼眉露出，图中没有从眼眉读取信息，实际效果取决于网格遮挡、顶点色、世界高度及 AA。
- **独立发影。** SM6 的 Emissive 以 ScreenPosition 读 SceneColor，转 HSV，逐通道乘 BackHSV 再转 RGB，最后乘 Color.rgb。Opacity=OpacityParam×(1−sat(SceneDepth/Depth))×lerp(R(1−UV0.g,Smooth,Offset),1,Texcoord_Strengh)。当前实例 Texcoord_Strengh=1，OpacityParam=0.528，Depth=3325.750732。独立网格与深度测试限定覆盖。旁边的 SceneDepth−PixelDepth 宽度支路未接到 SM6 输出；低 Feature Level 走 OpacityEm，当前实例为 0。

## 技术判定

| 重点 | 判定 |
| --- | --- |
| 各向异性 / Kajiya–Kay / Marschner | 资产图实现一条方向性正弦幂峰，可视作风格化 Kajiya–Kay 近似。没有 R/TT/TRT 纤维散射链。 |
| 多层高光 | MatCap、单峰与边缘调色叠加。只有一条独立 KK 叶瓣。 |
| 方向场与法线 | 使用打包高光法线和统一切线空间参考轴，ST 提供标量偏移。无独立二维发流向量采样。 |
| MatCap | 视角相关，实际使用 HairG 及顶点法线。 |
| 渐变与染色 | D 绘制、AO、发际线局部 tint。无显式沿发丝的根梢坐标、双端颜色或颜色 Ramp。 |
| 透射和背光散射 | 太阳和位置光会参与着色，图无入射纤维方向配合厚度/吸收的透射。 |
| 独立发影与眼眉透显 | 发影是独立半透明槽；刘海覆盖是 Masked + dither。具体可见差异见 GPU 消融。 |
| 发束遮蔽 | 几何叠放、D 色差、P.B 遮蔽和光泽门控共同塑形。无独立的逐发束遮蔽求解。 |
