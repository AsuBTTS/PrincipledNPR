<!-- Generated from Documentation/Hair/Integration.md. Edit the original, then run npm run docs:generate. -->

# Hair 颜色、透射与角色覆盖

**已实现并验证。** Hair 的四个模型共享发轴、根梢染色和发束遮蔽。角色可单独调整发色、加逆光，以及控制眼眉前的刘海透显和落在面部的独立发影。

## 实现方式与选择

这页讲四个模型共用的颜色与发轴，以及不同发束槽的透射和覆盖。先在 [Hair 总览](hair.md) 选方法，再回来检查素材和材质槽。

![Hair · 发轴决定光带方向](/images/parameters/hair.svg)

## 从材质槽开始

1. 在编辑器选中角色，打开 **窗口 → NPR 调制 → Specialized NPR → Hair · 头发**。选择头发材质槽并启用 Hair，然后选 [Texture](hair-texture.md)、[Kajiya–Kay](hair-kajiya-kay.md)、[Marschner](hair-marschner.md) 或 [Yan Fur](hair-yan-fur.md)。
2. 给直发、卷发或发片指定沿发束长度的美术发轴。网格切线沿 U，副切线沿 V。也可用解码后 RG 表示局部二维方向的贴图。选择资产实际导出的 UV 通道，检查镜像岛是否需要反转 G。点击 **预览** 在材质效果、发轴 RG 与根梢灰阶之间切换。先用这两个视图校对接缝，再进行染色和高光设定。
3. 通用 Toon、Rim Light 和 MatCap 在 Hair 派生前配置。Hair 继承该槽的源图，也可与其他材质槽的 Eye 共用角色。Outline 的槽过滤沿用通用外轮廓设置。Hair 和 Eye 分别绑定到自己的材质槽。
4. 为刘海使用 **Masked** 材质并分配区域遮罩。为面部发影选择预先沿面部布置的独立半透明 Unlit 网格槽，然后开启 **此槽是独立半透明面部发影**。在预览中显示全部材质，可以同时检查发束、覆盖网格和下面的脸。
5. 保存 Style Profile 或应用到所选槽后保存关卡。参数写入已有 MID。模型或覆盖槽类型发生改变时，由编辑器从 Hair 应用前的源图重新派生对应的材质。

## 参数和计算方式

数值控制按槽写入，颜色使用线性 RGB。硬域以材质校验为准。

| 参数 | 默认值和硬域 | 结果 |
| --- | --- | --- |
| 黑色素浓度、偏红色素占比 | 0、0，均为 0–1。初调浓度可从 0.1–0.5 开始 | 浓度 0 走直接颜色。增大浓度会降低底色线性 RGB，偏红占比改变 RGB 消光的比例 |
| 逐束色差幅度 | 0，0–1。常用 0–0.25 | 乘以 `1 + (2×顶点色R−1)×幅度`。为同一发束顶点写入相同 R，0.5 为中性 |
| 方向图 UV、发轴旋转、修正权重 | UV0，可选 UV0–3。0°，−180° 到 180°。权重 1，0–1 | 在切线平面内解码发轴角，应用旋转，再从网格切线按权重转向目标发轴 |
| 背光强度、背光柔和度 | 0、0.5，强度 0–4，柔和度 0–1 | 低成本背光，只在背面主光和逆光角域产生贡献 |
| 透射强度、染色、厚度、吸收 | 0、白、1、(0.45, 1.2, 2.2)。强度 0–4，线性 RGB 各 0–4，厚度及每单位厚度吸收各 0–8 | 强度控制叶瓣亮度，厚度控制相对光程。厚度为 0 时只有角度和染色影响透射 |
| 刘海作用权重、残留覆盖率、遮罩 | 0、1、白。权重及覆盖率均 0–1 | 蒙版取 UV0 的 R。残留覆盖率 0 可透出整块选中区域，1 恢复源覆盖 |
| 发影显示、乘色、强度、柔和度、遮罩 | 开、白、1、1、白。RGB 各 0–4，强度及柔和度均 0–1 | 只修改覆盖槽原发影。0 强度或关闭显示可看到下方未修改的面部 |

底色依次与基础贴图、整体染色、根梢渐变、遮蔽和顶点色差相乘。色素消光系数为 `σ = 浓度 × lerp((0.42, 0.70, 1.32), (0.25, 0.67, 1.55), 偏红占比)`，用固定相对光程 2 预览底色。对两种纤维模型，色素浓度大于零时，光路直接使用这个 σ。浓度为零时，纤维散射仍可从表面色反推或使用手动吸收系数。

Texture 和 Kajiya–Kay 使用单主光。令 `f = saturate(−dot(V,L))`，背面门控为 `smoothstep(0, lerp(0.05,1,柔和度), −L.z)`。门控乘以染色及 `背光强度 × f + 透射强度 × f² × exp(−σ × 厚度)`，结果加入自发光。这里的 σ 来自背光与透射组的每单位厚度吸收。Marschner 和 Yan Fur 使用自己的 TT、TRT 等光路。

刘海残留覆盖用 `1 − mask × weight × (1 − opacity)`，通过 UE 的 DitherTemporalAA 与源材质的 Opacity Mask 相交。保留零和一的精确端点。发影使用独立几何的 UV 接收区，软硬遮罩由 `lerp(step(0.5, Mask), Mask, Softness)` 决定，再乘原透明度与发影强度。适合现有面部覆盖网格，如陈千语的发影槽。几何接收范围由美术控制。

## 资源和验证范围

头发使用现有网格切线基。Hair Cards 可以按上述发轴与遮罩约定制作。Groom、独立几何投影发影、多灯或阴影图透射属于其他后端。测试用例的单灯、自发光透射和遮罩读回不能代表全角色 LOD、动画与 TAA / TSR 稳定性。

材质图使用 UE 节点连接源表面、贴图、乘色与插值。`NPRHairMaterialBuilder` 把共用发轴封装在 `MF_NPRHairDirection` 中，四个模型调用同一函数定义。函数随派生材质保存并 Cook。方向退化、消光、角域散射使用自定义节点，`FNPRHairParameters` 把参数映射到 MID。Coverage 使用引擎材质函数和原有透明层。

初始 EndfieldRender 对照、固定版本的 lilToon 研究及实验脚本归档在研究提交中。[Hair Research](https://github.com/AsuBTTS/PrincipledNPR/tree/c598561a24c6e68a072c949e42e15cfe413cd1d3/Documentation/Hair/Research)

复跑时使用 `Automation RunTests NPR.Hair.ColorTransmissionCoverageGPU` 查看线性像素读数和 Shader Map 统计。用 `NPR.Hair.EditorWorkflow` 保存测试关卡，从 `Saved/NPR/Hair/TextureMap.txt` 取得地图包路径，执行 Win64 Development Cook 并在 Game 启动后运行 `NPR.Hair.RestoredCoverageMap` 与四个模型的重载测试。

### UE 图像和 Shader 统计

2026-12-10 在 Windows DX12 SM6、UE 5.8.3、RTX 4060 Laptop GPU 上用 256×256 HDR 线性场景捕获验证背光、厚度、色素和两种覆盖。场景使用同机位的两张测试平面，后面保持同一底色材质。[像素和 Shader 统计](/generated/source/Documentation/Hair/Evidence/IntegrationMetrics.json)

| 刘海完整覆盖 | 刘海局部抖动 | 刘海完全透显 |
| --- | --- | --- |
| ![完整覆盖抓帧](/generated/source/Documentation/Hair/Evidence/IntegrationBangsFull.png) | ![半覆盖单帧](/generated/source/Documentation/Hair/Evidence/IntegrationBangsHalf.png) | ![完全透显抓帧](/generated/source/Documentation/Hair/Evidence/IntegrationBangsClear.png) |

| 启用独立发影 | 关闭独立发影 |
| --- | --- |
| ![发影启用抓帧](/generated/source/Documentation/Hair/Evidence/IntegrationFaceShadow.png) | ![发影关闭抓帧](/generated/source/Documentation/Hair/Evidence/IntegrationFaceShadowOff.png) |

| 测试模型 | Shader Map 最大像素指令数 | 引擎采样器数 | 代码图新增的纹理采样点 | 小平面捕获（ms） | 大球捕获（ms） |
| --- | ---: | ---: | ---: | ---: | ---: |
| 源材质 | — | — | — | 7.082 | 7.486 |
| Texture | 1299 | 7 | 7 | 8.707 | 7.677 |
| Kajiya–Kay | 1714 | 6 | 16 | 7.651 | 8.221 |
| Marschner | 1021 | 4 | 4 | 6.840 | 7.400 |
| Yan Fur | 1217 | 4 | 4 | 6.872 | 6.353 |

统计使用同一不透明 Unlit 源图。指令数包含引擎材质路径，是已编译像素排列的最大值。Kajiya–Kay 的层遮罩、Ramp 和噪声共用采样器，因此采样点多于采样器。Masked 图另外采样一次刘海遮罩，独立发影图采样一次接收区贴图。散射直接求值，额外的查找表占用为零。GPU 读数为 9 次热缓存场景捕获的时间戳中位数，包含引擎渲染和捕获工作，数值会随负载浮动。生产角色的材质净开销仍需在代表性镜头中分离测量。
