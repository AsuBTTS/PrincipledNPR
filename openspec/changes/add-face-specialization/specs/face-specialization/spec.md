# Face 特化材质规范

## Purpose

我们把面部颜色、法线、阴影和散射分成可单独编辑的功能，让不同脸型在头部转向、表情变化和换灯时仍能保留角色自己的画法。每个材质槽可以单独保存。

## ADDED Requirements

### Requirement: Independent Face controls
Face MUST 为纹理输入、法线修正、Single-SDF、Multi-SDF 和皮肤散射各提供启用状态与连续权重。资源不可用时按功能回退，权重为 0 与关闭等价。

#### Scenario: Sweep all feature combinations
- **WHEN** 在同一 UE 场景依次切换全部 32 种组合并逐项扫权重
- **THEN** 有效功能连续参与合成，每项权重 0 与对应关闭取得相同结果

### Requirement: Texture channels and two corrected normals
Face MUST 独立接受底色、手绘阴影、局部染色、AO 与结构遮罩。法线支持原始、球面、椭球面和自定义数据，漫反射与镜面各有控制。

#### Scenario: Redirect diffuse only
- **WHEN** 编辑法线代理并只开启漫反射重定向
- **THEN** 漫反射及依赖它的照明发生变化，镜面法线保持原值

### Requirement: Head-relative shadow composition
Face MUST 使用头部局部灯向求 Single-SDF 和 Multi-SDF。角度阈值和 UV 距离各自映射到明暗权重后按法线、Single、Multi 的顺序插值。

#### Scenario: Multi contribution reaches one
- **WHEN** Multi 图集有效、灯向在有效域且权重为 1
- **THEN** 三路阴影输出等于 Multi 在该方向及表情采样得到的结果

#### Scenario: Head turns through the side seam and light reaches a pole
- **WHEN** 灯保持不动，角色头部转动或主灯穿过顶点方向
- **THEN** 明暗随局部方向改变，左右接缝和极点按配置连续过渡

### Requirement: Distance atlas baking
编辑器 MUST 可从网格姿态或手绘明暗图生成有符号 UV 距离场，支持改变角采样密度，并检查姿态间的 UV 契约。

#### Scenario: Import a compatible expression layer
- **WHEN** 表情和中性脸使用相同 UV、角网格及距离编码
- **THEN** 连续姿态权重在方向插值之后混合两张距离并生成明暗边界

### Requirement: Skin response and light budget
Face MUST 支持 Wrap Diffuse、Burley 扩散和 UE 原生散射后端，实际参与量由皮肤模式、散射色、距离、厚度、遮罩和权重决定。皮肤贡献混在漫反射中，镜面独立。

#### Scenario: Unsupported native path
- **WHEN** 目标材质或平台缺少请求的原生扩散能力
- **THEN** 显示回退信息并保留其余 Face 功能

### Requirement: Face workspace and per-slot lifecycle
Face MUST 复用统一工作区的槽位选择、隔离和实时预览，提供六种可编辑预设、按能力显示的控件及四种调试视图。Style Profile 存放可共享值，角色绑定存放校准与稀疏覆盖。

#### Scenario: Save zero and reset inheritance
- **WHEN** 两个角色共享风格，其中一个槽局部覆盖为 0 后保存重开
- **THEN** 该槽读回 0，其他槽保持各自的值，Reset 后该槽重新继承风格

### Requirement: Acceptance in UE
Face MUST 提供实际 UE GPU 画面和测量、角色或脸型对照、动画与模块回归，以及 Editor、Game、Cook 和文档验证记录。

#### Scenario: Review results before publication
- **WHEN** 本地交付提交给用户验收
- **THEN** 可以查看 Face 画面、对应输入和机器可复跑记录，用户同意后才开 PR
