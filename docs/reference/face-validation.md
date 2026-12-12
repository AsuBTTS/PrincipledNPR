<!-- Generated from Documentation/Face/Acceptance.md. Edit the original, then run npm run docs:generate. -->

# Face 验收记录

Face 随 [PR #15](https://github.com/AsuBTTS/PrincipledNPR/pull/15) 进入 `dev`。[Issue #6](https://github.com/AsuBTTS/PrincipledNPR/issues/6) 的证据按功能整理如下。最近一次已记录的 Win64 验收基线为 `ab5b90c`，环境为 Windows、UE 5.8.3、DX12 SM6 和 RTX 4060 Laptop GPU。

## 构建与回归

| 检查 | 结果 |
| --- | --- |
| Win64 Editor 和 Game Development | 两项编译通过 |
| Face 验收关卡 | Cook、Stage、Pak、Package 通过，共 Cook 579 个包 |
| 打包回归 | `NPR.Face.RestoredMap` 通过，覆盖图集加载、动态材质恢复、显式零值和恢复继承 |
| 编辑器定向回归 | 6 项通过，覆盖 Face 双姿态工作区、Hair 编辑器流程、Toon 窄窗口渲染等 |
| 全项目 Cook | 全资产 Cook 两次失败，全部关卡及依赖 Cook 也失败，均为引擎访问冲突，UAT 返回 25 |

[构建与回归日志](/generated/source/Documentation/Face/Validation/2026-12-11/BuildAndRegression.json)

## 功能验证

| 项目 | 已验证内容 | 待验证或待处理 |
| --- | --- | --- |
| 贴图、法线和组合 | 陈千语完成 32 种开关搭配，四种法线来源与漫反射、高光权重有实拍 | 分功能补齐权重端点记录 |
| Single、Multi 和烘焙 | 手绘、网格输出 R16F 图集；陈千语完成横纵灯向及角色转向复拍；Wanderer 验证 45 层图集 | 真实角色独立右侧阈值图、接缝与极点连续扫角 |
| 双姿态与持久化 | 双姿态工作区、跨进程重开、槽隔离、显式零值与恢复继承 | 使用能实际驱动表情的样本 |
| 皮肤散射 | Native、Burley 有同机位权重开关实拍 | 灰块与颗粒感、目标平台回退验证 |
| 光照与 Hair | 全局距离场遮挡和自发光已实测，Face 与 Hair 可各在自己的槽工作 | Face 的距离场路径不接收骨骼刘海投影。Hair 的独立发影槽使用美术布置的覆盖网格 |
| 槽位与界面 | Face 可选槽、隔离、预览、应用和恢复继承；同槽被其他表面模块接管时报告冲突 | 属性字段中文化 |

[实拍图集](../features/face-validation-gallery.md) · [槽位隔离](/generated/source/Documentation/Face/Validation/2026-12-10/RoleIsolation.json) · [双姿态重开](/generated/source/Documentation/Face/Validation/2026-12-10/DualPoseReopen.json) · [复拍逐帧检查](/generated/source/Documentation/Face/Validation/2026-12-11/RenderVerification.json)

## 历史归档

- [2026-12-11 验收与矩阵归档](face-dev-validation.md)。包括角度图层、早期调试矩阵、操作标注和工作海报。
- [2026-12-10 工作记录](face-worklog.md)。包括早期回归和 GPU 数据。
