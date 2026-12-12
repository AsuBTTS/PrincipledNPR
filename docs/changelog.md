# 更新记录

## 2026-12-12 文档整站重排

- 阅读到文章末尾后自动进入下一篇；Face 状态改为“已实现但待验证”，并保留未完成项目说明。
- 按“开始使用 → Principled 参数 → 通用效果 → 特化效果 → 开发者 → 参考资料”重排导航，每个功能页统一为“实现方式对比 → 各方法原理 → 参数与使用 → 实现状态与验证入口”。
- 新增 12 张原理 SVG：描边两法、Toon 曲线、Rim 角度、MatCap 投影、Surface 合成、Face 距离场 / 图集 / Wrap、Eye 视差，以及 Hair 的 Kajiya–Kay、Marschner、Yan Fur 与参数流。
- 主要公式改用 LaTeX；新增[总体参数图](principled/chart.md)、[各功能参数图](principled/feature-charts.md)、[模块职责与数据流](developer/modules.md)和[测试配置与复现入口](reference/validation.md)。
- 合并重复页面：基础颜色并入 [Surface](features/surface-material.md)，Face 实拍图集拆进[面部](features/face.md)各节，MF_MatCap 接线并入 [MatCap](features/matcap.md)，窗口操作并入[总体介绍](guide/overview.md)。
- 按当前源码同步按钮名称（描边与 Toon 页为“使用关卡选中角色”、面部新增“第二姿态”）和面部暗面下限 0.72 的说明。

## Face 文档整理

- 按当前面部编辑器整理选槽、Single-SDF、Multi-SDF 双姿态烘焙和保存流程。
- 实拍图集按观察项目组织，旧矩阵和工作日志集中到参考资料。[Face 使用说明](features/face.md)

## 功能实拍图集

- 新增基础颜色及 Toon Light 的陈千语侧视参数矩阵。
- 给每个通用与特化功能补齐图集入口，复用已有 UE 画面。
## 入门与功能说明重整

- 用总体介绍接替快速开始，补齐当前通用与特化入口、参数映射和保存复用。
- 增加各模块的 SVG 参数与数据流图、Hair 方法总览、描边宽度矩阵和文档写作原则。完成的调研回到原始记录。

## Face 最新 dev 验收图集

- 文档目录拆成“通用”和“特化”，Face 的使用说明、工作记录、验收和矩阵图集放在同一个入口。
- 更新 138 张复拍的矩阵和 Win64 验收结果。Face 关卡打包回归通过，全项目 Cook 仍有引擎访问冲突。[Face 验收与矩阵归档](reference/face-dev-validation.md)

## Hair 颜色、透射与覆盖

- 四个 Hair 模型共享色素、逐束色差、发轴旋转和预览。Texture 和 Kajiya–Kay 增加主光背光与吸收透射。Masked 刘海与半透明面部发影分别保存在对应材质槽。[Hair 颜色、透射与角色覆盖](features/hair-integration.md)

## Hair Yan Fur

- Hair 新增带独立皮质与髓质控制的 Yan Fur 双圆柱近似，可逐槽保存 TTˢ 和 TRTˢ。[Yan Fur](features/hair-yan-fur.md)

## Hair Marschner

- Hair 新增三条可独立调整的纤维散射路径，支持共享根梢颜色、独立吸收、逐槽保存和重新应用。[Marschner](features/hair-marschner.md)

## Hair Kajiya–Kay

- Hair 新增多层方向高光。模型切换保留两种模型的参数，预览可用同一角色和不同灯向比较光带。[Kajiya–Kay](features/hair-kajiya-kay.md)

## Hair Texture

- Specialized NPR 新增 Hair 的 Texture 模型。支持根梢染色、双层贴图高光，以及共享风格和逐槽覆写。[Hair Texture](features/hair-texture.md)

## 2026-12-10 Face 验收补测与界面精简

- 修复在 Face 页选过第二姿态角色或主灯后切换关卡导致编辑器崩溃的问题；修复 Eye 测试残留选择导致后续测试断言失败的问题。
- Rim、Surface 和 Face 双姿态测试不再写入 `Documentation/` 或 `Content/NPR/Face`，被覆盖的历史验收图已恢复。
- 精简 NPR 调制窗口的导航、按钮和提示文字；Face 页顶栏分为烘焙、预览、预设三组。
- 新增第二种脸型、Single 扫角、法线来源、接收阴影、Face 与头发同屏、双姿态动画、散射对照七组 UE 图集；六个模块 29 项回归 28 项通过。[Face 工作记录](reference/face-worklog.md) · [验收状态](reference/face-validation.md)

## 2026-12-09 Face 开发记录

- 接入 Face 角色材质和调制页。网格烘焙采用更密的方向样本并支持圆顺影形，减轻脸颊和眼窝附近的折线。

- 增加手绘和网格姿态的多方向 UV 距离图集烘焙入口，以及三路阴影的材质函数。Style Profile 支持保存 Face 类型化值与字段覆盖。[Face 实现范围和操作](features/face.md)
- Face 文档加入带序号的编辑器截图、固定主灯矩阵、数据流与模块架构。[逐项验收状态](reference/face-validation.md)

## 2026-12-06：材质槽隔离与陈千语眼部对照

- Toon、Eye 和 MatCap 的槽位列表增加逐行隔离，工具栏状态与当前槽同步；隔离只影响预览副本。
- 在原有 `L_TwoStyle_CharacterProbe` 光照下留存陈千语改前、改后两张同机位 UE 图；原始对照在 `Documentation/Eye/Research/Validation.md`。

## 2026-12-06 Eye 眼睛特化

- 增加虹膜内陷、瞳孔与外层高光控制、角色空间绑定和独立 Eye 面板。透视平面实验确认核心视差、IOR=1 对照和外层位置。[Eye 操作](features/eye.md) · [GPU 证据](reference/eye-optics.md)

## 2026-12-03 MatCap 风格与编辑器接入

- MatCap 面板支持光泽贴图预览、完整参数控制、恢复默认值以及读取和保存 Style Profile。每槽配置随关卡保存，运行时可重新应用 Profile 或关卡中的配置。[MatCap 操作指南](features/matcap.md)

## 2026-12-03 MatCap 材质函数

- 新派生材质使用共享的 `MF_MatCap`。函数覆盖相机空间投影、UV 变换、Mip 偏移、颜色和遮罩，并分别输出加法光泽与四种混合后的颜色。[材质函数接线](features/matcap.md)

## 2026-11-15 MatCap 法线与 GPU 验证

- 修正直接连接的 Substrate 材质读取 BSDF 法线的方式。此前生成的资产可在 MatCap 面板重新应用并保存。GPU 回归覆盖镜头旋转、法线贴图、透视、手动曝光和旧图升级。见 [MatCap](features/matcap.md)。
- 修复 Toon 与 MatCap 组合后清空遮罩仍沿用旧值的问题，以及编辑器转换刚加载的 MatCap 材质时复制参数可能发生的崩溃。转换到直接 Substrate 根节点时同步更新 MatCap 的法线连接。
- 对齐演示关卡的大纲名称和文档步骤，补充 UE 原生窗口的原材质对比、同一倒角模型的冷暖贴图对比，以及可复现的 GPU 判定条件。见 [MatCap 验证](reference/matcap-validation.md)。

## 2026-11-14：MatCap 材质光泽

- 将 `MatCapWeight` 接到相机投影的加法光泽层，提供光泽贴图、染色、UV0 遮罩、法线影响和透视修正。使用 UE 材质节点追加到兼容的原表面。
- 在 NPR 调制中加入按槽预览、隔离、对比和应用。关卡保存每槽参数，运行时从已生成材质恢复。新增示例关卡、两张原创纹理与倒角测试网格。见 [MatCap](features/matcap.md)。

## 2026-10-28 至 29：Toon Light 参数、后端与编辑页

- 接通既有五个 Generic Toon 语义参数、稀疏覆写、模型选择与 S58 Adapter。坐标、原生 LUT 过滤和高光参考近似分别说明；保留原始高级 Profile 控制与既有语义默认值，见 [Toon Light](features/toon-shading.md)。
- 在原 NPR 调制窗口新增 Toon 页，采用左侧参数与可放大小曲线、中央角色预览和 Section/材质槽选择；私有预览与关卡应用分开，保存艺术风格及不可变后端预设。普通交互合并到 30Hz，仅更新变化的 Ramp，复用已准备的材质资源。
- 实机检查修正描边辅助网格命中后无法回到源材质槽的问题；保留描边算法，按附着关系找到源网格。继承模式保留原着色模型专用输入及实例覆写；原生取色器、保存风格、应用与独立关卡保存均留有实机证据。
- Editor/Game Development 构建、Cook/Stage/Archive 成功；13 项自动化、最后两项 UI 复测及独立打包 Game 两项测试通过，含实际 Toon/Default Lit 材质包切换。23 张 HDR 捕获中，漫反射对原生过滤参考最大残差 0.00730，高光参考最大误差 0.02229；热更新新增 Shader jobs/材质翻译均为 0，见[本轮验证](reference/toon-validation.md)。
- 保留初轮 R64 理想端点门限失败及窗口夹具输入断言记录。高光、冷 PSO、动画、多 LOD 和完整 S58 生产门禁分别保留限制；真实窗口图与旧概念图分开标注。
- 发布配置同步包含研究与 Toon 验收图的 LFS 下载、原始日志与数学输入的字节保留，避免线上缺图或 Git 转换改变原始证据。

## 2026-10-28：Toon 数学模型与实时 Profile 更新研究

- 审阅用户提供的完整 TeX/PDF，复算既有 HDR 数据，补充零宽、重叠色阶与越界生成条件；没有修改原始数学文件或统一参数契约。
- 新增 109 次动态更新、221 张主进程捕获和新 Editor 进程重开对照，累计增量 Shader jobs/材质翻译为 0；比较 Profile 通知、MID 偏移、纹理上传及预制资源切换，记录共享联动、同尺寸上传不自动刷新、图集全层重建与计时边界，。
- 给出Generic Adapter 草案：Editor 私有 Profile 连续预览、Runtime 不可变包切换。底层队列更新也只在 Editor 进程实验；Cook、正式 Runtime 与生产性能未验收，没有修改生产模块或旧 GPU 报告。

## 2026-10-28：Toon 后端隔离 GPU 调研

- 在 UE 5.8.3 / CL 58210709、RTX 4060 / DX12 SM6 完成 73 张受控 GPU 捕获和 12 项数值/图像检查；保存实际 Profile、HDR 读回、运行配置、测量、哈希和可复现夹具，。复核 315 个既有源码、配置和资产文件保持一致。
- 测得正阈值、线性柔和度、RGB 色阶、投影、方向/点/聚光、指定 Sky/Lumen 路径、高光响应、MID/双槽隔离和组合显示；记录负阈值被自身投影截断的反例。模型选择仍作为配置，完整 Toon Adapter、角色动画、Cook、性能与全生产门禁未验收。

## 2026-10-26：Rim 聚焦材质槽

- Rim 默认保留原材质图与贴图，在材质槽内启用，直接编辑颜色、宽度、柔和度和强度；不再必填 Recipe、Profile、Source Surface 或 Index。Surface/Recipe 继续作为底层能力，法线编辑留给未来独立入口。
- 顶部精简为读取和保存，参数使用自带重置箭头；新槽柔和度 12°，滑条可到 90°，旧配置与 v1 默认保留。支持保持原着色模型及明确的 Subsurface 选择。
- 修复旧 Recipe 路径的空法线贴图继承凹凸 DefaultNormal，以及旧绑定首次编辑只更新旧 MID 而未切换原表面副本的问题。常规 Development Editor 的 13 项回归全部通过（0 警告），保存与新进程重开有独立读回记录。
- 保存每槽独立局部值和生成材质，切换卡片保留其他槽的未保存预览。新流程验证单独记录在[原材质 Rim 检查](/generated/source/Documentation/RimLight/OriginalSurface-2026-10-26.md.txt)，不沿用较早工作区截图宣称通过。

## 2026-10-26：此前统一工作区

- `NPR 调制` 成为可进入、查看与跳转的总入口；顶部只保留 NPR 调制、Outline、Rim Light，分别使用 16、12、12 号字，保持相同高度和文字垂直居中。非后处理/后处理分类放在总览页面内部。总览列出各 Mesh/材质槽实际登记的效果，可以隔离查看或跳转对应编辑器。
- Rim 加入与 Outline 共用的角色视口、共享相机/灯光、原材质对比、Mesh/槽位隔离及单效果/组合预览；各 Mesh 的已保存槽位绑定分别保留。隔离仅修改预览副本，继续使用既有材质与描边控制器，没有新增渲染算法、Shader Pass 或修改现有资产。
- Rim 材质槽沿用 Outline 的卡片式布局，提供本槽启用、隔离、内联参数和重置；不建立全局 Rim，也不将 Profile 默认值称为角色级继承。有效槽的颜色选择器与强度拖动直接触发预览更新；预览 MID 按 Mesh/槽位独立缓存，仅在参数变化时复制，新增实际预览材质的 GPU 颜色/强度回归。
- 修复已保存绑定的连续未保存编辑在 Undo 时跳回 Profile 的问题，并将覆盖意图纳入事务；修复角色切换与失败清理覆盖外部材质的问题；图像门禁按必需测试名称检查，支持独立捕获、报告和输出路径。
- 保存 HUA 合并版本的[联调基线](/generated/source/Documentation/RimLight/Integration-2026-10-26.md.txt)，保留导航调整前的修复记录，补齐[最终执行记录](/generated/source/Documentation/Editor/WorkspaceValidation.json)：UE 5.8.3 / DX12 SM6、最终源码的 10 项自动化、30 张真实 GPU 导出、三个入口和总览分类的实机复核通过。同步五份原文、统一工作区、首页和旧入口说明；Pages 下载新截图与原始证据。构建与受控测试不代替动画、多 LOD、Cook、性能或任意角色材质的全面验收。

## 2026-10-25

- Rim Light 接入 Style Profile 四项解析（含线性 RGB、稀疏覆盖与重置）、显式 Surface 输入、单槽角色绑定恢复，以及 NPR 调制窗口的加载、实时预览和保存。2026-10-25 UE 5.8.3 Editor 构建通过；角色视觉、重开和 Undo 待验收，见 `Documentation/RimLight/EditorWorkflow.md`。


## 2026-10-22

- 按用户要求合并并迁出 12 份旧说明到 D 盘 `Doc_history/2026-10-22_历史文档整合`，保留带哈希的原文、图片和数据快照；工程保留仍被工具使用的契约及验收证据，历史索引记录迁出清单。
- 在 `Documentation/` 新增五份独立说明原文：项目架构设计、项目开发说明与约束、NPR 调制插件使用说明、outline_introduction、rim_light_introduction；`docs/` 参照生成网页阅读版，并检查两者一致。功能说明先算法后使用，补充与实际 UE 节点对应的 Rim、Outline 和 Surface 公式、例子与流程图。
- OpenSpec 接入五份当前文档的阅读与维护要求，并建立 Outline 和材质系统的现有行为规范。未创建示例中的虚构开发变更；本轮只做文档和流程配置，未改渲染代码、资产或 UI，也未重跑 UE。
- 修正文档 Mermaid 节点的段落行高，避免中文多行标签在实际预览中被裁切；不改变插件窗口样式。

- 正式采用方案 B，新增 Surface Master Family、共享基础表面/贡献函数、两个预制 Recipe 与小型 Composer。Default Lit 和原生 Toon 家族复用原有 `MF_RimLight` 与 `SetRimParameters`，保持旧参数、角度单位、默认值和 Mapping；BaseColor、Normal、原有 Emissive 与独立附加贡献共用一个槽 MID。
- 主工程 Game/Editor 构建、两项 Surface 自动化、90 项实际资产检查、17 张真实 GPU 捕获和 18 项汇总门禁通过；原有三项 Rim 自动化与八项图像门禁通过。BaseColor/Normal 在切换 Rim 前后差值为 0；HDR 相加相对误差约 0.885%；原生 Toon+Rim 单槽、Screen/Hull 共存已验证。范围是 UE 5.8.3 / DX12 SM6 独立静态球体，不覆盖角色、完整语义映射、Cook 或性能。
- 原有 Rim/Outline 源码、资产、地图和历史证据按开工基线保持，UI 未修改；补齐 [Surface 使用说明](./features/surface-material.md)、技术输入契约与原始执行证据。完整 Profile / Resolver / Execution Plan、MatCap 和风格化 Specular 尚未实现。

- 完成③ C++ / MID 动态调参：新增 `SetRimParameters`，先校验四项值及全部已绑定槽，再整组写入三个 Scalar 和 RGB Vector；支持角度转换、HDR、显式零值和黑色，缺参数或外部换材质时保留旧值。旧标量入口和材质算法保留。
- Game 与完整 Editor 构建通过，重开工程后通过三项 C++ 自动化、八项图像/自动化门禁和十项反射调用检查。真实 GPU 图像来自独立球体预览场景；同一个 MID 连续更新，回到强度 0 后与初始关闭图像完全一致。修正了同帧捕获可能只得到默认材质的验证问题，改为跨帧等待并检查实际像素变化；当前 UE 预览已刷新。

- 固定 Rim Light 四项材质参数的名称、类型、单位、默认值与范围，新增可选语义 ID `RimColor`（线性 RGB，缺失时继承白色），保留已有三个标量 ID。新增 `FNPRRimParameters` 校验和弧度转材质度数的方法，为第③步 MID 调参与第④步 Profile 存储提供接口约定；旧 C++ 标量 Patch 保持原样。
- 材质构造脚本从契约读取默认值；新增离线交叉检查和实际资产只读检查，分别通过 27 项、34 项。第②步早期 Game 自动化在资产加载阶段退出的记录保留；第③步最新 Editor 运行已补齐用例执行并通过。未修改 Rim 算法或重存人工编辑的资产。
- 同步参数参考、18 项概念示意图、开发管线、功能状态和交接说明。参数契约不代表完整 Resolver、MID 写入、Profile 保存或调制窗口已完成。

## 2026-10-21

- 创建角度 Rim Light 的纯节点材质函数、表面材质和预览实例，提供“亮边宽度、边缘柔和度、边缘光强度、边缘光颜色”。实例角度用度数，函数保留弧度语义；基础强度仍为 0，预览实例覆盖为 1。新增颜色为后端 Vector 输入，完整 Resolver 与调制窗口仍待接入；不引用 ToonProfile。

- 调整文档分组和入口：快速开始只介绍打开工程与调制窗口；Outline 页面承接描边操作、效果说明和实现方式；首页改为简洁的阅读指引。Principled 参数页改用使用者容易理解的语言说明设计目标，编辑器页补充各模块的关系图。

## 2026-10-20

- 修复 GitHub Pages 子路径下浏览器标签页图标的引用地址，让标签页能加载项目的青绿色图标。
- 将快速开始页的旧版 Outline 界面图换成 UE 5.8.3 当前“NPR 调制”窗口实机截图，并为站点导航和浏览器标签页加入采用项目青绿色的图标。旧图继续留作历史资料；操作流程图的节点文字改为显式引用，确保预览正常渲染。

- 将材质槽参数入口改为明显的“编辑参数 / 收起参数”按钮，增加背景、字重与点击区域；展开状态同时用文字表达。

- 将窗口入口统一为“NPR 调制”，内部提供 Outline 描边与 Rim Light 边缘光占位页；边缘光保持规划状态。材质槽改为分组卡片，隔离采用与预览目标同步的原生勾选框，局部参数按需展开。旧 Tab 标识与 Outline 脚本入口继续兼容。

- 角色级 Outline 窗口改为从真实网格读取材质槽，提供原生描边勾选、局部设置、重置与无效规则清理；新增材质槽隔离预览及可关闭的原材质对比。旧参数、关卡规则与预设契约保留，新增操作的验证范围单独记录。

- 修正项目的 Unreal Engine 关联：将启动器无法识别的机器专用 GUID 改为 UE 5.8 版本关联，使项目继续打开同一工作区并匹配已验证的 UE 5.8.3；没有迁移或复制资产。

- 补充 Outline 实现流程与角色级操作 Mermaid 图；将 UE 实机预览导出图以图注说明完整角色与材质槽隔离状态，并为文档站加入 Mermaid 渲染和 PNG 资源检查。

## 2026-10-19

- 创建 `dev` 分支，将当前 Outline 代码、资产、工具和既有文档保存为基线提交 `df01a4c`。
- 建立中文 VitePress 手册：分级导航、本地搜索、功能页面、参数体系、编辑器流程和开发者指南。
- 根据实际源码编写 lilToon 架构对照，使用固定提交链接；说明引擎差异和自主研究范围。
- 增加参数参考生成与新鲜度检查、精选离线源码/证据、状态清单检查和本地文档链接检查。
- 新增 AGENTS.md，要求后续参数、渲染、UI、资产结构与用户可见修复同步维护文档。
- 使用项目沿用的青绿色主题，区分亮暗背景；使用手册先讲操作，专业术语配白话说明。
- 按使用反馈改为“我们……”的团队口吻；首页和正文提供可展开、可跳转的左侧层级目录。主题参考 #42f4dc 的色相并整体压暗，采用 #14685f / #1b8c7d，去掉过亮的点缀。
- 增加构建产物的页面、资源与锚点检查，以及 GitHub Actions 文档构建流程（尚未在远端运行）。
- 在仓库 README 顶部添加 GitHub 可直接阅读的文档首页、快速开始、Outline 与开发者入口；本地预览地址不作为在线发布地址。
- 接入 GitHub Pages：从 `dev` 构建并自动发布文档网站，配置子目录路径，并在 README 顶部提供在线地址。构建检查与网站发布分别确认。
- 根据参数契约新增 17 项 Principled 参数变化方向图，并在参数说明页展示。图中按各自推荐范围取值，明确标为概念示意；构建会检查图与契约是否同步。
- 为 Principled、Outline 和后端映射表补充中文名称、白话用途解释及术语说明，同时保留原始 ID、单位、取值和契约文字。
- 将文档首页改为 VitePress 首页布局，加入青绿色初音未来插画和柔和的透明渐隐，并保留常用入口和 Outline 功能说明。
- 为 Principled、Outline 和后端映射表补充中文名称、白话用途解释及术语说明，同时保留原始 ID、单位、取值和契约文字。
- 明确 Shader 实现采用材质节点优先：重复节点网络先考虑材质函数；只有确有表达、复用或渲染阶段需要时再引入 HLSL 源码或独立 Pass，并注明现有 Outline 保持不变。
- 保留既有渲染代码、参数、算法、UI 和原始技术资料。本次未运行新的 UE 渲染验收。

## 既有 Outline 开发记录

2026-10-17 的角色多粒度、预设保存和时间稳定性验证，以及后续分层宽度/Mask 编译记录，继续保留在 `Documentation/Outline/`。后续功能不得直接沿用这些记录作为新增能力的通过证明，见[实现状态](./reference/status.md)。
