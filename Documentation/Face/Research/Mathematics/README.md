# Face 统一数学架构

我们把 Face 拆成表面输入、阴影场与皮肤响应三个阶段。五项功能都保存自己的开关和贡献权重，Texture、Normal、SDF、Multi-SDF、Hybrid、SkinLit 只作为可编辑预设。面部强弱、明暗色、粗糙度和局部细节可以共用一套艺术参数。

两张附图用于理解意图。其中“Specialized NPR · Face”表达三组能力与共用参数，另一张图表达法线归一化、阴影场融合和皮肤合成顺序。我们采纳这些设计方向。图中文字作为参考内容，没有把它当作额外指令。若单方向资源是角度阈值，不能和 UV 距离直接混合，所以先各自转换为明暗覆盖。同度量的多方向或表情距离图可以在阈值化前混合。[附图指纹和实验来源](Evidence/Environment.json)

上一阶段的 [EndfieldRender 资产回读](../Reference.md) 表明，当前参考脸用 Unlit、静态遮罩和独立发影覆盖。其目录中存在未绑定的 SDF，已保存的 Skin Profile 也未参与实际 Unlit。这里验证的是我们的新模型。生产材质、插件架构、Editor UI 与 Runtime 保持原样。

| 主题 | 内容 |
| --- | --- |
| [Texture Input](TextureInput.md) | 线性颜色、常量、手绘阴影和缺图回退 |
| [Normal Correction](NormalCorrection.md) | 头部坐标、代理法线、掩码与高光隔离 |
| [Single-Direction SDF](SingleSDF.md) | 水平角阈值、距离场语义、镜像和左右过渡 |
| [Multi-SDF 与烘焙](MultiSDF.md) | Yaw/Pitch/Pose、真实网格深度采样、编码与 Mip |
| [Subsurface Scattering](SubsurfaceScattering.md) | BSSRDF、轻量 Wrap、透射预算与原生映射 |
| [合成](Composition.md) | 计算顺序、依赖、中性值和六种组合 |
| [参数](Parameters.md) | 数学及艺术语义、动态显示、后端映射 |
| [验证](Validation.md) | 实际角色 GPU 图、数据、局限与复跑 |

**状态。** 独立 OpenGL 原型用陈千语 LOD0 的实际脸部三角形验证。缩窄脸和下颌变形是受控实验变体。单方向阈值图与多方向 UV 距离图均为本阶段烘焙。近似皮肤响应经过 GPU 实验，UE Profile 和 Substrate 原生散射是研究映射。
