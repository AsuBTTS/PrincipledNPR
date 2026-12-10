# Principled 参数空间

我们采用少量共享艺术控制，再把范围、距离、骨骼与资源配置交给各功能。这延续 Disney Principled 提倡的可解释和可插值设计。下表是研究草案，尚未创建语义登记或 UI。所有新功能默认关闭，旧实例继续保持原值。覆盖中的 0 有意义。Reset 删除当前层覆盖，取回上层或默认值。 [Disney Physically-Based Shading](https://www.disneyanimation.com/publications/physically-based-shading-at-disney/)

~~~mermaid
flowchart LR
  P["共享艺术参数"] --> C["颜色、AO、镜面与阴影边界映射"]
  E["五组 Enable 和 Weight"] --> V["有效性与连续权重"]
  A["网格、贴图、角图、姿态数据"] --> V
  H["头轴与灯选择"] --> N["Normal 数据"]
  H --> F["Single 与 Multi 的方向"]
  C --> N
  C --> F
  V --> S["Texture / Normal / Single / Multi / Skin"]
  N --> S
  F --> S
  S --> R["目标后端能力与回退"]
~~~

## 共享语义

| 参数 | 数学 / 艺术语义 | 默认；硬域；建议 | 依赖及映射 |
| --- | --- | --- | --- |
| Enable 与 Weight × 5 | 是否消费与连续参与比例，每功能独立 | false、1；布尔/[0,1]；渐变可任意取值 | 后端能力、实际资源有效性共同门控。权重 0 与禁用等价，不清除数据 |
| BaseColor、BaseTint | 缺图色、底色线性乘色 | (0.48,0.24,0.22)、白；各 [0,1]、[0,4]；亮度按项目工作流 | HDR 造型色和皮肤物理反照率约束分开，原生后端反照率限制到 [0,1] |
| LitTint、ShadowTint | 明暗两端色，以最终 T 插值 | 白、(0.55,0.39,0.43)；各 [0,4]；常用 0.25–1.2 | Tint 仅给直接漫反射，独立底色和镜面 |
| ShadowBias、ShadowSoftness | 影范围与软边，面向艺术的无量纲输入 | 0、0.5；[−1,1]/[0,1]；−0.2–0.2 / 0.25–0.75 | Normal 映射到 N·L 阈值。原型 Single 偏移=b、最小宽=.002+.042s；Multi 偏移=.10b UV、宽=.0008+.0084s UV。各后端保留单位标尺 |
| Roughness、SpecularLevel | 镜面宽度、F0 反射级 | 0.48、0.035；[0.04,1]/[0,0.08]；0.25–0.7 / 0.02–0.06 | 独立后端可换 GGX。当前实验使用简化角锥，幂=2/r²−2。Skin 不改镜面 |
| AOWeight、LocalDetail | 环境遮蔽和部位控制增益 | 0.48、0.63；[0,1]；0.2–0.8 | AO 只调环境。LocalDetail 默认用于保留局部原法线，纹理缺失回退中性 |
| HeadBinding、KeyLight | 明确角色头部旋转校准与灯的采法 | 未设置为显式校准提示，灯取当前指定主灯；单位旋转与合法资产 | 角色独立旋转，预览光/对象轴作为标注回退。点光中心或像素方向应由后端声明 |

## 专属参数和显示条件

| 功能 | 控件及默认 | 单位、硬域、建议 | UI 显示及回退 |
| --- | --- | --- | --- |
| Texture | Albedo、Paint、Structure、AO、SkinMask 资源；UVSet 0；PaintStrength .55 | 纹理与通道、合法 UV、[0,1]；常用 .2–.8 | 逐通道显示采样合同与 sRGB。缺纹理采用常量底色或遮罩中性 |
| Normal | ProxySource=原法线，Origin=(0,0,16) mm，Radii=(88,101,86) mm，DiffuseRedirect=1，SpecularRedirect=.12 | 半轴 [1,1000] mm；混合 [0,1]；镜面常 0–.35 | 球/椭球才显示几何；Custom 才要求法线资源、坐标和手性。实验预设选择椭球，轴尺寸是陈千语示例 |
| Single | Contract=必选，LeftRight=双通道，SeamHalfWidth=6°，Range=179.9°–180° | 左右半宽 [0°,30°]；角范围 [0°,180°] 且起点小于终点 | 双侧资源或显式镜像，阈值与真距分列单位。推荐从 90°–135° 校准退回区，而非定义所有背面 |
| Multi | DistanceLimit=.11 UV，YawKeys、PitchKeys、Pose，PoleFallback=.65 | [0.001,0.5] UV；角坐标递增；[0,1]；极点回退可从 .3–.8 起调 | 同时检查纹理数组与骨骼姿态图。无后二姿态样本按基础姿态计算；无数组资源关闭贡献 |
| Skin | SkinMode=Wrap，ScatterDistance=3 mm，Thickness=2 mm，ScatterColor=(1,.78,.64)，FillLeak=.18 | [0,20] mm / [0,50] mm / RGB[0,1] / [0,1]；常用 0.5–4 mm / 0.5–5 mm | Wrap 显示厚度和混合，Profile/Slab 显示资产、尺度与目标渲染路径。无路径按配置退回 Wrap 或禁用。距离 0 中性 |
| 可选 Skin 扩展 | TransmissionWeight=0，TransmissionLength=1 mm | [0,1]、[0,20] mm；在独立份额调节 | 仅支持薄层/透射时显示。当前为模型映射，未经 GPU 验证 |

## 后端映射与诊断

标准材质节点和 Material Function 优先实现颜色、法线、角门控与单阈值。Texture2DArray 的复合角度和姿态取样需要确认平台能力，重复算法可抽成一套可测试的函数。Skin 可保持材质内解析近似；选择原生 Profile 或 Substrate 时，参数解析器报告可兑现与待转换的语义。需要真实逐灯可见性时，应确认引擎材质访问路径。只有现有材质/渲染接口缺少所需资源才评估独立 Pass。

UI 顶层展示三个阶段与五个独立复选框和权重。预设只是同时填这些值。章节按启用状态、资源、合同与后端显示数学单位；若 Multi 权重为 1，显示 Single 的值仍保留但当前由 Multi 接管。基础颜色、法线镜面权重和漫反射散射权重来自三个不同域，UI 不共享同义不符的数值。
