<!-- Generated from Documentation/ToonLight/使用说明与实现.md. Edit the original, then run npm run docs:generate. -->

# Toon Light 明暗

赛璐璐风格的核心就一条线：明暗交界。Toon 页让你决定这条线**放在哪**、**有多软**，再单独加一块高光。调好的整套响应可以存成风格，也能打包成运行时材质。

**状态：已实现并验证**，范围限于 2026-10-28 至 29 的环境与夹具（UE 5.8.3、RTX 4060 Laptop、DX12 SM6）：Editor/Game 构建、Cook、13 项自动化、23 张 HDR 捕获，以及独立 Game 的两项绑定测试都通过。高光仍是参考近似，完整 S58 生产门禁还没验收。

## 1. 实现方式对比

Toon 页的第一个选择是**着色模型**：

| | Substrate Toon | 继承原模型 / Default Lit |
| --- | --- | --- |
| 明暗 | 由艺术参数生成原生 Toon 曲线，交界位置和软硬都能调 | 保留原着色，Toon 艺术值只保存不执行 |
| 高光 | 由艺术参数生成近似高光曲线 | 原材质自己的高光 |
| 适合 | 想要清楚的色阶、可控的交界 | 原材质已经有满意的受光（比如 Subsurface），只想统一存风格 |
| 代价 | 切换模型、首次生成需要编译 | 几乎不改原图 |

“继承原模型”会保留受支持源图的着色模型和实例覆写，不会偷偷换成 Default Lit。旧风格加载时新字段默认 `Inherit`，不会改变已有场景。

## 2. 方法一：Substrate Toon

### 2.1 算法原理

**明暗曲线。** 设 \(q=\mathbf N\cdot\mathbf L\in[-1,1]\)，中心 \(\tau\)，半宽 \(w\)：

$$
z=\operatorname{clamp}\Bigl(\frac{q-\tau+w}{2w},0,1\Bigr)\quad(w>0),\qquad
H(z)=z^2(3-2z)
$$

$$
\mathbf R=\mathbf R_\text{dark}+(\mathbf R_\text{lit}-\mathbf R_\text{dark})\cdot H(z)
$$

\(w=0\) 时退化成硬阶跃：\(q<\tau\) 取 0，\(q=\tau\) 取 0.5，\(q>\tau\) 取 1。过渡形状也可以选线性 \(z\)。

![明暗交界的位置与软硬](/images/diagrams/toon-ramp.svg)

例：\(\tau=0.20\)、\(w=0.08\)，过渡从 \(q=0.12\) 开始、到 \(0.28\) 结束，\(q=0.20\) 正好是两色中点。

原生曲线用 \([0,1]\) 坐标，所以先换算 \(u=(q+1)/2\)、\(t=(\tau+1)/2\)、\(h=w/2\)。生成器保留原函数的支持区间和导数：线性用少量转折键，Hermite 用三次曲线和切线，每通道通常不超过 5 个键。越界时先限制函数的可达域，不会把域外的亮平台压成 1。

引擎会把曲线在 \((i+0.5)/R\) 处采样成 FP16 纹理再双线性读取（\(R\) 默认 64），所以转折点附近会有过滤差异。

**高光映射。** 参考模型用半向量与法线的夹角 \(\theta\)，半峰角 \(\beta\)：

$$
\delta=0.95\,s\cdot\min\bigl(\beta,\tfrac{\pi}{2}-\beta\bigr),\qquad
S(\theta)=k\,\bigl(1-H(\theta;\beta,\delta)\bigr)
$$

\(s\) 是边缘柔度，\(k\) 是峰值倍率。原生 SpecularRamp 吃的是 GGX 分布经能量查表后的值，所以 Adapter 用各向同性 roughness = 0.5 的 \(D(\theta)/D(0)\) 反算参考曲线。原生着色还包含视角相关的能量 LUT、F0、可见度和灯型处理，矩形光、各向异性和复杂视角下不保证角域等价。界面上标着“原生后端近似”，就是这个意思。

### 2.2 参数与使用

| 参数 | 含义与默认 | 硬域 / 推荐 |
| --- | --- | --- |
| `TerminatorDotCenter` | 明暗中心，默认 0 | [-1, 1] / [-0.5, 0.5] |
| `TerminatorDotHalfWidth` | 过渡半宽，默认 0.05 | [0, 0.5] / [0, 0.25] |
| `SpecHalfAngleRad` | 高光半峰角，默认 8°，存弧度 | [1°, 60°] / [1°, 25°] |
| `SpecEdgeSoftness` | 高光边缘柔度，默认 0.15 | [0, 1] |
| `SpecPeakScale` | 高光峰值倍率，默认 1 | 非负有限 / [0, 2]；超过 FP16 上限 65504 会拒绝 |

解析顺序：契约默认 → Style Defaults → Generic 材质覆写 → 当前槽的稀疏覆写。行尾 ↺ 删除本槽覆写，别用写 0 代替。暗部 / 亮部响应 RGB 是线性系数，还会再乘原底色和照明，不是屏幕上的绝对颜色。

![Toon Light 页面：左侧参数和小曲线、中央角色、右侧 Section 列表](/generated/source/Documentation/ToonLight/Validation/UI/Narrow.png)

1. 选中角色，打开 **通用 → Toon 光照**，点 **使用关卡选中角色**。
2. 在模型上点选区域，或在右侧选 `LOD / Section → 材质槽`。同一槽的行会一起选中。需要看清就 **隔离当前槽**。
3. 选着色模型，调中心、半宽、响应颜色和高光。小曲线上拖动改中心，按住 Shift 拖动改半宽；**放大编辑 ↗** 打开大曲线。也可以点 **创建 / 刷新私有预览**。
4. 需要原始曲线、偏移纹理、排线、消光时展开“后端高级”。先取消 **由艺术参数生成曲线**（或高光的对应开关），再手动改 Ramp，否则下次调艺术参数会把它重新生成。
5. 点 **保存风格**：同时保存统一艺术参数和含原始高级设置的后端预设。
6. 点 **应用到所选槽**：生成独立的不可变资源包并写入角色绑定。最后**保存关卡**。

选择是按材质槽生效的：多个 Section 共用一个槽时会一起变。预览里的描边辅助网格也能被点中，系统会顺着附着关系找回源网格，不用为了选区域关掉描边。普通左键选择，拖动超过 4 像素不切换。

陈千语 30°、45° 侧视。上半只移动明暗中心，看衣料亮区大小的变化；下半中心固定在 0，只改过渡半宽，看交界怎样变软：

![Toon Light 色阶中心与过渡的陈千语侧视图集](/generated/source/Documentation/ToonLight/Validation/CharacterGallery.png)

[输入、角度和原始帧哈希](/generated/source/Documentation/ToonLight/Validation/CharacterGallery.json)

## 3. 方法二：继承原模型 / Default Lit

### 3.1 算法原理

不生成 Toon 曲线，原材质的着色模型和专用输入原样保留。艺术值照常保存进风格，材质包会记下“本后端不执行这些 Ramp 映射”的限制。之后切回 Substrate Toon 时，这些值立刻生效。

### 3.2 参数与使用

在第 3 步把着色模型选成 **继承原模型** 或 **Default Lit**，其余步骤相同。生成高光时会用独立的 `NPR_ToonReferenceRoughness=0.5`，原来的粗糙度连接保存在转接节点里；关掉艺术高光或切回 Default Lit 时原连接自动恢复。

## 4. 保存、运行时与支持范围

- 后端包包含独立的 ToonProfile、母材质和材质实例，不覆盖现有资产。`NPRStyleBindingComponent` 保存目标 Mesh 和 `ToonPackage`，注册时调用 `ApplyConfiguredToon`。
- 运行时为每个槽创建自己的 MID。先检查所有槽和参数再换材质，任一失败就整体失败；恢复时只还原仍归本组件管的材质。
- 同一表面再加 Rim 时，`ApplyConfiguredRim` 只更新 Rim 的四个参数，不会用旧 Rim 母材质盖掉 Toon。
- 支持 Opaque / Masked 的传统输入、Material Attributes、直接 Toon 和直接 Shading Models 根节点。任意分层 Substrate 和透明材质会在换材质前给出诊断。
- 首次启动可能遇到 PSO miss，“没有新增 Shader 编译”不等于“首次切换绝无卡顿”。

## 5. 实现状态与验证入口

**已实现并验证**（范围见上）。2026-12-11 在 `dev`（`ab5b90c`）的定向回归中，`NPR.Toon.WidgetRender` 窄窗口渲染通过（此前 12-10 的一轮全模块回归里它曾失败，见 [Face 工作记录](../reference/face-worklog.md)）。详细数值、原始数据和未覆盖项：[本轮验证](../reference/toon-validation.md) · [Validation.json](/generated/source/Documentation/ToonLight/Validation.json) · [验收清单](/generated/source/Documentation/ToonLight/ImplementationPlan.md.txt) · [后端约定](/generated/source/Documentation/ToonLight/ToonBackendContract.v1.json)。

源码（相对 `Plugins/PrincipledNPR/Source/`）：参数 `NPRRuntime/Public/NPRToonParameters.h`；风格解析 `NPRStyleProfile::ResolveToonParameters`；转换与曲线 `NPREditor/Private/NPRToonBackend.cpp`；页面 `NPRToonEditorUI.cpp`；自动化 `NPR.Toon.Contract / Adapter / EditorWorkflow / Persistence / Render / RuntimeBinding / WidgetRender`。
