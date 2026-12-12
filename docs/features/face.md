<!-- Generated from Documentation/Face/Implementation.md. Edit the original, then run npm run docs:generate. -->

# Face 面部

二次元脸最怕什么？转个头、换盏灯，鼻子下面冒出一块脏影子，眼窝黑成一片。Face 的思路是：**阴影的形状由你画、由你烘，不全交给几何**。能保留原网格的起伏，也能让鼻梁、眼窝和脸颊按设计形成整齐的影形。

**状态：开发中。** 距离图集烘焙、三路阴影合成、双姿态、逐槽角色材质和工作区都已接通，陈千语和 Wanderer 有实拍，验收关卡的 Win64 打包与 `NPR.Face.RestoredMap` 通过。表情样本、散射画质和全项目 Cook 还在处理，见 [Face 验收记录](../reference/face-validation.md)。

## 1. 实现方式对比

| 方法 | 画面变化 | 什么时候用 |
| --- | --- | --- |
| 贴图与法线（Non-SDF） | 法线和主灯算基础明暗，可加 UV 阴影遮罩 | 想保留几何受光，或先把肤色和法线调顺 |
| Single-SDF | 一组水平响应控制左右明暗交界 | 主要是左右转头、转灯 |
| Multi-SDF | 按水平角、俯仰角和姿态从图集里取影形 | 还要管高低光、仰俯头，或两种姿态 |
| 皮肤散射 | Wrap、Native 或 Burley 调整明暗过渡和皮肤扩散 | 和上面任何一种叠加 |

前三种决定“影子在哪”，按 \(T_N\to T_S\to T_M\) 的顺序混合；皮肤散射决定“影子边上的皮肤怎么透”。

先看三种阴影方式的直观差别：Non-SDF 用法线和 UV 遮罩作基准，Single 用水平距离场，Multi 同时采样水平和高低角。水平组保持灯高 0°，竖直组保持水平角 0°。

![横向和纵向灯光下的 Non-SDF、Single-SDF 和 Multi-SDF](/generated/source/Documentation/Face/Validation/2026-12-11/Dev/FaceDirectionMatrix/SDF方向对比矩阵.png)

[原图](/generated/source/Documentation/Face/Validation/2026-12-11/Dev/FaceDirectionMatrix/SDF方向对比矩阵.png) · [设置与取样](/generated/source/Documentation/Face/Validation/2026-12-11/FaceDirectionMatrix.json)

**SDF 是什么？** 有符号距离场。图集里每个像素记着它离明暗交界有多远，正数在亮面，负数在暗面。运行时在交界附近做平滑过渡，既能保留手绘影形，又能在相邻角度之间插值。

### 工作区一览

![UE 5.8.3 中的 Face 工作区](/generated/source/Documentation/Face/Validation/2026-12-10/WorkspaceDualPose.png)

1. 选中角色，打开 **窗口 → NPR 调制 → 特化 → 面部**，点 **读取角色**。在右边选脸部材质槽，**隔离** 确认范围。
2. 在“Face 风格”选共享 Style Profile，或直接调当前槽。在“头部与主灯”设置头骨或 Socket、局部坐标和方向灯（头部局部 X 向前、Y 向右、Z 向上）。没指定灯时可以给备用灯向。
3. 从顶栏 **预设** 里挑一个起点：Texture、Normal、SDF、Multi-SDF、Hybrid 或 SkinLit。
4. 用 **转动灯光** 看左右变化，用原材质对比看前后差别。调试视图可以看漫反射法线、距离场、阴影权重和散射，看完切回 Beauty。
5. 点 **应用** 写回关卡角色，再保存关卡。**恢复继承** 删除当前槽覆写；显式填 0 会作为覆写保留。

## 2. 贴图与法线

### 2.1 原理

**底色**在线性空间里混合：纹理权重 \(w_t=0.25\) 时，底色是 75% 基础色 + 25% 贴图色。

**法线代理**替换一部分网格法线：球面代理用“球心 → 表面”的方向，椭球面代理按三个半径重新分配方向，适合较窄或较长的脸。漫反射法线 \(\mathbf n_d\) 和镜面法线 \(\mathbf n_s\) 各自混合，所以能压平眼窝的明暗起伏，同时保留高光变化。

**基础明暗**里，法线只负责一个宽的体积渐变。阴影区域交给 SDF 决定，暗面保持可读的肤色：

$$
x=\mathbf n_d\cdot\mathbf L,\qquad f_\text{form}=\operatorname{lerp}\bigl(0.72,\ 1,\ \operatorname{sat}(x)\bigr)
$$

0.72 是当前写在 `FaceLighting.hlsl` 里的暗面下限，还不是可调参数。

### 2.2 参数与使用

1. 确认底色贴图的 UV，脸部材质支持 UV0–3。
2. 选法线来源：原始网格、球面、椭球面或自定义；漫反射强度和镜面强度分开调。
3. 用结构遮罩减弱眼窝、鼻翼等局部的修正。

原始网格、球面、椭球面、自定义四种法线并排：前两行用 RGB 显示世界空间法线，后几行看漫反射和镜面强度对最终画面的影响。

![四种 Face 法线来源实拍](/generated/source/Documentation/Face/Validation/2026-12-10/NormalModes.png)

**UV 阴影遮罩**：每对左边保留遮罩，右边关闭。肤色、法线、SDF 权重和曝光在组内一致。

![同光位的 UV 遮罩开关对照](/generated/source/Documentation/Face/Validation/2026-12-11/Dev/FaceNoUVMatrix/UV遮罩开关对照.png)

[无 UV 遮罩的完整方向矩阵](/generated/source/Documentation/Face/Validation/2026-12-11/Dev/FaceNoUVMatrix/SDF方向对比矩阵.png) · [设置与取样](/generated/source/Documentation/Face/Validation/2026-12-11/FaceNoUVMatrix.json)

## 3. Single-SDF

### 3.1 原理

![距离场怎样给出影形](/images/diagrams/face-sdf.svg)

阈值图按脸部 UV 记录“这个位置从哪个水平角开始变暗”。运行时把灯向换到头部坐标，算出当前水平角相对阈值的余量 \(r\)，再平滑成明暗：

$$
\sigma(r;b,q)=\operatorname{smoothstep}\bigl(-q,\ q,\ r-b\bigr),\qquad q=\max(q_\text{soft},10^{-5})
$$

$$
T_S=\operatorname{lerp}\Bigl(T_N,\ \operatorname{lerp}\bigl(\sigma(r_L),\sigma(r_R),s\bigr),\ i_S\Bigr)
$$

\(b\) 是边界偏移，\(q\) 是柔和度，\(s\) 选左右侧，\(i_S\) 是 Single 的作用强度。

- **阈值模式**：给左、右两张图，或用单侧图走镜像路径。
- **真距模式**：从图集里读灯高 0° 那一行。
- 背向和正上、正下这些非前向区域，按角度回退到基础明暗。

### 3.2 参数与使用

1. 启用 Single-SDF，选角度阈值图或真距图集。
2. 先调边界位置，再调柔和度和权重。
3. 高低灯向也要改变影形？换 Multi-SDF。

阈值图八方向扫角：第一行用参考角色的 G 通道作左图并镜像；第二行给右侧一张测试用的双色图，用来确认右侧确实单独采样。背向和极点三列在三种设置下差为 0，说明回退生效。

![Single-SDF 八方向扫角](/generated/source/Documentation/Face/Validation/2026-12-10/SingleThreshold.png)

真实角色的独立右侧阈值图还没有验证。

## 4. Multi-SDF

### 4.1 原理

图集按 **水平角 × 俯仰角 × 姿态** 保存 UV 距离图。运行时取相邻四个方向，在两条角轴上双线性插值：

$$
d_A=\operatorname{lerp}\bigl(\operatorname{lerp}(d_{00},d_{10},u),\ \operatorname{lerp}(d_{01},d_{11},u),\ v\bigr)
$$

\(u\)、\(v\) 是水平角和俯仰角的插值比例。另一个姿态同样得到 \(d_B\)，姿态权重 \(p\) 在两者之间插值，再变成明暗：

$$
d=\operatorname{lerp}(d_A,d_B,p),\qquad T_M=\operatorname{lerp}\bigl(T_N,\ \sigma(d;b_M,q_M),\ i_M\bigr)
$$

最后三路按顺序合成：

$$
T=\operatorname{lerp}\bigl(\operatorname{lerp}(T_N,T_S,w_S),\ T_M,\ w_M\bigr)
$$

灯高 0° 时，Single 真距和 Multi 读的是同一行，两者的水平影边会很接近。

### 4.2 烘焙、参数与使用

指定现有图集，或展开“Multi-SDF 烘焙”：按角色 UV 选通道，设置方向角键和分辨率。默认 17 个水平键 × 5 个俯仰键、192×192，每个姿态 85 层；整个图集最多 512 层、256 MiB 原始数据。方向层存成线性 R16F 纹理数组。

| 烘焙方式 | 怎么做 |
| --- | --- |
| **网格姿态** | 用所选槽当前的 LOD0 姿态，从面部 UV 找表面位置和法线，向每个灯向投射判断受光。UV 有重叠时启用“保留最前接收面”（陈千语样例就用了）。拐角圆顺调影线尖角，影边柔度调过渡宽度 |
| **双姿态** | 在同一关卡摆好第二个角色（相同骨骼网格和头骨、对应材质槽），点 **第二姿态** 指定它，再点 **网格姿态**。烘完用姿态权重检查两端和中间 |
| **手绘图** | 每个角度和姿态给一张同尺寸亮暗图（红通道，白为亮），按水平角、俯仰角、姿态排好，可另给 UV 接收区遮罩，点 **手绘图** |

烘焙输出是可保存的 Face 图集资产。工作区会自动选中新图集、开启 Multi-SDF 并切到距离场视图。

**固定主灯，角色转身和俯仰。** 主灯固定在水平 +35°、高低 +28°，基准、不同 Single 设置和 Multi 设置并排，权重和柔度写在行标题里：

![固定主灯下角色转身和俯仰的 SDF 对照](/generated/source/Documentation/Face/Validation/2026-12-11/Dev/FaceFixedKeyMatrix/固定主灯_角色朝向_SDF矩阵.png)

[各行设置与取样](/generated/source/Documentation/Face/Validation/2026-12-11/FaceFixedKeyMatrix.json)

**换一张脸。** Wanderer 是另一套网格和 UV，烘出 45 层图集：

![Wanderer 不同灯向](/generated/source/Documentation/Face/Validation/2026-12-10/WandererFace.png)

**双姿态与动画抽帧。** 相邻帧过渡连续。注意这个样本的下颌只动了 0.014 cm，还不能证明表情插值：

![双姿态图集与动画抽帧](/generated/source/Documentation/Face/Validation/2026-12-10/DualPoseAnimation.png)

## 5. 皮肤散射

### 5.1 Wrap、Native、Burley 的原理

**Wrap（方向光）** 把明暗交界往暗面推。散射距离 \(D\)、厚度 \(h\) 按 RGB 通道 \(c\) 展开：

$$
d_c=D\cdot(1,\ 0.66,\ 0.39)_c,\qquad
t_c=\frac{d_c}{d_c+\max(h,0)+10^{-4}},\qquad
a_c=0.83\,t_c
$$

$$
W_c=\frac{\max(x+a_c,\ 0)}{(1+a_c)^2},\qquad
\mathbf D_\text{scatter}\propto\operatorname{lerp}(0.72,\ 1,\ W_c)
$$

红光走得最远，所以交界处会透出一点暖色。\(a_c\) 越大，受光范围越往暗面扩。

![Wrap 散射把明暗交界推软](/images/diagrams/face-skin-wrap.svg)

**Native** 用 UE Substrate Slab 的扩散，平均自由程由散射距离和颜色推出。**Burley** 走原生散射材质，读取散射 Profile。平台不支持扩散时，Face 回退到 Wrap。

### 5.2 参数、操作与同机位对照

1. 先用 Wrap 定下脸部明暗。
2. 在目标 UE 渲染路径上，同机位比较 Native 和 Burley。
3. 用散射权重、颜色和距离调皮肤响应。

![Native 和 Burley 散射开关对照](/generated/source/Documentation/Face/Validation/2026-12-10/ScatterComparison.png)

[取样记录](/generated/source/Documentation/Face/Validation/2026-12-10/ScatterComparisonMetrics.json)。实拍里的灰块和颗粒感是已知问题，保留在图中。

**灯光控制。** 接收阴影沿全局距离场朝主灯追踪，需要在项目里启用全局距离场；独立自发光可以单独调。骨骼网格的刘海一般不在距离场里，所以刘海不会投到脸上，需要时用头发的[独立发影槽](hair-integration.md)。

![接收阴影与自发光](/generated/source/Documentation/Face/Validation/2026-12-10/LightingControls.png)

## 6. 保存、复用与当前实现状态

- 五组开关在新 Style Profile 里默认关闭，每组主权重 0–1。绑定按“共享风格 → 当前槽覆写”解析，把头部局部灯向、图层号和权重写进该槽的 MID。
- 所有有效贡献归零时，该槽恢复原材质。
- 同一槽被其他表面模块接管时，Face 会报告冲突；头发和眼睛用各自的槽。
- 共享风格能给别的角色引用；烘焙图集可以分配给使用相同面部 UV 和角键设置的槽。

![从图集和风格配置到动态材质的数据流](/generated/source/Documentation/Face/Guide/DataFlow.svg)

| 已验证 | 待处理 |
| --- | --- |
| 陈千语 32 种开关组合；四种法线来源 | 各功能的权重端点记录 |
| 手绘和网格烘焙 R16F 图集；横纵灯向与角色转向复拍；Wanderer 45 层 | 真实角色的独立右侧阈值图；接缝与极点连续扫角 |
| 双姿态工作区、跨进程重开、槽隔离、显式零值与恢复继承 | 能真正驱动表情的样本 |
| Native、Burley 同机位开关 | 灰块与颗粒；目标平台回退 |
| 验收关卡 Win64 打包、`NPR.Face.RestoredMap` | 全项目 Cook（引擎访问冲突） |

**状态：开发中。** [验收记录](../reference/face-validation.md) · [2026-12-11 复拍归档](../reference/face-dev-validation.md) · [2026-12-10 工作记录](../reference/face-worklog.md) · [参数表](../principled/parameters.md) · [模块架构图](/generated/source/Documentation/Face/Guide/Architecture.svg)

源码：[工作区](/generated/source/Plugins/PrincipledNPR/Source/NPREditor/Private/NPRFaceEditorUI.cpp.txt) · [运行时绑定](/generated/source/Plugins/PrincipledNPR/Source/NPRRuntime/Private/NPRStyleBindingFace.cpp.txt) · [光照代码](/generated/source/Tools/Face/FaceLighting.hlsl.txt) · [SDF 响应构建](/generated/source/Tools/Face/build_face_sdf_response.py.txt)
