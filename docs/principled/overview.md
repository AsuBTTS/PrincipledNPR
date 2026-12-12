# Principled 参数

让使用者先说清楚想要的画面，再为当前材质选合适的计算。例如，移动 Toon 的明暗交界需要调整曲线。控制屏幕描边宽度用像素，控制外壳描边宽度用厘米。参数名字说的是画面意图，单位和映射说的是渲染做法。

![从画面意图到 UE 渲染的总体参数图](/images/parameters/overview.svg)

## 设计原则

1. **一个控制对应一个看得见的变化。** 明暗边界位置和柔和度分别控制。底色与附加光泽分开。
2. **单位跟着算法走。** 屏幕空间用像素，几何外扩用厘米，皮肤散射距离用毫米。按参数参考表检查默认值、硬域与推荐范围。
3. **共享的风格和角色自己的调整分层保存。** Style Profile 提供共享值，逐槽覆盖保存特例。显式写入的 0 生效，恢复继承会删除这层覆盖。
4. **先检查材质能接哪些输入，再写入后端。** 例如 Eye 的高度场模式要读高度图，Face 的 Multi-SDF 要读适配当前 UV 和姿态的图集。

## 每组参数怎样接到渲染

| 功能 | 从参数到后端 | 参数与数据流图 |
| --- | --- | --- |
| Outline | 角色和局部宽度分别映射到屏幕像素半径或外壳位移 | [描边](../outline/outline_introduction.md) |
| Surface | Recipe 显式组织基础表面与附加贡献，Composer 生成后端包 | [Surface](../features/surface-material.md) |
| 基础颜色 | 纹理在线性空间乘 RGB 倍率，作为基础受光颜色 | [基础颜色](../features/base-color.md) |
| Toon Light | 控制明暗交界与高光，转换给原生 Toon 曲线和材质 | [Toon Light](../features/toon-shading.md) |
| Rim Light | 四项控制换算为角度、颜色和增益，传入亮边计算 | [Rim Light](../rim/rim_light_introduction.md) |
| MatCap | 视图投影结合贴图、颜色和强度，写入逐槽材质 | [MatCap](../features/matcap.md) |
| Face | 头部局部灯向、距离图集和权重送入脸部材质函数；皮肤模式选择散射后端 | [Face](../features/face.md) |
| Eye | 眼局部坐标与虹膜深度送入平面、折射、高度场或几何路线 | [Eye](../features/eye.md) |
| Hair | 根梢颜色与发轴供四种模型复用，各模型再读取自己的高光和光路参数 | [Hair](../features/hair.md) |

跨模块共享语义处于**开发中**，由适用的后端逐项接入，Face、Eye、Hair、Outline 等使用各自的专用控制。查数值见[自动参数参考](parameters.md)，查写入顺序见[参数映射](mapping.md)。
