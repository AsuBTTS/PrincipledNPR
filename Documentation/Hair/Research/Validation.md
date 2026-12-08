# GPU 实验与证据

## 实际资产消融

2026-12-08，Windows，UE 5.8.3（58210709），D3D12 SM6，GeForce RTX 4060 Laptop GPU（621.47）。加载原始 Map_Main，使用 SKM_Qianyu / SKM_Base LOD0 和真实槽 9、10。通过离屏 SceneCapture2D 导出 Final Color LDR，768×768，水平 FOV 29°，机位距目标 100 cm。主批次关 TemporalAA、Bloom、MotionBlur，曝光手动且固定。每项唯一改变的因素以 Captures.json 为准；未保存场景、材质或实例。基础运行 26 张，补充运行 11 张。参考光照以关卡 DirectionalLight_0 初始旋转为基准，正面方向接近 +Y，侧光和背光分别把光的 yaw 转 90°、180°。

![UE 5.8.3 原场景的视角、灯向与分支消融联系表](Evidence/UE/Overview.jpg)

[26 张原始 GPU 导出与设置](Evidence/UE/Captures.json) · [基础像素数据](Evidence/UE/Deltas.csv) · [11 项补充实验](Evidence/UEExtra/Captures.json) · [补充像素数据](Evidence/UEExtra/Deltas.csv) · [补充图像联系表](Evidence/UEExtra/Overview.jpg) · [显卡日志与源码指纹](Evidence/Environment.json)

下表的 MAE 是同机位窗口的平均 RGB 绝对差，量化单位为 8 位显示码值。头发窗口为 x[198,580)、y[127,345)，上脸窗口为 x[254,510)、y[310,435)。窗口包含部分背景、配饰或皮肤，不是分割遮罩。BaseRepeat 头发 MAE 0.48，约 0.32% 像素至少一通道差 ≥4；小于或接近该变化的消融只能判断本机位信号弱。不同视角的 RGB 差包含投影与可见区域变化，不用于度量高光响应。

| 实验 | 观测与范围 |
| --- | --- |
| 角度 −45°、+45°、+120°、俯 25° | 刘海与侧发宽条移位，转到后侧时背部与马尾形状占主导。角度扫图同时包含光泽投影、法线及遮挡变化。 |
| 侧灯、背灯、低角灯 | 原图相对正面头发 MAE 4.34、6.90、0.98。发束上可见明暗变化，背灯没有出现独立通透发丝层，符合资产的非透射公式。 |
| 关闭 KK（正面、背灯） | 头发 MAE 0.79、1.17；≥4 的像素均约 4%。变化集中在小片高光。把 KK_Spe_Direction 临时设为 1，在侧灯同角下关闭该峰的 MAE 为 1.45，可证明灯能驱动算法；默认方向权重 0。 |
| 关闭 MatCap（正面、+45°） | 头发 MAE 1.77、2.04，≥4 比例 16.69%、19.58%。削弱更宽的反光，比 KK 覆盖范围大。 |
| HN 与视向法线 | TexNormal_Strengh=0 和 CameraNormal_Strengh=0 的 MAE 约 0.49、0.48，接近重复底噪。实例本身是 Unlit，Normal 输出支路的强度改动没有直接进入 Emissive。用零值 HN 去掉两组重建 XY，MAE 0.76，≥4 比例 4.39%；也会改 KK 和 Lambert 使用的输入。零是接线意义上的平法线，和保留压缩纹理、只改强度的实验不同。 |
| ST 中性、零值、角色 ST 替换 | 正面几个固定机位均接近重复底噪。实例 Shift_RimOffset=1.272838，Smooth=0.904，R(V·Ng) 的理论上界为 sat(1/0.904−1.272838)=0，因而该位置偏移链在当前参数下会被压掉。ST 的通道用途从接线可见，关闭时无法用该角色抓帧证明它已塑形。 |
| D、P 与 AO | D 替换为均匀线性 0.5，头发 MAE 115.34，颜色和整体亮度同时变，该数字不能当作“纹理细纹的独立贡献”。P 四通道置 0.5 的 MAE 9.18，明显损失光泽/明暗，性质是打包输入综合消融。AO_Color 改白带来 MAE 1.00，可单独确认部分缝隙层次。 |
| 几何、Emissive 与引擎直光 | 同网格临时换引擎 DefaultMaterial，轮廓和明显重叠分束仍可辨，头发 MAE 33.39。它是有独立灯光和材质响应的几何对照。MSRE.a=0 的 MAE 10.04，头发主体接近黑，其余位置光仍在图中。关闭引擎 DirectLighting 时皮肤及服装显著变暗，自定义头发仍保留亮带；连线中的大气灯向量仍可存在。 |
| 独立发影 | 槽 10 的 Opacity 与 OpacityEm 置零，上脸 MAE 1.84、≥4 像素占 5.28%，证明正面局部像素确实由附加网格变暗。主要拿来确认合成覆盖范围。 |
| 子实例与刘海 | 同几何切换 ML_Mask，正面及 +45° 的上脸 MAE 1.37、1.53。补充运行允许 TemporalAA show flag 后，同机位子/父上脸 MAE 1.37。画面证实额头/上脸覆盖不同；测试没有做动画序列或按眉/眼像素分割，因此不评估 TSR 运动重影、跨角色眼眉可读性或抗锯齿优劣。 |

几何对照另以 UE 导出 SKM_Chen LOD0 FBX，在 Blender 按对象坐标焊接到 1e−5 个 FBX 导入单位，再按材质槽统计连通分量。主发槽 15,576 三角面、54 个连通分量，发影槽 238 三角面、4 个连通分量。分量是网格连通性，不能逐一解释为艺术家眼中的“发束”。文件中包含边界边、UV0 范围、骨骼权重汇总，支持 D/HN/P 的共同 UV 输入判断。 [拓扑数据](Evidence/MeshTopology.json) · [几何对照原始导出](Evidence/UE/DefaultLitGeometry.png) · [发影关闭原始导出](Evidence/UE/ShadowOff.png)

## 扩展方案 GPU 探针

用独立 OpenGL 3.3 上下文（Intel RaptorLake-S Mobile Graphics Controller，驱动 32.0.101.7088）在真实 GPU 执行程序化曲面像素着色。圆弧发束和弯曲发片是测试几何，光在程序中显式指定，绘制层、MatCap 风格视角项、双角带和逆光衰减可以单独开关。图像是该脚本的 GPU 输出。它验证数学响应和旋转/镜像基底压力条件，未加载陈千语、Unity 或 UE 着色模型。

![真实 OpenGL 探针以程序化发束和发片验证层数、光照、相机和方向场](Evidence/GPUProbe.png)

- 视角改 45° 和灯向改 70° 理论应分别移动动态带。全 ROI RGB MAE 分别 5.42 和 12.04。改变单层到双层为 2.76，第二层与主层局部有重叠，但颜色能单独辨认。
- 同样的弯曲发片，直接把 UV 切线旋转 70° 带来 MAE 10.94。按原发轴恢复方向，普通和镜像基底分别降到 0.029 与 0.023。这是固定真实发轴可对布局解耦的 GPU 证据。
- 同一背光画面关闭吸收透射灯项产生 MAE 6.68，发片视角补光关闭为 3.77。前者仅验证了我们定义的美术近似，原生 TT 或多重散射需要另做对应的 GPU 测试。

[探针配置、原始 RGB 哈希和测量值](Evidence/GPUProbe.json)

## 复跑

在项目根目录执行。UE 路径换成本机已安装的 5.8 版本，工程使用已编译的 NPREditor 审计工具。D3D 运行需要真实显卡，将原始读回写入 Saved/HairResearch。复制证据前可另选目录，以免覆盖现有对照。OpenGL 需要 Python 3、moderngl 和 Pillow，Blender 用后台运行。Texture 导出使用 NullRHI，FBX 使用有 RHI 的补充实验导出。

~~~powershell
$ue = 'E:/Unreal Engine/UE_5.8/Engine/Binaries/Win64/UnrealEditor.exe'
$cmd = Join-Path (Split-Path $ue) 'UnrealEditor-Cmd.exe'
$project = (Resolve-Path PrincipledNPR.uproject).Path
$research = (Resolve-Path Documentation/Hair/Research).Path
& $cmd $project -run=pythonscript "-script=$research/audit_assets.py" -nullrhi -unattended -NoSound -NoSourceControl
& $cmd $project -run=pythonscript "-script=$research/export_source.py" -nullrhi -unattended -NoSound -NoSourceControl
& $ue $project "-ExecutePythonScript=$research/capture_reference.py" -d3d12 -RenderOffscreen -unattended -NoSound -NoSourceControl
& $ue $project "-ExecutePythonScript=$research/capture_reference.py" -d3d12 -RenderOffscreen -unattended -NoSound -NoSourceControl -HairResearchExtra
python "$research/compact_graph.py" Saved/HairResearch Saved/HairResearch/Review
python "$research/summarize_captures.py" Saved/HairResearch/UE Saved/HairResearch/Review/UE
python "$research/summarize_captures.py" Saved/HairResearch/UEExtra Saved/HairResearch/Review/UEExtra
python "$research/analyze_textures.py" Saved/HairResearch/Source Saved/HairResearch/Review
python "$research/gpu_hair_probe.py" Saved/HairResearch/Review
& 'E:/Blender 5.2/blender.exe' --background --factory-startup --python "$research/analyze_mesh.py" -- (Resolve-Path Saved/HairResearch/Source).Path
~~~

环境边界是一个真实 UE 发型、两个程序几何、桌面 DX12 与一块 OpenGL GPU。UE 原生 Hair 和 lilToon 没有在本次做同资产 GPU 跑图，并且未评估帧耗或完整动态序列。参考内容的可见结论限于本次抓帧，正式跨发型、Groom/卡片对照和相机时间稳定性仍待后续验证。
