<!-- Generated from Documentation/Eye/Validation/Integration.md. Edit the original, then run npm run docs:generate. -->

# Eye 编辑器与运行时集成验收

2026-12-06，Windows、UE 5.8.3（CL 58210709）、DX12 SM6、RTX 4060 Laptop GPU。使用独立进程执行离屏渲染和自动化。

| 验证 | 结果 |
| --- | --- |
| Editor 与 Game 目标 | Win64 Development 构建通过。 |
| 光路 | 零深度、IOR=1 与外层高光的独立位置通过 GPU 读回。[原型实验](eye-optics.md) |
| 项目原素材复用 | 使用陈千语的原网格、贴图、高度图和眼影，在三个角度对比原材质、Flat、Parallax、Refracted、POM。逐帧记录在原始文档目录 `Documentation/Eye/Validation/Character.md`。 |
| 兼容材质 | Default Lit、原参考 Unlit、Substrate Toon、原生 Eye 根节点通过真实 RHI 的派生及编译。共享槽覆写、显式零、无效区域、关闭恢复以及外部更换材质通过测试。 |
| 编辑器工作区 | Specialized NPR → Eye 实际打开并选中材质槽。修改版近景读回可见虹膜，原材质与效果预览分别读回。 |
| 眼骨 | 陈千语原骨架的眼骨转向更新眼局部坐标，角色位移更新世界原点。 |
| 重新加载 | 编辑器重开保存关卡，五个槽可还原源材质并重新生成 MID。 |
| Cook 与独立 Game | Win64 Cook、打包、归档和独立启动通过。运行时测试打开保存关卡，确认五种深度模式、原贴图引用、关闭恢复和重新应用。 |
| 原有 NPR 回归 | 全量执行 30 项，26 项直接通过，3 项带警告通过。并行高显存占用时，MatCap 描边没有读到绿色轮廓，随后在独立进程复跑通过。 |

首次 Cook 成功后，独立 Game 验证发现示例地图曾保存动态材质实例，导致绑定复原时源材质不匹配。我们让 Eye 接入编辑器保存保护，将运行时 MID 标记为临时对象，并额外处理了由同一个绑定拥有而被序列化的旧实例。修复后重存关卡、重新 Cook，并在打包程序中通过 `NPR.Eye.RestoredMap`。

![UE 中的 Eye 工作区及实际预览视口。](/generated/source/Documentation/Eye/Validation/Integration/Workspace.png)

[自动化结构化记录](/generated/source/Documentation/Eye/Validation/Integration/Automation.json) · [五种后端的 GPU 图与成本](eye-demo.md)
