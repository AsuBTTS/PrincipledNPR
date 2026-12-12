# 总体参数图

先看全景：每个功能读哪些输入，最后落到哪个后端。

![从画面意图到 UE 渲染的总体参数图](/images/parameters/overview.svg)

## 一张表看懂各功能的数据流

| 功能 | 美术控制 | 中间计算 | 落到哪里 |
| --- | --- | --- | --- |
| [描边](../outline/outline_introduction.md) | 方式、颜色、基础宽度、区域倍率 | 角色 → 组件 → 材质槽 → Section 逐级替换 | 反向壳写 `WidthCm`，屏幕空间写 `WidthPixels` |
| [Surface 与基础颜色](../features/surface-material.md) | 底色贴图、颜色倍率、法线强度、附加自发光 | Recipe 校验参数归属 | Surface 母材质的 MID |
| [Toon 明暗](../features/toon-shading.md) | 明暗中心、过渡半宽、高光半峰角、柔度、峰值 | 生成原生 Toon 曲线（最多约 5 个键） | 不可变的 ToonProfile + 材质包 |
| [Rim 边缘光](../rim/rim_light_introduction.md) | 宽度、柔和度、强度、颜色 | 弧度 → 度 | `MF_RimLight` 的四个中文参数 |
| [MatCap](../features/matcap.md) | 贴图、权重、染色、遮罩、UV 变换 | 法线转相机空间 → UV | `MF_MatCap`，加到自发光或混合底色 |
| [面部](../features/face.md) | 五项开关和权重、头部与主灯 | 头部局部灯向、图集层号 | Face 主材质（方向光 / Native / Burley） |
| [眼睛](../features/eye.md) | 模式、内陷深度、折射率、高光 | 视线投影到眼坐标 | `MF_NPREyeOptics` + `MF_NPREyeAppearance` |
| [头发](../features/hair.md) | 模型、发轴、根梢颜色、各光路增益 | 共用发轴函数 | 四种模型各自的派生材质 |

## 两个关键约定

- **“0”和“没写”不一样。** 0 是你选的值，会被保存；没写才会去上一层找。
- **同一个槽，同一时间只归一个特化模块。** 面部、眼睛、头发各占自己的槽；通用效果可以先叠在槽上，再让头发从它派生。

精确数值在[参数参考](parameters.md)，写入位置在[映射](mapping.md)。
