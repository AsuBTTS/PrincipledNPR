# Proposal

## Why

我们希望在风格化角色上直接调节虹膜和瞳孔的内陷，并从侧面看到它们与角膜高光的相对位移。当前参考模型的双 POM 与亮斑小片已经产生层次，也暴露了掠射角越界及缺乏明确定义的深度问题。

## What Changes

- 实现可复用的 Eye 着色函数、实际材质与 Flat、Parallax 核心后端。验证近似折射、POM 和真实分层几何，并明确每种后端可接入的范围。
- 为眼部区域、空间、图集、虹膜与瞳孔、角膜高光、眼白与眼睑阴影定义参数。支持每槽及明确分区的左右眼编辑。
- 将 Eye 接入 Profile、现有运行时绑定和 Specialized NPR 的独立面板，提供共享角色近景、实时调节、还原及持久化。
- 在代表性网格、参考角色和实际 GPU 上对比深度算法、光照与组合效果。交付测试证据及文档。
- 保留 EndfieldRender 原始资产。眼球注视与眨眼系统由角色提供，Eye 适配其动画。

## Capabilities

### New Capabilities

- eye-specialization — 眼睛空间、成像、可编辑外观、运行时绑定及验收。

### Modified Capabilities

## Impact

NPRRuntime 的语义与绑定、NPREditor 的材质派生与工作区、插件 Eye 资产与材质执行、文档及测试。范围依据 [Issue #11](https://github.com/AsuBTTS/PrincipledNPR/issues/11)。
