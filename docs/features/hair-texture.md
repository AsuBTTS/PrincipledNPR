<!-- Generated from Documentation/Hair/Texture.md. Edit the original, then run npm run docs:generate. -->

# Hair Texture 头发特化材质

**已实现并验证。** 这一阶段用贴图控制发束颜色和绘制高光。我们可以在已有头发材质上添加两层不同形状的亮带，分开设置发根、发梢和发束暗缝，并选择让高光跟随视角或基底光照。

| 陈千语原材质 | 应用 Hair Texture 后 |
| --- | --- |
| ![UE GPU 捕获的陈千语原始头发](/generated/source/Documentation/Hair/Evidence/ChenQianyuOriginal.png) | ![同镜头下应用 Hair Texture 后的头发](/generated/source/Documentation/Hair/Evidence/ChenQianyuHairTexture.png) |

图像由 UE 场景捕获导出。两侧共用角色、相机和灯光。右侧只在头发槽上使用偏蓝的梢色及一层程序渐变高光，原发影材质保持原有绑定。

## 实现方式与选择

贴图适合已经画好高光位置和形状的角色。先准备根梢和高光纹理，再用分层颜色与强度细调。

![Hair Texture · 绘制颜色与高光](/images/parameters/hair-texture.svg)

## 参数与计算

| 控制 | 默认 | 硬域及建议 | 计算 |
| --- | --- | --- | --- |
| 启用、模型 | 关闭、Texture | 开关。此表说明 Texture 模型的参数 | 关闭时输出源材质。 |
| 基础颜色贴图、整体/根/梢染色 | 空、线性白 | 颜色各通道 0–4，常用 0.25–1.5 | 空贴图取白。原底色乘基础颜色、整体染色和根梢染色。 |
| 根梢坐标及渐变起止 | UV0 的 V，正向，0→1 | U/V、可反转。范围 0–1，起止至少相差 0.001。 | 用 `smoothstep(Start, End, u)` 在发根与发梢之间插值。 |
| 发丝方向和镜像 | 网格基底 X 轴，方向图空，G 轴正向 | 网格切线、网格副切线、UV0 的 RG 方向图 | 在 UE 提供的局部切线基中解码 RG，归一化后投影视线，零向量回退到切线。G 可反转以适配已镜像的资源。 |
| 遮蔽贴图及强度、共用高光遮罩 | 贴图空、强度 0 | 红通道 0–1 | 底色乘 `lerp(1, AO, Strength)`。空的共用高光遮罩取 1。 |
| 两层高光贴图、颜色、混合权重 | 每层空、线性白、0 | 颜色 0–4，权重 0–1。贴图 Alpha 参与覆盖。 | 每层以贴图颜色和染色计算目标颜色，强度、Alpha 和共用遮罩相乘后用作插值权重。 |
| 每层的 UV、混合方式 | 缩放 1、偏移 0、旋转 0°、Add | 每轴缩放 0.25–4、偏移 ±1，旋转 ±180°。Add、Replace、Screen。 | 围绕中心缩放与旋转，最后平移。两层按第一层、第二层顺序合成。 |
| Ramp 与视角影响 | Ramp 空、权重 0 | 0–1，常用从 0.1 试起 | 以切线空间视线的法向余弦绝对值读取横向 Ramp。视角权重同时按发轴平移高光 UV。 |
| 高光受光比例 | 1 | 0–1 | 1 让颜色混合随源材质受光。向 0 调整时将高光的正增量移到原自发光。Unlit 直接处理原自发光颜色。 |

所有贴图使用普通 sRGB Texture2D。方向图的 RG 以 sRGB 解码后的线性值为基准，0.5 表示零偏移。项目原有 `HairShiftAngleRad` 等草案语义保持原有定义。Texture 后端的贴图旋转和视角位移是独立的艺术控制。

例如，源红通道为 0.2，某层高光红通道 0.4，Alpha 与遮罩均为 1，权重为 0.5。Add 的输出是 0.4，Replace 的输出是 0.3，Screen 的输出是 0.36。Unlit 或高光正增量走自发光时仍受场景曝光和色调映射影响。

## 使用

1. 在关卡选择角色，打开 **窗口 → NPR 调制 → Specialized NPR → Hair · 头发**。从列表或角色预览中选中头发材质槽。勾选该行的 **隔离** 可以单看这个槽。
2. 勾选 **启用 Hair**。选一张包含 Alpha 的高光贴图，将第一层权重设为 0.3。用 **Add** 增亮原底色。需要直接覆盖颜色时使用 **Replace**，需要柔和渐亮时使用 **Screen**。第二层可独立选择贴图、颜色、变换和方式。
3. 设置发根和发梢颜色，检查模型 UV0 的发根方向。可选择 U 或 V 并反转根梢。如果有代表暗缝的遮蔽贴图，用红通道与遮蔽强度控制加深的幅度。
4. 要复用参数，选择 **Style Profile** 并点 **读取风格**。**保存风格** 将面板参数写入 Profile。直接改参数后应用会把与所选 Profile 不同的字段作为槽位覆写保存。**恢复默认值** 会重置当前草稿，再点 **读取风格** 可恢复到 Profile 的值。
5. 点击 **应用到所选槽** 后保存关卡。运行时会按硬引用恢复派生材质、Profile 和局部覆写。用 **恢复原材质** 移除 Hair 并回到 Hair 应用前的材质。需要同时用 Toon、Rim 或 MatCap 时，先应用这些通用效果，再给同一槽派生 Hair。

## 兼容范围

支持不透明和 Masked 传统表面，以及直接连接的 Substrate Toon、Slab、Shading Models 和 Unlit。保留源图的裁切、法线和着色模型。老材质与空配置可继续使用。视角高光以网格切线基和 UV0 为基础。颜色、风格化透射、刘海透显和独立发影的操作见 [Hair 颜色、透射与角色覆盖](hair-integration.md)。其他模型见 [Kajiya–Kay](hair-kajiya-kay.md)、[Marschner](hair-marschner.md) 和 [Yan Fur](hair-yan-fur.md)。

## 实现入口

`FNPRHairParameters` 管理参数和校验，`FNPRHairSlot` 读取 Profile 与局部覆写，`UNPRStyleBindingComponent` 管理运行时材质实例。`NPRHairMaterialBuilder` 派生材质，复用既有材质参数拷贝和资产保存入口。`SNPRHairEditor` 管理逐槽草稿、隔离与预览。


## 验证

2026-12-10，在 Windows、UE 5.8.3、RTX 4060 Laptop GPU 和 DX12 SM6 下执行 Editor 与 Game Development 构建。编辑器运行 `NPR.Hair.EditorWorkflow`、`NPR.Hair.TextureGPU`、`NPR.Eye.Contract`、`NPR.MatCap.ProjectionGPU`、`NPR.Rim.StyleProfile`，五项通过。

- 平面与球体验证两层高光、根梢反转、遮罩、Ramp、UV 变换、混合和高光受光比例。关闭 Hair 的中心像素误差为 0，两层各贡献约 0.201 的线性红或绿通道。相同机位下，变换前后中心像素的最大通道差约 0.150。[GPU 线性读数](/generated/source/Documentation/Hair/Evidence/Metrics.json)
- 陈千语的真实网格使用来源头发材质派生，正面抓帧有 7050 个像素的最大线性 RGB 差超过 0.025。覆盖同一角色和视角；透显、投射阴影及动画稳定性不属于本验证。
- 测试中的兼容 Substrate Toon 派生材质仍暴露先前的 Rim 与 MatCap 参数。编辑工作流覆盖 Profile 本地零值、不同网格的材质隔离和恢复来源材质。
- Hair 图最多新增七个纹理采样点。该数字来自图结构，包含基础色、方向、遮蔽、共享遮罩、Ramp 和两层贴图。GPU 耗时与跨资源性能仍需单独测量。

运行 `Automation RunTests NPR.Hair.EditorWorkflow+NPR.Hair.TextureGPU` 可复现。截图与像素读数位于 `Saved/NPR/Hair/Texture/`，工作流用例写出的复载地图路径位于 `Saved/NPR/Hair/TextureMap.txt`。

以该路径指定打包关卡执行 Win64 Development Cook、Stage 和 Archive。用打包后的游戏程序打开该关卡并运行 `Automation RunTests NPR.Hair.RestoredTextureMap`。本轮打包与运行测试均通过。程序从磁盘恢复派生材质、Profile 和显式零权重，随后再次应用配置并恢复原材质。
