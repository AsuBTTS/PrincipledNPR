<!-- Generated from Documentation/Face/Implementation.md. Edit the original, then run npm run docs:generate. -->

# Face 特化材质

Face 用于调节面部贴图、法线、灯向阴影和皮肤响应。我们可以给每个面部材质槽选一套共享风格，也可以只为当前角色微调。当前状态为**开发中**。陈千语和第二种脸型 Wanderer 已经验证了转灯、转身时的 SDF 影形，原生散射、多角色隔离和打包也有 UE 实测；表情样本、头发投影和散射画面问题仍待处理。[Issue #6 验收记录](../reference/face-validation.md)

## 实现方式与选择

| 想调整什么 | 选择 |
| --- | --- |
| 只修亮面圆润程度 | 调整法线；漫反射与镜面分别校正 |
| 保持左右转灯的画法 | Single-SDF，使用水平距离场或方向阈值 |
| 高低灯向和不同姿态都参与 | Multi-SDF，按角度与姿态查 UV 距离图集 |
| 调整皮肤明暗柔和度 | 选择 Wrap、Burley 或 Native，结合当前后端条件 |

![Face · 面部阴影与散射](/images/parameters/face.svg)

## 实际效果对照

![固定主灯下的 Face 实测矩阵，六种设置和九个角色朝向](/generated/source/Documentation/Face/Validation/FixedKeyMatrix.png)

矩阵由 54 张 UE 渲染导出图拼接。方向灯固定在水平 +35°、高低 +28°。相机、曝光和 UV0 阴影遮罩相同。每行标有 SDF 权重和影边柔度。Single 读取水平图层，Multi 还根据脸与灯的高低差改变影形。这轮使用同一角色和同一个中性表情。[矩阵记录](/generated/source/Documentation/Face/Validation/FixedKeyMatrix.json)

只关闭 Chen UV0 的 `PaintMap` 时，42 个对照画面大体一致，少数变化出现在脸部边缘。皮肤底色贴图仍参与着色。高角度下的大面积暗区主要来自 SDF 图层和入射光角度。[遮罩开关对照](/generated/source/Documentation/Face/Validation/UVMaskComparison.png) · [图像差异](/generated/source/Documentation/Face/Validation/UVMaskDifference.json)

## 影形和皮肤明暗

基础、Single 和 Multi 先得到统一明暗权重，再用这个权重在亮面色和暗面色之间过渡。我们在风格化漫反射里只保留宽缓的法线起伏，减少眼窝、鼻翼和嘴角被多次压暗的现象。距离图的圆顺会调整尖角形状，影边柔和度控制明暗过渡宽度。圆顺先在 UV 域平滑有符号距离，再从平滑后的轮廓重新计算欧氏距离。

方向光材质提供 Wrap Diffuse。它是一种风格化漫反射近似，输入是漫反射法线和灯向的点积 `x`，计算 `max(x + a, 0) / (1 + a)²`，其中 `a` 来自厚度和散射距离。它让明暗过渡扩展到部分背光区域。Native 使用 Substrate Slab Diffusion，Burley 另外指定 UE 散射 Profile。两个原生材质都已在 UE 选中并绑定，皮肤扩散的可见差异还需要单独验证。平台不支持扩散时会使用 Wrap 并显示提示。镜面反射有独立法线。

纹理颜色在线性空间做插值。纹理权重为 `0.25` 时，底色由 75% 基础颜色和 25% 贴图颜色组成。法线可用原始网格、球面、椭球面或自定义法线。球面从代理中心指向当前点，椭球面在归一化前让头部局部坐标分别除以对应半径的平方。结构遮罩可以减弱代理在眼窝、鼻翼等位置的影响。漫反射和镜面各用自己的插值比例。

### 当前使用范围

- 骨骼网格主材质支持 UV0–3。更高通道的输入会回退，保存的值照常保留。
- `ReceiveShadow` 在材质里沿全局距离场向主灯追踪。项目需要启用全局距离场，否则没有效果；骨骼网格的头发通常不在距离场里，刘海不会投到脸上。[光照控制实测](/generated/source/Documentation/Face/Validation/2026-12-10/LightingControls.png)
- 角色验证使用陈千语和 Wanderer 的面部槽。同槽叠加已有表面模块和有效的表情样本仍在待验范围。[验收清单](../reference/face-validation.md)

[查看 Face 完整实拍图集](face-validation-gallery.md)，其中包含固定主灯角色转向、横纵灯向与 UV 遮罩开关矩阵。

## 距离图集怎样算

我们把每个灯向的 UV 像素分为岛外、亮区和暗区。UV 是贴图上的二维坐标，横纵方向都用 0 到 1。对亮像素计算到最近暗像素的距离，暗像素到最近亮像素的距离取负号。岛外采用最近接收像素的距离，减少贴图边缘混进无关值。若一张图全亮或全暗，直接写入对应符号的距离上限。

像素偏移 `(dx,dy)` 转成 `(dx/宽度,dy/高度)` 再计算欧氏距离。比如 16×8 图中横移 1 像素是 0.0625 UV，纵移 1 像素是 0.125 UV。默认距离上限为 0.11 UV。结果按该上限截断，保存到线性 R16F 纹理数组，每像素用 16 位浮点保留正负。距离场阶段的输入、单位和误差推导见 [Multi-SDF 数学](/generated/source/Documentation/Face/Research/Mathematics/MultiSDF.md.txt)。

网格路径将 LOD0 三角形栅格化到指定 UV 通道，在每个覆盖像素插值得到位置和法线。对每个灯向，我们先比较法线与灯向的点积，再投一条从该点指向灯的射线。有面部三角形挡住时，像素进入暗区。投射起点沿灯向偏移一小段距离，以免命中自己。这个距离以头部空间的厘米表示。

## 烘焙接口

1. **选角度和姿态。** 工作区默认用 17 个水平键和 5 个俯仰键，单一 Neutral 姿态合计 85 层。可以编辑角键，水平轴和俯仰轴分别覆盖 −180° 到 +180° 和 −90° 到 +90°。网格圆顺默认为 0.04 UV；在 `192×192` 图上约相当于 8 个纹素。角度先排水平，再排俯仰，最后排姿态。背向首尾和极点重复层共用相同灯向。
2. **提供输入。** 手绘路径为每层提供一张同尺寸的二维图，红通道白为亮。可选的接收遮罩用红通道大于等于 0.5 区分 UV 岛。网格路径为每个姿态提供一个组件和材质槽，各组用同一网格资产、UV 和槽。设定组件空间的头部坐标，局部 X 向前、Y 向右、Z 向上。调整明暗阈值时，0.12 表示法线与灯向点积大于 0.12 才可成为亮区。
3. **选择资产路径。** 编辑器蓝图或 Python 调用 `NPRFaceBakeLibrary` 的手绘或网格入口，指定 `/Game` 下的新路径。保存结果依赖输入覆盖、纹理分辨率、UE 平台纹理能力和资源可写性。
4. **检查图集。** 返回的资源包含角键、UV 标识、姿态、分辨率和距离纹理数组。系统会检查背向接缝、极点重复层及图集大小。若工具报告 UV 重叠，可更换 UV，或根据脸部朝向显式选择保留最靠前的接收面。

当前投射体来自所选面部槽，其他槽位的头发和饰件继续由各自材质处理。图集上限为 512 层和 256 MiB 原始数据。手绘图每轴最多 4096 像素，网格输出每轴最多 1024 像素。网格采样基于当前 LOD0 姿态。Face 页面支持当前姿态、双姿态和手绘输入；编辑器蓝图或 Python 也可提交多个姿态组件。

## 三路阴影合成

我们先让基础法线照明 `T_N` 与 Single-SDF 的 `T_S` 按 `w_s` 混合，再用 `w_m` 混入 Multi-SDF 的 `T_M`。三个输入都是 0 到 1 的明暗权重，权重都为 0 时输出 `T_N`。比如基础、Single、Multi 分别为 0.125、0.625、0.875，两个权重都为 0.5 时先得到 0.375，再得到 0.625。Multi 权重为 1 时输出 0.875。

`MF_NPRFaceShadow` 用两个 UE Lerp 节点实现这个顺序。开关、资源有效性和角度回退由逐槽绑定映射到材质函数。运行时的角键选择会给出相邻四个方向的层号和两个插值比例。Face 主材质采样这些方向层，再把合成明暗送到漫反射。

`MF_NPRFaceSDFResponse` 在三路混合前处理两种图的输入。Single 的左右输入是相同单位的余量。方向阈值图在采样后应先减去归一化角度。真距图以 UV 距离作为余量。左右各自扣除偏移、平滑过渡成明暗，再在鼻梁附近混合。Multi 输入两种姿态各四个相邻方向的 UV 距离，每种姿态先按角度插值，再按姿态插值，最后把距离换成明暗。函数输出合成明暗、混合距离和两路各自的明暗，角色材质用这些输出接入贴图采样、方向和回退参数。

头部局部坐标采用 X 向前、Y 向右、Z 向上，转角分别为 `atan2(Y, X)` 和 `atan2(Z, sqrt(X² + Y²))`。Single 的真距路径固定用灯高 0° 的水平行。Multi 会取左右角及高低角附近的四张图。灯高 0° 时两条路径可以读到同一行，因此这两种材质在水平转灯实验中的影边很接近。[角色画面和实际取样层号](/generated/source/Documentation/Face/Validation/DirectionalLayers.png)

## 数据流与架构

![Face 数据流，从烘焙和风格配置到实时着色](/generated/source/Documentation/Face/Guide/DataFlow.svg)

烘焙资产和风格设置在 Face 槽汇合。绑定组件把灯向转换到头部局部空间，选出图层和插值比例。Face 主材质从图集中采样，由材质函数把距离变成明暗权重，再与肤色、法线和皮肤响应组合。

![Face 模块架构，编辑器、运行时组件和材质](/generated/source/Documentation/Face/Guide/Architecture.svg)

在编辑器里，修改属性后会更新预览副本；点击「应用」才将槽位配置写到关卡角色。关卡重开时，绑定组件在注册阶段恢复槽的动态材质实例。实时更新在网格之后读取头部与灯向，各槽持有自己的材质实例。[Face 工作区](/generated/source/Plugins/PrincipledNPR/Source/NPREditor/Private/NPRFaceEditorUI.cpp.txt) · [运行时绑定](/generated/source/Plugins/PrincipledNPR/Source/NPRRuntime/Private/NPRStyleBindingFace.cpp.txt)

## Style Profile 参数

新建 Style Profile 或读取缺少 Face 字段的旧风格时，五项开关默认关闭。每一项权重的取值为 0 到 1。六种组合预设写入普通开关和权重，所以应用后可以继续改动。覆盖接口记录字段名，填 0 仍表示覆盖。移除该字段名后将重新读取共享风格的值。字段的默认值、单位、硬域、推荐值和显示条件见 [Face 参数契约](/generated/source/Documentation/Face/FaceParameters.v1.json) 和[生成参数页](../principled/parameters.md)。

## 在 NPR 调制窗口操作

![Face 工作区截图，红框编号对应下方六步](/generated/source/Documentation/Face/Guide/Workspace.png)

图为 UE 5.8.3 中的陈千语验证关卡。下方局部图取自同一界面的不同滚动位置。[原始工作区截图](/generated/source/Documentation/Face/Guide/WorkspaceRaw.jpg) · [SDF 设置](/generated/source/Documentation/Face/Guide/SDFSettingsRaw.jpg) · [烘焙设置](/generated/source/Documentation/Face/Guide/BakeSettingsRaw.jpg) · [调试菜单](/generated/source/Documentation/Face/Guide/DebugMenuRaw.jpg)

这组截图拍于 12-10 界面精简之前，按钮文字略有不同。精简后的界面如下，顶栏分为「烘焙 / 预览 / 预设」三组，槽位按“槽号 + 材质槽名”列出：

![12-10 精简后的 Face 页，自动化测试保存的真实截图](/generated/source/Documentation/Face/Validation/2026-12-10/WorkspaceDualPose.png)

1. **读取角色。** 在关卡中选中角色，打开「窗口 → NPR 调制 → 特化 → 面部」，点击「读取角色」。
2. **选面部材质槽。** 从右侧选面部槽，勾选「隔离」，在中间的预览中确认脸部覆盖范围。
3. **设置风格和主灯。** 选共享 Style Profile，或直接改当前槽。设置头骨或 Socket 和头部局部坐标。选择方向灯，或填写备用灯向。顶部六种组合预设可作为起点，应用预设后可以继续改开关和权重。
4. **选用或烘焙图集。** 已有图集可以直接指定。需要新建时，展开「Multi-SDF 烘焙」填写 UV、角度和分辨率，再点「烘焙 · 网格姿态」或「烘焙 · 手绘图」。陈千语的面部 UV 有重叠，重烘这个样例时使用「Use Frontmost UV」保留最靠前的接收面。
5. **预览和检查。** 点「预览 · 转动灯光」检查光向变化，用「原材质对比」查看调整前后。调试下拉框提供漫反射法线、距离场、阴影权重和散射四项。检查后切回 Beauty。
6. **应用和保存。** 点击「应用」把配置写入关卡角色，再保存关卡。「恢复继承」会清空本槽覆盖，重新读取共享风格。

使用指定的方向灯时，组件在网格更新后按头部局部方向选择图集层。权重为 0 的效果退出计算，全部有效贡献归零时该槽恢复原材质。Face 调制页使用现有对照和隔离视口。当前 Face 主材质占用所选槽，已由其他表面模块接管的同槽会显示冲突。

## UE 实测记录

2026-12-09 在 Windows、UE 5.8.3、DX12 SM6 和 RTX 4060 Laptop GPU 上验证了图集和混合函数。

- 手绘测试保存了 16×8、15 层数组。烘焙工具拒绝了背向首尾不一致的图。
- 从陈千语 LOD0 的面部槽烘焙了 192×192、15 层数组。该槽 UV 有重叠，启用最前接收面后保存成功。[烘焙报告](/generated/source/Documentation/Face/Validation/BakeResults.json)
- 在新的编辑器进程加载数组。GPU 从半亮图层读出约 0.99951 和 0.000067，确认正负距离写入并可采样。[纹理数组读回](/generated/source/Documentation/Face/Validation/AtlasReadback.json)
- 材质函数测了 Single、Multi 两项权重在 0、0.25、0.5、0.75 和 1 的 25 种搭配，结果与公式一致。[三路阴影 GPU 读回](/generated/source/Documentation/Face/Validation/ShadowReadback.json)
- SDF 响应验证用 10 组 GPU 数值检查左右过渡、四个方向节点、两个姿态和回退。[SDF 响应读回](/generated/source/Documentation/Face/Validation/SDFResponseReadback.json)
- 三项 UE 自动化检查了 UV 距离计算、角键定位和风格字段覆盖。[自动化摘要](/generated/source/Documentation/Face/Validation/Automation.json)

![陈千语面部槽正向光的 UV 距离图](/generated/source/Documentation/Face/Validation/ChenAtlasFront.png)

图像由 UE 的线性纹理数组采样输出。浅色对应正距离，深色对应负距离。这是正向光的 UV 数据视图。角色最终光照、皮肤和妆容需另行验收。

## 眼窝与脸颊的折点

2026-12-09 在 UE 5.8.3、DX12 SM6 下复测陈千语。早期画面右眼下方的投影突然转折，法线又压低一次亮度，让边界更突兀。新版使用 85 个方向层。每层在 0.04 UV 半径内圆顺后重新计算距离，再用肤色过渡表现明暗。

| 对照 | UE 场景捕获 |
| --- | --- |
| 原始影形与明暗 | ![调校前的混合组合](/generated/source/Documentation/Face/Validation/FaceCornerBefore.png) |
| 新明暗与旧图集 | ![新漫反射配原图集](/generated/source/Documentation/Face/Validation/FaceCornerToneOnly.png) |
| 新明暗与圆顺图集 | ![同机位下的圆顺影形](/generated/source/Documentation/Face/Validation/FaceCornerAfter.png) |

同轮测了 32 种开关组合和 17 个附加样本。换灯后脸部 RGB 采样平均差约为 39.6 个 8 位色阶。权重归零时槽材质恢复，相同位置与原始参考平均相差约 0.38 个色阶。Native 和 Burley 都选中了对应材质。这个镜头下两种散射的开关差异接近帧间噪声，可见效果仍待独立测量。[新图集烘焙](/generated/source/Documentation/Face/Validation/RoundedBake.json) · [角色捕获与数值](/generated/source/Documentation/Face/Validation/CharacterResults.json)

在新的 UE 进程重新打开验证关卡时，面部槽自动恢复动态材质。工具检查了 Face 页入口、预览隔离和外部替换后保留现有材质。[保存、重开和槽位保护](/generated/source/Documentation/Face/Validation/PersistenceResults.json)

## 2026-12-10 实测图集

这一轮补了第二种脸型、法线、接收阴影、头发同屏、双姿态动画和散射对照。每张图的拍摄条件、数值和局限写在 [Face 工作记录](../reference/face-worklog.md)。

| 内容 | UE 实拍 |
| --- | --- |
| 第二种脸型 Wanderer，不同灯向 | ![Wanderer 面部](/generated/source/Documentation/Face/Validation/2026-12-10/WandererFace.png) |
| Single-SDF 八方向扫角，含背向与极点 | ![Single 扫角](/generated/source/Documentation/Face/Validation/2026-12-10/SingleThreshold.png) |
| 四种法线来源，漫反射与高光分开 | ![法线来源](/generated/source/Documentation/Face/Validation/2026-12-10/NormalModes.png) |
| 接收阴影与独立自发光 | ![光照控制](/generated/source/Documentation/Face/Validation/2026-12-10/LightingControls.png) |
| Face 与头发同屏 | ![Face × Hair](/generated/source/Documentation/Face/Validation/2026-12-10/FaceHairMatrix.png) |
| 双姿态图集与动画抽帧 | ![双姿态动画](/generated/source/Documentation/Face/Validation/2026-12-10/DualPoseAnimation.png) |
| Native 与 Burley 散射开关 | ![散射对照](/generated/source/Documentation/Face/Validation/2026-12-10/ScatterComparison.png) |

## 源码与验证范围

- [编辑器接口](/generated/source/Plugins/PrincipledNPR/Source/NPREditor/Public/NPRFaceBakeLibrary.h.txt)负责保存烘焙输出。[图集契约](/generated/source/Plugins/PrincipledNPR/Source/NPRRuntime/Public/NPRFaceDistanceAtlas.h.txt)描述资源和角键。
- [距离变换](/generated/source/Plugins/PrincipledNPR/Source/NPREditor/Private/NPRFaceDistanceTransform.cpp.txt)先沿横轴、再沿纵轴求最近样本。网格采集与投射见[网格烘焙](/generated/source/Plugins/PrincipledNPR/Source/NPREditor/Private/NPRFaceMeshBake.cpp.txt)。
- [UE 烘焙验证脚本](/generated/source/Tools/Face/verify_face_bake.py.txt)读实际角色并调用保存路径。[阴影函数构造与采样](/generated/source/Tools/Face/build_face_shadow_function.py.txt)记录材质函数和 UE GPU 数值。[重开采样脚本](/generated/source/Tools/Face/verify_face_atlas_sampling.py.txt)检查实际 R16F 资产。
- 独立 OpenGL 原型与原始参考材质截图保存在 [Face 原始调研](/generated/source/Documentation/Face/Research/README.md.txt)。复跑覆盖了 32 种开关组合，项目验收以 UE 材质为准。[OpenGL 原型复跑](/generated/source/Documentation/Face/Validation/PrototypeRerun.json)
- 逐条核对 Issue 的结果见 [Face 验收状态](../reference/face-validation.md)。执行项见 [OpenSpec 实施步骤](/generated/source/openspec/changes/add-face-specialization/tasks.md.txt)。
