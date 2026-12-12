<!-- Generated from Documentation/Hair/Integration.md. Edit the original, then run npm run docs:generate. -->

# Hair 颜色、透射与角色覆盖

发轴决定高光的方向，根梢染色控制发色渐变。背光和透射用于调整逆光下的发束颜色。刘海遮挡和面部发影可以分别在对应的材质槽中设置。

**状态：已实现并验证。**

## 1. 实现方式对比

| 要解决的问题 | 做法 | 用在哪个槽 |
| --- | --- | --- |
| 光带方向不对 | 校准发轴：切线 / 副切线 / RG 方向图 + 旋转 | 头发槽 |
| 发色不自然 | 色素浓度 + 偏红占比，或直接染色；逐束色差 | 头发槽 |
| 逆光发梢不透 | 低成本背光 + 透射叶瓣（Texture、Kajiya–Kay） | 头发槽；Marschner / Yan Fur 用自己的 TT、TRT |
| 刘海挡住眼睛 | Masked 材质 + 区域遮罩，抖动透显 | 刘海槽 |
| 脸上的发影 | 预先布置的半透明 Unlit 覆盖网格 | 独立发影槽 |

## 2. 发轴与颜色

### 2.1 原理

**发轴。** 在切线平面里解码发轴角，加上旋转，再从网格切线按修正权重转向目标发轴。四个模型调用同一个 `MF_NPRHairDirection`。

**底色。** 依次乘基础贴图、整体染色、根梢渐变、遮蔽和逐束色差：

$$
\mathbf C=\mathbf C_\text{src}\cdot\mathbf B\cdot\mathbf t\cdot\mathbf t_\text{root/tip}\cdot\operatorname{lerp}(1,AO,s)\cdot\bigl(1+(2v_R-1)\,\delta\bigr)
$$

\(v_R\) 是顶点色红通道（同一束写同一个值，0.5 为中性），\(\delta\) 是逐束色差幅度。

**色素。** 浓度 \(\rho\) 大于 0 时，用消光系数代替直接颜色：

$$
\boldsymbol\sigma=\rho\cdot\operatorname{lerp}\bigl((0.42,0.70,1.32),\ (0.25,0.67,1.55),\ r\bigr)
$$

\(r\) 是偏红占比，预览底色时用固定相对光程 2。对 Marschner 和 Yan Fur，\(\rho>0\) 时光路直接用这个 \(\boldsymbol\sigma\)；\(\rho=0\) 时仍可从表面色反推或手动输入。

### 2.2 参数与使用

| 参数 | 默认和硬域 | 作用 |
| --- | --- | --- |
| 黑色素浓度、偏红占比 | 0、0；均 0–1，浓度从 0.1–0.5 试起 | 0 走直接颜色 |
| 逐束色差幅度 | 0；0–1，常用 0–0.25 | 见公式 |
| 方向图 UV、发轴旋转、修正权重 | UV0（可选 UV0–3）、0°（±180°）、1（0–1） | 校准光带方向 |

1. 打开 **特化 → 头发**，选头发槽，启用 Hair，选一个模型。
2. 给直发、卷发或发片指定沿发束长度的发轴：切线沿 U，副切线沿 V，或用 RG 方向图。选资产实际导出的 UV 通道，镜像岛可能要反转 G。
3. 点 **预览**，在材质效果、发轴 RG 和根梢灰阶之间切换，先把接缝校对好，再上颜色和高光。

## 3. 背光与透射

### 3.1 原理

Texture 和 Kajiya–Kay 用一盏主光做低成本逆光。令 \(f=\operatorname{sat}(-\mathbf V\cdot\mathbf L)\)：

$$
g=\operatorname{smoothstep}\bigl(0,\ \operatorname{lerp}(0.05,1,\kappa),\ -L_z\bigr),\qquad
E\mathrel{+}=g\cdot\mathbf t_T\cdot\bigl(k_b f+k_t f^2 e^{-\boldsymbol\sigma_T h}\bigr)
$$

\(\kappa\) 是背光柔和度，\(k_b\)、\(k_t\) 是背光和透射强度，\(h\) 是厚度，\(\boldsymbol\sigma_T\) 是这一组自己的吸收。只在背面主光和逆光角域才有贡献。

### 3.2 参数与使用

| 参数 | 默认和硬域 |
| --- | --- |
| 背光强度、柔和度 | 0、0.5；0–4、0–1 |
| 透射强度、染色、厚度、吸收 | 0、白、1、(0.45, 1.2, 2.2)；强度 0–4，RGB 各 0–4，厚度和吸收各 0–8 |

厚度为 0 时只有角度和染色影响透射。

## 4. 刘海透显与面部发影

### 4.1 原理

**刘海。** 残留覆盖率 \(o\)、遮罩 \(m\)、作用权重 \(w\)：

$$
\text{coverage}=1-m\cdot w\cdot(1-o)
$$

通过 UE 的 DitherTemporalAA 和源材质的 Opacity Mask 相交，0 和 1 两端精确保留。

**发影。** 用独立几何的 UV 接收区，软硬由柔和度 \(\kappa\) 决定：

$$
\text{shadow}=\operatorname{lerp}\bigl(\operatorname{step}(0.5,M),\ M,\ \kappa\bigr)\cdot\text{opacity}\cdot k
$$

只修改覆盖槽原有的发影，几何接收范围由美术布置。

### 4.2 参数与使用

| 参数 | 默认和硬域 |
| --- | --- |
| 刘海作用权重、残留覆盖率、遮罩 | 0、1、白；均 0–1，遮罩取 UV0 的 R |
| 发影显示、乘色、强度、柔和度、遮罩 | 开、白、1、1、白；RGB 各 0–4，强度和柔和度 0–1 |

1. 刘海用 **Masked** 材质，分配区域遮罩。
2. 发影选一个预先沿面部布置的半透明 Unlit 网格槽，开启 **此槽是独立半透明面部发影**。
3. 预览里 **显示全部材质**，同时检查发束、覆盖网格和下面的脸。
4. 保存风格或 **应用到所选槽**，保存关卡。模型或覆盖槽类型变化时，编辑器从 Hair 应用前的源图重新派生。

| 刘海完整覆盖 | 局部抖动 | 完全透显 |
| --- | --- | --- |
| ![完整覆盖抓帧](/generated/source/Documentation/Hair/Evidence/IntegrationBangsFull.png) | ![半覆盖单帧](/generated/source/Documentation/Hair/Evidence/IntegrationBangsHalf.png) | ![完全透显抓帧](/generated/source/Documentation/Hair/Evidence/IntegrationBangsClear.png) |

| 启用独立发影 | 关闭独立发影 |
| --- | --- |
| ![发影启用抓帧](/generated/source/Documentation/Hair/Evidence/IntegrationFaceShadow.png) | ![发影关闭抓帧](/generated/source/Documentation/Hair/Evidence/IntegrationFaceShadowOff.png) |

和面部的关系：面部的接收阴影走全局距离场，接收不到骨骼网格刘海的投影；需要刘海落影时用这里的独立发影槽。面部和头发各占自己的槽。

## 5. 实现状态与验证

**已实现并验证。** 2026-12-10，Windows DX12 SM6、UE 5.8.3、RTX 4060 Laptop，256×256 HDR 线性场景捕获验证背光、厚度、色素和两种覆盖。[像素和 Shader 统计](/generated/source/Documentation/Hair/Evidence/IntegrationMetrics.json)

| 测试模型 | 最大像素指令数 | 采样器 | 新增采样点 | 小平面（ms） | 大球（ms） |
| --- | ---: | ---: | ---: | ---: | ---: |
| 源材质 | — | — | — | 7.082 | 7.486 |
| Texture | 1299 | 7 | 7 | 8.707 | 7.677 |
| Kajiya–Kay | 1714 | 6 | 16 | 7.651 | 8.221 |
| Marschner | 1021 | 4 | 4 | 6.840 | 7.400 |
| Yan Fur | 1217 | 4 | 4 | 6.872 | 6.353 |

时间是 9 次热缓存场景捕获的中位数，包含引擎渲染和捕获工作，会随负载浮动。

复现：`Automation RunTests NPR.Hair.ColorTransmissionCoverageGPU`；打包后运行 `NPR.Hair.RestoredCoverageMap` 和四个模型的重载测试。Groom、几何投影发影、多灯或阴影图透射属于其他后端。早期研究归档在[研究提交](https://github.com/AsuBTTS/PrincipledNPR/tree/c598561a24c6e68a072c949e42e15cfe413cd1d3/Documentation/Hair/Research)。
