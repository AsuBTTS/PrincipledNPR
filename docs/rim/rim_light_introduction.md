<!-- Generated from Documentation/rim_light_introduction.md. Edit the original, then run npm run docs:generate. -->

# Rim 边缘光

表面一转到侧对相机，边缘就亮起来，角色立刻从背景里跳出来。Rim 就做这一件事，四个旋钮管完：亮边往里伸多宽、边界多软、什么颜色、多亮。

**状态：** 独立 Rim 材质、四项参数契约、C++ / MID 动态调参和原材质派生**已实现并验证**；完整 Principled 解析和任意角色的自动转换仍在**开发中**。

## 1. 实现方式对比

| | 从原材质派生 | Surface Recipe 组合 |
| --- | --- | --- |
| 做法 | 复制原材质图，在自发光上追加 `MF_RimLight` | 用 Surface 母材质显式组织底色、法线和自发光，再接 Rim |
| 原贴图和参数 | 全部保留 | 需要把输入重新指定给母材质 |
| 入口 | **通用 → Rim 边缘光**，按槽勾选 | 内容浏览器里的 `MI_NPRSurface_Preview`，或 Composer 接口 |
| 怎么选 | 日常给角色加亮边，选它 | 写程序、做底层组合调试时用 |

两条路共用同一个亮边算法。

## 2. 方法一：从原材质派生（日常用法）

### 2.1 算法原理

![用侧面角决定亮边](/images/diagrams/rim-angle.svg)

**第一步：把表面朝向换成“离轮廓多远”的角度。** 侧对相机是 0°，正对相机是 90°。

$$
\gamma=\arcsin\bigl(\operatorname{sat}(\mathbf N\cdot\mathbf V)\bigr),\qquad
\omega=\theta_\text{width}\cdot\frac{\pi}{180},\qquad
w_a=\theta_\text{soft}\cdot\frac{\pi}{180}
$$

\(\theta_\text{width}\,\)、\(\theta_\text{soft}\,\) 是界面上的宽度和柔和度（度）。\(\mathbf N\) 默认是顶点世界法线 `VertexNormalWS`，\(\mathbf V\) 是从表面指向相机的 `CameraVectorWS`。

**第二步：平滑过渡，顺手抗锯齿。** 用 `DDX`、`DDY` 估计相邻像素的变化，保证过渡至少有半个像素宽：

$$
p(x)=\max\Bigl(\tfrac12\bigl(|\partial_x x|+|\partial_y x|\bigr),10^{-5}\Bigr),\qquad
w=\max\bigl(w_a,\,p(\gamma)\bigr)
$$

$$
u=\operatorname{sat}\Bigl(\frac{\gamma-\omega+w}{2w}\Bigr),\qquad
\text{shape}=1-u^2(3-2u)
$$

所以柔和度设成 0 也不会出锯齿。

**第三步：挡掉背面，加到自发光。**

$$
q=\mathbf G\cdot\mathbf V,\quad v=\operatorname{sat}\Bigl(\frac{q+p(q)}{2p(q)}\Bigr),\quad
\text{front}=v^2(3-2v)
$$

$$
E=E_\text{base}+\mathbf c\cdot k\cdot\text{shape}\cdot\text{front}+E_\text{extra}
$$

\(\mathbf G\) 是几何法线，\(\mathbf c\) 是颜色，\(k\) 是强度。只有权重做 0–1 限制，最终相加不截断，HDR 亮度保留。

举例：宽度 8°、柔和 2°、正面门控接近 1 时——

| 侧面角 γ | u | shape | 看起来 |
| --- | --- | --- | --- |
| 6° | 0 | 1 | 完整亮边 |
| 8° | 0.5 | 0.5 | 过渡中点 |
| 10° | 1 | 0 | 没有亮边 |

注意：Rim 是**自发光**，不认灯光方向，也不会被投射阴影压暗。它是一层造型亮边，不是物理反光。算法全部用材质节点搭成，没有额外 HLSL 文件，源头在 `Tools/create_rim_light_assets.py`。

### 2.2 参数与使用

| 控制 | 默认 | 硬范围 | 建议先试 |
| --- | --- | --- | --- |
| 亮边宽度 | 8° | 0°–90° | 1°–35° |
| 边缘柔和度 | 新槽 12°（旧资产和程序结构 2°），是过渡半宽 | 0°–90° | 4°–25° |
| 边缘光强度 | 0（预览实例覆盖为 1） | 有限非负 | 0–2 |
| 边缘光颜色 | 线性 RGB 白 | 每通道有限非负，忽略 Alpha | 0–1 |

强度 0 和黑色都是合法的“关掉”。柔和度大于宽度时，可能没有完整强度区。角度宽度不是固定像素厚度，模型形状和距离都会影响观感。

1. 选中角色，打开 **通用 → Rim 边缘光**，点 **读取选中角色**。
2. 在 **网格与材质槽** 里按槽名找到目标，勾选 **启用 Rim**。
3. 直接调颜色、宽度、柔和度和强度，预览实时更新。切到别的槽，草稿会保留。
4. 用 **隔离**、**隔离当前 Mesh**、**只看当前 Rim 效果** 和原材质对比检查。默认保持原着色模型，需要时单独选 **Subsurface · 次表面**（会重新生成副本并编译）。
5. 点 **保存角色 Rim**。

不需要填 Index、选 Recipe，也不需要重新指定底色、法线和自发光。**风格资产**（可选）只是参数来源，每个槽的值独立保存；Rim 没有全局或角色级继承链。

同一 Toon 表面依次是原材质、Rim 归零、绿色 Rim、更高强度。看亮边的同时，留意中心色阶有没有被保住：

| 原材质 | Rim 归零 | 绿色 Rim | 提高强度 |
| --- | --- | --- | --- |
| ![原 Toon 表面](/generated/source/Documentation/RimLight/OriginalSurface-2026-10-26/Toon/Original.png) | ![Rim 归零](/generated/source/Documentation/RimLight/OriginalSurface-2026-10-26/Toon/Off.png) | ![绿色 Rim](/generated/source/Documentation/RimLight/OriginalSurface-2026-10-26/Toon/Green1.png) | ![较强绿色 Rim](/generated/source/Documentation/RimLight/OriginalSurface-2026-10-26/Toon/Green2.png) |

[原表面实拍记录](/generated/source/Documentation/RimLight/OriginalSurface-2026-10-26.md.txt) · 归零与原材质的最大通道差为 0。

## 3. 方法二：Surface Recipe 组合（底层）

### 3.1 算法原理

亮边计算和方法一完全一样，区别在于表面是怎么来的：Surface 母材质分别接收 BaseColor、Normal、Emissive，Rim 的贡献和原有自发光、附加自发光三份相加。Rim 不写底色和法线，也不覆盖原有自发光。合成规则见 [Surface 与基础颜色](../features/surface-material.md)。

### 3.2 参数与使用

- **在编辑器里看：** 打开插件内容 `RimLight / MI_RimLight_Preview`，单独比较四项参数；或打开 `Surface / MI_NPRSurface_Preview` 看完整组合。
- **在程序里调：** 先 `ApplyPackage` 绑定已经接好 Rim 的材质，再在同一个 MID 上调用 `SetRimParameters`，不用每次重建材质。

```cpp
FNPRRimParameters Rim;
Rim.RimGrazingAngleRad = FMath::DegreesToRadians(25.0);
Rim.RimEdgeHalfWidthRad = FMath::DegreesToRadians(2.0);
Rim.RimPeakScale = 1.0f;
Rim.RimColor = FLinearColor(1.0f, 0.2f, 0.1f);
FString Error;
const bool bUpdated = Binding->SetRimParameters(Rim, Error);
```

程序结构里的角度是**弧度**，材质参数是**度**，接口负责转换。任何一项不合法、槽里缺参数或材质已被别人换掉，整次更新失败并保留旧值。`RestoreMaterials` 只恢复仍归本组件管的材质。详见[动态调参说明](/generated/source/Documentation/RimLight/RuntimeBinding.md.txt)。

| 宽度变化 | 颜色变化 |
| --- | --- |
| ![较宽亮边的真实球体导出](/generated/source/Documentation/RimLight/BindingValidation/Wide25.png) | ![红色亮边的真实球体导出](/generated/source/Documentation/RimLight/BindingValidation/Red25.png) |

来源：2026-10-22，UE 5.8.3 / DX12 SM6，512×512 受控球体的渲染导出。

## 4. 实现状态与验证入口

限制：

- 不响应灯光方向和投射阴影；最终显示受曝光、雾和色调映射影响。
- 依赖像素导数，只能用在像素阶段，不能接到顶点位移。
- 透明 Blend Mode 还没适配；复杂材质层、动画、多 LOD、Cook 和性能需要各自验收。

| 记录 | 覆盖 |
| --- | --- |
| [参数与材质契约](/generated/source/Documentation/RimLight/MaterialParameters.v1.json) | 四项参数的 ID、单位和材质名 |
| [Rim 执行记录](/generated/source/Documentation/RimLight/ImplementationValidation.json)、[图像指标](/generated/source/Documentation/RimLight/BindingValidation/ImageMetrics.json) | 2026-10-22，三项自动化、八项图像门禁 |
| [原材质 Rim 检查](/generated/source/Documentation/RimLight/OriginalSurface-2026-10-26.md.txt) | 2026-10-26，原表面派生、逐槽保存、Subsurface |
| [槽位操作说明](/generated/source/Documentation/RimLight/EditorWorkflow.md.txt) | 源图支持范围与旧数据兼容 |

源码：`NPRRimParameters`、`NPRStyleBindingComponent`、`NPRRimMaterialBuilder`、`Tools/create_rim_light_assets.py`。
