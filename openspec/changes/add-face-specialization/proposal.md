# Face 特化材质提案

## Why

脸部的阴影边界、鼻梁和嘴唇细节、皮肤柔和度常需要分别调节。我们将 Issue #6 的 Face 原型带到 UE 调制工作区，让美术能在实际角色上选择材质槽、逐项调整并保存。

## What Changes

- 接入 Specialized NPR / Face，提供纹理、法线、Single-SDF、Multi-SDF、皮肤散射五个独立开关与连续权重。
- 加入统一 Face 参数、角色逐槽绑定、六组可编辑预设和四种调试视图。
- 接入手绘遮罩和网格姿态烘焙，生成可烹饪的多方向 UV 距离场。
- 在 UE 运行时验证编辑、保存、读取、组合、原生皮肤扩散与已有模块的兼容。

## Capabilities

### New Capabilities

- `face-specialization` 记录 Face 的参数、编辑、烘焙与渲染行为。

### Modified Capabilities

## Impact

涉及 StyleProfile、StyleBindingComponent、NPREditor 调制工作区、Face 材质函数与独立派生资产、Face 研究与网页文档。当前远端 dev 包含 Eye 和材质槽隔离。Face 的 OpenGL 原型提供数学验证，UE 的 Face 实现需提交对应 GPU 证据。EndfieldRender 资产用作只读参考。
