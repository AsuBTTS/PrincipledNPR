<!-- Generated from Documentation/Hair/Marschner.md. Edit the original, then run npm run docs:generate. -->

# Hair Marschner

把一根发丝想成一根半透明的玻璃纤维，光有三条路可走：直接在表面反射（R）、穿过去（TT）、进去反射一次再出来（TRT）。分开控制这三条路，就能单独调表面光泽、背光透色和偏色的次高光。

**状态：已实现并验证。**

| 陈千语原头发 | 同机位加入三路散射 |
| --- | --- |
| ![UE GPU 捕获的陈千语原头发](/generated/source/Documentation/Hair/Evidence/MarschnerChenQianyuOriginal.png) | ![同角色用 Marschner 近似增加纤维光泽](/generated/source/Documentation/Hair/Evidence/MarschnerChenQianyuFiber.png) |

## 1. 原理

![一根发丝里的三条路](/images/diagrams/hair-marschner.svg)

UE 原生 Hair 已经有 R、TT、TRT，但材质里没有逐路径增益、独立方位宽度和吸收系数。我们沿用 Marschner 的角度分离和光路次序，用高斯近似和一次横截面采样，在表面材质路径里把这些控制做出来。

**1. 纵向角。** 用共用发轴 \(\mathbf T\)：

$$
\theta_i=\arcsin(\mathbf T\cdot\mathbf L),\qquad \theta_o=\arcsin(\mathbf T\cdot\mathbf V),\qquad \theta_h=\tfrac12(\theta_i+\theta_o)
$$

把两个向量投影到垂直发轴的截面上，求方位夹角 \(\phi\)，接近退化时平滑淡出。

**2. 三个叶瓣。** 毛鳞片倾角 \(\alpha\)、纵向半高宽 \(\beta\)：

| 路径 | 纵向中心 | 纵向半高宽 | 方位中心 |
| --- | --- | --- | --- |
| R | \(-2\alpha\) | \(\beta\) | 0（同方位） |
| TT | \(\alpha\) | \(\beta/2\) | \(2\gamma_t-2\gamma_i+\pi\) |
| TRT | \(4\alpha\) | \(2\beta\) | \(4\gamma_t-2\gamma_i\) |

方位中心用固定入射高度 \(h=0.5\) 估计：先由纵向差角求截面的等效折射率，再算入射角 \(\gamma_i\) 和折射角 \(\gamma_t\)，最后折回无符号夹角。设 \(a\)、\(b\) 为到纵向和方位中心的角差除以对应半高宽：

$$
G=2^{-a^2-b^2}
$$

**3. 能量与吸收。** Schlick Fresnel 近似 \(F\)，一次透射 \(A=e^{-\sigma d}\,\)：

$$
R:\ F,\qquad TT:\ (1-F)^2A,\qquad TRT:\ (1-F)^2F\,A^2
$$

TRT 一进一出加一次内反射，所以走两段光程。默认从染色后的表面线性 RGB 估计吸收：

$$
\sigma=-0.5\,\ln\bigl(\operatorname{clamp}(\mathbf C,0.001,1)\bigr)
$$

也可以手动输入 RGB 吸收系数。吸收只影响 TT 和 TRT，R 保持无色。三路乘各自增益后相加，经共用高光遮罩进入自发光。

[Marschner 等人的论文](https://graphics.stanford.edu/papers/hair/) · [UE 5.8 Substrate Hair BSDF 接口](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/UMaterialExpressionSubstrateHair-)

## 2. 参数

| 参数 | 默认 | 硬域与常用值 |
| --- | --- | --- |
| 纵向半高宽度 \(\beta\) | 10° | 1°–35°，先试 5°–16° |
| 方位半高宽度 | 25° | 3°–75°，先试 12°–40° |
| 毛鳞片倾角 \(\alpha\) | 2° | −8°–8°，先试 0°–4° |
| 折射率 | 1.55 | 1.1–2.0 |
| RGB 吸收 | 按表面色估算；手动初值 (0.18, 0.48, 1.05) | 每通道 0–8，以每单位纤维半径计；0 无吸收 |
| R、TT、TRT 增益 | 1、0.75、0.65 | 各 0–2；0 单独关掉一路 |

## 3. 操作

1. 打开 **特化 → 头发**，选槽，启用 Hair，模型选 **Marschner · 纤维散射近似**。
2. 指定发轴。转镜头、切灯光；关卡里读 **Atmosphere Sun Light 0** 的方向。
3. 想看单条路径，就把另外两路增益设 0：迎光迎镜头看 R，背光看 TT，转灯转镜头找 TRT 次高光。
4. 调纵向、方位宽度，选吸收来源。手动值越高，该通道透射越弱。
5. **应用到所选槽**，保存关卡。

已经使用 UE Hair 散射的源材质会被要求换成兼容的普通表面，避免同一槽叠两套纤维高光。

## 4. 实现状态与验证

**已实现并验证。** 2026-12-10，UE 5.8.3、Windows DX12 SM6、RTX 4060 Laptop，Editor / Game 构建、7 项编辑器用例、Win64 打包和三种模型的打包恢复测试通过。

| 受控平面中心 | GPU 线性红通道增量 | 同条件计算值 |
| --- | ---: | ---: |
| 正面主光，只开 R | 0.046509 | 0.046562 |
| 背面主光，只开 TT | 0.194824 | 0.194786 |
| 正面主光，只开 TRT | 0.036743 | 0.036723 |

示例吸收下，红通道 TT 保留约 47%，TRT 约 22%；主光从正面转到背面，R 从 0.046509 降到 0。[线性读数](/generated/source/Documentation/Hair/Evidence/MarschnerMetrics.json) · [只开 R](/generated/source/Documentation/Hair/Evidence/MarschnerR.png) · [只开 TT](/generated/source/Documentation/Hair/Evidence/MarschnerTT.png) · [只开 TRT](/generated/source/Documentation/Hair/Evidence/MarschnerTRT.png)

陈千语对照中 6171 个像素的线性 RGB 差超过 0.018。复现：`Automation RunTests NPR.Hair.MarschnerGPU`，输出在 `Saved/NPR/Hair/Marschner/`。

这是单主光方向的实时近似。真实光强与颜色、投射阴影、Groom、多重散射、连续截面采样和 TRT 焦散需要别的后端。
