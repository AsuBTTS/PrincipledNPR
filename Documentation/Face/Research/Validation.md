# 实际 GPU 与扩展探针验证

## EndfieldRender 实际资产

2026-12-08，在 Windows、UE 5.8.3（58210709）、D3D12 SM6、GeForce RTX 4060 Laptop GPU（621.47）加载 Map_Main。使用关卡 SKM_Qianyu 的 LOD0，覆盖其真实的两个脸相关材质槽及独立发影槽。SceneCapture2D 导出 640×640 Final Color LDR，固定手动曝光、水平 FOV 29°、机位距目标 66 cm，关闭 TemporalAA、Bloom、MotionBlur。主批次是离屏编辑器，骨骼变体另用 SIE Play World，以实际关节读回判断姿态是否生效。资产和关卡不保存，截图与数据只写入 Saved/FaceResearch，归档后的图片保持原文件字节。

![UE 原场景面部机位、灯向、法线与遮罩消融联系表](Evidence/UE/Overview.jpg)

[原始捕获清单、机位与哈希](Evidence/UE/Captures.json) · [逐项像素差](Evidence/UE/Deltas.csv) · [显卡日志与源码指纹](Evidence/Environment.json)

我们以固定矩形量化显示结果。中央皮肤窗口 x∈[253,389)、y∈[318,404)，上脸窗口 x∈[210,432)、y∈[225,316)。后者包括眼、眉和刘海，不能把其变化全部归因于皮肤。MAE 是逐通道平均 8 位 RGB 绝对差，另报至少一通道差值 ≥4 的像素比例。原样复拍中央皮肤 MAE 0.48，显著变化像素约 0.07%。固定机位的消融可对比贡献，跨视角的差值会混入投影和遮挡。

| 实验 | 实际结果 |
| --- | --- |
| 相机向左右各移 40°、上移 24° | 鼻翼、颊缘、刘海和局部边光覆盖明显不同；中心 MAE 7.16、7.53、11.86。不能把这组数直接解读为灯光变化。 |
| 水平太阳扫角 | 正前 −90° 为基准，采 ±2°、±15°、±45°、±90°，另采背面。正前左/右 2° 直接比较中央 MAE 0.48，约 0.06% ≥4。宽角时中央仍接近复拍量，上脸随头发与眼部变化，背灯上脸 MAE 7.15。脸中央未观察到光驱动的静态 G 遮罩边界移动或左右切换。 |
| 顶灯与下灯 | 顶灯 pitch −89°、下灯 +65°，相对正前 −25° 中央 MAE 0.52、0.49，顶灯上脸 MAE 5.90。当前面中央的稳定来自自发光和静态遮罩；结果不能作为动态 SDF 极点稳定的证据。 |
| 关闭 CameraNormal/LightNormal | 中央 MAE 0.00006，上脸 0.00031，符合调整只写 Unlit 的 Normal。两个值归零没有去掉网格表面法线，视向 rim 和 MatCap 仍使用原有法线。 |
| 固定贴图消融 | T_Face_M 四通道填 0，中央 MAE 3.92，约 66% 像素有至少 4 码值变化，同时改变 R/G/A 三个输入。把 ShadowColor 单独设为白 RGB、A=0 时中央变化接近复拍。正机位看见的皮肤大部分不在 G 的强遮罩区，G 的染色链由节点而非这张图证明。 |
| 局部色、底图、AO | SeColor 中性化中央 MAE 7.60，底色换为线性常量后为 21.54。后者包含亮度变化，不能当作细纹独立贡献。AOColor 白乘色的差异大多在局部，中央 ≥4 像素 1.98%。 |
| Rim、MatCap 与自发光 | Rim 中性化中央 MAE 1.34，约 5.29% 像素差 ≥4。MatCap 清零的中央 MAE 0.54，本机位作用弱。MSRE.a/MatCap 归零并中和 rim 后中央 MAE 138.33，脸主体近黑。 |
| 真实场景光与原生几何对照 | 关闭引擎 DirectLighting，脸中央 MAE 0.49、上脸 1.98，服装明显暗。把两个脸槽临时换成引擎 DefaultMaterial，能看到几何阴影和鼻梁结构，转侧灯时中央 MAE 46.54。更换材质同时改变贴图与粗糙响应，所以仅用来确认同一几何和灯的方向贡献。 |
| 独立发影 vs 硬件投影 | 关闭槽 10 的 Opacity 与 OpacityEm，上脸 MAE 3.06，约 7.89% ≥4。关闭三组件的硬件 CastShadow 上脸 MAE 0.52，接近复拍。此结果证明当前上脸可见发影主要是附加网格合成；没有据此排除该角色的头发在其他 Lit 接收者上投影。 |

### 头部和表情

姿态批次只将有实际骨骼读回的捕获认定为验证。关卡原动画和我们施加的骨骼变形分别标识。SIE 所用 World 会运行场景逻辑，角度与表情定量对在同一 SIE 批次比较，不和编辑器批次混算。

![UE SIE 骨骼扫测，保留同机位灯光对照和原动画三个取样时刻](Evidence/UEPose/Overview.jpg)

| 骨骼对照 | 实际读回与可见结果 |
| --- | --- |
| 固定灯、相机，头部单独左右转 | Bip001_Head 的世界 yaw 从 96.522° 到 128.521°、64.521°，颈部和身体原定位保留。UV 描色随脸转，鼻尖、上脸和刘海遮挡改变。恒定矩形中的脸位移很大，中央 MAE 约 26.31、26.37，不作为阴影面积指标。 |
| 头左转后固定姿态，再改变灯向 | 顺头 yaw 旋转灯 32° 的中央 MAE 1.50，从正前灯转为侧灯的中央 MAE 3.50；上脸分别为 1.86、8.29。头发、视向遮挡和相邻槽都在窗口内；实际皮肤图无头轴光投影，画面差不能当作 SDF 随动。 |
| 受控下颌位移 | jawJoint 的世界 Z 从 145.665 cm 到 144.265 cm。lipMdnJoint 的读回 Z 没有同幅移动，画面下唇/颏局部变化小，中央 MAE 0.80（正灯）和 0.81（侧灯的同灯对照），这不是完整开口表情。 |
| 原表情动画 | 取 0.8、1.6、3.2 秒。眉部关节 browLf02Joint 的 Z 比基准提高约 0.11、0.50、0.90 cm，眼缘及头发投影覆盖随姿态变化，贴图保持附着。眉部专项复制轨的读回未确认变化，所以仅把原动画帧用于眉眼观察；仍需有标准闭眼、开口、笑与皱眉的独立测试资产。 |

[14 张 SIE 原始导出、骨骼/灯光读回](Evidence/UEPose/Captures.json) · [姿态像素测量](Evidence/UEPose/Deltas.csv)

## 扩展模型 GPU 探针

在 Intel RaptorLake-S Mobile Graphics Controller 的 OpenGL 3.3 上执行独立像素着色，驱动 32.0.101.7088。输入是三个程序化高度场（中性、宽脸、开口），在 160² 的 UV 域按 7 个 yaw × 3 个 pitch 生成有符号距离图。着色用静态纹理式遮罩、代理法线、单俯仰 SDF、角度网格 Multi-SDF 或 Hybrid。图像来自实际 GPU，几何与贴图均为程序样本。它没有加载同一 UE 资产，也没有运行 lilToon、原生 UE SSS 或真实 SDF 烘焙工具链。

![GPU 程序化脸型、方向图和左右接缝对照](Evidence/FaceGPUProbe.png)

- **水平连续性。** 在故意没对齐的左右端点上，−1° 到 +1° 硬切换的全图 MAE 为 17.43，窄带跨混降到 3.34，四帧连续采样约 0.046。全周按 2° 采样时连续 Multi-SDF 的最大相邻 MAE 7.39，侧边几何遮挡变化仍可很快，不能以平均差单独证明时间稳定。
- **抬灯对照。** 以同一程序高度场在未参与训练的灯角重新烘焙二值真值，IoU=预测亮区与参考亮区交集面积 ÷ 并集。中性脸 (49°,41°) 的单俯仰/Multi-SDF IoU 为 0.842/0.950，(−63°,−26°) 是 0.728/0.787。中性脸 (22°,21°) 的单俯仰略好于 Multi-SDF（0.982 对 0.977），提升不是全角域保证。
- **头部随动和极端角。** 灯 54°、头 32° 与灯 22°、头 0° 的局部结果 RGB MAE 为 0。到 pitch=90°，把 yaw 从 −45° 改为 +45° 仍是 MAE 0。注意俯仰 80° 的非极点例子 Multi-SDF IoU 只有 0.475，代理法线约 0.848，表明角度格需要更多近极采样或更早的代理回退。空并集按记录脚本记 0，只作为无有效 IoU 的边界，不参加质量结论。
- **表情与跨脸型。** 开口形状采中性贴图时 Multi-SDF IoU 为 0.923，使用开口匹配图为 0.988。宽脸也在留出角度单独计算了 IoU。这支持对每种 UV/几何和表情保留可重烘的资源合同，尚不能代表真实角色口腔、骨骼之外的变形或多个美术风格都已验收。

[着色器运行设备、输入角度和数值结果](Evidence/FaceGPUProbe.json) · [21 个方向的中性距离图](Evidence/GeneratedNeutralAtlas.png) · [三组距离场源数据](Evidence/FaceSDFAtlas.npz)

## 复跑

在项目根目录，把 UE 路径改成本机版本。审计需要已编译的项目 NPREditor。两个 UE 进程分别写 Saved/FaceResearch/UE 和 UEPose。GPU 探针需要 Python 3.11、numpy、scipy、moderngl、Pillow，以及可用 OpenGL 3.3 GPU。源纹理导出只在 Saved 内保留，PNG 通道缩略图和哈希存档。路径中的引擎与插件版本由运行数据记录。

~~~powershell
$ue = 'E:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe'
$cmd = Join-Path (Split-Path $ue) 'UnrealEditor-Cmd.exe'
$project = (Resolve-Path PrincipledNPR.uproject).Path
$research = (Resolve-Path Documentation/Face/Research).Path
& $cmd $project -run=pythonscript "-script=$research/audit_assets.py" -nullrhi -unattended -NoSound -NoSourceControl
& $cmd $project -run=pythonscript "-script=$research/audit_references.py" -nullrhi -unattended -NoSound -NoSourceControl
& $ue $project "-ExecutePythonScript=$research/capture_reference.py" -d3d12 -RenderOffscreen -unattended -NoSound -NoSourceControl
& $ue $project "-ExecutePythonScript=$research/capture_reference.py" -d3d12 -RenderOffscreen -unattended -NoSound -NoSourceControl -FaceResearchPose
python "$research/compact_graph.py" Saved/FaceResearch Saved/FaceResearch/Review
python "$research/analyze_textures.py" Saved/FaceResearch/Source Saved/FaceResearch/Review
python "$research/summarize_captures.py" Saved/FaceResearch/UE Saved/FaceResearch/Review/UE "$research/capture_cases.json"
python "$research/summarize_captures.py" Saved/FaceResearch/UEPose Saved/FaceResearch/Review/UEPose "$research/capture_pose_cases.json"
python -B "$research/gpu_face_probe.py" Saved/FaceResearch/Review
~~~

本次验证限一个真实角色、程序化脸型以及桌面 GPU；没有做完整动画序列的盲评、跨拓扑真实角色、真实多灯或物理皮肤散射的帧耗验证。
