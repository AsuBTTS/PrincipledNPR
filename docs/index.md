---
layout: home
aside: false
hero:
  name: Principled NPR
  text: 用看得见的效果，调整角色风格
  tagline: 从脸上的明暗、头发的光泽到角色的轮廓，在 Unreal Engine 中为角色寻找属于自己的风格。
  image:
    src: /images/miku-hero.png
    alt: 青绿色调的初音未来插画，手边托着一颗青绿色光球
  actions:
    - theme: brand
      text: 了解系统
      link: /guide/overview
---

## 项目介绍

选中角色和想调整的材质槽，在预览中试一试。改变明暗的交界，让眼睛多一层深度，或给头发换一种高光。满意后把设置应用到角色，也可以保存为风格，留给下一个角色继续用。

第一次使用可以从[系统介绍](./guide/introduction.md)和[安装与环境](./guide/installation.md)开始。[总体介绍](./guide/overview.md)会带你认识各个入口和保存方式。

## 通用与特化

**通用效果**适合角色的不同部位。[描边](./outline/outline_introduction.md)勾勒轮廓，[Toon Light](./features/toon-shading.md)调整明暗与色阶，[Rim Light](./rim/rim_light_introduction.md)点亮边缘，[MatCap](./features/matcap.md)添加材质光泽。基础颜色、法线和自发光由[表面材质](./features/surface-material.md)提供。

**特化效果**为角色部位准备了更细的控制。[Face](./features/face.md)调整面部法线、灯向阴影和皮肤响应，[Eye](./features/eye.md)塑造眼内层次，[Hair](./features/hair.md)提供多种发丝高光、颜色和透射方法。

每个功能页都从效果和选择开始，再介绍原理、参数和操作。想先看看画面，可以打开[功能实拍图集](./features/gallery.md)。

## Principled 参数

我们把常用的美术控制组织成参数，再映射到材质和渲染实现。这样可以直接调节影边、光泽和颜色，也能在需要时深入查看背后的计算。[Principled 参数](./principled/overview.md)介绍设计和映射，[开发者文档](./architecture/项目架构设计.md)介绍模块如何协作。

功能仍在持续开发。各功能的实现和验证范围见[实现状态](./reference/status.md)。

