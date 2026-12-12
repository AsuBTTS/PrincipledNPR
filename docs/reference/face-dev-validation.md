<!-- Generated from Documentation/Face/DevValidation-2026-12-11.md. Edit the original, then run npm run docs:generate. -->

# Face 验收与矩阵归档（2026-12-11）

我们在 UE 5.8.3、Windows DX12 SM6 和 RTX 4060 Laptop GPU 上复查了 `dev` 的 `ab5b90c`。本页记录本轮复拍与打包结果，历史海报保留 12 月 9 日至 10 日的原图、测量和待处理项。

[Face 使用说明](../features/face.md) · [逐项验收状态](face-validation.md) · [历史工作记录](face-worklog.md)

## Win64 构建与打包

| 检查 | 结果 |
| --- | --- |
| Win64 Editor 与 Game Development | 两项编译均通过 |
| Face 验收关卡 Cook、Stage、Pak 和 Package | 通过，Cook 完成 579 个包 |
| 打包版 `NPR.Face.RestoredMap` | 通过。读取烘焙的 R16F 图集、恢复动态材质，并确认显式零值与恢复继承 |
| 编辑器定向回归 | 6 项通过，包含 Face 双姿态工作区、Hair 编辑器流程与 Toon 窄窗口渲染 |
| 全资产 Cook | 两次均因引擎访问冲突失败，UAT 返回 25 |
| 全部关卡及其依赖 Cook | 同样因引擎访问冲突失败，具体触发资产尚未定位 |

[构建和回归日志摘录](/generated/source/Documentation/Face/Validation/2026-12-11/BuildAndRegression.json)

## dev 基线 ab5b90c 复拍

我们沿用参考图集里的角色资源、机位、曝光和灯光条件。138 张实拍逐帧确认 10 个非 Face 槽保留原材质。带 UV 遮罩的横纵灯向矩阵有 42 张，与历史帧逐像素一致。无 UV 遮罩与固定主灯两组的头发和服装取样区仍有像素差，测量值保留在报告里。表情样本、发影投射和散射画面的局限仍见逐项验收状态。

[逐帧对照摘要](/generated/source/Documentation/Face/Validation/2026-12-11/RenderVerification.json) · [有遮罩取样](/generated/source/Documentation/Face/Validation/2026-12-11/FaceDirectionMatrix.json) · [无罩取样](/generated/source/Documentation/Face/Validation/2026-12-11/FaceNoUVMatrix.json) · [固定主灯取样](/generated/source/Documentation/Face/Validation/2026-12-11/FaceFixedKeyMatrix.json)

### 保留 UV 遮罩 · 横纵灯向复拍

![保留 UV 遮罩 · 横纵灯向复拍](/generated/source/Documentation/Face/Validation/2026-12-11/Dev/FaceDirectionMatrix/SDF方向对比矩阵.png)

### 无 UV 遮罩 · 横纵灯向复拍

![无 UV 遮罩 · 横纵灯向复拍](/generated/source/Documentation/Face/Validation/2026-12-11/Dev/FaceNoUVMatrix/SDF方向对比矩阵.png)

### UV 遮罩开关 · 同机位复拍

![UV 遮罩开关 · 同机位复拍](/generated/source/Documentation/Face/Validation/2026-12-11/Dev/FaceNoUVMatrix/UV遮罩开关对照.png)

### 固定主灯 · 角色水平旋转与俯仰复拍

![固定主灯 · 角色水平旋转与俯仰复拍](/generated/source/Documentation/Face/Validation/2026-12-11/Dev/FaceFixedKeyMatrix/固定主灯_角色朝向_SDF矩阵.png)

## 历史矩阵与工作海报

打开原始矩阵可以查看完整行列标注。

- [固定主灯 · 角色水平和竖直转向](/generated/source/Documentation/Face/Validation/FixedKeyMatrix.png)
- [固定灯转角色 · 阴影调试](/generated/source/Documentation/Face/Validation/2026-12-11/History/FaceAnnotatedAtlas/04_固定灯转角色.png)
- [头部水平旋转](/generated/source/Documentation/Face/Validation/2026-12-11/History/FaceTurnSweep/HeadYaw.png)
- [保留 UV 遮罩 · Non-SDF / Single-SDF / Multi-SDF 横纵矩阵](/generated/source/Documentation/Face/Validation/2026-12-11/Dev/FaceDirectionMatrix/SDF方向对比矩阵.png)
- [保留 UV 遮罩 · 水平灯向](/generated/source/Documentation/Face/Validation/2026-12-11/History/FaceDirectionMatrix/水平灯向矩阵.png)
- [保留 UV 遮罩 · 竖直灯向](/generated/source/Documentation/Face/Validation/2026-12-11/History/FaceDirectionMatrix/竖直灯向矩阵.png)
- [无 UV 遮罩 · Non-SDF / Single-SDF / Multi-SDF 横纵矩阵](/generated/source/Documentation/Face/Validation/2026-12-11/History/FaceNoUVMatrix/SDF方向对比矩阵.png)
- [无 UV 遮罩 · 水平灯向](/generated/source/Documentation/Face/Validation/2026-12-11/History/FaceNoUVMatrix/水平灯向矩阵.png)
- [无 UV 遮罩 · 竖直灯向](/generated/source/Documentation/Face/Validation/2026-12-11/History/FaceNoUVMatrix/竖直灯向矩阵.png)
- [UV 遮罩开关 · 完整矩阵](/generated/source/Documentation/Face/Validation/UVMaskComparison.png)
- [水平极端灯向 · 实际效果与阴影权重](/generated/source/Documentation/Face/Validation/2026-12-11/History/FaceTurnSweep/LampHorizontal.png)
- [竖直极端灯向 · 实际效果与阴影权重](/generated/source/Documentation/Face/Validation/2026-12-11/History/FaceTurnSweep/LampVertical.png)
- [Single-SDF · 阈值图和镜像扫角](/generated/source/Documentation/Face/Validation/2026-12-10/SingleThreshold.png)
- [关键案例与原始图层](/generated/source/Documentation/Face/Validation/DirectionalLayers.png)
- [陈千语 · 正向灯 UV 距离图](/generated/source/Documentation/Face/Validation/ChenAtlasFront.png)
- 脸颊折点调校：[早期影形](/generated/source/Documentation/Face/Validation/FaceCornerBefore.png) · [仅调整明暗](/generated/source/Documentation/Face/Validation/FaceCornerToneOnly.png) · [圆顺后的影形](/generated/source/Documentation/Face/Validation/FaceCornerAfter.png)
- [陈千语 · 烘焙图集全层](/generated/source/Documentation/Face/Validation/2026-12-11/History/FaceAnnotatedAtlas/01_原始85层.png)
- [烘焙图集 · 水平转灯](/generated/source/Documentation/Face/Validation/2026-12-11/History/FaceAnnotatedAtlas/02_水平转灯.png)
- [烘焙图集 · 灯光升降](/generated/source/Documentation/Face/Validation/2026-12-11/History/FaceAnnotatedAtlas/03_灯高低.png)
- [阴影路径拆分](/generated/source/Documentation/Face/Validation/2026-12-11/History/FaceAnnotatedAtlas/05_路径拆分.png)
- [法线代理与 SDF 隔离](/generated/source/Documentation/Face/Validation/2026-12-11/History/FaceTurnSweep/SourceIsolation.png)
- [Wanderer · 第二种脸型](/generated/source/Documentation/Face/Validation/2026-12-10/WandererFace.png)
- [法线来源与漫反射／镜面权重](/generated/source/Documentation/Face/Validation/2026-12-10/NormalModes.png)
- [Blendable GBuffer · 散射早期实拍](/generated/source/Documentation/Face/Validation/2026-12-11/History/FaceScatterComparisonTAA/FaceScatterComparison.png)
- [Adaptive GBuffer · 散射复拍](/generated/source/Documentation/Face/Validation/2026-12-11/History/FaceScatterAdaptiveWarmed/FaceScatterComparison.png)
- [接收阴影与自发光](/generated/source/Documentation/Face/Validation/2026-12-10/LightingControls.png)
- [Face 与 Hair · 分别切换](/generated/source/Documentation/Face/Validation/2026-12-10/FaceHairMatrix.png)
- [双姿态动画抽帧 · 下颌样本局限保留](/generated/source/Documentation/Face/Validation/2026-12-10/DualPoseAnimation.png)
- [Face 编辑器操作 · 序号与红框](/generated/source/Documentation/Face/Validation/2026-12-11/History/FaceWalkthrough/Face编辑器操作标注.png)

[历史工作交付海报原图](/generated/source/Documentation/Face/Validation/2026-12-11/FacePoster.png) · [海报原图来源和哈希](/generated/source/Documentation/Face/Validation/2026-12-11/PosterSources.json) · [矩阵来源和哈希](/generated/source/Documentation/Face/Validation/2026-12-11/MatrixSources.json)

![Face 特化材质工作交付海报](/generated/source/Documentation/Face/Validation/2026-12-11/FacePoster.png)
