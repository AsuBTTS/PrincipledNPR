<!-- Generated from Documentation/MatCap/MaterialFunction.md. Edit the original, then run npm run docs:generate. -->

# 在 UE 材质中使用 MF_MatCap

更新日期为 2026-12-03。打开内容浏览器的插件内容，在 `PrincipledNPR/MatCap` 找到 `MF_MatCap`。函数用 UE 原生材质节点完成取样、UV 变换、线性颜色处理和混合。它有两个 RGB 输出，可分别用于追加光泽或修改颜色。

![MatCap 与 Rim 同槽时的两种 Outline](/generated/source/Documentation/MatCap/MaterialFunctionEvidence/OutlineComparison.png)

三个球体使用相同材质、MatCap 权重、Rim 设置和相机。依次显示无描边、Screen Outline 和 Inverted Hull。这些图由 UE 的场景捕获和 GPU 读回生成。

## 接到材质图

1. 在像素阶段向 `CameraNormal` 输入归一化后的相机空间法线。普通材质可对 `PixelNormalWS` 做 World → Camera 变换。Substrate 的法线来自对应 BSDF 输入，切线空间法线须先转到世界空间。选择透视修正时，向 `CameraRay` 输入相反方向的相机空间 `CameraVectorWS`，即从相机指向像素。
2. 连接 sRGB 的 `Texture Object`，如示例冷色光泽贴图。把 `Weight` 设为 0.65，逐步调整贴图、缩放、偏移和旋转。着色前的计算使用线性 RGB。
3. 要保留表面的原有着色，使用 `Contribution`，把它与原自发光相加。编辑器派生的逐槽 MatCap 默认走这一条路径。可以直接连接 Unlit 的 `Emissive Color` 查看贡献。
4. 要让混合后的底色参与 BRDF，把原底色连接 `BaseColor`，再将 `BlendedColor` 接到 Default Lit 的 `Base Color`。Unlit 可以把源颜色送入同一输入，并用 `BlendedColor` 驱动 `Emissive Color`。两个输出的值分别用于各自的材质输入。

## 输入和输出

| 输入 | 默认值 | 用法 |
| --- | --- | --- |
| `CameraNormal`、`CameraRay` | `(0,0,-1)`、`(0,0,1)` | 相机空间单位向量。默认值用来查看贴图中央。调试正交视口时可使用固定射线。 |
| `Perspective` | 0 | 0 使用固定相机基底，1 使用像素视线修正。 |
| `UVScale`、`UVOffset`、`RotationDegrees` | `(1,1)`、`(0,0)`、0° | 先围绕中心缩放，接着旋转，最后位移。缩放每轴限制在 `[0.25,4]`，偏移可先尝试 ±0.2。使用 Clamp 采样。 |
| `MatCapTexture`、`MipBias` | 黑纹理、0 | 输入带 Mip 的普通 sRGB Texture2D。偏移限制在 `[0,8]`，从 0–4 试起。0 使用导数估算的原采样层级。 |
| `Tint`、`Intensity` | 线性白 `(1,1,1)`、1 | 非负的线性 RGB 染色和 `[0,4]` 倍率，乘到 MatCap 的 RGB。 |
| `MaskTexture`、`MaskUV` | 白纹理、UV0 | 用同样的 Color 采样类型读取遮罩，保留旧遮罩的 sRGB 解码。遮罩的 UV 独立于相机投影。 |
| `MaskChannel`、`MaskStrength`、`InvertMask` | R、1、0 | 通道数值 0–3 对应 RGBA，强度 0 跳过遮罩，1 采用完整遮罩。反转从 0 到 1。 |
| `Weight` | 0 | `[0,1]`。与生效后的遮罩相乘，用于插值。权重 0 保留底色，并使增量为 0。 |
| `BaseColor`、`BlendMode` | 黑、Add | 仅供 `BlendedColor` 使用，0 Replace、1 Add、2 Multiply、3 Screen。 |

令采样后的线性颜色为 `S`，基底为 `B`，有效权重为 `a`。`Contribution = a × S`。`BlendedColor` 在 `B` 与混合目标间按 `a` 插值。四个目标依次是 `S`、`B + S`、`B × S` 以及 `B + (1 − saturate(B)) × saturate(S)`。最后一种在 SDR 范围得到 Screen 的效果，并保留已经高于 1 的基底通道。

## 现有材质与复现

`NPRMatCapGraph::Add` 为派生材质连接 `MF_MatCap`，并继续使用现有纹理、染色、混合权重、法线影响和透视修正参数名。MatCap 面板和运行时逐槽参数支持 UV、Mip、强度、遮罩及混合控制。已有的内联 MatCap 材质在使用默认参数时继续沿用旧图，需要新增控制时，编辑器在派生图中接入共享函数并保留原表面及其他已应用效果。

函数资产保存在插件 Content 中。用 `Tools/create_matcap_function.py` 可以在没有该资产的工作区从原生节点生成它。已有资产按路径与归属标记识别，保留编辑过的内容。参数设计与 WebGL 验证见[第一阶段研究](../research/matcap-phase1.md)，旧版资产的 UE 5.8.4 验证见[验证记录](../reference/matcap-validation.md)。

## 本轮 UE 验证

2026-12-03 在 Windows、UE 5.8.3、RTX 4060 Laptop GPU、DX12 SM6 完成 Editor 构建与 GPU 捕获。材质函数实现前先复跑原有投影自动化，再在同一夹具下运行新函数。

| 验证 | 实测结果 |
| --- | --- |
| 既有投影和材质兼容 | 更换成函数后，原用例写出的投影、半权重、法线、透视和曝光指标与前置基线一致。同槽 Toon＋Rim 中 MatCap 的线性增量与独立参考相符。[基线](/generated/source/Documentation/MatCap/MaterialFunctionEvidence/BaselineMetrics.json) · [函数版本](/generated/source/Documentation/MatCap/MaterialFunctionEvidence/ProjectionMetrics.json) |
| 混合、UV 和 Mip | 在 Unlit 球面用 GPU 像素检查 Replace、Add、Multiply、Screen，位移 0.15 和旋转 90° 均有对应读回。Mip Bias 从 0 调到 4 后，棋盘对比指标从 0.383425 降至 0.0483482。[函数读数](/generated/source/Documentation/MatCap/MaterialFunctionEvidence/FunctionMetrics.json) |
| 受光路径 | 开灯到关灯时，Default Lit 底色混合的红通道增量从 0.450439 降至 0，Toon 自发光的增量在两档均为 0.50293。两路各自减去同灯光下的零 MatCap 基线。[函数读数](/generated/source/Documentation/MatCap/MaterialFunctionEvidence/FunctionMetrics.json) |
| Outline | 在 Default Lit Surface 上分别测试 Screen 和 Inverted Hull。两种描边都保留中心颜色、远处背景及原 MID。相对无描边，新增符合绿色判据的像素分别为 3701 和 5916。[读数](/generated/source/Documentation/MatCap/MaterialFunctionEvidence/OutlineMetrics.json) |
| 编辑器逐槽回归 | 既有 `NPR.MatCap.EditorWorkflow` 通过，覆盖真实角色材质槽、MID 参数更新、应用与恢复，以及旧版内联 MatCap 和 Toon 组合。 |

运行 `Automation RunTests NPR.MatCap.ProjectionGPU+NPR.MatCap.OutlineGPU` 可复现。截图和线性读数分别输出到 `Saved/NPR/MatCap/Projection/` 和 `Saved/NPR/MatCap/Outline/`。对照图只对原始 512 × 512 LDR 捕获做缩放和排版。光照用例覆盖方向光开关，实际投影阴影、Substrate 底色混合和 Cook 仍需独立验证。
