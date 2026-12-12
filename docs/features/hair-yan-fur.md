<!-- Generated from Documentation/Hair/YanFur.md. Edit the original, then run npm run docs:generate. -->

# Hair Yan Fur

动物毛和人发最大的区别在“芯”里：毛发中心有一层髓质，光进去会被打散。Yan Fur 在 Marschner 的外层纤维里再套一个同轴的髓质圆柱，把原本集中的透射光摊成更宽、更柔的散射。

**状态：已实现并验证。**

| 短毛网格，髓质半径 0 | 同一网格，髓质半径 0.75 |
| --- | --- |
| ![UE GPU 捕获的无髓质短毛网格](/generated/source/Documentation/Hair/Evidence/YanFurTuftNoMedulla.png) | ![打开髓质散射后的同一短毛网格](/generated/source/Documentation/Hair/Evidence/YanFurTuftWithMedulla.png) |

## 1. 原理

![在发丝里再套一层髓质](/images/diagrams/hair-yan.svg)

Yan 等人 2015 年的双圆柱模型分别表示皮质和髓质，2017 年的模型保留 R、TT、TRT，并用 TTˢ、TRTˢ 表示主要的髓质散射。我们采用同折射率的内外层和固定光路几何，复用 [Marschner](hair-marschner.md) 的角域和折射计算。

**多少光会穿过髓质？** 髓质半径比 \(r\)：沿截面均匀分布的入射点里，比例 \(r\) 会穿过髓质。穿过时的平均弦长是 \(\pi r/2\)，加上纵向斜率：

$$
d_m=\min\Bigl(d,\ \frac{\pi r}{2\cos\theta_d}\Bigr),\qquad d_c=d-d_m
$$

\(d\) 是外层模型里的一段光程，分母带掠射保护。

**髓质吃掉多少、散出多少？** 吸收 \(\sigma_a\)（RGB）、散射 \(\sigma_s\)，总消光 \(\sigma_t=\sigma_a+\sigma_s\)，\(A=e^{-\sigma_t d_m}\,\)。直达的 TT 乘 \(A\)，TRT 乘 \(A^2\)，再按 \(r\) 和 \(1-r\) 与只穿皮质的情况混合。R 不进髓质。

$$
TT^{s}\propto\frac{\sigma_s}{\sigma_t}(1-A),\qquad TRT^{s}\propto\frac{\sigma_s}{\sigma_t}(1-A^2)
$$

两个散射叶瓣乘对应的皮质透射和 Fresnel 权重，角度上用更宽的高斯包络，再乘峰值归一化的 Henyey–Greenstein 方向项（各向异性 \(g\)）。

两个好用的退化：\(r=0\) 直接等于同参数的 Marschner；\(\sigma_s=0\) 时两个散射叶瓣为 0，但髓质吸收仍会让直达 TT、TRT 变暗。

[双圆柱模型论文](https://cseweb.ucsd.edu/~ravir/paper_fur.pdf) · [五叶瓣模型论文](https://doi.org/10.1145/3072959.3073600)

## 2. 参数

| 参数 | 默认 | 硬域与作用 |
| --- | --- | --- |
| 外层纤维 | 同 Marschner 出厂值 | 纵向 / 方位宽度、毛鳞片倾角、折射率、皮质吸收、R/TT/TRT 增益，独立存储 |
| 髓质半径比 \(r\) | 0.45 | 0–0.95；0 退化为 Marschner |
| 髓质吸收 \(\sigma_a\) | RGB (0.12, 0.25, 0.45) | 各 0–8，每单位纤维半径；越大越暗，长光程更敏感 |
| 髓质散射 \(\sigma_s\) | 1 | 0–8；越大越多直达光转入宽叶瓣 |
| 髓质各向异性 \(g\) | 0.25 | −0.6–0.8；正值偏前向，负值偏反向，0 各向同性 |
| TTˢ、TRTˢ 增益 | 0.75、0.65 | 各 0–2；显式 0 可单独关闭 |

## 3. 操作

1. 打开 **特化 → 头发**，选短毛、耳朵、尾巴等槽，模型选 **Yan Fur · 双圆柱散射近似**，启用 Hair。
2. 设置发轴；预览灯用于调参，关卡散射方向来自 **Atmosphere Sun Light 0**。
3. 先把髓质半径设 0，看同外层参数下的 Marschner；再加大半径看变化。分别调 **TTs · 髓质透射散射** 和 **TRTs · 髓质内反射散射**，其余路径设 0 可单看一路。
4. 吸收削弱对应颜色通道，散射决定分流比例，各向异性往 0 调方向更均匀。
5. **应用到所选槽**，保存关卡。

## 4. 实现状态与验证

**已实现并验证。** 2026-12-10，UE 5.8.3、Windows DX12 SM6、RTX 4060 Laptop：八项编辑器用例、Editor / Game 构建、Cook、Stage、Archive 通过，打包程序通过四种模型的恢复测试。

| 受控平面 | GPU 读数 | 同设置计算值 |
| --- | ---: | ---: |
| TTˢ 线性红通道增量 | 0.271484 | 0.271545 |
| TRTˢ 线性红通道增量 | 0.020508 | 0.020466 |
| 半径为 0 时与 Marschner 的最大误差 | 正面 0、背面 0 | 0 |

保留髓质后直达 TT 从 0.194824 降到 0.123291。[GPU 读数](/generated/source/Documentation/Hair/Evidence/YanFurMetrics.json) · [TTˢ 捕获](/generated/source/Documentation/Hair/Evidence/YanFurTTs.png) · [TRTˢ 捕获](/generated/source/Documentation/Hair/Evidence/YanFurTRTs.png)。短毛对照有 16,293 个像素的线性 RGB 差大于 0.013。

复现：`Automation RunTests NPR.Hair.YanFurGPU`，输出在 `Saved/NPR/Hair/YanFur/`。真实动物材料标定、多次体散射查找表、近远场过渡、Groom、投射阴影、GPU 耗时和 LOD 稳定性需要独立验证。
