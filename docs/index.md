---
layout: home
aside: false
hero:
  name: Principled NPR
  text: 用看得见的效果，调整角色风格
  tagline: 脸上的明暗、头发的光泽、角色的轮廓——在 Unreal Engine 里，用画面意图来调。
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

## 一句话

选中角色和材质槽，在预览里试效果，满意了就应用到角色，或者存成风格留给下一个角色。原材质一直保留，随时能对比、能还原。

## 文档怎么读

| 章节 | 读什么 |
| --- | --- |
| [开始使用](./guide/introduction.md) | 系统是什么、怎么装、工作区怎么用 |
| [Principled 参数](./principled/overview.md) | 参数怎么设计、总图与各功能参数图、参数参考和后端映射 |
| 通用效果 | [描边](./outline/outline_introduction.md) · [Surface 与基础颜色](./features/surface-material.md) · [Toon 明暗](./features/toon-shading.md) · [Rim 边缘光](./rim/rim_light_introduction.md) · [MatCap 光泽](./features/matcap.md) |
| 特化效果 | [面部](./features/face.md) · [眼睛](./features/eye.md) · [头发](./features/hair.md) |
| [开发者](./architecture/项目架构设计.md) | 架构、数据流、渲染管线、参数契约、开发约束 |
| [参考资料](./reference/status.md) | 实现状态、验证记录与复现入口、历史归档 |

每个功能页都按同一个顺序写：**实现方式对比 → 每种方法的原理 → 参数与使用 → 实现状态**。只想调效果，看“参数与使用”；想知道为什么，看“原理”。

功能还在持续开发，“现在到底能不能用”以[实现状态](./reference/status.md)为准。
