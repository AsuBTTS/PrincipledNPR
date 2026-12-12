---
layout: home
aside: false
hero:
  name: Principled NPR
  text: 用看得见的效果，调整角色风格
  tagline: 我们正在为泛二次元角色制作一套 UE5 材质渲染编辑工具。我们希望先按画面想要的变化调整明暗、反光和轮廓，再由系统处理底层渲染参数。
  image:
    src: /images/miku-hero.png
    alt: 青绿色调的初音未来插画，手边托着一颗青绿色光球
  actions:
    - theme: brand
      text: 了解系统
      link: /guide/overview
    - theme: alt
      text: 查看描边功能
      link: /features/outline
---

## 从左侧目录开始

我们把文档按用途放在左侧分组里。第一次打开工程，可以先读[系统介绍](./guide/introduction.md)、[安装与环境](./guide/installation.md)和[总体介绍](./guide/overview.md)；需要调整描边、明暗或反光时，可以在“通用”找对应功能；面部、眼睛和头发的独立编辑流程放在“特化”。Face 的使用说明和验收图集从同一组进入。想了解插件实现，可以继续看“开发者”。点击分组标题可以展开或收起，点击页面名称即可跳转。

## 我们做到哪一步了

我们已经接通 Outline 的主要使用流程，可以对整角色和局部区域调整描边，并提供左右对比预览、预设保存和图片导出。[统一效果工作区](./guides/npr-workspace.md) 集中显示各 Mesh 和材质槽上的效果，可预览和保存 Rim、Toon 与 [MatCap](./features/matcap.md)。[Surface Master](./features/surface-material.md) 保留基础颜色、法线和自发光。各项功能的验证范围列在 [实现状态](./reference/status.md)。

[查看所有功能实拍图集](./features/gallery.md) · [查看实现状态与验证记录](./reference/status.md) · [查看更新记录](./changelog.md)

## 五份当前说明

- [项目架构设计](./architecture/项目架构设计.md)：先理解系统怎样分工。
- [项目开发说明与约束](./developer/项目开发说明与约束.md)：开发前核对各模块要求。
- [NPR调制插件使用说明](./guides/NPR调制插件使用说明.md)：按当前界面操作。
- [outline_introduction](./outline/outline_introduction.md)：描边算法、引擎公式与使用。
- [rim_light_introduction](./rim/rim_light_introduction.md)：角度 Rim 算法、节点公式与使用。

旧说明的合并和迁移位置见[历史归档索引](./reference/legacy.md)。
