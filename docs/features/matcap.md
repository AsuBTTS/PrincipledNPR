<!-- Generated from Documentation/MatCap/使用说明与实现.md. Edit the original, then run npm run docs:generate. -->

# MatCap 光泽

MatCap 的思路很朴素：拿一张画好的“光泽球”，表面朝哪儿，就去球上对应的位置取颜色。正对镜头取中心，越侧越靠边。金属反光、柔和亮面、手绘高光，一张贴图就能搞定，而且完全不依赖场景灯光。

**状态：已实现并验证。** 2026-11-14 至 15 在 UE 5.8.4 验证了逐槽预览、应用、关卡重开和 Win64 打包运行；2026-12-03 在 UE 5.8.3 验证了风格接入、原生窗口、GPU 投影、描边共存和打包后恢复。

## 1. 实现方式对比

| | 逐槽 MatCap 页 | 在材质图里接 `MF_MatCap` |
| --- | --- | --- |
| 做法 | 编辑器从原材质派生，自动接入光泽 | 自己在材质图里连函数 |
| 混合方式 | 独立自发光（默认），或混合表面颜色 | `Contribution` 和 `BlendedColor` 两个输出任选 |
| 预览和保存 | 有隔离、原材质对比、Style Profile、逐槽保存 | 自己管 |
| 怎么选 | 给角色加一层光泽，选它 | 手搭材质、需要特殊接线时用 |

两条路是同一套投影和混合，只是谁来接线不同。

## 2. 方法一：逐槽 MatCap 页

### 2.1 算法原理

![用表面朝向查一张光泽球](/images/diagrams/matcap-projection.svg)

**从法线到 UV。** 先按“表面法线影响” \(n\) 在几何法线和材质表面法线之间插值，转到相机空间（X 右、Y 上、Z 前）：

$$
\mathbf N=\operatorname{toCam}\bigl(\operatorname{normalize}(\operatorname{lerp}(\mathbf N_\text{vert},\mathbf N_\text{surf},n))\bigr),\qquad
\mathbf R=-\operatorname{toCam}(\mathbf V_\text{cam})
$$

**透视修正。** 透视视口里，画面边缘的实际视线和镜头正前方有夹角。开启修正后按每个像素的视线旋转取样基底：

$$
\mathbf P=\mathbf N_{xy}-\mathbf R_{xy}\,\frac{\mathbf N\cdot\mathbf R+N_z}{\max(1+R_z,\,0.001)},\qquad
\mathbf Q=\operatorname{lerp}(\mathbf N_{xy},\mathbf P,p)
$$

$$
\mathbf{uv}=\bigl(0.5+0.5\,Q_x,\ 0.5-0.5\,Q_y\bigr)
$$

\(p\) 是透视修正系数。\(\mathbf R=(0,0,1)\) 时 \(\mathbf P=\mathbf N_{xy}\,\)，画面中心不变。

**混合。** 默认的独立自发光路径：

$$
\mathbf C=T(\mathbf{uv})\cdot\mathbf t\cdot m\cdot a,\qquad E=E_\text{old}+\mathbf C
$$

\(T\) 是光泽贴图，\(\mathbf t\) 染色，\(m\) 遮罩（UV0 取样），\(a\) 权重。举例：关掉透视修正，相机空间法线 \(xy=(0.5,0)\) 取样在 \(\mathbf{uv}=(0.75,0.5)\)；该点线性 RGB 是 (0.8, 0.4, 0.2)，白色染色，遮罩和权重都是 0.5，那么加到自发光的就是 (0.2, 0.1, 0.05)。

线性加法有个好处：权重为 0 时完全回到原材质，而且能和 Toon、Rim 独立调。选 **混合表面颜色** 时，则在底色处按权重和遮罩做 Replace、Add、Multiply 或 Screen 插值，结果参与原有照明。

### 2.2 参数与使用

| 面板名称 | 默认 | 范围 | 作用 |
| --- | --- | --- | --- |
| 启用 MatCap | 关 | 开 / 关 | 关闭时权重写 0，保留贴图和参数 |
| 光泽贴图 | 空 | sRGB Texture2D，启用前必填 | 边缘 Clamp 采样 |
| 混合权重 | 0 | [0, 1]，从 0.65 试起 | 语义 ID `MatCapWeight` → `NPR_MatCapWeight` |
| 染色 | 线性白 | 每通道 [0, 1] | 逐通道乘到贴图 |
| 遮罩 | 空 | sRGB Texture2D，UV0 | 黑色去掉光泽，白色保留 |
| 表面法线影响 | 1 | [0, 1] | 0 用几何法线，1 用材质法线 |
| 透视修正 | 0 | [0, 1] | 模型移到画面边缘时最明显 |
| UV 缩放 / 偏移 / 旋转 | (1,1) / (0,0) / 0° | [0.25, 4] / [-0.5, 0.5] / [-180°, 180°] | 先缩放，再旋转，最后平移 |
| Mip 模糊 / 光泽强度 | 0 / 1 | [0, 8] / [0, 4] | 正偏移取更模糊的层级 |
| 遮罩通道 / 影响 / 反转 | R / 1 / 关 | RGBA / [0, 1] / 开关 | 影响为 0 或无遮罩时整槽生效 |
| 光照集成 / 混合方式 | 独立自发光 / Add | Replace、Add、Multiply、Screen | 混合表面颜色时参与原照明 |

两张贴图都要求开 sRGB、非虚拟纹理、非 Normal Map。

1. 想先玩示例，打开关卡 `L_MatCapDemo`。选中角色或静态网格，打开 **通用 → MatCap**，点 **读取选中角色**。
2. 在 **Mesh / 材质槽** 里选目标，或直接点预览里的模型。先 **隔离当前槽** 确认范围，再 **显示全部材质** 看全貌。
3. 选一张 **光泽贴图**（比如 `T_MatCapCool`），勾选 **启用 MatCap**，权重设 0.65。先保持白色染色和空遮罩，看清贴图本身的形状。
4. 打开原材质对比：左边原材质，右边当前效果。如果这个槽已经有 Toon 或 Rim，把权重拨到 0 再拨回 0.65，就能单独看出 MatCap 的贡献。
5. 要共享参数，在 **Style Profile** 里选资产和材质类别：**读取风格** 载入，**保存风格默认值** 写回（没选资产会弹出创建对话框）。**恢复默认值** 回到插件默认。
6. 点 **应用到所选槽**，保存关卡。关闭效果也是同样的流程：取消启用后应用，参数会保留。

![MatCap 原生窗口中同一球体的原材质和冷色光泽预览](/generated/source/Documentation/MatCap/Evidence/GuideSphereComparison.png)

左边原材质，右边 `T_MatCapCool`、权重 0.65：红蓝格纹还在，左上和左下多了冷色光泽。

| 冷色贴图 `T_MatCapCool` | 暖色贴图 `T_MatCapWarm` |
| --- | --- |
| ![倒角模型使用冷色 MatCap](/generated/source/Documentation/MatCap/Evidence/GuideBeveledCool.png) | ![同一倒角模型使用暖色 MatCap](/generated/source/Documentation/MatCap/Evidence/GuideBeveledWarm.png) |

同一倒角模型、同一相机和灯光，只换贴图。倒角和平面朝向不同，取样位置也不同。

**运行时：** 蓝图或 C++ 调用 **Set Mat Cap Parameters**（目标 Mesh、槽号、完整的 `FNPRMatCapParameters`），**Apply Mat Cap Profile** 从风格读参数，**Apply Configured Mat Cap** 恢复关卡里保存的值。字段不合法、启用时贴图为空或槽材质已被替换，都会返回失败和原因。

## 3. 方法二：在材质图里接 MF_MatCap

### 3.1 算法原理

`MF_MatCap`（插件内容 `PrincipledNPR/MatCap`）就是方法一用的同一个函数，全部由 UE 原生节点组成。它有两个 RGB 输出。设采样后的线性颜色为 \(S\)、底色为 \(B\)、有效权重为 \(a\)：

$$
\text{Contribution}=a\,S,\qquad
\text{BlendedColor}=\operatorname{lerp}(B,\ X,\ a)
$$

| BlendMode | 目标 \(X\) |
| --- | --- |
| 0 Replace | \(S\) |
| 1 Add | \(B+S\) |
| 2 Multiply | \(B\cdot S\) |
| 3 Screen | \(B+(1-\operatorname{sat}(B))\cdot\operatorname{sat}(S)\) |

最后一种在 SDR 范围内就是 Screen，同时保留已经高于 1 的底色通道。

### 3.2 参数与使用

1. 往 `CameraNormal` 接归一化的相机空间法线（普通材质对 `PixelNormalWS` 做 World → Camera；Substrate 用对应 BSDF 的法线输入，切线空间先转世界空间）。要透视修正，往 `CameraRay` 接取反的相机空间 `CameraVectorWS`。
2. 接一张 sRGB 的 `Texture Object`，`Weight` 设 0.65，再调缩放、偏移和旋转。
3. 想保留原着色：把 `Contribution` 加到原自发光上（逐槽 MatCap 默认就是这样）。
4. 想让混合后的底色参与 BRDF：原底色接 `BaseColor`，`BlendedColor` 接到 Default Lit 的 `Base Color`。

| 输入 | 默认 | 说明 |
| --- | --- | --- |
| `CameraNormal`、`CameraRay` | (0,0,-1)、(0,0,1) | 相机空间单位向量 |
| `Perspective` | 0 | 0 固定基底，1 像素视线修正 |
| `UVScale`、`UVOffset`、`RotationDegrees` | (1,1)、(0,0)、0° | 缩放每轴 [0.25, 4] |
| `MatCapTexture`、`MipBias` | 黑、0 | 偏移 [0, 8] |
| `Tint`、`Intensity` | 线性白、1 | 强度 [0, 4] |
| `MaskTexture`、`MaskUV`、`MaskChannel`、`MaskStrength`、`InvertMask` | 白、UV0、R、1、0 | 遮罩 UV 独立于投影 |
| `Weight` | 0 | [0, 1]，0 时增量为 0 |
| `BaseColor`、`BlendMode` | 黑、Add | 只给 `BlendedColor` 用 |

没有该资产的工作区可以用 `Tools/create_matcap_function.py` 从原生节点重建。

![MatCap 与 Rim 同槽时的两种 Outline](/generated/source/Documentation/MatCap/MaterialFunctionEvidence/OutlineComparison.png)

同材质、同 MatCap 权重和 Rim 设置，依次是无描边、Screen 描边和反向壳描边。

## 4. 实现状态与验证入口

**已实现并验证。** 限制：

- 支持 Opaque 和 Masked，含传统材质属性、直接连接的 Substrate Toon、Slab 和 Shading Models。复杂 Substrate 分层和半透明需要另外接入。
- 每槽一层按相机方向取样的光泽。用 Material Attributes 的派生图只支持独立自发光。
- 双目视差、头发专用坐标、动画、多 LOD、自动曝光过渡和其他平台还要专项验证。
- 角色材质已经内置 MatCap 时，沿用原入口调整；只有需要额外一层光泽时才在这里启用。

| 记录 | 覆盖 |
| --- | --- |
| [MatCap 验证记录](../reference/matcap-validation.md) | 2026-11-14 至 15：投影、法线贴图、透视、曝光、Toon/Rim 叠加、打包；最终回归与复现命令 |
| [MF_MatCap 验证](../reference/matcap-material-function.md) | 2026-12-03：混合、UV、Mip、受光路径、描边共存的 GPU 读数 |

源码：`NPRMatCapGraph`（节点构造）、`NPRMatCapMaterialBuilder`（派生）、`NPRMatCapEditorUI`（页面）、`FNPRMatCapParameters` 与 `UNPRStyleBindingComponent`（校验和运行时）。
