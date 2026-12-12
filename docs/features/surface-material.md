# Surface 表面与基础颜色

所有效果最终都落在一个“表面”上：底色是什么、法线朝哪、自发光有多少。这一页讲两件事——**底色怎么定**，以及**多个效果怎样在同一个槽里和平共处**。

**状态：** Surface 母材质与 Recipe 组合**已实现并验证**（2026-10-22，UE 5.8.3 / DX12 SM6，静态球体）；跨材质统一的颜色控制（色相、饱和度、明度一键换色）仍是**规划中**。

## 1. 实现方式对比

| | 基础颜色：贴图 × 倍率 | Surface 母材质 + Recipe |
| --- | --- | --- |
| 解决什么 | 皮肤、头发、衣服的主色 | 把底色、法线、自发光和多个 NPR 效果组织在同一个槽 |
| 在哪用 | 原材质自己的底色输入，或 Surface 的 `NPR_BaseColor*` | 内容浏览器里的 Surface 资产，或 Composer 程序接口 |
| 适合 | 角色已有材质，只想换色 | 搭新材质、写程序、调试效果组合 |

日常给角色加效果，不需要碰 Surface：Rim、MatCap、Toon 都会直接从原材质派生。Surface 是底层能力。

![底色、法线与自发光分开算](/images/diagrams/surface-compose.svg)

## 2. 方法一：基础颜色

### 2.1 算法原理

$$
\mathbf C_\text{base}=T_\text{base}(\mathbf{uv}_0)\cdot\mathbf c
$$

贴图保留局部细节，线性 RGB 倍率 \(\mathbf c\) 负责整体染色。都在线性空间里乘，Alpha 不参与。透明度由原材质负责。

### 2.2 参数与使用

| 输入 | 默认 | 说明 |
| --- | --- | --- |
| `NPR_BaseColorTexture` | 白纹理 | UV0 颜色纹理。角色原贴图要显式指定，不会自动转换原材质图 |
| `NPR_BaseColor` | 线性 RGB 0.18 | 乘到贴图上 |
| 原材质的 BaseColor | 由源材质决定 | Generic、Face、Hair 都会读它 |

在原材质里改颜色，原工作流照旧。想用 Surface：在预览实例里配贴图和颜色，运行时由 Composer 选 Recipe、`ApplyPackage` 绑定，再通过 MID 调。

陈千语 30°、45° 侧视。服装槽用 Surface 材质读取同一张原服装贴图，分别给出中性、暖色、冷色倍率，光位和其他槽不变：

![陈千语服装基础颜色倍率的两视角图集](/generated/source/Documentation/Surface/Validation/BaseColorGallery.png)

[输入、角度和原始帧哈希](/generated/source/Documentation/Surface/Validation/BaseColorGallery.json)

注意：契约里还没有接通统一的“色相、饱和度、明度”参数。别把源材质里同名的参数当成统一接口。

## 3. 方法二：Surface 母材质 + Recipe

### 3.1 算法原理

三件事分开算，谁也不改谁：

$$
\mathbf n=\operatorname{normalize}\bigl(\operatorname{lerp}(\mathbf n_\text{flat},\ \mathbf n_\text{tex},\ s_n)\bigr)
$$

$$
E=\underbrace{T_E\cdot\mathbf c_E\cdot k_E}_{E_\text{base}}+E_\text{rim}+\underbrace{\mathbf c_A\cdot k_A}_{E_\text{extra}}
$$

- \(E_\text{base}\,\) 是原有自发光（贴图 × 颜色 × 强度），\(E_\text{rim}\,\) 是 Rim 贡献，\(E_\text{extra}\,\) 是附加自发光。
- 法线是平坦法线和解码后的法线贴图按强度 \(s_n\) 插值。Rim 仍用自己的顶点世界法线，不会被法线贴图悄悄改掉。
- 三份自发光直接相加，不限幅。
- 全部用材质节点和 Material Function，不新增 HLSL 或独立 Shader Pass。原生 Toon 的光照阶段仍由 UE 处理。

| 资产 | 用途 |
| --- | --- |
| `MF_NPRSurfaceInputs` | 底色、法线和原有自发光 |
| `MF_RimLight` | 原有角域 Rim，直接引用 |
| `MF_NPRAdditiveColor` | 颜色 × 强度的附加自发光 |
| `MF_NPRComposeEmissive` | 三份贡献相加 |
| `M_NPRSurface_DefaultLit` / `SR_DefaultLit_Rim` | 普通不透明家族与 Recipe |
| `M_NPRSurface_Toon` / `SR_Toon_Rim` | 原生 Toon 家族（引用未标定的探针 Profile） |
| `MI_NPRSurface_Preview` | Default Lit 预览实例 |

两个 Master 复用同一套函数，只在最后接普通表面输出还是原生 Toon BSDF 上不同。强度 0 能关掉贡献，但不保证省掉全部计算。

**Recipe 和 Composer。** `UNPRSurfaceRecipe` 记录家族、预制材质、效果 ID、参数归属、依赖和组合规则；一个参数只能归一个效果。Composer 按调用方给的顺序，在指定家族里挑第一个满足请求的 Recipe，未知效果不会被静默跳过。挑选只生成绑定包，`ApplyPackage` 才真正创建 MID 并换材质。

### 3.2 参数与使用

1. 打开插件内容 `Principled NPR Content / Surface`，双击 `MI_NPRSurface_Preview`。
2. 指定 BaseColor、Normal、Emissive 贴图和倍率。注意：母材质引用的 Engine DefaultNormal 带细节，不要光看名字就当它是平坦法线；不需要法线时把强度设 0。
3. “边缘光”组沿用 [Rim](../rim/rim_light_introduction.md) 的四项参数；“附加自发光”是第二份独立贡献。
4. 程序接入：调用 `UNPRSurfaceComposerLibrary::ComposePackage`（家族、候选 Recipe、请求效果、目标槽），再 `ApplyPackage`，之后用 `SetRimParameters` 或原生 MID 接口调参。

`NPR_` 开头的参数是后端输入，**不是**全局语义 ID，原生 MID 接口也不会自动做硬域校验。全部字段见[参数参考](../principled/parameters.md)。

| 基础表面 | 同槽加 Rim 与附加自发光 | 原生 Toon | 同槽 Toon 与 Rim |
| --- | --- | --- | --- |
| ![基础颜色纹理和切线法线](/generated/source/Documentation/Surface/Validation/SurfaceBase.png) | ![基础表面、Rim 和附加自发光](/generated/source/Documentation/Surface/Validation/SurfaceRim.png) | ![Toon 表面基线](/generated/source/Documentation/Surface/Validation/ToonBase.png) | ![Toon 与 Rim](/generated/source/Documentation/Surface/Validation/ToonRim.png) |

来源：512×512 独立预览场景的真实渲染导出。开关 Rim 前后 BaseColor 和 Normal 缓冲差为 0；三份自发光相加的相对误差约 0.885%，低于 1% 门限。

## 4. 实现状态与验证入口

- Surface 组合：**已实现并验证**。覆盖基础表面、同槽多贡献、原生 Toon + Rim、两种描边共存。角色、动画、Cook 和性能还没验收。
- 统一颜色控制：**规划中**。需要先约定颜色空间、叠加顺序和遮罩规则。
- 默认只支持普通不透明的 StaticMesh / SkeletalMesh，不自动适配 Material Layers、Masked、Translucent、WPO 或任意原材质图。
- 描边不归 Surface 管：屏幕描边继续用 CustomDepth/Stencil 和后处理，反向壳继续用辅助几何。

| 记录 | 内容 |
| --- | --- |
| [实施记录](/generated/source/Documentation/Surface/Implementation.md.txt) | 方案与步骤 |
| [汇总门禁](/generated/source/Documentation/Surface/ImplementationValidation.json) | 18 项汇总检查 |
| [资产检查](/generated/source/Documentation/Surface/AssetAudit.json) | 90 项真实二进制资产检查 |
| [GPU 指标](/generated/source/Documentation/Surface/Validation/GpuMetrics.json) | 17 张 GPU 捕获的读数 |
| [Rim 回归](/generated/source/Documentation/Surface/RimRegression/ImageMetrics.json) | 原有 Rim 图像门禁重跑 |

源码：`NPRSurfaceRecipe.h/.cpp`、`Tools/create_surface_master_assets.py`、`Tools/audit_surface_master_assets.py`、`Tools/check_surface_validation.py`；测试 `NPRSurfaceComposerTests.cpp`、`NPREditor/Private/Tests/NPRSurfaceRenderTests.cpp`。
