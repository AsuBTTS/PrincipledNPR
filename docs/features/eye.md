<!-- Generated from Documentation/Eye/Implementation.md. Edit the original, then run npm run docs:generate. -->

# Eye 眼睛

好看的二次元眼睛有层次：虹膜像沉在角膜下面，转动视角时，虹膜图案相对高光和眼白微微错开。Eye 就是把这层“深度感”做出来——**内层**（虹膜、瞳孔）按深度采样，**外层**（角膜高光）留在表面。

**状态：已实现并验证。** 范围：Windows、UE 5.8.3、DX12。包括五种示例配置、陈千语原角色素材适配、工作区实际读回和独立 Game 重开。

## 1. 实现方式对比

| 模式 | 做法 | 画面 | 什么时候选 |
| --- | --- | --- | --- |
| Flat | 原坐标，不加深度 | 和原材质一样平 | 只想调颜色、瞳孔、高光 |
| Parallax | 直线视线穿到虹膜平面 | 有内陷感，开销最小 | 大多数情况的起点 |
| Refracted | 按角膜法线和折射率弯折视线 | 侧看时内层偏移更自然 | 想要“玻璃珠”式的折射感 |
| ParallaxOcclusion（POM） | 沿视线步进高度图 | 虹膜有起伏 | 有线性高度贴图 |
| Geometry | 用模型自带的角膜壳和内层 | 真实遮挡和深度 | 模型本来就是分层几何 |

![视线穿过角膜，落在更深的虹膜上](/images/diagrams/eye-parallax.svg)

陈千语在 −40°、0°、+40° 下对比原材质、Flat、Parallax、Refracted 和 POM。每个角度都保留原眼影和头发，留意虹膜相对外层光斑的位移：

![陈千语 Eye 多视角和五种设置](/generated/source/Documentation/Eye/Validation/Character/ReferenceReuse.png)

[角色读回](/generated/source/Documentation/Eye/Validation/Character/CharacterReadback.json)

## 2. 共同基础：眼坐标

所有模式都先把视线换到统一的眼坐标里：`World Camera Vector` 投影到眼的局部 Right、Up、Forward 上，以**虹膜半径为 1**。网格 UV 分区映射成入口点 \(\mathbf P\) 的 \(xy\)，视线取反得到向内的射线 \(\mathbf D=-\mathbf V\)。

角膜拱面用一个近似：

$$
s=c\,\bigl(1-\mathbf P_{xy}\cdot\mathbf P_{xy}\bigr),\qquad c\le d
$$

\(c\) 是角膜拱高，不超过当前内陷深度 \(d\)。虹膜可以再加一个“碗”：

$$
d_\text{eff}=d+b\,\bigl(1-\operatorname{sat}(r^2)\bigr)
$$

\(b\) 是中心比边缘多凹进去的量（`IrisConcavity`），\(r\) 是到虹膜中心的距离。

内层 UV 会在虹膜孔径和纹理分区内限制位移（`MaxOffset`），掠射角附近用 `GrazingFade` 淡出，眼外区域得到低覆盖权重。外层高光走自己的 UV，不跟着内层动——这就是“两层错开”的来源。

## 3. Flat

### 3.1 原理

不做求交，直接用眼部原始局部坐标采样虹膜、瞳孔和高光。内陷深度为 0 时，其他模式也退化成这个结果。

### 3.2 参数与使用

只需要外观参数：虹膜贴图、缩放、染色、亮度和对比度（`IrisScale / Tint / Brightness / Contrast`），瞳孔（`PupilMode` 选 Baked、Ellipse 或 Texture），角膜边缘（`LimbusColor / Width / Softness`），高光（`Highlight*`）和眼白、眼睑。适合先把颜色调对，再切到有深度的模式。

## 4. Parallax

### 4.1 原理

视线沿直线进入，在深度 \(d\) 处与虹膜平面相交：

$$
\mathbf Q=\mathbf P+t\,\mathbf D,\qquad t=\frac{-d-P_z}{D_z}
$$

横向偏移量：

$$
\Delta=\frac{(s+d)\,\mathbf D_{xy}}{-D_z}
$$

例：虹膜半径 0.55 cm、\(d=0.30\) 时，物理内陷约 0.165 cm。35° 视角的中央样本偏移约 \(0.30\times\tan35^\circ=0.210\) 个半径，最终输出再经过掠射衰减、偏移上限和圆形孔径保护。带凹面时更新两轮半径。

### 4.2 参数与使用

| 参数 | 单位 / 硬域 | 默认 / 推荐 |
| --- | --- | --- |
| `IrisDepth` | 虹膜半径比 [0, 1] | 0.30 / 0.15–0.45 |
| `IrisConcavity` | 半径比 [0, 0.5] | 0 / 0–0.15 |
| `CorneaCurvature` | [0, 1] | 0.20 / 0.10–0.35 |
| `MaxOffset` | 虹膜直径 UV [0, 0.5] | 0.22 / 0.10–0.28 |
| `GrazingFade` | 视线余弦 [0.01, 1] | 0.24 / 0.15–0.35 |

快速比较内陷比：0、0.15、0.30、0.45 各看一次。

## 5. Refracted

### 5.1 原理

用解析的角膜法线让视线在入口处弯折：

$$
\mathbf N_c=\operatorname{normalize}(2c\,P_x,\ 2c\,P_y,\ 1),\qquad
\mathbf D=\operatorname{refract}\Bigl(-\mathbf V,\ \mathbf N_c,\ \frac{1}{\eta}\Bigr)
$$

之后的求交和 Parallax 一样。\(\eta=1\) 时折射退化为直线，结果与 Parallax 一致。真实角膜的曲面交点和透射轮廓由模型决定，这里是单槽近似。

### 5.2 参数与使用

在 Parallax 的参数之上加 `CorneaIOR`：无量纲 [1, 1.6]，默认 1.376，推荐 1.30–1.45。侧视时比较 Parallax 和 Refracted，折射会让内层的移动更“粘”在角膜曲面上。

## 6. ParallaxOcclusion（POM）

### 6.1 原理

在 \(d\) 之上叠加高度图：所选通道的值乘以 \(d\) 加到深度上（值越大越内陷）。沿射线按视角分配步数采样，找到第一次穿越，在两次采样之间插值。循环固定使用入口处的梯度来控制 mip；图集采样限制在边界内半个纹素。

### 6.2 参数与使用

| 参数 | 说明 |
| --- | --- |
| `DepthMap` / `DepthMapChannel` | 线性高度纹理，必须提供；选一个 RGBA 通道 |
| `POMMinSteps` / `POMMaxSteps` | [4, 48]，默认 8 / 24；最小不超过最大 |

图集边缘留好 mip 填充，远景会更稳定。

## 7. Geometry

### 7.1 原理

材质不做任何求交，直接用模型自带的角膜壳和内层几何——遮挡和深度都是真的。材质不会为你创建角膜壳。

### 7.2 参数与使用

只适用于本来就是分层几何的眼睛模型。外观参数照常可调；深度相关参数不生效。独立测试场景的实体分层结果见 [Demo 实测](../reference/eye-demo.md)。

## 8. 操作步骤

1. 选中角色，打开 **特化 → 眼睛**，点 **读取角色**。在右侧列表选眼睛材质槽，行尾 **隔离** 只影响预览副本，和 **隔离当前槽** 同步。
2. 在左侧指定 UV 通道、单眼区域，或 **共享双眼槽** 的两个分区。按模型设置眼局部朝外和朝上轴；眼骨可选，空值用网格组件空间。
3. 选 Style Profile 或直接配置当前槽，启用 Eye 并选模式。
4. 用 **近看**、**左转 40°** / **右转 40°**、**转动预览灯** 和原材质对比检查；**切换深度调试** 看覆盖、深度和偏移。
5. 点 **应用，**保存关卡**。恢复继承** 清除当前眼的局部覆写；关闭 Eye 或选 Inherit 会保留绑定前的材质。

高光模式有三种：Fixed、ViewAligned 走线性 HDR 自发光；Lit 调制兼容源材质的镜面通路，由灯光和材质一起决定。原材质已有的 MatCap 或高光仍由原图控制，两者重叠时在 Eye 或源材质里调权重。眼睑暗化作用于虹膜和眼白底色，原角色的眼影槽和眼睑几何继续负责遮挡。

### 适配已有眼睛素材：陈千语

`SKM_Chen` 的两个主虹膜和多块小亮斑都在槽 8，双眼 UV0 重叠，可以共用一份 Eye 风格（要分开控制，需要资产作者提供可区分的 UV 分区）。槽 5 的 `MI_Eye_Shadow` 继续独立使用。

1. 在试验关卡副本里，把槽 8 设为 `/Game/NPR/EyeDemo/Reference/MI_NPREyeChen_Source`。它继承参考 `MI_Chen_Eye`，把源虹膜的 `Height Ratio_BaseColor` 设为 0、保留原亮斑分支，于是虹膜视差完全交给 Eye。
2. 打开 Eye 面板，选槽 8，指定 `SP_NPREyeChen`：直接读原来的 `T_actor_chen_iris_01_D`，用烘焙瞳孔，`T_Eye.G` 作为高度。
3. 按角色朝向设置眼轴（参考场景从世界 +Y 正视相机，要换算到组件或眼骨局部），同机位比较 POM、Flat 和原材质，先调深度和图集范围，再校准明暗。

## 9. 实现状态与验证入口

**已实现并验证。** 原材质颜色通过兼容根节点接入：支持 Unlit、常规表面和声明的直接 Substrate 单层节点，复杂根节点会提示。实际受光高光在有受光通路的材质上验收。

| 记录 | 覆盖 |
| --- | --- |
| [UE 光路原型](../reference/eye-optics.md) | GPU 求交与高度迭代 |
| [平面、曲面与分层关卡](../reference/eye-demo.md) | 五种后端与实体分层 |
| [编辑器及打包验收](../reference/eye-integration.md) | 工作区读回与独立 Game 重开 |
| [参数与资源契约](../developer/eye-parameters.md) | 全部语义、单位、默认值和依赖 |

源码：`NPREyeParameters`（语义）、`NPREyeBinding`（角色数据）、`NPREyeMaterial`（写 MID）、`UNPRStyleBindingComponent`（槽位与恢复）、`NPREyeMaterialBuilder`（派生源图）；材质函数 `MF_NPREyeAppearance`（着色与合成）和 `MF_NPREyeOptics`（求交与高度迭代），都在常规表面材质的像素阶段执行。
