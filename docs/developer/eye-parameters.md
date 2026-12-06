<!-- Generated from Documentation/Eye/EyeParameters.v1.md. Edit the original, then run npm run docs:generate. -->

# Eye 参数与资源契约 v1

## 数据归属

Eye 是显式槽位特化。旧资产从关闭且 Inherit 开始。外观可由风格 Profile 提供，零、黑色、关闭开关和清空纹理均可显式覆写。重置移除该字段的覆写。角色绑定保存目标网格、每眼坐标、UV 分区和兼容入口，不将网格数据写入共享风格。

下表的名称是 Eye 语义。后端把每组值打包到材质参数；每个角色的绑定也可以根据眼骨更新其空间向量。色值采用线性 RGB，Alpha 不参与设计；分量硬域为 0–16，通常在 0–1 选择，HDR 高光可超过 1。

| 语义 | 单位和硬域 | 默认／推荐 | 依赖 |
| --- | --- | --- | --- |
| Enable / DepthMode | 开关／Inherit、Flat、Parallax、Refracted、ParallaxOcclusion、Geometry | 关闭／Inherit，已绑定调试选 Parallax | Inherit 保留源，Geometry 使用实际分层模型 |
| EyeMask / MaskChannel | 线性纹理／RGBA 单通道 | 空／R | 可选，UV 分区仍限制作用区域 |
| IrisDepth | 虹膜半径比 [0,1] | 0.30／0.15–0.45 | 深度求交；0 使用原虹膜坐标 |
| IrisConcavity / CorneaCurvature | 虹膜半径比 [0,0.5]／[0,1] | 0、0.20／0–0.15、0.10–0.35 | 虹膜碗深和角膜拱高；深度关闭同时关闭额外视差 |
| CorneaIOR | 无量纲 [1,1.6] | 1.376／1.30–1.45 | Refracted；1 与对应直线模型一致 |
| MaxOffset / GrazingFade | 虹膜直径 UV [0,0.5]／视线余弦 [0.01,1] | 0.22、0.24／0.10–0.28、0.15–0.35 | 视差限幅和掠射过渡 |
| DepthMap / DepthMapChannel / POMMinSteps / POMMaxSteps | 线性纹理、RGBA 单通道、步数 [4,48] | 数据空／R／8、24 | POM 必须有高度图，选定通道值越大越内陷。最小步数不超过最大值 |
| IrisTexture / IrisMask | 彩色纹理／线性 R 遮罩 | 空／空 | 未指定的颜色来自兼容源或显式后端默认；可选遮罩与虹膜同域 |
| IrisCenter / IrisExtent | 图集 UV 中心和半轴 | (0.5,0.5)／(0.5,0.5) | 分区在 [0,1] 内，半轴至少 0.001 |
| IrisScale / Tint / Brightness / Contrast | 倍数 [0.25,2]／RGB／倍率 [0,4] | 1、白、1、1 | 虹膜及内层纹理 |
| GradientColor / GradientStrength | RGB／权重 [0,1] | 白、0 | 渐变以虹膜局部位置定义 |
| LimbusColor / LimbusWidth / LimbusSoftness | RGB／半径比 [0,0.5] | 黑、0、0.03 | 虹膜外沿 |
| PupilMode / PupilMask | Baked、Ellipse、Texture／线性 R | Baked／空 | 烘焙瞳孔由源贴图提供；Texture 要求可分离遮罩 |
| PupilRadius / PupilAspect / PupilSoftness / PupilColor | 半径比 [0,1]、宽高比 [0.15,6]、半径比 [0,0.2]、RGB | 0.32、1、0.025、黑 | 单独可控的瞳孔与虹膜共用求交坐标 |
| CorneaRoughness / CorneaSpecular / CorneaNormal | 粗糙度和镜面 [0,1]／UE Normalmap | 0.12、0.32、空 | 可响应场景光的后端；可选独立角膜法线 |
| HighlightEnable / HighlightMode | 开关／Fixed、ViewAligned、Lit | 开启／Fixed | Lit 依赖可用的受光材质或声明的光照输入 |
| HighlightTexture / HighlightMask / HighlightColor | 彩色纹理／线性 R／RGB | 空、空、白 | 独立外层 UV，纹理色与遮罩分开 |
| HighlightStrength / AdditionalHighlight | 线性倍率 [0,8] | 1、0／0–2 | 高光分支 |
| HighlightPosition / HighlightSize / HighlightRotation | 眼部 UV [0,1]、UV 半轴 [0.001,1]、度数 [−180,180] | (0.35,0.30)、(0.08,0.06)、0° | 外层光斑 |
| HighlightSoftness / HighlightDepthOffset | 权重 [0,1]／半径比 [−0.5,0.5] | 0.25、0 | 原始位置和可选艺术偏移 |
| ScleraTint / ScleraShade | RGB／权重 [0,1] | 白、0 | 虹膜外的眼白区域 |
| LidMask / LidColor / LidStrength / LidSoftness / LidOffset | 线性 R／RGB／权重 [0,1]／权重 [0,1]／眼部 UV [−1,1] | 空、暖暗色、0、0.15、0 | 眼睑覆盖，真实遮挡由模型及原有动画决定 |
| LightingInfluence / EmissionColor / EmissionStrength | 权重 [0,1]／RGB／倍率 [0,8] | 1、白、0 | 材质家族定义受光路径。MatCap 继续用现有独立功能 |

## 角色绑定

- 每眼配置骨骼（或 Mesh 局部空间）、中心、朝外、朝上和实际虹膜半径，单位为厘米；第三轴由前两轴构造。
- 每眼声明 UV 通道 [0,7]、中心、半宽半高和 U 镜像。同槽双眼需要明确分区，区域及采样图集 UV 都在 0–1 内。两个区域交叠时需要可区分的分区数据。
- 虹膜图可选色彩纹理，眼部/虹膜/瞳孔/高度/眼影遮罩为线性纹理。FNPREyeParameters 的类型和 Validate 检查是运行时输入边界。网格/纹理支持和最终 Shader 精度分别验收。
- 具备实体虹膜、瞳孔开口或眼壳的模型可提供真实遮挡。当前技术分工以 [UE 光路原型](../reference/eye-optics.md) 为证据起点，单槽 UV 路径的深度变化不改动 GPU 几何深度。瞳孔额外几何内陷由兼容网格形态提供，属于高级测试范围。
