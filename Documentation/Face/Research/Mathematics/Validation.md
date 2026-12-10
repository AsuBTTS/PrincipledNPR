# GPU 实验及验证边界

2026-12-09，Windows 上用 Intel RaptorLake-S Mobile Graphics Controller 的 OpenGL 3.3，驱动 32.0.101.7088。CPU 只负责资产读取、欧氏距离变换、案例调度和图像测量。GPU 以 768² 正交深度和 192² UV 渲染烘焙输入，以 320² RGBA32F 渲染最终计算及诊断通道。原图保存为同尺寸 PNG，RGB 应用显示 Gamma 2.2。联系表由这些类型的实际读回缩放排版。

几何取已归档指纹匹配的 UE 5.8.3 陈千语 SKM_Chen LOD0 FBX。Blender 从实际 **槽 6、2,800 三角面、UV0 和每角法线** 提取数据。实验套件保留实际原脸，并以宽度 0.79 制造窄脸，同时采原网格下颌和下唇骨骼权重，移动 489 个顶点，最大约 8.99 mm。它们是同拓扑受控变体。单独采样头部表面，没有眼睛、睫毛、眉、头发或角色最终材质合成。本阶段独立渲染没有打开 UE 编辑器。 [几何与坐标](Evidence/ChenMesh.json) · [设备、附件与数据指纹](Evidence/Environment.json)

![陈千语 LOD0 独立 GPU 五项权重扫测](Evidence/WeightSweeps.jpg)

## 五项独立效果、连续权重和组合

这里的 MAE 为同时被覆盖的像素上的线性 RGB 绝对差均值，未用显示 Gamma。每个功能独立扫 0、0.25、0.5、0.75、1，同时在其他功能均 0.55 时再扫一次，共 50 个采样点。测了 32 种开关，所有配置等价于“全开但无相应资源”的对应有效位屏蔽。零权重与禁用比较最大差为 0，独立满权重与同算法默认完整开关一致。用独立 CPU 重算同一像素的三项凸组合，与 GPU 明暗最大差 1.19e−7。底图缺失时保持常量色，仍可观察局部遮罩；缺底图和遮罩时与 Texture 关闭一致。

| 功能 | 单开 0→1 MAE | 其他功能 0.55 时 MAE |
| --- | ---: | ---: |
| Texture | 0.09085 | 0.07922 |
| Normal | 0.04728 | 0.03149 |
| Single | 0.01341 | 0.00774 |
| Multi | 0.00778 | 0.01570 |
| Skin | 0.04214 | 0.04852 |

Single 保持 1 时，Multi 从 0 到 1 的四个相邻差依次约 0.00395、0.00481、0.00566、0.00652。亮区在同锁定灯向移动，原型按共同明暗覆盖插值。各级差非零和连续函数推导共同支持这条路径；几张离散截图不代表完整运动下没有锐边闪烁。六个备选名称已用同一 Shader 和组合矩阵渲染。 [六种组合](Evidence/SixPresets.jpg) · [阴影融合](Evidence/SDFTransition.jpg) · [权重数据](Evidence/Weights.csv) · [完整报告](Evidence/GPUResults.json)

## 几何、方向、精度与散射

- **坐标与反射隔离。** 让头、灯和相机共同做 33° yaw、18° pitch、11° roll，覆盖像素差 0，线性 RGB MAE 约 2.15e−8。只改镜头或头部时形体与光泽可见变化。以修正法线权重开启、镜面修正权重为 0，镜面法线读回差为 0。切换 Normal 不改 Albedo。
- **角形状。** UV 有效采样约 24,747 texel。两个水平侧约 25% 和 26% 的原始 texel 出现暗后回亮，证实一张角阈值图不足以恢复完整的几何投影。中性脸四个留出角 (−62°,23°)、(62°,−30°)、(25°,78°)、(175°,10°) 的亮区 IoU 约 0.933、0.925、0.879、0.394。最后一种背向图剩下的亮区小，绝对亮区比例从重烘的 9.0% 降至估计的 3.8%，适合为后方边缘补钥帧或保留有意的暗面回退。
- **左右、垂直与表情。** Single 前向 −1°/+1° 的 RGB MAE 0.00476。该差含直接法线角度变化。替换独立左右为镜像时固定角度 MAE 0.00817。Multi 在 ±180° 邻侧约 7.8e−6；正极点不同 yaw 的差为 0。宽度变体和下颌变体分别烘焙，留出角数据同表可查。下颌同一角匹配 Atlas 改画面的 MAE 仅约 0.00016，在此取景不把它解释为肉眼可辨的改进。完整表情、不同拓扑角色和量产发影仍待验。
- **距离编码。** 固定机位、同灯的 T 通道相较 R32F，R16F MAE 为 0.0000102，R8 UNORM 为 0.000419；门限 0.5 两边不一致占可见像素约 0.006% 和 0.037%。半尺寸平均 Mip 约 0.191%，按该低分级零面重建约 1.89%。这个试验的重建方法对该样本偏差更大，不应当作通用 Mip 规则。尚未验证 BC 压缩、UV 孤岛加边和运动跨 Mip。
- **SSS 与阴影共存。** 同一 SDF 画面开启轻量 Skin，线性 RGB MAE 约 0.02567，而基础明暗各分支与镜面读回差均为 0。散射距为 0 时全图差低于 6e−8；外部可见性为 0 时被覆盖像素直接漫反射为 0。解析 GPU 栅格另外测了 Wrap 的角积分 0.5，以及单位法线最大误差 1.19e−7。 [散射对照](Evidence/SkinResponse.jpg) · [解析 GPU 数据](Evidence/AnalyticChecks.json)

![实网格头部方向、法线代理和受控变形](Evidence/DirectionsAndShapes.jpg)

原始 PNG 示例 [Hybrid](Evidence/Captures/Chen_Hybrid.png) · [Multi-SDF](Evidence/Captures/Chen_MultiSDF.png) · [头部旋转](Evidence/Captures/Chen_HeadRotation.png) · [下颌变形](Evidence/Captures/Chen_JawPose.png) · [SSS 开](Evidence/Captures/Chen_SDF_WithSkin.png) / [SSS 关](Evidence/Captures/Chen_SDF_WithoutSkin.png)

## 计算成本

GPU timer query 每组 28 次 draw + clear，取 5 组的中位数并按 draw 折算。存档批次基线约 0.44 ms，纹理与 SkinLit 约 0.49、0.50 ms，单 SDF 约 0.50 ms，Multi 约 0.56 ms，Hybrid 与全开约 0.71、0.73 ms。另一次独立运行的 Multi 约 0.54 ms，说明这类桌面测量存在明显运行间漂移。时序含固定绘图成本，测量时 Multi 使用第二姿态读取，原型所有功能共用一份可动态分支的 Shader。差值包含纹理、分支、覆盖面积及驱动调度。原生 UE 各后端的帧耗不可从这个计时外推。 [计时样本与运行设置](Evidence/GPUResults.json)

## 复跑

在项目根目录使用 Python 3.11，安装 numpy、scipy、moderngl、Pillow。真实 GPU 的 OpenGL 3.3 上下文必需，脚本拒绝已知软件渲染器。原始 T_Face 与 cm_M 可复用 [Face 资产审计](../audit_assets.py) 导出到 Saved/FaceResearch/Source。可用存档的陈千语面部几何数值直接复跑，或用 Blender 后台从 UE 导出的同一 LOD0 FBX 读取。

~~~powershell
$e = 'Documentation/Face/Research/Mathematics/Evidence'
$input = 'Saved/FaceResearch/Source'
$run = 'Saved/FaceMath/Review'
# 可选：同一 LOD0 FBX 的几何复提取
& 'E:/Blender 5.2/blender.exe' --background --factory-startup --python "$e/extract_chen.py" -- (Resolve-Path 'Saved/HairResearch/Source/SKM_Chen.fbx').Path (Resolve-Path 'Saved/FaceMath').Path
python -B "$e/run_gpu.py" "$e/ChenMesh.npz" "$input/T_Face.png" "$input/T_actor_common_female_face_01_cm_M.png" "$run"
python -B "$e/analytic_checks.py" "$run/AnalyticChecks.json"
~~~

[UE FBX 导出复现入口](../../../Hair/Research/capture_reference.py) · [GPU 脚本](Evidence/run_gpu.py) · [手绘遮罩转换脚本](Evidence/convert_painted.py) · [CPU 转换测试](Evidence/PaintedConversionCheck.json)

工程接入、完整高低端后端兼容、硬件发影、UE 原生 Profile / Substrate 散射及真实跨角色验证仍待完成。当前结果不授予生产状态。
