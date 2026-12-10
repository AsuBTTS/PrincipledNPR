# 表面材质组合现有功能规范

## Purpose

记录方案 B 已实现的 Surface 母材质家族、预制 Recipe 选择、Rim 参数、显式绑定和统一效果工作区。规范与易读说明分工：Documentation/项目架构设计.md 解释架构，Documentation/项目开发说明与约束.md 说明模块约束，Documentation/rim_light_introduction.md 解释算法和使用。完整风格解析与任意角色自动转换仍未完成。

## Requirements

### Requirement: Preserve base surface and additive contributions

Surface 材质 MUST 保留基础颜色、切线法线与原有自发光。最终自发光按 BaseEmissive + RimColorContribution + AdditionalEmissiveContribution 相加，不用 Rim 覆盖原表面，也不对最终 HDR 贡献做 0–1 截断。

#### Scenario: Rim is changed on a composed surface
- **WHEN** 同一个兼容 Surface MID 更新 Rim 四项参数
- **THEN** 原 BaseColor、Normal 和基础自发光输入保持原值
- **AND** Rim 仅改变其独立附加贡献

### Requirement: Prebuilt family selection

Composer MUST 在调用方明确指定的家族中按候选顺序选择第一个兼容 Recipe，返回现有类型的绑定包；不能静默丢弃所请求效果、跨家族回退或在运行时生成任意材质图。

#### Scenario: Requested effect is unavailable
- **WHEN** 请求 MatCap 等当前 Recipe 不支持的效果
- **THEN** 返回错误且不改变目标网格的材质

### Requirement: Independent effect ownership

Recipe MUST 声明效果标识、输出契约、组合规则、依赖和参数归属，检查实际参数类型与唯一归属。多个 Surface 效果通过同一个兼容材质槽 MID 更新，不能互相占用参数名。

#### Scenario: Two effects claim the same parameter
- **WHEN** 两个效果声明相同实际材质参数
- **THEN** Recipe 校验拒绝冲突

### Requirement: Per-slot MatCap

兼容表面的 MatCap 必须按相机空间法线查询光泽贴图。默认把线性 RGB 贡献加到原自发光，支持表面颜色的材质也可选择 Replace、Add、Multiply 或 Screen。`MatCapWeight` 使用 `0–1` 并在关闭时写 `0`。逐槽编辑器预览放在预览世界，应用后保存已生成材质、槽位参数以及所选风格和材质类别。运行时从已生成材质恢复 MID，并可重新应用已保存参数或显式解析 Style Profile。

#### Scenario: MatCap is added to an already edited slot
- **WHEN** 在已有 Toon 与 Rim 的兼容材质槽预览并应用 MatCap
- **THEN** 同一槽位保留先前的 Toon Profile 与 Rim 参数，并允许独立改变 MatCap
- **AND** 保存后的关卡在新进程加载时恢复 MatCap 的贴图和数值

#### Scenario: MatCap settings are invalid or a live slot has been replaced
- **WHEN** 尝试写入非法权重、缺少必需贴图或已被外部替换的槽位
- **THEN** 返回诊断并保留当前网格材质

### Requirement: Frozen rim parameter contract

Rim MUST 保留 MF_RimLight、FNPRRimParameters、SetRimParameters 与既有映射。材质控制为亮边宽度 8°、边缘柔和度 2°、边缘光强度 0、边缘光颜色白色；两个程序角度为弧度，写入中文材质参数前转为度。0、黑色和有限非负 HDR 颜色是有效值。

#### Scenario: Canonical rim values are written
- **WHEN** 调用者提供合法弧度角度、强度与 RGB
- **THEN** 专用入口检查全部绑定槽，再转换两个角度并一起写入四项参数

### Requirement: All-slot validation and ownership-safe restore

显式绑定与 Rim 更新 MUST 在改变目标槽或写入参数前完成所需检查。任一目标失败时不产生部分 Rim 写入；恢复时只恢复仍由该组件持有的材质，不覆盖其他系统替换的材质。

#### Scenario: Another system replaces a bound slot
- **WHEN** 外部系统替换某个绑定槽的材质
- **THEN** 后续 Rim 更新拒绝该绑定状态，恢复操作保留外部材质

### Requirement: Separate surface inputs and semantic mapping

系统 MUST 区分 NPR_ 开头的 Backend 材质输入和统一 Principled 语义 ID。新技术输入使用原生 MID 写入时由调用者校验数值域；Recipe 类型检查不能声称已校验任意原生写入或任意图的实际算法。

#### Scenario: A surface texture is assigned
- **WHEN** 角色接入 Surface 家族
- **THEN** 明确提供对应纹理和数值，不推断任意原材质图已经自动转换

### Requirement: Preserve independent outline execution

Surface 组合 MUST 保留 Screen Outline 的后处理和 Inverted Hull 的几何后端，由原控制器管理，不强制将它们接入 Surface 母材质。

#### Scenario: A surface recipe is selected
- **WHEN** Composer 选择兼容的表面 Recipe
- **THEN** 不接管 Outline 的 Stencil、后处理 MID 或辅助几何设置

### Requirement: Report current capability and evidence limits

文档 MUST 说明统一工作区与显式槽位绑定的实际范围，保留完整风格解析与任意角色自动转换未完成的边界；Toon+Rim 的既有证明限于未标定探针和受控球体。编译、二进制资产检查、图像、Cook 和性能分别记录，不相互代替。

#### Scenario: A runtime package is composed successfully
- **WHEN** Recipe 检查和绑定包构造成功
- **THEN** 包保持既有 NotRun 渲染验收状态，不因选择成功自动升级为画面通过

### Requirement: Unified workspace and isolated character preview

NPR 调制 MUST 作为统一入口，按后处理和非后处理分类现有效果，按 Mesh/材质槽列出实际登记的绑定。Rim 与总览 MUST 提供角色视口、原材质对比、Mesh/槽位隔离和单效果过滤，复用现有渲染路径；不得通过修改关卡可见性或关卡参数实现隔离。

顶部导航 MUST 只保留 NPR 调制、Outline、Rim Light；NPR 调制使用 16 号字，Outline 和 Rim Light 使用较小的 12 号字，内容高度一致，文字垂直居中。后处理/非后处理分类 MUST 位于 NPR 调制总览的页面内容中，不占用顶部导航栏。

#### Scenario: One slot or effect is isolated
- **WHEN** 使用者选择隔离一个 Mesh、槽位或已登记效果
- **THEN** 仅临时预览副本改变，源角色可见性和材质不变
- **AND** 原材质与效果视口共享相机与灯光

### Requirement: Editor transactions and ownership-safe cleanup

Rim 编辑器 MUST 将显示值和稀疏覆盖意图一起撤销；已保存目标的连续未保存编辑不得通过重读 Profile 跳回保存值。释放预览和切换角色时 MUST 保留外部替换的材质。

#### Scenario: Undo a second unsaved edit
- **WHEN** 保存强度 0.4 后依次编辑为 0.8、1.6，再撤销一次
- **THEN** 显示值和当前 MID 回到 0.8，并保留对应覆盖意图

#### Scenario: Switch away after another system replaces the material
- **WHEN** 外部替换当前槽后，使用者读取另一个角色
- **THEN** 旧角色保留外部材质，清理不能重新应用保存配置覆盖它

### Requirement: Per-slot Hair Texture appearance

兼容的头发槽位可以使用 Texture 模型。渲染时独立读取根梢坐标、发丝方向、暗缝遮蔽和两层绘制高光，保留源着色模型及其他材质槽。配置支持 Style Profile、局部覆写、重新应用和恢复源材质。

#### Scenario: Local Hair weight is zero
- **WHEN** 某槽将共享风格中非零的高光权重覆写为零并保存关卡
- **THEN** 在运行时恢复零值，另一个槽继续使用自己的配置

### Requirement: Kajiya–Kay directional Hair highlights

Kajiya–Kay 模型使用共享发轴计算 0–4 层方向高光。每层独立控制颜色、强度、半高宽度、偏移、形状、遮罩、Ramp 和扰动。切换模型须保留 Texture 与 Kajiya–Kay 的独立设置。

#### Scenario: Authoring switches the active Hair model
- **WHEN** 编辑者在原槽从 Texture 切换到 Kajiya–Kay 并应用
- **THEN** 从应用 Hair 前的材质派生新图并保留原 Texture 设置，其他材质槽不受影响
- **AND** Cook 后恢复已选模型与局部覆写，允许在已生成的模型 MID 更新参数

### Requirement: Marschner-inspired fiber scattering on Hair surfaces

Marschner 模型使用共享发轴，独立计算 R、TT 和 TRT。逐路径零增益有效。TT 和 TRT 分别使用一段和两段有效光程。使用色素时从色素取得消光系数，否则由所选的表面色估计或手动吸收提供系数。

#### Scenario: Marschner local overrides are restored
- **WHEN** 编辑者保存带有局部零 TT 增益的 Marschner 槽位并 Cook
- **THEN** 游戏加载时恢复零权重和其他参数，可在同一个已生成模型的 MID 热更新

### Requirement: Yan Fur double-cylinder approximation

Yan Fur 在外层 R、TT、TRT 上另计算髓质的 TTˢ 和 TRTˢ。其独立皮质与髓质参数可通过 Style Profile 及逐槽覆写序列化。髓质半径为零时与相同外层参数的 Marschner 输出一致。

#### Scenario: Medulla parameters change on an assigned fur slot
- **WHEN** 运行时更新已生成 Yan Fur 槽的髓质半径、吸收、散射或散射叶瓣权重
- **THEN** 同一 MID 接收控制值，重新应用时恢复保存的显式零值与髓质参数

### Requirement: Shared Hair color and model-specific transmission

四种模型共享发轴材质函数、底色、根梢、色素和逐束色差。低成本主光背光与透射只适用于 Texture 和 Kajiya–Kay。纤维模型直接以各自的散射路径计算透射，保留另一模型的参数数据供切换时恢复。

#### Scenario: Switch from stylized backlight to fiber scattering
- **WHEN** 编辑者先在 Texture 槽位设置背光和透射强度，再切换到 Marschner
- **THEN** 新图沿用共享颜色和方向，透射来自纤维光路。切回 Texture 时恢复先前的背光和透射强度

### Requirement: Independent bangs coverage and face shadow

Masked Hair 可根据遮罩将残留覆盖与原始 Opacity Mask 相交。面部发影使用显式选择的传统 Unlit 半透明覆盖槽。它将色调和遮罩应用到覆盖槽的原自发光和透明度。

#### Scenario: The two coverage slots are restored from a cooked level
- **WHEN** 编辑者在一个 Masked 头发槽保存刘海透显，并在独立覆盖槽保存发影，再 Cook 该关卡
- **THEN** 各自动恢复自己的持久化值，覆盖调整不改变接收面部或其他头发槽的配置
