import { defineConfig } from 'vitepress'
import { withMermaid } from 'vitepress-plugin-mermaid'
import katex from 'katex'
const docsBase = process.env.DOCS_BASE || '/'
const docsBasePath = docsBase.endsWith('/') ? docsBase : `${docsBase}/`
const section = (text: string, items: [string, string][]) => ({ text, collapsed: !['开始使用', '通用', '特化'].includes(text), items: items.map(([text, link]) => ({ text, link })) })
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
    nav: [{ text: '使用手册', link: '/guides/NPR调制插件使用说明' }, { text: '开发者', link: '/architecture/项目架构设计' }, { text: '更新记录', link: '/changelog' }],
    sidebar: [
      section('开始使用', [['系统介绍','/guide/introduction'],['安装与环境','/guide/installation'],['总体介绍','/guide/overview'],['NPR 调制插件使用说明','/guides/NPR调制插件使用说明']]),
      {
        text: 'Principled 参数', link: '/principled/overview', collapsed: false, items: [
          { text: '参数参考', link: '/principled/parameters' },
          { text: '后端映射', link: '/principled/mapping' }
        ]
      },
      section('通用', [['Outline 描边','/outline/outline_introduction'],['Surface 材质组合','/features/surface-material'],['Rim Light 边缘光','/rim/rim_light_introduction'],['基础颜色','/features/base-color'],['Toon Light 明暗','/features/toon-shading'],['MatCap','/features/matcap']]),
      {
        text: '特化', collapsed: false, items: [
          { text: 'Eye 眼睛特化', link: '/features/eye' },
          {
            text: 'Face 面部特化', link: '/features/face', collapsed: false, items: [
              { text: 'Face 实拍图集', link: '/features/face-validation-gallery' }
            ]
          },
          { ...section('Hair 头发特化', [
            ['Hair Texture', '/features/hair-texture'], ['Hair Kajiya–Kay', '/features/hair-kajiya-kay'],
            ['Hair Marschner', '/features/hair-marschner'], ['Hair Yan Fur', '/features/hair-yan-fur'],
            ['颜色、透射与覆盖', '/features/hair-integration']
          ]), link: '/features/hair' }
        ]
      },
      { text: '功能实拍图集', link: '/features/gallery' },
      { text: '统一效果工作区', link: '/guides/npr-workspace' },
      section('开发者', [['项目架构设计','/architecture/项目架构设计'],['项目开发说明与约束','/developer/项目开发说明与约束'],['渲染管线','/developer/shader-pipeline'],['参数契约与校验','/developer/parameter-schema'],['文档写作原则','/developer/文档写作原则']]),
      section('参考资料', [['lilToon 源码对照','/reference/liltoon-comparison'],['既有技术资料','/reference/legacy'],['实现状态与证据','/reference/status'],['Face 验收记录','/reference/face-validation'],['Toon Light 验证','/reference/toon-validation'],['MatCap 验证','/reference/matcap-validation'],['Eye GPU 原型验证','/reference/eye-optics'],['Eye 关卡实测','/reference/eye-demo'],['文档开发','/reference/documentation']])
    ],
    search: { provider: 'local', options: { locales: { root: { translations: { button: { buttonText: '搜索文档', buttonAriaLabel: '搜索文档' }, modal: { noResultsText: '没有找到结果', resetButtonTitle: '清除搜索', footer: { selectText: '选择', navigateText: '切换', closeText: '关闭' } } } } } } },
    outline: { label: '本页目录', level: [2,3] }, docFooter: { prev: '上一页', next: '下一页' },
    lastUpdated: { text: '最近更新' }, footer: { message: '实现状态以源码和有界验证证据为准。第三方参考见技术对照。' }
  }
}))
