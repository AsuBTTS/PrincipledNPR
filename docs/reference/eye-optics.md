<!-- Generated from Documentation/Eye/Validation/OpticsProbe.md. Edit the original, then run npm run docs:generate. -->

# UE 眼睛光路原型读回

2026-12-06，UE 5.8.3，Windows DX12 SM6，RTX 4060 Laptop GPU 驱动 616.56。独立编辑器重新加载保存的 M_NPREyeOpticsProbe 与 MF_NPREyeOptics，将单面测试片转向相机，透视相机在固定距离环绕。共导出 34 张 512×512 图。下面按三角度、六种对照展示同一张程序图案和固定外层标记。

![UE SceneCapture2D 实际 GPU 导出的 Eye 光路对照，横向为模式，纵向为视角。](/generated/source/Documentation/Eye/Validation/OpticsProbe/Comparison.png)

| +40° 路径 | 瞳孔中心 X（像素） | 相对 Flat |
| --- | ---: | ---: |
| Flat | 254.40 | 0 |
| Parallax，深度 0 | 254.38 | −0.02 |
| Parallax，深度 0.30 | 208.15 | −46.25 |
| Refracted，IOR=1 | 208.14 | −46.26 |
| Refracted，IOR=1.376 | 221.03 | −33.37 |
| POM，合成高度输入 | 198.05 | −56.35 |

±40° 的方向相反，IOR=1 对照与直线解在 0.2 像素内相符。每个机位按同一个 LDR 阈值读外层标记，最大变动约 1.14 像素；阈值受底下移动的虹膜颜色影响。POM 本轮用恒定深度合成输入，验证材质里实际进入迭代分支与边界变形；有起伏深度图、真实分层几何和实际角色的生产链路仍另行验收。第一次捕获中测试片背朝相机，产生黑图；纠正网格方向后重新运行，并给捕获加上可见性检查。

本图材质为独立 Unlit 原型，统计像素指令 249。最新编辑器样例读回没有按算法分离 Shader permutation，指令数也不代表 GPU 耗时。正反视角、深度增量、高度场、角色动画、兼容材质与性能的验收范围分别记录。

[完整读回数据](/generated/source/Documentation/Eye/Validation/OpticsProbe/Readback.json) · [原型捕获脚本](/generated/source/Tools/Eye/verify_eye_optics.py.txt)
