<!-- Generated from Documentation/Hair/KajiyaKay.md. Edit the original, then run npm run docs:generate. -->

# Kajiya–Kay 方向性头发高光

**已实现并验证。** Kajiya–Kay 根据发丝朝向、相机和主光方向移动高光带。我们可以用不同颜色、宽度和位置控制主副光带，让亮带在转头时横过发束。

## 实现方式与选择

方向性高光适合让光带跟发丝和灯向移动。先校准发轴，再调光带的偏移和宽窄。

![Kajiya–Kay · 拉长高光带](/images/parameters/hair-kajiya.svg)

## 光照与计算

采用 UE 几何切线空间，`N=(0,0,1)`。由网格切线或解码后的 RG 得到二维发轴 `D`，近零方向回退到局部 X 轴。预览使用预览灯的方向，关卡使用 UE 同索引的 **Atmosphere Sun Light 0**。方向由表面指向光源，`LightInfluence=0` 使用纯视角响应。着色器在读取到零长度的光方向时也回退到视线。它度量一盏主光与视角的几何关系，源材质的照明和阴影仍由自己的着色模型计算。

```text
V' = normalize(V + (D.x, D.y, 0) × tan(ViewOffset))
L' = lerp(V', L, LightInfluence)
H  = Normalize(V' + L')
Tᵢ = (D.x × cos(Shiftᵢ), D.y × cos(Shiftᵢ), sin(Shiftᵢ))
aᵢ = abs(asin(clamp(dot(Tᵢ, H), -1, 1)))
```

当两方向接近反向，使用半程向量长度平滑淡出。平滑带以 `aᵢ / Width` 为归一化距离，通过柔和度和像素导数过渡。Cosine 形状使用经典 Kajiya–Kay 的余弦幂，指数由半高角定义为 `log(0.5) / log(cos(Width))`。两者在半高角处约半亮。遮罩使用 UV0 红通道。Ramp 横坐标从光带中心向外，超过半高角时取末端。方向扰动用 UV0 的红通道，把偏移转换为 `(2r−1)×NoiseAngle`。各层结果乘强度、遮罩和线性颜色后相加，由源材质的自发光输出呈现。这条高光路径没有灯光衰减、投射阴影或纤维散射。

| 参数 | 默认 | 取值 |
| --- | --- | --- |
| 层数 | 2 | 0–4；0 关闭全部方向高光 |
| 切线偏移 | 主层 −10°、副层 +9° | −60° 到 60°，常用 ±20° |
| 半高宽度 | 7°、4° | 0.5° 到 60°，常用 3°–18° |
| 形状与柔和度 | Smooth Band，0.24、0.45 | Smooth Band 或 Cosine。柔和度 0–1，仅用于 Smooth Band |
| 强度、染色 | 0.24、0.12，线性白 | 强度 0–8，色彩每通道 0–4。常用强度 0–1 |
| 遮罩、Ramp、扰动 | 空、空、0° | 普通 sRGB 颜色纹理。扰动 0°–30°，空遮罩和空 Ramp 取 1 |
| 主光权重、视角偏移 | 1、0° | 0–1，−45° 到 45° |

## 编辑方法

1. 打开 **窗口 → NPR 调制 → Specialized NPR → Hair · 头发**。选择一个头发材质槽，在 **头发计算模型** 选 **Kajiya–Kay · 方向高光**，启用 Hair。
2. 先选发丝方向来源。可以用网格切线、网格副切线，或用资产的 UV 通道采样 RG 方向图。按 [Hair 颜色、透射与角色覆盖](hair-integration.md) 校对 G 轴、发轴旋转和根梢坐标。
3. 默认有两层。将其设成容易区分的颜色，在保持相机不动时切换预览灯，再转动相机确认光带与发丝的关系。0–4 层按顺序累加。每层可独立开关并设置强度、遮罩、Ramp 和扰动贴图。
4. 点击 **应用到所选槽** 并保存关卡。切换模型后，编辑器从 Hair 应用前的材质派生对应的新图。Style Profile 和槽位覆写会保留两种模型的参数。运行时在已生成的同一模型 MID 上更新数值。需要更换模型时先在编辑器生成对应的派生材质。

## 适用范围

适用材质类型与 Texture 相同。纤维散射见 [Marschner 近似](hair-marschner.md)。兽类毛发见 [Yan Fur 近似](hair-yan-fur.md)。根梢、颜色、发轴和共用高光遮罩可与 Texture 共用，各层的角度参数独立存储。后端使用四个高光位置，每层上限三次纹理采样，并共用 Wrap 与 Clamp 采样器。关闭一层会将其增益设为零。生产 GPU 耗时、动画与多 LOD 稳定性仍需独立测量。


## 验证

2026-12-10 在 UE 5.8.3、Win64 Development、RTX 4060 Laptop GPU、DX12 SM6 下复测。Editor 和 Game 构建及 Cook、Stage、Archive 均通过。

| 相机固定，主光朝向一 | 相机固定，主光朝向二 |
| --- | --- |
| ![UE 球体上的两条 Kajiya–Kay 高光](/generated/source/Documentation/Hair/Evidence/KajiyaTwoBands.png) | ![转动场景主光后移动的两条高光](/generated/source/Documentation/Hair/Evidence/KajiyaSunTurned.png) |

球体实验固定材质、相机和两层参数。只转动 Atmosphere Sun Light 0 时，ROI（画面中央取样区域）内的像素最大线性 RGB 通道差的均值为 0.263495。主光权重为 0 时，在同一视角转灯的差值为 0。主层半高宽度从 10° 改为 3° 后，光带变窄且保留峰值，区域均差为 0.069704。独立遮罩、Ramp、方向扰动、视角偏移和最多四层的断言通过。[GPU 线性读数](/generated/source/Documentation/Hair/Evidence/KajiyaMetrics.json)

| 陈千语的原头发效果 | 同机位加入 Kajiya–Kay 光带 |
| --- | --- |
| ![陈千语原头发](/generated/source/Documentation/Hair/Evidence/KajiyaChenQianyuOriginal.png) | ![陈千语头发加入两层方向高光](/generated/source/Documentation/Hair/Evidence/KajiyaChenQianyuHighlights.png) |

两图使用相同的预览灯、相机和陈千语网格。右图仅启用头发材质槽的两层方向高光，独立发影槽保持原材质。整幅 256 × 256 抓帧中有 1418 个像素的最大线性 RGB 通道差超过 0.03。

- 用编辑器执行 `Automation RunTests NPR.Hair.EditorWorkflow+NPR.Hair.KajiyaGPU+NPR.Hair.TextureGPU+NPR.MatCap.ProjectionGPU+NPR.Rim.StyleProfile+NPR.Eye.Contract`。六项全部通过。工作流覆盖在同一槽切换两个模型并保留各自参数，以及不同网格间的独立配置。
- 从 `Saved/NPR/Hair/TextureMap.txt` 读取该用例生成的关卡包路径。以它执行 Win64 Development 打包，启动该关卡，运行 `Automation RunTests NPR.Hair.RestoredTextureMap+NPR.Hair.RestoredKajiyaMap`。两项均通过，覆盖同一关卡恢复两个模型、保留局部零权重、实时修改和重新应用配置。
