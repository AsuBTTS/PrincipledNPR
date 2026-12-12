<!-- Generated from Documentation/Hair/KajiyaKay.md. Edit the original, then run npm run docs:generate. -->

# Hair Kajiya–Kay

Kajiya–Kay 根据发丝方向、视角和主光位置计算高光带。分别调整主副两层的位置、宽度和颜色，可以形成双层高光。

**状态：已实现并验证。**

| 相机固定，主光朝向一 | 只转动主光 |
| --- | --- |
| ![UE 球体上的两条 Kajiya–Kay 高光](/generated/source/Documentation/Hair/Evidence/KajiyaTwoBands.png) | ![转动场景主光后移动的两条高光](/generated/source/Documentation/Hair/Evidence/KajiyaSunTurned.png) |

## 1. 原理

![高光跟着发轴走](/images/diagrams/hair-kk.svg)

在 UE 的几何切线空间里，\(\mathbf N=(0,0,1)\)，二维发轴 \(\mathbf D\) 来自网格切线或解码后的 RG 方向图（近零时回退到局部 X 轴）。

**视线与光照方向**　 视角偏移 \(\phi_v\) 控制视线沿发轴的偏移量，主光权重 \(\lambda\) 控制主光方向对高光的影响：

$$
\mathbf V'=\operatorname{normalize}\bigl(\mathbf V+(D_x,D_y,0)\tan\phi_v\bigr),\qquad
\mathbf L'=\operatorname{lerp}(\mathbf V',\mathbf L,\lambda),\qquad
\mathbf H=\operatorname{normalize}(\mathbf V'+\mathbf L')
$$

**分层发轴偏移**　 偏移角 \(s_i\) 让第 \(i\) 层的“等效发轴”朝法线倾斜：

$$
\mathbf T_i=\bigl(D_x\cos s_i,\ D_y\cos s_i,\ \sin s_i\bigr),\qquad
a_i=\bigl|\arcsin\bigl(\operatorname{clamp}(\mathbf T_i\cdot\mathbf H,-1,1)\bigr)\bigr|
$$

\(a_i\) 越小越亮。形状有两种：

- **Smooth Band**：以 \(a_i/w_i\) 为归一化距离，按柔和度和像素导数做平滑过渡。
- **Cosine**：经典的余弦幂，指数由半高角 \(w_i\) 定义，

$$
e_i=\frac{\ln 0.5}{\ln\cos w_i},\qquad I_i=\cos^{e_i}a_i
$$

两种形状在半高角处都约为半亮。各层乘强度、遮罩和线性颜色后相加，进入自发光。

主光在预览里用预览灯，在关卡里用 UE 同索引的 **Atmosphere Sun Light 0**；\(\lambda=0\) 时是纯视角响应。这条路径没有灯光衰减、投射阴影或纤维散射。

## 2. 参数

| 参数 | 默认 | 取值 |
| --- | --- | --- |
| 层数 | 2 | 0–4；0 关闭全部方向高光 |
| 切线偏移 | 主层 −10°、副层 +9° | −60°–60°，常用 ±20° |
| 半高宽度 | 7°、4° | 0.5°–60°，常用 3°–18° |
| 形状、柔和度 | Smooth Band；0.24、0.45 | Smooth Band 或 Cosine；柔和度 0–1 |
| 强度、染色 | 0.24、0.12；线性白 | 强度 0–8（常用 0–1），颜色每通道 0–4 |
| 遮罩、Ramp、扰动 | 空、空、0° | sRGB 贴图；扰动 0°–30°，用 UV0 红通道换成 \((2r-1)\times\) 扰动角 |
| 主光权重、视角偏移 | 1、0° | 0–1；−45°–45° |

根梢、颜色、发轴和共用高光遮罩与 Texture 共用；各层角度参数独立存储。每层最多三次纹理采样，共用 Wrap 和 Clamp 采样器。

## 3. 操作

1. 打开 **特化 → 头发，**选头发槽**，头发计算模型** 选 **Kajiya–Kay · 方向高光**，启用 Hair。
2. 选发轴来源（切线 / 副切线 / RG 方向图），按 [颜色、透射与角色覆盖](hair-integration.md) 校对 G 轴、发轴旋转和根梢坐标。
3. 先把两层设成容易区分的颜色。相机不动、切换预览灯；再转相机，确认光带和发丝的关系。
4. **应用到所选槽**，保存关卡。

## 4. 实拍、状态与验证

| 陈千语原头发 | 同机位加两层方向高光 |
| --- | --- |
| ![陈千语原头发](/generated/source/Documentation/Hair/Evidence/KajiyaChenQianyuOriginal.png) | ![陈千语头发加入两层方向高光](/generated/source/Documentation/Hair/Evidence/KajiyaChenQianyuHighlights.png) |

只启用头发槽的两层高光，发影槽保持原材质。256×256 抓帧中 1418 个像素的线性 RGB 差超过 0.03。

**已实现并验证。** 2026-12-10，UE 5.8.3、Win64 Development、RTX 4060 Laptop、DX12 SM6：

- 只转动 Atmosphere Sun Light 0，取样区的平均最大通道差 0.263495；主光权重为 0 时转灯差值为 0。主层半高宽度 10° → 3°，光带变窄、峰值保留。[GPU 读数](/generated/source/Documentation/Hair/Evidence/KajiyaMetrics.json)
- 编辑器六项用例通过，覆盖同槽切换模型保留各自参数。
- 打包后 `NPR.Hair.RestoredTextureMap+NPR.Hair.RestoredKajiyaMap` 通过。

复现：`Automation RunTests NPR.Hair.EditorWorkflow+NPR.Hair.KajiyaGPU`。生产 GPU 耗时、动画和多 LOD 稳定性需要单独测。
