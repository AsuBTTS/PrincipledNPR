# EndfieldRender 眼睛材质实查

2026-12-06 在 UE 5.8.3（CL 58210709）重开本项目二进制资产。主要证据为 UE 导出的表达式属性、输入/输出连接、材质实例覆盖、纹理导入属性及资产注册表。本文的“参考材质”指本项目里的 EndfieldRender 文件。

**参考方案已经做了两次 POM（视差遮蔽映射）。它以独立的纹理采样位移让虹膜和高光看起来处在不同深度。** 这两次只取偏移后的 UV 用于着色。根节点使用 Unlit 与 Emissive，折射设置为 RM_None。参考高光随视角移动，来源是纹理和独立视差。眼部阴影是另一个半透明材质实例。

## M_Common_Eye 和 MI_Chen_Eye

M_Common_Eye 是 Opaque Surface、Unlit。根材质连接 SetMaterialAttributes_0，其中只有 Emissive Color 指向 Add_2。名为 BaseColor 的向量在自发光分支内调色。当前图没有连接原生 Eye 模型的 Iris Mask/Iris Distance，也没有输出 POM 的 Pixel Depth Offset、World Position 或 Shadow。Map_Main 的 SKM_Qianyu / SKM_Base 使用 SKM_Chen，槽 8 M_actor_chen_iris_01_002 绑定眼睛，槽 5 M_eyeshadow_common_01 绑定阴影。骨架有 Eye、Iris、Pupil 和多个 Highlight 相关关节，实际槽位的几何分工见后文。MI_Chen_Eye 继承该图并覆盖下列值，保存的实例记录没有静态开关覆写。

| 控制 | 母材质默认 | MI_Chen_Eye | 含义 |
| --- | --- | --- | --- |
| Base_UV | (1,1,0,0) | 继承 | RG 为 UV0 缩放，BA 为偏移；变换后截到 0–1 |
| Height Ratio_BaseColor | -5 | -1.714043 | 除以 100 送入虹膜 POM，实例实际值 -0.01714043 |
| Height Ratio_HighLight | -5 | 0.220753 | 除以 100 送入高光 POM，实例实际值 +0.00220753 |
| BaseColor / BaseColor_Power | (1,1,1) / 1 | (2,2,2) / 1 | 线性 RGB 乘数／RGB 幂指数 |
| TonemapInverse | 1 | 继承 | 原色与反 Film Tonemap 结果的 Lerp 权重，默认全用反变换 |
| HighLightColor | (1,1,1) | (0.614583,0.525232,0.407475) | T_Eye.R 高光色 |
| HighLightColorAdd | (0,0,0) | (1.5,1.5,1.5) | 第二次虹膜纹理采样的附加高光增益 |
| T_Base_Color | T_White_Linear | T_actor_chen_iris_01_D | 同名两个采样节点共用一份实例纹理 |
| EyeMask / HighlightColor | T_Eye / T_Eye | 仍为 T_Eye / T_Eye | 前者给两次 POM 提供高度，后者给高光提供 R |

高度参数是带符号的 UV 比例控制，两个实例值异号且绝对值相差约 7.76 倍。材质里的数值无法直接换算成厘米、角膜厚度或真实视差强度比，实际位移还受高度纹理、视点、切线基底与参考平面影响。保存的标量节点没有对应的有效正宽度滑条范围需要作为硬域解释。合成过程中用到 HDR 增益。

### 计算链

设 uv0 为变换并截断后的 UV。MaterialFunctionCall_1 以 T_Eye.G 做高度场，MaterialFunctionCall_2 以 T_Eye.B 做高度场，分别输出 u_i 与 u_h；两次各给 Min Steps=25、Max Steps=45，使用引擎 ParallaxOcclusionMapping 函数。Reference Plane 沿用 1，Use World Coordinates 与 Render Shadows 沿用关闭。PC 路径用视线和顶点法线的夹角调步数，以切线视线及高度比推进 UV。循环用 SampleGrad 读取指定通道，用视线在前后两步与高度的差做插值求交。令 r_k 为当前归一化射线高度、H_k 为读出的高度，首次 H_k>r_k 时，按 w=(H_k-r_k)/[(r_{k-1}-H_{k-1})+(H_k-r_k)] 向前一步回退 w 个 UV 步长。结果只接 Parallax UVs，因而变化发生在采样位置；材质本身没有推动网格、像素深度或硬件阴影。

令 I=T_Base_Color(u_i)，H=T_Base_Color(u_h)，M=T_Eye(u_h).R。节点接线对应下列过程。

    C0 = lerp(I.rgb, H.rgb, I.a) × BaseColor.rgb
    C1 = lerp(C0, FilmToneMapInverse(C0), TonemapInverse)
    C2 = RGB_Remapped(saturate(pow(C1, BaseColor_Power)))
    Emissive = C2 + M × HighLightColor.rgb
                  + H.rgb × H.a × HighLightColorAdd.rgb

基础混合用 I.a，附加高光用 H.a，属于不同位置的两次 alpha 读取。MF_Tonemap 将输入通过恒为 1 的乘数再送给 UE FilmToneMapInverse。UE 5.8.3 的 TonemapCommon.ush 里，这个函数先将输入截到 0–1 并变换到 ACEScg 的 AP1 色域，对暗部和亮部分别用幂函数拟合、在中间段平滑混合，再转换回工作色域。MF_RGB_Remapped 将三个颜色通道分别用作曲线采样时间，从 CL_Render 的 CB_RGB_Remapped 曲线行读对应颜色通道，再拼回 RGB。对 CB_RGB_Remapped 原曲线读取 0、0.1、0.25、0.5、0.75、0.9、1 七点，各 RGB 输出与输入相等，曲线槽提供可替换的颜色重映射。Saturate 位于曲线之前，最后高光相加之后没有最终 0–1 钳位。母材质里有一个未接入终点的 T_EyeBaseColor 节点；不能据此多算一次眼白采样。

### 纹理与 MatCap

- T_Eye 为 512×512、BC7、sRGB 关闭、XY Wrap，按纹理组生成 Mip。R 是直取的高光遮罩，G 为虹膜视差高度，B 为高光视差高度。POM 用纹理对象和梯度采样，R 遮罩另按 u_h 采样。查看 UE 导出的源图，G 是中心低、边界高的环形渐变；B 是反向的局部椭圆亮区并另有角落图案；R 主要集中在下侧的弧面和小点。8 位源文件的中心像素 (256,256) 的 RGB 为 (0,0,120)。
- T_actor_chen_iris_01_D 为 512×512、BC7、sRGB 开启、XY Wrap，按纹理组生成 Mip。两处母材质采样器声明为 Linear Color，母材质默认纹理确为线性白。实例纹理 sRGB 导入与母材质采样器标签存在差异，不能仅凭标签断言 GPU 对实例纹理关闭 sRGB 解码。纹理 RGB 已画入瞳孔与虹膜主色，角落也有独立亮点；A 主要覆盖图集角落的亮斑区域，主虹膜中心为 0。这也解释了高光层可以复用同一张贴图。
- spa-eye、spa-eye2、spa-eye_hi 均为 288×297、sRGB 开启、Editor Icon 压缩、无 Mip。资产注册表未返回这三个包的硬/软引用者，眼睛母材质、实例与递归材质函数也没有给它们采样位置。一个真实 MatCap 通常从视空间法线取 XY 转为纹理坐标，本图的高光 UV 则来自 POM。邻近的 MatCap 文件可用于另行试验。

## 网格怎样参与分层

我们把 SKM_Chen 的 LOD0 从 UE 导出到临时 FBX，在 Blender 5.2 中按材质分组、按位置焊接 UV 接缝后统计连通片与边界。每只眼在槽 8 有一个 120 三角形的开放主虹膜片（24 条边界边）和 3 个独立开放小片（8、8、12 三角形）。主片 UV 接近整张图；三个小片 UV 分别落在纹理的三个角落亮斑区域。两眼都由各自 Iris 骨全权重驱动。槽 5 的眼影另有左右各一个 16 三角形的独立片，权重分给眼缘及 Irissd 关节。

这意味着参考角色同时用了 **实际的独立亮斑小片、材质中的双 POM 和独立眼影覆盖片**。把两个 POM 高度归零时，亮斑网格仍保有自己的位置和 UV，画面仍可能出现不同于主虹膜的投影变化。图中红色瞳孔细节来自主虹膜贴图；本次眼睛槽的连通片和不透明材质里没有发现独立透光角膜壳。FBX 和原始纹理导出仅用于本机检查，证据保存了片数、边界、UV 范围与骨权重。[网格读回](Evidence/MeshTopology.json)

## MI_Eye_Shadow 和 M_Shadow

MI_Eye_Shadow 继承 M_Shadow。父材质是 Unlit Translucent Surface，根只连接 Emissive 与 Opacity。该图在覆盖几何上画一层带颜色的半透明暗化。

桌面分支用相同屏幕位置读取 SceneColor 与 SceneDepth。颜色链为 HSVToRGB(RGBToHSV(SceneColor) × BackHSV) × Color。默认 BackHSV=(1,1,1)，实例 Color=(0.151042,0.151042,0.151042)。普通半透明混合下，这条链近似把原场景颜色乘暗后再按 Alpha 混入。它受覆盖几何、场景色读取阶段和半透明排序影响。

    mask = MF_MaskRemapped(1-UV0.g, Smooth, Offset)
    coverage = lerp(mask, 1, Texcoord_Strengh)
    depthGate = 1 - saturate(SceneDepth / Depth)
    contactGate = saturate((SceneTexture.SceneDepth - PixelDepth) / OpacityWidth + Strengh)
    Alpha = coverage × Opacity × depthGate × contactGate

MF_MaskRemapped 的中间项为 saturate(Mask_Input / Smooth - Offset)，由函数默认 Strengh 与 1 混合。实例 Smooth=0.816、Offset=-0.554745、Opacity=0.752、Texcoord_Strengh=0，父材质 Depth=1000、OpacityWidth=0.1、Strengh=0，深度值随 UE 场景单位变化。对 1-UV0.g=0 的位置，中间遮罩约 0.555；当 1-UV0.g≥0.363 时饱和为 1。Feature Level Switch 的两个低级分支改用 coverage × OpacityEm（实例 0.584）并用常量替代 SceneColor HSV 输入。材质没有把任何光源的方向传给这条链，深度门控也不提供虹膜内部的实际遮挡。这条独立阴影方案可参考于眼睑贴合的色彩控制。

## 可吸收的设计

- 保留分开的虹膜 UV、外层高光与眼皮暗化控制。从同一个眼局部空间推导这些输入后，可复用控制思想；参考实例的带符号 POM 参数留在各自的参考资产。
- 把内层视差强度定义成可解释的深度比。默认让角膜高光定位于外层法线，眼皮边界也保留外层或几何坐标。需要绘制风格贴花时可另外提供基于纹理的亮斑偏移。
- 需要真实灯光响应、独立角膜厚度、折射放大、网格遮挡或可调瞳孔时，应显式增加相应的材质后端或资产契约。始终先用测试图案验证可控深度，再用角色检查天然几何及美术贴图的组合。
- 逆 Film Tonemap 依赖当前显示链，默认 NPR Eye 以线性输入、明确的主受光路径和可选风格高光做迁移。UE 的 POM 属于已存在的材质函数，无需为复刻思路新增渲染 Pass。

[资产哈希、槽位与实例参数](Evidence/AssetReadback.json) · [M_Common_Eye 连线](Evidence/M_Common_Eye-chain.txt) · [M_Shadow 连线](Evidence/M_Shadow-chain.txt) · [Eye 扩展设计](EyeDepth.md) · [GPU 实验与证据](Validation.md)
