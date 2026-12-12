---
layout: home
aside: false
hero:
  name: Principled NPR
  text: UE5 二次元角色渲染插件
  tagline: 在同一个窗口调整角色的轮廓、明暗、面部阴影和发丝高光。
  image:
    src: /images/miku-hero.png
    alt: 青绿色调的初音未来插画，手边托着一颗青绿色光球
  actions:
    - theme: brand
      text: 开始使用
      link: /guide/introduction
    - theme: alt
      text: 总体介绍
      link: /guide/overview
---

## 插件简介

在 UE5 中选中角色，打开 **窗口 → NPR 调制**。选择材质槽后，可以对比原材质和当前效果。调整结果可应用到关卡中的角色，常用设置可以保存为预设或共享风格。

## 文档目录

| 章节 | 内容 |
| --- | --- |
| [开始使用](./guide/introduction.md) | 系统介绍、安装与工作区操作 |
| [Principled 参数](./principled/overview.md) | 设计原则、参数图、取值范围与后端映射 |
| 通用效果 | [描边](./outline/outline_introduction.md) · [Surface 与基础颜色](./features/surface-material.md) · [Toon 明暗](./features/toon-shading.md) · [Rim 边缘光](./rim/rim_light_introduction.md) · [MatCap 光泽](./features/matcap.md) |
| 特化效果 | [面部](./features/face.md) · [眼睛](./features/eye.md) · [头发](./features/hair.md) |
| [开发者](./architecture/项目架构设计.md) | 架构、数据流、渲染管线、参数契约、开发约束 |
| [参考资料](./reference/status.md) | 实现状态、验证记录与复现入口、历史归档 |
