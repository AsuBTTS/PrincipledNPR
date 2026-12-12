import { defineConfig } from 'vitepress'
import { withMermaid } from 'vitepress-plugin-mermaid'
import katex from 'katex'
const docsBase = process.env.DOCS_BASE || '/'
const docsBasePath = docsBase.endsWith('/') ? docsBase : `${docsBase}/`
const section = (text: string, items: [string, string][]) => ({ text, collapsed: !['开始使用', 'Principled 参数', '通用效果', '特化效果', 'Hair 头发'].includes(text), items: items.map(([text, link]) => ({ text, link })) })
export default withMermaid(defineConfig({
  lang: 'zh-CN', title: 'Principled NPR', description: '面向泛二次元角色的风格化材质渲染编辑系统',
  base: docsBasePath, lastUpdated: true,
  markdown: {
    config(md) {
      md.inline.ruler.before('escape', 'inline-math', (state, silent) => {
        if (state.src.slice(state.pos, state.pos + 2) !== '\\(') return false
        const end = state.src.indexOf('\\)', state.pos + 2)
        if (end < 0) return false
        if (!silent) {
          const token = state.push('inline_math', 'span', 0)
          token.content = state.src.slice(state.pos + 2, end)
        }
        state.pos = end + 2
        return true
      })
      md.renderer.rules.inline_math = (tokens, index) => katex.renderToString(tokens[index].content, { throwOnError: true })
      md.block.ruler.before('fence', 'display-math', (state, start, end, silent) => {
        const line = state.src.slice(state.bMarks[start] + state.tShift[start], state.eMarks[start]).trim()
        if (line !== '$$') return false
        let next = start + 1
        while (next < end && state.src.slice(state.bMarks[next] + state.tShift[next], state.eMarks[next]).trim() !== '$$') next++
        if (next === end) return false
        if (silent) return true
        const token = state.push('display_math', 'div', 0)
        token.content = state.getLines(start + 1, next, state.tShift[start], false)
        state.line = next + 1
        return true
      })
      md.renderer.rules.display_math = (tokens, index) => katex.renderToString(tokens[index].content, { displayMode: true, throwOnError: true })
    }
  },
  head: [['link', { rel: 'icon', type: 'image/svg+xml', href: `${docsBasePath}npr-mark.svg` }]],
  mermaid: {
    securityLevel: 'strict', startOnLoad: false, theme: 'base',
    themeVariables: {
      primaryColor: '#e8f4f1', primaryTextColor: '#173d37', primaryBorderColor: '#14685f',
      lineColor: '#1b8c7d', secondaryColor: '#edf5f2', tertiaryColor: '#f8fbfa'
    }
  },
  themeConfig: {
    logo: '/npr-mark.svg',
    nav: [{ text: '开始使用', link: '/guide/introduction' }, { text: '参数', link: '/principled/overview' }, { text: '开发者', link: '/architecture/项目架构设计' }, { text: '更新记录', link: '/changelog' }],
    sidebar: [
      section('开始使用', [['系统介绍', '/guide/introduction'], ['安装与环境', '/guide/installation'], ['总体介绍', '/guide/overview']]),
      section('Principled 参数', [['参数设计原则', '/principled/overview'], ['总体参数图', '/principled/chart'], ['各功能参数图', '/principled/feature-charts'], ['参数参考', '/principled/parameters'], ['参数到渲染后端的映射', '/principled/mapping']]),
      section('通用效果', [['Outline 描边', '/outline/outline_introduction'], ['Surface 表面与基础颜色', '/features/surface-material'], ['Toon Light 明暗', '/features/toon-shading'], ['Rim Light 边缘光', '/rim/rim_light_introduction'], ['MatCap 光泽', '/features/matcap']]),
      {
        text: '特化效果', collapsed: false, items: [
          { text: 'Face 面部', link: '/features/face' },
          { text: 'Eye 眼睛', link: '/features/eye' },
          { ...section('Hair 头发', [
            ['Texture', '/features/hair-texture'], ['Kajiya–Kay', '/features/hair-kajiya-kay'],
            ['Marschner', '/features/hair-marschner'], ['Yan Fur', '/features/hair-yan-fur'],
            ['颜色、透射与角色覆盖', '/features/hair-integration']
          ]), link: '/features/hair' }
        ]
      },
      section('开发者', [['项目总体架构', '/architecture/项目架构设计'], ['模块职责与数据流', '/developer/modules'], ['渲染管线', '/developer/shader-pipeline'], ['参数契约与校验', '/developer/parameter-schema'], ['开发说明与约束', '/developer/项目开发说明与约束'], ['文档写作原则', '/developer/文档写作原则']]),
      {
        text: '参考资料', collapsed: true, items: [
          { text: '各功能实现状态与验证范围', link: '/reference/status' },
          { text: '测试配置、原始数据与复现入口', link: '/reference/validation', collapsed: true, items: [
            { text: 'Toon Light 验证', link: '/reference/toon-validation' },
            { text: 'MatCap 验证', link: '/reference/matcap-validation' },
            { text: 'MF_MatCap 验证', link: '/reference/matcap-material-function' },
            { text: 'Face 验收记录', link: '/reference/face-validation' },
            { text: 'Eye GPU 光路原型', link: '/reference/eye-optics' },
            { text: 'Eye 关卡实测', link: '/reference/eye-demo' },
            { text: 'Eye 编辑器与打包', link: '/reference/eye-integration' },
            { text: 'Eye 参数与资源契约', link: '/developer/eye-parameters' },
            { text: '工作区实机记录', link: '/reference/workspace-validation' }
          ] },
          { text: '历史记录与归档索引', link: '/reference/legacy', collapsed: true, items: [
            { text: '更新记录', link: '/changelog' },
            { text: 'Face 2026-12-11 复拍归档', link: '/reference/face-dev-validation' },
            { text: 'Face 2026-12-10 工作记录', link: '/reference/face-worklog' },
            { text: 'lilToon 技术对照', link: '/reference/liltoon-comparison' },
            { text: '文档开发', link: '/reference/documentation' }
          ] }
        ]
      }
    ],
    search: { provider: 'local', options: { locales: { root: { translations: { button: { buttonText: '搜索文档', buttonAriaLabel: '搜索文档' }, modal: { noResultsText: '没有找到结果', resetButtonTitle: '清除搜索', footer: { selectText: '选择', navigateText: '切换', closeText: '关闭' } } } } } } },
    outline: { label: '本页目录', level: [2,3] }, docFooter: { prev: '上一页', next: '下一页' },
    lastUpdated: { text: '最近更新' }, footer: { message: 'Principled NPR · UE5 二次元角色渲染插件' }
  }
}))
