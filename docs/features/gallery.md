# 功能实拍图集

从这里按功能打开实际 UE 画面。图集页同时给出控制项、测试对象和出处。新拍的角色对照使用陈千语 30°、45° 侧视，每个视角内固定灯光和机位。

## 通用

| 功能 | 看哪组画面 |
| --- | --- |
| Outline 描边 | [屏幕空间与反向壳的三档宽度](../outline/outline_introduction.md)。陈千语在 30°、45° 分别对照像素线宽和厘米外扩。 |
| Surface 材质组合 | [基础表面、Rim、自发光和 Toon 同槽组合](surface-material.md)。使用既有 UE 球体实拍。 |
| Rim Light 边缘光 | [原表面、归零、绿色亮边和提高强度](../rim/rim_light_introduction.md)。另有宽度、柔度和颜色的球体证据。 |
| 基础颜色 | [同一服装贴图的中性、暖色和冷色倍率](base-color.md)。使用 Surface 的真实贴图和颜色输入，保留其他材质槽。 |
| Toon Light 明暗 | [明暗中心与过渡半宽](toon-shading.md)。角色侧视中单独改一项参数，显示色阶位置和软硬。 |
| MatCap 光泽 | [原材质与光泽、冷暖光泽贴图](matcap.md)。复用球体和倒角模型的真实 UE 预览。 |

## 特化

| 功能 | 看哪组画面 |
| --- | --- |
| Eye | [陈千语多视角](eye.md)。原材质、Flat、Parallax、Refracted 和 POM 的角色对照，以及独立测试场景的实体分层结果。 |
| Face | [Face 实拍图集](face-validation-gallery.md)。横纵灯向、固定主灯转向、UV 遮罩、法线、散射和双姿态。 |
| Hair Texture | [原发束与贴图高光](hair-texture.md)。同一陈千语发束材质槽的前后对照。 |
| Hair Kajiya–Kay | [方向性高光](hair-kajiya-kay.md)。陈千语原发束与双层高光，另有球体转灯对照。 |
| Hair Marschner | [三条光路](hair-marschner.md)。陈千语发束前后比较和 R、TT、TRT 分路证据。 |
| Hair Yan Fur | [髓质散射开关](hair-yan-fur.md)。短毛夹具同机位对照和两条髓质散射证据。 |
| Hair 颜色、透射与覆盖 | [刘海覆盖与面部发影](hair-integration.md)。完整、半覆盖与完全透显，另有发影开关。 |

新做的基础颜色和 Toon 矩阵可在 UE Editor 使用 `Automation RunTests NPR.Docs.CharacterGallery` 复拍。输出在 `Saved/FeatureCharacterGallery`。每张图的设置和哈希与图集一起保存。
