<!-- Generated from Documentation/outline_introduction.md. Edit the original, then run npm run docs:generate. -->

# Outline 描边

描边干一件事：把角色从背景里“框”出来。难点在于线宽到底跟谁走——跟着屏幕像素，还是跟着模型大小？这决定了你该用哪种方法。

**状态：** 基础后端、角色分组、旧单槽流程和材质槽界面**已实现并验证**；分层宽度、顶点色和贴图局部宽度**已实现但待验证**（有编译和资产记录，还缺完整图像验收）。

## 1. 实现方式对比

| | 反向壳 | 屏幕空间 |
| --- | --- | --- |
| 线从哪来 | 把模型沿法线外扩一层“壳”，只画背面 | 在画面里查找角色标记，向外扩张 |
| 宽度单位 | 厘米（模型空间） | 像素（屏幕空间） |
| 远近变化 | 远处细、近处粗，像真的有厚度 | 远近基本一样粗 |
| 局部控制 | 顶点色 R、UV0 宽度贴图 | 只能按区域整块调 |
| 统一外轮廓 | 不支持 | 支持 UnifiedSilhouette |
| 怎么选 | 想要有体积感、随透视变化的线 | 想要画面上读起来稳定的线 |

![两种描边怎样“长”出来](/images/diagrams/outline-methods.svg)

先看实拍：陈千语 30° 和 45° 侧视，每个角度两行，屏幕空间依次 1、3、6 px，反向壳依次 0.2、0.6、1.2 cm。每行只改宽度，机位、颜色和原材质都不变。注意最宽的反向壳在脸部交界处会多出线条。

![陈千语 30° 与 45° 侧视描边宽度矩阵](/generated/source/Documentation/Outline/Guide/OutlineWidthMatrix.png)

来源：UE 5.8.3，Win64、DX12 SM6，Scene Capture，脚本 `Tools/verify_outline_width_gallery.py`。[参数、哈希和像素统计](/generated/source/Documentation/Outline/Guide/OutlineWidthMatrix.json)

## 2. 方法一：反向壳

### 2.1 算法原理

复制一份辅助网格，把每个顶点沿法线往外推一点，然后只画它的背面。原模型挡住了壳的中间，只有边缘露出来——这就是线。

先算这个区域的宽度，再推顶点：

$$
w=w_\text{hull}\cdot s_\text{edge}\cdot s_\text{local}
$$

$$
\Delta\mathbf p=\mathbf n_\text{WS}\cdot w\cdot \operatorname{lerp}(1,\,c_R,\,k_c)\cdot \operatorname{lerp}\bigl(1,\,\operatorname{sat}(M_R),\,k_m\bigr)
$$

| 符号 | 含义 |
| --- | --- |
| \(w_\text{hull}\,\) | 壳宽度，单位 cm，对应 `HullWidthCm` |
| \(s_\text{edge}\,\)、\(s_\text{local}\,\) | 边缘来源倍率、最深一层的区域倍率 |
| \(\mathbf n_\text{WS}\,\) | 顶点世界法线 `VertexNormalWS` |
| \(c_R\)、\(M_R\) | 顶点色红通道、UV0 宽度贴图红通道 |
| \(k_c\)、\(k_m\) | 两个局部开关，0 关、1 开 |

\(\Delta\mathbf p\) 接到材质的 World Position Offset。举个例子：壳宽 0.1 cm，顶点红色 0.5，贴图红色 0.8，两个开关都开，实际外扩 \(0.1\times0.5\times0.8=0.04\) cm。

壳不修改原模型资产，也不碰原表面材质。普通骨骼角色用姿势跟随，复杂变形需要单独检查。

### 2.2 参数与使用

| 控制 | 默认 / 硬范围 | 说明 |
| --- | --- | --- |
| 壳宽度 | 0.1 cm；0–5 cm | 只对反向壳生效 |
| 描边颜色 | 线性 RGB (0.015, 0.008, 0.025)；每通道 0–1 | 屏幕上还会受曝光和色调映射影响 |
| 边缘来源倍率 | 1；0–4 | 轮廓和手工区域边界各一项 |
| 区域倍率 | 1；0–4 | 0 有效，表示这块不画 |
| 顶点红通道控制 | 关 | 先确认模型真的有顶点色 |
| UV0 宽度贴图 | 关，贴图为空 | 线性 Masks 类型、非虚拟 Texture2D；0 隐去，1 全宽 |

乘完两项倍率后仍要在硬范围内（壳宽 ≤ 5 cm），超了运行时会报错。贴图在顶点上读取，细节受顶点数量限制。

1. 在关卡大纲选中角色，打开 **窗口 → NPR 调制 → 通用 → 描边**。
2. 点 **使用关卡选中角色**，再点 **创建 / 打开角色级配置**。
3. 描边方式选 **反向壳 · 几何描边**，从默认 0.1 cm 开始，颜色先挑一个显眼的。
4. 在 `Meshes` 里展开组件和材质槽，用 **描边** 开关决定哪些槽参与。
5. 想让头发和衣服粗细不同，选 IndependentRegions（独立区域），在本槽 **编辑参数** 里**先勾选**要覆写的字段，再填值。只填不勾，仍然继承父级。
6. 用 **隔离** 看单个槽，再恢复全角色看遮挡和接缝。
7. 点 **保存基础预设与当前关卡**，重开关卡确认。

区域设置按“角色 → 组件 → 材质槽 → Section”继承，以最深一层勾选的字段为准，倍率不逐层相乘。

## 3. 方法二：屏幕空间

### 3.1 算法原理

辅助网格不直接画线，而是在 CustomDepth（深度）和 CustomStencil（区域编号）里留下标记。后处理材质对每个像素问一句：“我附近有没有本组角色？有的话它在不在我前面？”

先把宽度换成内部渲染分辨率下的采样半径：

$$
r=\operatorname{clamp}(w_\text{px},0,8)\cdot f_\text{res},\qquad w_\text{px}=w_\text{screen}\cdot s_\text{edge}\cdot s_\text{local}
$$

\(f_\text{res}\,\) 是引擎的 `View.ViewResolutionFraction`，让宽度按最终输出像素来读。然后在 4 圈、每圈 16 个方向上采样：

$$
\theta_d=\frac{2\pi d}{16},\qquad r_k=\frac{k}{4}r,\qquad
\mathbf{uv}_{d,k}=\mathbf{uv}+(\cos\theta_d,\sin\theta_d)\,r_k\,\mathbf s^{-1}
$$

\(d=0..15\)，\(k=1..4\)，\(\mathbf s^{-1}\,\) 是缓冲尺寸的倒数（来自 `GetSceneTextureBufferSize`，不是窗口尺寸）。最后：

$$
\text{hit}=\exists\,|S-S_\text{id}|<0.5,\qquad
\text{vis}=\bigl[\min D_\text{custom}\le D_\text{scene}+b\bigr],\qquad
C=\operatorname{lerp}(C_\text{scene},C_\text{outline},\text{hit}\cdot\text{vis})
$$

\(S\) 是采样点的 Stencil，\(b\) 是深度容差 `DepthBiasCm`，用来少画藏在前景遮挡物后面的线。当前像素本身属于本组，或采样宽度小于 0.01 时，直接保留原色。

这一步在景深之后、时间抗锯齿之前执行，所以描边也享受引擎的时间稳定处理。它不会自动识别衣服褶皱、纹理线或物体相交边。

### 3.2 参数与使用

| 控制 | 默认 / 硬范围 | 说明 |
| --- | --- | --- |
| 屏幕宽度 | 1.25 px；0–8 px | 只对屏幕空间生效 |
| 深度容差 | 0.1 cm；0–5 cm | 遮挡判断的宽容度，不是另一种线宽 |
| 描边颜色、边缘来源倍率、区域倍率 | 同反向壳 | — |

例：基础 1.25 px、边缘倍率 1、区域倍率 0.8 → 1 px。

操作和反向壳一样，只是第 3 步选 **Screen · 屏幕描边**。想要整个人物只有一条外轮廓：选 Screen Space + UnifiedSilhouette（统一外轮廓），同组设置必须一致，只允许局部关闭。

| 原材质 | 屏幕空间描边 |
| --- | --- |
| ![原材质导出图](/generated/source/Documentation/Outline/Temporal/Validation/Candidate1/Screen_Static100/000/Original.png) | ![Screen 描边导出图](/generated/source/Documentation/Outline/Temporal/Validation/Candidate1/Screen_Static100/000/Outline.png) |

来源：2026-10-17 的真实渲染导出。颜色和线宽是当时的测试设置，不代表当前默认值。

## 4. 保存与复用

- **描边预设**（`UNPROutlinePreset`）只存基础参数，可以套到别的角色。
- **角色配置**（哪些槽参与、局部覆写）存在关卡里。
- **关闭角色描边（保留配置）** 只是关掉，随时能 **启用角色描边**。
- **导出双视口 PNG** 只是截图，输出在 `Saved/NPR/Outline/Previews/`，不能代替保存。

### 旧的单槽流程还在

用于一个主骨骼网格上的受控不透明槽。练习场景是 `/Game/NPR/Maps/L_Outline_Workflow`，角色 `Outline_ControlledCharacter_Slot02`，2 号槽。点 **转换 / 更新单槽 Outline 绑定** 会创建原材质的子实例，只替换这一个槽；**恢复单槽原材质并移除绑定** 换回原材质，生成的资产不会自动删除。整角色模式不需要转换按钮，两套流程别混着用。

## 5. 实现状态与验证入口

已知限制：

- 主要面向普通不透明网格，透明和裁切材质还没接通。
- Section 只支持单 LOD、独占材质槽；共享槽和多 LOD 覆写会被拒绝。
- 没有自动折痕或遮挡边分类。辅助网格和后处理有额外开销。
- 移动平台、Nanite、复杂动画、Cook 和性能还没全面验收。

| 记录 | 覆盖 |
| --- | --- |
| [时间稳定性](/generated/source/Documentation/Outline/Temporal/Acceptance.json) | 2026-10-17，67 项有界检查 |
| [材质槽界面](/generated/source/Documentation/Outline/MaterialSlotUI.md.txt) | 2026-10-20，隔离、参数展开、对比和窗口宽度 |
| [宽度层实现](/generated/source/Documentation/Outline/WidthLayers/Implementation.json) | 分层宽度与遮罩的编译和资产记录 |
| [Surface 共存](/generated/source/Documentation/Surface/ImplementationValidation.json) | 2026-10-22，两种描边与 Surface 同时存在 |

源码：`NPROutlinePreset`、`NPROutlineActorComponent`、`NPROutlineComponent`、`NPROutlineEditorLibrary`、`NPROutlineEditorUI`。全部字段见[参数参考](../principled/parameters.md)。
