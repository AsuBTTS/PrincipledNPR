<!-- Generated from Documentation/Hair/Marschner.md. Edit the original, then run npm run docs:generate. -->

# Marschner 纤维散射近似

**已实现并验证。** 在 Hair 面板选择 Marschner，可以分别调整表面反射 R、透射 TT 和经历一次内部反射的 TRT。这个模型适用于已有发束网格。光带根据发丝方向、相机和一盏主光移动，吸收让走过较长光程的 TRT 更容易变暗和染色。

## 实现方式与选择

想分别控制表面反射和穿过纤维的颜色时，使用三条光路的纤维近似。

![Marschner · 三条纤维光路](/images/parameters/hair-marschner.svg)

## 算法与参数

Marschner 的原论文将各光路分解为纵向分布和方位分布。UE 原生 Hair 已包含 R、TT、TRT，但原生材质的可编辑输入没有逐路径增益、独立方位宽度和吸收系数。这里沿用角度分离与光路次序，使用高斯近似和一次横截面采样，在项目的表面材质路径中提供这些控制。[Marschner 等人的论文](https://graphics.stanford.edu/papers/hair/) · [UE 5.8 Substrate Hair BSDF 接口](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/UMaterialExpressionSubstrateHair-)

1. 用 Hair 共用的发轴 `T`，光向 `L` 和视线 `V` 计算 `θi = asin(dot(T,L))`、`θo = asin(dot(T,V))`。纵向半角是 `θh=(θi+θo)/2`。把两向量投影到垂直发轴的截面求方位夹角。接近退化的投影平滑淡出。
2. 三条路径的纵向中心分别为 `−2α、α、4α`，半高宽度为 `β、β/2、2β`。设 `a` 和 `b` 为与纵向、方位中心的角差除以相应半高宽度，角域权重为 `2^(−a²−b²)`。
3. 方位中心使用固定的归一化入射高度 `h=0.5` 估计。先用纵向差角得到横截面等效折射率，再求入射角 `γi` 与折射角 `γt`。R 以同方位为中心，TT 和 TRT 采用 `2γt−2γi+π`、`4γt−2γi` 并折回无符号夹角。
4. 使用 Schlick Fresnel 近似 `F`，用 Beer–Lambert 计算一次透射 `A=exp(−σd)`。在角域权重与艺术增益之前，三路分别乘 `F`、`(1−F)²A`、`(1−F)²FA²`。TRT 的一入一出还包含一次内部反射，吸收用两段光程。
5. 默认从经过染色的表面线性 RGB 估计 `σ=−0.5 ln(clamp(C,0.001,1))`。手动模式直接使用输入的 RGB 系数。所选吸收模式只影响 TT 和 TRT，R 保留无色反射。三条路径相加，经现有共用高光遮罩后进入自发光。

| 参数 | 默认 | 硬域与常用值 |
| --- | --- | --- |
| 纵向半高宽度 | 10° | 1°–35°，可先试 5°–16° |
| 方位半高宽度 | 25° | 3°–75°，可先试 12°–40° |
| 毛鳞片倾角 | 2° | −8° 到 8°，可先试 0°–4° |
| 折射率 | 1.55 | 1.1–2.0，无单位 |
| RGB 吸收 | 默认按表面色估算，手动初值 (0.18, 0.48, 1.05) | 每通道 0–8，0 表示无吸收 |
| R、TT、TRT 增益 | 1、0.75、0.65 | 各 0–2。0 可单独切掉路径，0–1 为常用范围 |

## 使用

1. 在 **窗口 → NPR 调制 → Specialized NPR → Hair · 头发** 选择材质槽，勾选 **启用 Hair**，再选 **Marschner · 纤维散射近似**。
2. 使用网格切线、副切线或 RG 方向图指定发轴。在预览中转动镜头并切换灯光。关卡读取 **Atmosphere Sun Light 0** 的方向。
3. 要检查单条路径，把其他两条强度设为 0。迎着光源和镜头可看 R，背光更容易看 TT。转动灯光和镜头可以观察 TRT 的次高光。
4. 设置纵向和方位半高宽度。选择由表面颜色估算吸收，或输入手动 RGB 吸收系数。手动值用每单位纤维半径的吸收量表示。数值越高，该通道透射越弱。
5. 应用到所选槽并保存关卡。Style Profile 与局部覆写一起恢复。切回 Texture 或 Kajiya–Kay 时，两种模型自己的参数仍可使用。运行时可以直接调整已保存模型的参数。更换模型需要生成该模型的派生材质。

## 范围

模型保留来源材质的着色、透明裁切以及已接入的通用效果。支持普通不透明和 Masked 表面及受支持的单层 Substrate 图。对于已经使用 UE Hair 散射的源材质，编辑器要求改用兼容的普通表面，避免同槽叠加两套纤维高光。

这是单主光方向的实时近似，主材质负责原来的照明和阴影。纤维增量走自发光，当前只读取主光方向。真实光强与颜色、投射阴影、Groom、多重散射、连续截面采样及 TRT 焦散需要独立后端验证。兽类毛发的髓质路径见 [Yan Fur 近似](hair-yan-fur.md)。

## 验证

2026-12-10 在 UE 5.8.3、Windows DX12 SM6、RTX 4060 Laptop GPU 上通过 Editor 和 Game Development 构建、7 项编辑器用例、Win64 Cook、Stage 和 Archive。打包后的程序通过三种 Hair 模型的恢复测试。

| 受控平面中心 | GPU 线性红通道增量 | 同条件计算值 |
| --- | ---: | ---: |
| 正面主光，独立 R | 0.046509 | 0.046562 |
| 背面主光，独立 TT | 0.194824 | 0.194786 |
| 正面主光，独立 TRT | 0.036743 | 0.036723 |

GPU 读回比较相同平面的零散射基线。示例吸收参数下，红通道 TT 保留无吸收读数的约 47%，TRT 保留约 22%。将场景主光从正面转到背面，R 增量从 0.046509 降至 0。[线性读数](/generated/source/Documentation/Hair/Evidence/MarschnerMetrics.json) · [独立 R](/generated/source/Documentation/Hair/Evidence/MarschnerR.png) · [独立 TT](/generated/source/Documentation/Hair/Evidence/MarschnerTT.png) · [独立 TRT](/generated/source/Documentation/Hair/Evidence/MarschnerTRT.png)

| 陈千语原头发 | 同机位加入三路散射 |
| --- | --- |
| ![UE GPU 捕获的陈千语原头发](/generated/source/Documentation/Hair/Evidence/MarschnerChenQianyuOriginal.png) | ![同角色用 Marschner 近似增加纤维光泽](/generated/source/Documentation/Hair/Evidence/MarschnerChenQianyuFiber.png) |

对照保留相同模型、相机和灯光。只对头发槽应用散射，独立发影槽保持原材质。抓帧中有 6171 个像素的最大线性 RGB 通道差超过 0.018。

- 编辑器执行 **Automation RunTests NPR.Hair.MarschnerGPU** 可复跑数值与图像，输出位于 `Saved/NPR/Hair/Marschner/`。
- **NPR.Hair.EditorWorkflow** 验证模型切换保留三套参数，并生成包含三种模型的测试关卡。其包路径写入 `Saved/NPR/Hair/TextureMap.txt`。用这个包路径打包 Win64 Development，启动后执行 **Automation RunTests NPR.Hair.RestoredTextureMap+NPR.Hair.RestoredKajiyaMap+NPR.Hair.RestoredMarschnerMap**。
- 打包恢复验证涵盖三种模型、Profile 与局部覆写。运行时可以在同一个 Marschner MID 上写入 TT 增益，并重新应用关卡配置恢复显式零值。
