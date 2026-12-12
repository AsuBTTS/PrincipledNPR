# 各功能参数图

各图列出功能参数及其作用。参数的默认值、单位和取值范围见[参数参考](parameters.md)。

## 通用效果

### 描边

![Outline · 两种线宽](/images/parameters/outline.svg)

两种方式各有自己的宽度单位，像素和厘米之间没有固定换算比例。→ [描边](../outline/outline_introduction.md)

### Surface 与基础颜色

![Surface · 搭建可组合的材质](/images/parameters/surface.svg)

![基础颜色 · 纹理与颜色倍率](/images/parameters/base-color.svg)

底色 = 贴图 × 线性 RGB 倍率；自发光三份贡献直接相加。→ [Surface 与基础颜色](../features/surface-material.md)

### Toon 明暗

![Toon · 光照响应曲线](/images/parameters/toon.svg)

中心管交界在哪，半宽管多软，高光单独映射。→ [Toon 明暗](../features/toon-shading.md)

### Rim 边缘光

![Rim · 从表面朝向到亮边](/images/parameters/rim.svg)

宽度和柔和度都是角度，不是像素厚度。→ [Rim 边缘光](../rim/rim_light_introduction.md)

### MatCap 光泽

![MatCap · 用表面朝向查高光贴图](/images/parameters/matcap.svg)

权重为 0 时完全回到原材质。→ [MatCap](../features/matcap.md)

## 特化效果

### 面部

![Face 参数如何进入阴影与散射](/images/parameters/face.svg)

五组功能各有开关和 0–1 权重，全部归零时该槽恢复原材质。→ [面部](../features/face.md)

### 眼睛

![眼部视线、内层与外层采样流程](/images/parameters/eye.svg)

内陷深度以虹膜半径为单位；内层（虹膜、瞳孔）和外层（高光）分开采样。→ [眼睛](../features/eye.md)

### 头发

![Hair 共享参数与渲染路径](/images/parameters/hair.svg)

发轴、根梢颜色和遮蔽四个模型共用，各模型再加自己的光路参数：

![Hair Texture 参数](/images/parameters/hair-texture.svg)

![Kajiya–Kay 参数](/images/parameters/hair-kajiya.svg)

![Marschner 参数](/images/parameters/hair-marschner.svg)

![Yan Fur 参数](/images/parameters/hair-yan.svg)

→ [头发](../features/hair.md)
