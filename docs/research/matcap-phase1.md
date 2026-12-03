<!-- Generated from Documentation/MatCap/Research/Phase1.md. Edit the original, then run npm run docs:generate. -->

# MatCap 第一阶段研究与参数设计

2026-12-03。我们用同一球体和相机对照 MatCap 参数，确定操作含义、建议范围及进入 UE 实现前要验证的接口。研究基线为 [Issue #5](https://github.com/AsuBTTS/PrincipledNPR/issues/5) 与 [现有 MatCap 分支提交 7ae09d6](https://github.com/AsuBTTS/PrincipledNPR/commit/7ae09d621d911365b6fafe6e9ec960b68d0aa39b)。

## 1. 原理与参考实现

MatCap 把球形贴图中预绘制的反光或阴影当作查找表。正对相机的表面通常取贴图中央，倾斜的面向边缘取样。它能在头发上画亮带，也能给金属画窄光斑、给布料画宽而柔和的光泽。高光会随观察方向在曲面上移动，贴图里的环境、灯光位置和遮挡都由作者绘制。把同一层高光与原材质高光叠加时，可能出现两个亮斑，偏移或增大权重也可能暴露贴图边缘。该模型不计算光线遮挡、物理反射和各向异性切线响应。

| 参考 | 实现分工与设计取舍 |
| --- | --- |
| [Unity Toon Shader MatCap](https://github.com/Unity-Technologies/com.unity.toonshader/blob/a04621d8ea682de3a0ae760c12e150d76430992d/com.unity.toonshader/Documentation~/MatCap.md#material-capture-matcap-settings) | 提供相机模式、旋转稳定、专用法线、Mip 模糊、Add 与 Multiply。它能调 MatCap 在阴影中的比例。我们把投影稳定与美术 UV 调整分别定义，阴影选项取决于 UE 后端能否提供对应信号。 |
| [lilToon 投影](https://github.com/lilxyzw/lilToon/blob/e698a2f791bd28dd1aabf227c74f14bedeca3587/Assets/lilToon/Shader/Includes/lil_common_functions.hlsl#L506-L521) · [采样和混合](https://github.com/lilxyzw/lilToon/blob/e698a2f791bd28dd1aabf227c74f14bedeca3587/Assets/lilToon/Shader/Includes/lil_common_frag.hlsl#L1409-L1454) | 根据相机方向或像素视线构造正交基底。相机上轴可替换成世界上轴，着色阶段还能访问项目自己的灯光颜色和阴影量。其第二层有独立参数。我们保留项目现有透视修正，之后再验证滚转稳定与层叠。 |
| [Poiyomi 10.0 MatCap](https://www.poiyomi.com/10.0/shading/matcap) | 提供多种投影、四个独立区块、RGBA 遮罩、颜色/灯光混合、亮度和独立自发光控制。把独立光泽与底色处理视为不同用途，能避免艺术家误把一个强度滑块当作全部效果的开关。 |

已有分支使用一个逐槽 MatCap 层，提供启用、纹理、线性 RGB 染色、权重、UV0 红通道遮罩、表面法线影响和透视修正。它在传统材质或直接连接的 Substrate 节点追加线性自发光。已保存的 `MatCapWeight` 为 `[0,1]`，新槽默认 0。既有材质图、旧遮罩的 sRGB 解码和已保存权重都按现有含义兼容。[使用说明与实现](../features/matcap.md) · [既有 UE 验证](../reference/matcap-validation.md)

## 2. 候选计算顺序

1. 按表面法线影响，在顶点平滑法线和材质表面法线间插值并归一化，再从世界空间转到相机空间。透视模式可按从像素指向相机的射线修正取样基底。正交下每条射线方向相同，修正量应为零。
2. 取投影法线的 X 和负 Y，对应 U 向右、V 向下。以纹理中央为轴，先缩放，再旋转，最后加偏移。超出范围用 Clamp 取边缘颜色，纹理边缘因此宜留柔和且连续的颜色。UV 乘 2 会缩小模型上可见的光斑。给 U 加正偏移会向纹理右侧采样，同一图案会在球面上向左移动。
3. 采样纹理 RGB，计算线性光泽色 `S = TextureRGB × Tint × Intensity`。遮罩独立使用网格 UV0。空遮罩取 1。有效覆盖率为 `a = Weight × lerp(1, MaskChannel, MaskStrength)`，反转在插值前应用，有效关闭则覆盖率为 0。
4. 要改变底色时，先算混合目标 `F`，再算 `lerp(B, F, a)`。若选择独立光泽，只将 `a × S` 加到已有自发光。以下公式以非负线性 RGB 为输入。

| Blend Mode | 混合目标 F | 可见变化 |
| --- | --- | --- |
| Replace | `S` | 用手绘色替换底色，权重控制覆盖范围。 |
| Add | `B + S` | 黑色零贡献，可产生 HDR。 |
| Multiply | `B × S` | 白色保持底色，黑色压暗，倍率大于 1 可以变亮。 |
| Screen | `B + (1 − saturate(B)) × saturate(S)` | SDR 区间近似常见滤色，已高于 1 的底色通道保留。 |

强度调整光泽输入，混合权重调整该操作的覆盖率。Add 下两者乘积等效，独立加法界面可以将强度放到高级区。Multiply 下强度 0 使参与覆盖的区域变黑，权重 0 才复原。选择 HDR Add 后，最终显示亮度仍受曝光、色调映射及其他后处理影响。额外的 Brightness 倍率和 Intensity 重复，暂不另设入口。

## 3. 参数空间

这里的范围是设计提案。现有字段沿用正式契约，新字段须经过 UE 接线与资产兼容检查才能发布。数值均须有限。纹理、采样、染色与混合默认按材质槽应用。

| 阶段 | 参数 | 默认值 | 硬范围与推荐范围 | 语义和约束 |
| --- | --- | --- | --- | --- |
| 现有 | Enable / Texture | 关 / 空 | 开关 / 普通非虚拟颜色 Texture2D，sRGB 开 | 启用时必须提供有效贴图。生产接口仍拒绝启用加空贴图。实验把空贴图显示为原表面，用来观察无贡献。 |
| 现有 | Tint | 线性白 | RGB 各通道 `[0,1]` | 乘到解码后的纹理，忽略 Alpha。 |
| 现有 | Weight | `0` | `[0,1]`，首次预览可从 `0.65` 试起 | 与遮罩共同决定覆盖。零值有效。已保存值保持原义。 |
| P0 | Intensity | `1` | 倍率 `[0,4]`，推荐 `[0.5,2]` | 混合前放大线性光泽。可见上限取决于贴图和曝光。 |
| P0 | Scale XY / Offset XY | `(1,1)` / `(0,0)` | 每轴 `[0.25,4]` / `[-0.5,0.5]`，常用 `[0.5,2]` / `[-0.2,0.2]` | 缩放绕中心，偏移以归一化 UV 为单位。0 缩放会让对应轴退化成一条采样线。 |
| P0 | Rotation | `0°` | 以度显示，规范化到 `[-180°,180°)`，常用 ±90° | 正值把右向采样轴绕中心转向 +V。底层数值可存弧度，避免和相机滚转补偿共用参数。 |
| P0 | Blur | `0` | Mip 偏移 `[0,8]`，先尝试 `[0,4]`，有效上限取决于纹理的已加载层级 | 每增加 1 级，纹理分辨率约减半。生产优先验证导数驱动的普通采样加正 Mip Bias。实验使用绝对 Mip 级控制变量。无 Mip 的贴图不显示该控制。 |
| P0 | Lighting Integration / Blend Mode | 自发光叠加 / Add | 自发光叠加或表面底色，后者候选四种混合 | 着色模型和实际接线决定可选项。切换不应将存档静默转成其他路径。 |
| 现有 / P0 | Mask Texture / Mask Channel / Mask Strength | 空 / R / `1` | 普通非虚拟 Texture2D / RGBA / `[0,1]` | UV0 取指定通道。旧遮罩保持 sRGB 解码，数据遮罩建议显式支持 sRGB 关闭的导入方式后再启用。影响为 0 时绕过遮罩，黑色全强度移除本层。 |
| 现有 | Normal Influence / Perspective | `1` / `0` | 均为 `[0,1]` | 分别控制投影法线和离轴修正，对着色模型原有法线输入无写入。 |
| 后续 | Flip XY / Projection Mode / Roll Correction | 关闭 / 常规 / 关闭 | 两轴布尔 / 投影枚举 / 布尔 | 翻转放到旋转之前。滚转稳定需要世界上轴投影及接近极点时的退化处理。反射方向投影可用于金属偏斜，双眼一致性另验。 |
| 后续 | Lighting Influence / Shadow Influence | 未启用 | 若后端具备独立信号，均为 `[0,1]` | 需要真实灯光与可见度输入。采用 Base Color 路径时接受模型原本的受光方式，不额外暴露无对应效果的比例。 |
| 后续 | Normal Map / Normal Strength / Backface Mask / Invert | 空 / `1` / 关闭 / 关闭 | 专用切线法线与倍率 `[0,2]` / 布尔 | 专用法线独立于材质受光，需验证切线、镜像 UV 和双面。反转只适用于有遮罩的槽。 |
| 后续 | Contrast / Saturation / Hue／Base Color Influence／Emission Strength | 中性 | 先独立论证 | 对比度需要定义枢轴和负值处理，饱和度和色相需要确定色彩空间。独立自发光路径上 Emission Strength 会与 Intensity 重叠，暂用同一倍率。 |
| 后续 | Multi-layer / Layer Order | 一层 | 若验证通过，先限制为两层 | 通用编辑可按数组顺序逐层混合。两层纯 Add 在线性域可交换，含 Replace／Multiply 则一般不可交换。每层的额外采样与 Shader Permutation 分开度量。 |

## 4. UE 着色模型与信号边界

| 着色路径 | 可以验证的接入点 | 需要检查的表现 |
| --- | --- | --- |
| Default Lit | 常规 Base Color 或保留原自发光再 Add | 改底色让 BRDF 继续处理照明。金属材质的 Base Color 还参与镜面反射颜色，因此不能把它理解为只给漫反射染色。检查多个 Metallic 与 Roughness 组合，以及高光重复。 |
| Unlit | 最终可见颜色走 Emissive。可选择独立光泽相加，或显式用原输出做 B 进行四种混合 | 比较固定曝光下的 HDR 值和后处理。没有普通材质直接受光与投影明暗可供比例控制。 |
| 项目 Substrate Toon / Slab / Shading Models | 已有派生图能在适用根节点叠加 Emissive。候选底色由对应根的 Albedo／Diffuse 输入接入 | 先测试直接连接的 Toon 模型，比较亮暗部、Rim 共存和法线保留。随后验证 Slab 以及复杂层图是否有明确插入点。 |
| Hair / Cloth / Eye 等专用模型 | 依据该模型暴露的数据及根材质图判断 | 普通头发、金属和布料贴图可采用同一个 MatCap 算法。引擎专用着色模型、双面或透明资产单独做兼容验证。 |

候选只使用普通 Surface 材质节点可获得的输入。当前 MatCap 分支的节点没有可用于独立控制每盏灯或投影阴影的可见度输入。自发光的局部贡献不会因为直射光被遮挡而自动乘上同样的系数，间接光、色调映射和 Bloom 则可能改变最终画面。若要做可调的真实阴影响应，必须先找到支持的后端信号，再分别验证前向和延迟路径。手绘遮罩仍适合控制某个部位的光泽范围。[UE 着色模型](https://dev.epicgames.com/documentation/en-us/unreal-engine/shading-models-in-unreal-engine) · [UE 自发光输入](https://dev.epicgames.com/documentation/unreal-engine/using-the-emissive-material-input-in-unreal-engine?lang=en-US) · [UE 纹理采样参数](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/UMaterialExpressionTextureSample?application_version=5.8)

## 5. 实际球体测量

Windows 上的 Edge WebGL 2 使用 AMD Radeon 610M、ANGLE D3D11。片元着色器求射线与单位球的真实交点，使用球面法线与 UV 在 GPU 采样。球体输出为 257 × 257，输入纹理为 256 × 256。我们在 RGBA32F 帧缓冲读线性 RGB，另导出便于查看的 sRGB 对照图。光照对照用简化 Lambert 光照隔离混合顺序，并不模拟 UE 的着色系统。实验纹理由程序生成。

![GPU 球体对照，包括光泽纹理、UV 调整、Mip 和遮罩](/generated/source/Documentation/MatCap/Research/Evidence/SphereComparisons.png)

| 对照 | GPU 读回与可见影响 |
| --- | --- |
| 关闭和权重 | 灰贴图 Replace 的中心红通道随权重 `0 / 0.5 / 1` 得到 `0.2200 / 0.3610 / 0.5020`，半权重等于两端的中点。 |
| 四种混合 | 同一中心像素全权重的红通道为 Replace `0.5020`、Add `0.7220`、Multiply `0.1104`、Screen `0.6115`。Add 的强度 4 输出 `2.2278`，Multiply 的强度 0 为黑色。 |
| 缩放、位移和旋转 | 同一点的 U 从 `0.6650` 变到横向缩放 2 后的 `0.8300`。加 `0.15` 偏移后为 `0.8156`。旋转 90° 后原 U 成为 V。较大缩放和偏移组合触发 Clamp。 |
| Mip 模糊 | 高频格在 Mip `0 / 2 / 4` 时，中心区域相邻像素的平均红通道差为 `0.2881 / 0.1379 / 0`，Mip 4 已失去网格。推荐从较低级别开始。 |
| 法线和透视 | 表面法线影响 `0 / 0.5 / 1` 对应中心 U `0.5000 / 0.6921 / 0.8549`。离轴透视修正把选定像素 U 从 `0.4150` 移到 `0.5020`，正交对照不变。 |
| 遮罩和受光 | R 通道只影响对应半球，G 通道改为上下半球。遮罩影响 0.5 留下半量混合。改变模拟灯光后，底色路径的增量为 `0.2411 → 0.4563`，独立 Add 路径均为 `0.5020`。 |

十项 GPU 断言均通过。详见 [线性读数](/generated/source/Documentation/MatCap/Research/Evidence/Measurements.json)、[实验页面源码](/generated/source/Documentation/MatCap/Research/SphereLab.html.txt) 和 [测量脚本](/generated/source/Documentation/MatCap/Research/measure-sphere.mjs.txt)。在本地浏览器直接打开 `SphereLab.html`，从双光斑切换到高频网格或 UV 渐变，再逐个改变参数。普通本地文件访问即可运行。自动捕获使用开启 WebGL 硬件加速的独立浏览器配置，然后用 Node.js 22+ 运行 `node measure-sphere.mjs <本地 DevTools 端口>`。

本轮实测范围是 WebGL 球体。现有的 UE 分支验证可作为逐槽 Additive 基线。下一轮需要在 UE 受控关卡复测 UV、Mip Bias、底色混合、曝光和投影阴影，同时检查转成 Substrate Toon 后的输入路径与相同材质槽上的 Rim。层级、滚转、透明和真实光照影响仍需要各自的可重复实验。
