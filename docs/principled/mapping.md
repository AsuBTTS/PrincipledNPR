# 参数到渲染后端的映射

这一页回答：**我调的这个值，最后写进了哪个材质参数？中间转换了什么？**

```text
画面控制 → 读共享值和槽位覆写 → 检查当前材质能接哪些输入 → 换单位 → 写入后端
```

覆写以稳定 ID 为键。缺字段就读上一层，写 0 就保留 0，“恢复继承”删除本层字段。硬域用来校验，推荐范围只是调节参考。

## Toon 明暗

五个 Generic 参数（`TerminatorDotCenter`、`TerminatorDotHalfWidth`、`SpecHalfAngleRad`、`SpecEdgeSoftness`、`SpecPeakScale`）由 Adapter 转成原生 Toon 曲线：

$$
u=\frac{q+1}{2},\qquad t=\frac{\tau+1}{2},\qquad h=\frac{w}{2}
$$

\(q=\mathbf N\cdot\mathbf L\) 原本在 \([-1,1]\)，原生曲线用 \([0,1]\) 坐标，所以中心和半宽一起换算。高光以各向同性 roughness = 0.5 的 GGX 分布反算参考曲线，属于**近似**映射。结果写进新的不可变 ToonProfile 和材质包，不改原资产。→ [Toon 明暗](../features/toon-shading.md)

## Rim 边缘光

| 语义 ID | 材质参数名 | 类型 | 写入前的转换 |
| --- | --- | --- | --- |
| `RimGrazingAngleRad` | `亮边宽度` | Scalar | 弧度 × 180/π → 度 |
| `RimEdgeHalfWidthRad` | `边缘柔和度` | Scalar | 弧度半宽 × 180/π → 度半宽 |
| `RimPeakScale` | `边缘光强度` | Scalar | 直接传 |
| `RimColor` | `边缘光颜色` | Vector | 线性 RGB 直接传，Alpha 忽略 |

材质内部再把度转回弧度。所以别把语义里的弧度值直接写进这两个中文参数。`FNPRRimParameters` 负责类型、默认值和 `Validate`，`SetRimParameters` 在同一个 MID 上更新四项。→ [Rim 边缘光](../rim/rim_light_introduction.md)

## MatCap

`MatCapWeight` 直接映射到标量 `NPR_MatCapWeight`（0–1），关闭时写 0。贴图、染色、遮罩、UV 变换和混合方式是逐槽后端控制，由 `FNPRMatCapParameters` 校验。→ [MatCap](../features/matcap.md)

## Surface 组合

```text
UNPRSurfaceRecipe → ComposePackage → UNPRBackendStylePackage → ApplyPackage → 同槽 MID
```

Composer 在指定家族里挑第一个满足请求的 Recipe，并校验参数归属和类型。`NPR_` 开头的参数是后端输入，不是全局语义 ID。→ [Surface 与基础颜色](../features/surface-material.md)

## 描边

描边有自己的继承链：`Actor.BaseSettings → Component → Material Slot → Section`，按勾选字段逐级替换，区域倍率取最深一层，不逐层相乘。

$$
w=w_\text{base}\cdot s_\text{edge}\cdot s_\text{local}
$$

| 写入的材质参数 | 来源 |
| --- | --- |
| `OutlineColor` | 描边颜色 |
| `WidthCm` / `WidthPixels` | 当前方式的区域宽度 \(w\)，不活动方式写 0 |
| `DepthBiasCm` | 屏幕空间的深度容差 |
| `UseVertexColorWidth`、`UseWidthMask`、`WidthMask` | 反向壳的局部宽度开关与贴图 |

`StencilId` 和辅助网格可见性是运行数据，不是风格参数。像素宽度不能直接换算成厘米，它取决于距离、投影和几何。→ [描边](../outline/outline_introduction.md)

## 特化效果

| 功能 | 怎样写入 |
| --- | --- |
| 面部 | 解析“共享风格 → 槽位覆写”，把头部局部灯向、图集层号和各项权重写进 Face 主材质的 MID |
| 眼睛 | `NPREyeMaterial` 把语义参数写成实际 MID 参数，眼轴和 UV 分区来自 `NPREyeBinding` |
| 头发 | `FNPRHairParameters` 把参数映射到当前模型的 MID；换模型需要编辑器重新派生材质 |

| 粒度 | 当前支持 |
| --- | --- |
| 整角色 / 多 Mesh | 描边有角色级配置；其他效果按槽绑定 |
| Mesh / 组件 | 描边有组件级覆写 |
| 材质槽 | 所有效果的基本单位；同槽的多个 Section 一起变 |
| Section | 只有描边支持，且要求单 LOD、独占材质槽 |
| 顶点 / UV0 | 反向壳描边可乘顶点色 R 和 UV0 遮罩；屏幕空间不行 |
