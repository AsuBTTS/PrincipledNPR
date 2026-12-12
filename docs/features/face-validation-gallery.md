<!-- Generated from Documentation/Face/Gallery.md. Edit the original, then run npm run docs:generate. -->

# Face 实拍图集

看不同做法怎样改变脸上的明暗。以下角色画面来自 UE 5.8.3。方向矩阵保持相机和曝光一致，按行比较阴影方式，按列比较灯向或角色朝向。点击对应图片的原图链接可放大查看行列标注。

## 横向和纵向灯光

Non-SDF 用法线与 UV 遮罩作为基准，Single 使用水平距离场，Multi 同时采样水平和高低角。水平组保持灯高 0°，竖直组保持水平角 0°。

![横向和纵向灯光下的 Non-SDF、Single-SDF 和 Multi-SDF](/generated/source/Documentation/Face/Validation/2026-12-11/Dev/FaceDirectionMatrix/SDF方向对比矩阵.png)

[原图](/generated/source/Documentation/Face/Validation/2026-12-11/Dev/FaceDirectionMatrix/SDF方向对比矩阵.png) · [设置与取样](/generated/source/Documentation/Face/Validation/2026-12-11/FaceDirectionMatrix.json)

## UV 遮罩开关

每对左边保留遮罩，右边关闭遮罩。肤色贴图、法线、SDF 权重与曝光保持各自组内一致。

![同光位的 UV 遮罩开关对照](/generated/source/Documentation/Face/Validation/2026-12-11/Dev/FaceNoUVMatrix/UV遮罩开关对照.png)

[开关对照原图](/generated/source/Documentation/Face/Validation/2026-12-11/Dev/FaceNoUVMatrix/UV遮罩开关对照.png) · [无 UV 遮罩的完整方向矩阵](/generated/source/Documentation/Face/Validation/2026-12-11/Dev/FaceNoUVMatrix/SDF方向对比矩阵.png) · [设置与取样](/generated/source/Documentation/Face/Validation/2026-12-11/FaceNoUVMatrix.json)

## 固定主灯，角色转身和俯仰

方向灯固定在水平 +35°、高低 +28°。不带 SDF 的基准、不同 Single 设置和 Multi 设置并排展示。权重和柔度写在矩阵行标题中。

![固定主灯下角色转身和俯仰的 SDF 对照](/generated/source/Documentation/Face/Validation/2026-12-11/Dev/FaceFixedKeyMatrix/固定主灯_角色朝向_SDF矩阵.png)

[原图](/generated/source/Documentation/Face/Validation/2026-12-11/Dev/FaceFixedKeyMatrix/固定主灯_角色朝向_SDF矩阵.png) · [各行设置与取样](/generated/source/Documentation/Face/Validation/2026-12-11/FaceFixedKeyMatrix.json)

## 法线与皮肤

### 法线来源

原始网格、球面、椭球面和自定义法线并排对照。前两行以 RGB 显示世界空间法线，后几行比较漫反射和镜面高光调节对最终画面的影响。

![四种 Face 法线来源实拍](/generated/source/Documentation/Face/Validation/2026-12-10/NormalModes.png)

[法线原图](/generated/source/Documentation/Face/Validation/2026-12-10/NormalModes.png)

### 皮肤散射

同机位比较 Native 和 Burley 的开关。试验中的灰块和颗粒保留在实拍图中。

![Native 和 Burley 散射开关对照](/generated/source/Documentation/Face/Validation/2026-12-10/ScatterComparison.png)

[散射原图](/generated/source/Documentation/Face/Validation/2026-12-10/ScatterComparison.png) · [取样记录](/generated/source/Documentation/Face/Validation/2026-12-10/ScatterComparisonMetrics.json)

## 角色与其他设置

| 对照 | 可以观察什么 |
| --- | --- |
| [Wanderer 不同灯向](/generated/source/Documentation/Face/Validation/2026-12-10/WandererFace.png) | 另一套脸部网格和 UV 的 45 层烘焙结果 |
| [Single 八方向扫角](/generated/source/Documentation/Face/Validation/2026-12-10/SingleThreshold.png) | 左右响应与背向、极点回退，独立右图使用测试素材 |
| [头部水平转向](/generated/source/Documentation/Face/Validation/2026-12-11/History/FaceTurnSweep/HeadYaw.png) | 同一朝向的 Beauty 和阴影权重 |
| [接收阴影与自发光](/generated/source/Documentation/Face/Validation/2026-12-10/LightingControls.png) | 从静态遮挡接收阴影，以及独立调节自发光 |
| [Face 与 Hair 同场](/generated/source/Documentation/Face/Validation/2026-12-10/FaceHairMatrix.png) | 面部和头发在各自材质槽启用、关闭 |
| [双姿态图集与动画抽帧](/generated/source/Documentation/Face/Validation/2026-12-10/DualPoseAnimation.png) | 该样例在动画帧变化下的取样连续性，样本的下颌位移为 0.014 cm |

[Face 使用说明](face.md) · [验收与复拍记录](../reference/face-validation.md)
