<!-- Generated from Documentation/Hair/Texture.md. Edit the original, then run npm run docs:generate. -->

# Hair Texture

最直接的一种：光带画在贴图里，画哪亮哪。我们在原头发材质上叠两层不同形状的亮带，分开设置发根、发梢和发束暗缝，还能选高光跟随视角还是跟随基底光照。

**状态：已实现并验证。**

| 陈千语原材质 | 应用 Hair Texture 后 |
| --- | --- |
| ![UE GPU 捕获的陈千语原始头发](/generated/source/Documentation/Hair/Evidence/ChenQianyuOriginal.png) | ![同镜头下应用 Hair Texture 后的头发](/generated/source/Documentation/Hair/Evidence/ChenQianyuHairTexture.png) |

右边只在头发槽上用了偏蓝的梢色和一层程序渐变高光，原发影材质保持不动。

## 1. 原理

![Hair Texture · 绘制颜色与高光](/images/parameters/hair-texture.svg)

**根梢颜色。** 用根梢坐标 \(u\)（默认 UV0 的 V）在发根和发梢颜色之间插值：

$$
k=\operatorname{smoothstep}(u_0,\ u_1,\ u),\qquad
\mathbf C=\mathbf C_\text{src}\cdot\mathbf B\cdot\mathbf t\cdot\operatorname{lerp}(\mathbf t_\text{root},\mathbf t_\text{tip},k)\cdot\operatorname{lerp}(1,\ AO,\ s_{AO})
$$

**两层高光。** 每层用贴图颜色和染色得到目标色 \(\mathbf H_i\)，插值权重是强度、贴图 Alpha 和共用遮罩的乘积：

$$
\alpha_i=a_i\cdot A_i\cdot M,\qquad \mathbf C\leftarrow\operatorname{lerp}\bigl(\mathbf C,\ \operatorname{blend}(\mathbf C,\mathbf H_i),\ \alpha_i\bigr)
$$

`blend` 是 Add、Replace 或 Screen，先第一层后第二层。例：源红通道 0.2，高光红通道 0.4，Alpha 和遮罩都是 1，权重 0.5 → Add 得 0.4，Replace 得 0.3，Screen 得 0.36。

**视角影响。** 用切线空间视线的法向余弦绝对值读横向 Ramp，视角权重同时沿发轴平移高光 UV。“高光受光比例”从 1 往 0 调时，高光的正增量逐渐挪到自发光（Unlit 直接处理自发光颜色）。

## 2. 参数

| 控制 | 默认 | 范围 | 说明 |
| --- | --- | --- | --- |
| 基础颜色贴图、整体 / 根 / 梢染色 | 空、线性白 | 颜色各通道 0–4，常用 0.25–1.5 | 空贴图取白 |
| 根梢坐标、渐变起止 | UV0 的 V，正向，0→1 | U/V、可反转；起止至少差 0.001 | |
| 发丝方向、镜像 | 网格切线基 X 轴，方向图空，G 正向 | 切线 / 副切线 / UV0 的 RG 方向图 | 零向量回退到切线 |
| 遮蔽贴图、强度、共用高光遮罩 | 空、0 | 红通道 0–1 | 空遮罩取 1 |
| 两层高光贴图、颜色、权重 | 空、线性白、0 | 颜色 0–4，权重 0–1 | 贴图 Alpha 参与覆盖 |
| 每层 UV、混合方式 | 缩放 1、偏移 0、旋转 0°、Add | 缩放 0.25–4、偏移 ±1、旋转 ±180° | 绕中心缩放旋转，再平移 |
| Ramp、视角影响 | 空、0 | 0–1，从 0.1 试起 | |
| 高光受光比例 | 1 | 0–1 | 见上文 |

所有贴图用普通 sRGB Texture2D。方向图的 RG 以解码后的线性值为准，0.5 是零偏移。

## 3. 操作

1. 打开 **特化 → 头发**，选头发槽，行尾 **隔离** 单看它。
2. 勾选 **启用 Hair**，模型选 Texture。选一张带 Alpha 的高光贴图，第一层权重设 0.3，用 **Add** 提亮。要直接盖颜色用 **Replace**，要柔和提亮用 **Screen**。第二层独立设置。
3. 设置发根和发梢颜色，检查 UV0 的根梢方向（可选 U / V、可反转）。有暗缝遮蔽贴图就用红通道加深。
4. **读取风格** / **保存风格** 管 Style Profile；**恢复默认值** 重置当前草稿。
5. **应用到所选槽**，保存关卡。

## 4. 实现状态与验证

**已实现并验证。** 2026-12-10，Windows、UE 5.8.3、RTX 4060 Laptop、DX12 SM6，Editor 与 Game 构建，五项编辑器用例通过。

- 平面和球体验证两层高光、根梢反转、遮罩、Ramp、UV 变换、混合和受光比例：关闭 Hair 时中心像素误差为 0，两层各贡献约 0.201 的线性红或绿通道。[GPU 读数](/generated/source/Documentation/Hair/Evidence/Metrics.json)
- 陈千语真实网格：正面抓帧 7050 个像素的线性 RGB 差超过 0.025。透显、投射阴影和动画稳定性不在这次验证范围内。
- 最多新增七个纹理采样点（基础色、方向、遮蔽、共享遮罩、Ramp、两层贴图）。

复现：`Automation RunTests NPR.Hair.EditorWorkflow+NPR.Hair.TextureGPU`，输出在 `Saved/NPR/Hair/Texture/`。打包后运行 `NPR.Hair.RestoredTextureMap`，从磁盘恢复派生材质、Profile 和显式零权重。

支持不透明、Masked 传统表面，以及直接连接的 Substrate Toon、Slab、Shading Models 和 Unlit，保留源图的裁切、法线和着色模型。
