<!-- Generated from Documentation/Hair/YanFur.md. Edit the original, then run npm run docs:generate. -->

# Yan Fur 双圆柱毛发散射近似

**已实现并验证。** Yan Fur 在发丝外层皮质之外增加同轴的内层髓质。我们可以把原来较集中的透射光分散到更宽的区域，并控制暗色短毛与较亮绒毛的背光和次高光。编辑入口复用 Hair 的逐槽预览与 Style Profile。

## 实现方式与选择

需要加入髓质带来的宽散射时，用双圆柱近似。细密发束可以从外层参数开始。

![Yan Fur · 外层纤维与髓质](/images/parameters/hair-yan.svg)

## 实时近似

Yan 等人 2015 年的同轴双圆柱模型分别表示皮质和髓质，2017 年模型沿用 R、TT、TRT，并以 TTˢ、TRTˢ 表示主要的髓质散射贡献。这里采用同折射率的内外层与固定光路几何，复用 [Marschner 近似](hair-marschner.md) 的角域和折射计算。[双圆柱模型论文](https://cseweb.ucsd.edu/~ravir/paper_fur.pdf) · [五叶瓣模型论文](https://doi.org/10.1145/3072959.3073600)

核心计算使用以下量：

- `r` 为髓质半径与整个纤维半径之比。沿截面均匀分布的投影入射点中，比例 `r` 的射线穿过髓质。
- 在穿过髓质的条件下，横截面的平均弦长是 `πr/2`。加入纵向斜率后，髓质光程取 `d_m = min(d, πr/(2 cos θd))`，皮质光程是 `d_c = d-d_m`。其中 `d` 是现有外层模型的一段光程，角度分母带有掠射保护。
- 设 RGB 髓质吸收为 `σa`、髓质散射为 `σs`，髓质总消光是 `σt=σa+σs`。令 `A=exp(−σt d_m)`，穿过髓质的直达路径乘 `A`。TRT 依相同路径近似两次通过，乘 `A²`。两路再按 `r` 和 `1−r` 与只穿过皮质的情况混合。表面反射 R 不进入髓质。
- TTˢ、TRTˢ 分别取髓质首次相互作用中归入散射的比例 `(σs/σt)(1−A)`、`(σs/σt)(1−A²)`，各乘相应皮质透射和 Fresnel 权重。角度上使用更宽的高斯包络，乘峰值归一化的 Henyey–Greenstein 形方向项。两路可以用独立增益预览或调节。
- `r=0` 时直接返回相同外层参数下的 R、TT、TRT。`σs=0` 时双散射叶瓣均为 0，髓质吸收仍可使直达 TT、TRT 变暗。

| 参数 | 默认 | 硬域与作用 |
| --- | --- | --- |
| 外层纤维 | 与 Marschner 出厂值相同 | 独立存储纵向和方位宽度、毛鳞片倾角、折射率、皮质吸收及 R/TT/TRT 增益。 |
| 髓质半径比 | 0.45 | 0–0.95。0 退化为同参数的 Marschner。 |
| 髓质吸收 | RGB (0.12, 0.25, 0.45) | 各 0–8，以每单位纤维半径计。数值越大，光越弱，长光程更敏感。 |
| 髓质散射 | 1 | 0–8，以每单位纤维半径计。提高散射可将更多直达光转入宽叶瓣。 |
| 髓质各向异性 | 0.25 | −0.6 到 0.8。正值加强前向倾向，负值偏向反向，0 为各向同性方向项。 |
| TTˢ 与 TRTˢ 增益 | 0.75、0.65 | 各 0–2。显式 0 支持独立关闭和逐槽覆写。 |

## 使用

1. 在 **窗口 → NPR 调制 → Specialized NPR → Hair · 头发** 选择短毛、耳朵、尾巴等表面材质槽，选择 **Yan Fur · 双圆柱散射近似**，勾选 **启用 Hair**。
2. 为网格设置合适的发丝方向，可选网格切线、网格副切线或 RG 方向图。原裁切和原材质着色照常工作。预览灯用于调参，关卡的散射方向来自 **Atmosphere Sun Light 0**。
3. 将髓质半径设成 0 可查看同外层参数下的 Marschner 效果，再增大半径观察变化。独立调整 **TTs · 髓质透射散射** 与 **TRTs · 髓质内反射散射**。将其余路径设为 0 可检查单路。
4. 提高髓质吸收会削弱相应颜色通道，散射系数控制从直达路径分流到宽叶瓣的比例。髓质各向异性向 0 调节可获得较均匀的方向响应。
5. 点击 **应用到所选槽**，再保存关卡。Yan Fur 的外层参数与独立 Marschner 模型分别存储。风格和局部值可随关卡恢复。运行时在已生成的 Yan Fur 材质实例上可实时更新这些数值。

## 验证与适用边界

该后端用于兼容的普通不透明或 Masked 表面，保留原材质着色模型。纤维增量沿用单主光方向的自发光路径。实时近似使用角域包络与截面平均光程，实际动物材料标定、论文的多次体散射查找表、近场与远场过渡、Groom、投射阴影、生产 GPU 耗时和 LOD 稳定性需要独立验证。

## 验证记录

2026-12-10 在 UE 5.8.3、Windows DX12 SM6、RTX 4060 Laptop GPU 下验证。有八项编辑器自动化、Win64 Development Editor 和 Game 构建、Cook、Stage 及 Archive 通过。独立打包程序通过四种 Hair 模型的恢复测试。

| 受控平面 | GPU 读数 | 同设置计算值 |
| --- | ---: | ---: |
| TTˢ 的线性红通道增量 | 0.271484 | 0.271545 |
| TRTˢ 的线性红通道增量 | 0.020508 | 0.020466 |
| 髓质半径为零，与 Marschner 的最大线性通道误差 | 正面 0、背面 0 | 0 |

测试将髓质散射设为 0，确认两个散射叶瓣关闭。保留髓质后，直达 TT 从 0.194824 降到 0.123291，增加 RGB 吸收使 TTˢ 的红、蓝通道分别为 0.255859 和 0.176758。负各向异性在同机位降低了 TTˢ 中心响应。[GPU 读数](/generated/source/Documentation/Hair/Evidence/YanFurMetrics.json) · [TTˢ 捕获](/generated/source/Documentation/Hair/Evidence/YanFurTTs.png) · [TRTˢ 捕获](/generated/source/Documentation/Hair/Evidence/YanFurTRTs.png)

| 程序短毛网格，髓质半径 0 | 同一网格，髓质半径 0.75 |
| --- | --- |
| ![UE GPU 捕获的无髓质短毛网格](/generated/source/Documentation/Hair/Evidence/YanFurTuftNoMedulla.png) | ![打开髓质散射后的同一短毛网格](/generated/source/Documentation/Hair/Evidence/YanFurTuftWithMedulla.png) |

对照使用原生锥体布置的短毛簇和相同材质、机位以及光向，仅改变髓质半径。256 × 256 图像有 16,293 个像素的最大线性 RGB 通道差大于 0.013。抓帧用于观察两种设置的受控差异。

- 编辑器运行 **Automation RunTests NPR.Hair.YanFurGPU** 可复现单叶瓣、髓质消光、各向异性与零半径退化。原始抓帧位于 `Saved/NPR/Hair/YanFur/`。
- **NPR.Hair.EditorWorkflow** 验证模型切换保留各自参数，并生成四模型关卡。读取 `Saved/NPR/Hair/TextureMap.txt` 取得包路径。Cook 后分别运行 **NPR.Hair.RestoredTextureMap**、**NPR.Hair.RestoredKajiyaMap**、**NPR.Hair.RestoredMarschnerMap** 和 **NPR.Hair.RestoredYanFurMap**。
- Yan Fur 的打包测试读取原 Profile、髓质半径和局部零 TTˢ，验证同一 MID 可实时调参，再重新应用保存值。
