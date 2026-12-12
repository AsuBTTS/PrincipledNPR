# 文档站点开发

采用 VitePress 默认主题，中文分级导航、页内目录、亮暗主题和本地搜索已配置。本地搜索随静态构建生成，不需要外部搜索服务。功能参考：[VitePress 入门](https://vitepress.dev/guide/getting-started)和[站内搜索](https://vitepress.dev/reference/default-theme-search)。

## 本地运行

在工程根目录运行，Windows 若受 PowerShell 脚本策略影响可改用 `npm.cmd`。

```powershell
npm ci
npm run docs:dev
```

打开终端显示的本地地址，通常为 `http://127.0.0.1:5173`。

```powershell
npm run docs:build
npm run docs:preview
```

构建产物在 `docs/.vitepress/dist/`。预览通常为 `http://127.0.0.1:4173`；端口占用时以终端为准。部署到子目录时先设置 `DOCS_BASE`，例如 `/PrincipledNPR/`，再构建。

## 在线发布

我们使用 GitHub Pages 托管[在线文档](https://asubtts.github.io/PrincipledNPR/)。`.github/workflows/docs.yml` 会在 `dev` 的相关文件更新后构建、检查并发布网站；构建失败时不会发布新版本。`main` 和 Pull Request 只做构建检查。

发布时使用 `DOCS_BASE=/PrincipledNPR/`，确保导航、搜索、图片和源码下载都指向正确的子目录。仓库的 Pages 来源设置为 GitHub Actions，`github-pages` 环境允许 `dev` 部署。我们只上传构建出的静态文档，不上传完整 UE 工程和游戏资产。

推送后可以在仓库 Actions 中查看 Documentation 工作流。需要看到部署成功，再打开在线地址确认页面；仅有“代码已推送”或“构建成功”不代表网站已经发布。

## 日常维护

1. 有原文的页面（功能页、总体介绍、架构、约束、验证记录等）在 `Documentation/` 改原文；`docs/` 里只直接改手写页（首页、开始使用、Principled 参数、Surface、开发者和参考资料的总览页）。原文与网页的对应关系见 `Tools/docs.mjs` 的 `documentationPages`。
2. 新增页面时在 `docs/.vitepress/config.mts` 的侧栏登记。
3. 原文、参数或相关源码变化后运行 `npm run docs:generate`：同步阅读版、更新参数表、离线证据和参数示意图。
4. 人工检查参数解释、功能状态、截图来源和操作步骤，自动表代替不了这一步。
5. 运行 `npm run docs:build`，再预览检查桌面和窄屏导航、搜索与图片。首次安装用 `npm ci`。

`docs/public/generated/`、构建产物、缓存和 `node_modules` 都不提交。生成的参数页和参数示意图要提交，方便审查数据变化。原理图放在 `docs/public/images/diagrams/`，参数图放在 `docs/public/images/parameters/`。直接修改阅读版会在下次生成时被原文覆盖。

OpenSpec 直接引用 `Documentation/` 原文；`openspec/specs/` 记录已有行为，不替代手册。2026-10-22 迁出的 12 份旧说明见[历史记录与归档索引](./legacy.md)。

## 页面写法

见[文档写作原则](../developer/文档写作原则.md)。
