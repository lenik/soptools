# WorldMan 项目流程 SOP

本归档是构建 **WorldMan** 模块的默认 SOP（含 `backend/`、`web/`、可选 `mobile/` 与 e2e 测试）。web 可来自 **Figma Make**（`001a` figm）或 **Codex**（布局 `004` 之后在 `web/` 下用 `007z` 创建）。对应的 `010` 变体经 `parent: 004a, 007z` 汇合。各步骤是可独立复用的提示词/命令文件。

本包为简体中文版；英文源见 `suite/worldman/default/`。

## 命名规范

```text
<seq><variant>.<_padded_role>.<title>.(md|sh|get)
```

示例：

```text
001a.__figm.create_web.get
004a._shell.ensure_layout.sh
007z.__code.create_web.md
010a.__code.refactor_web.md
010z.__code.organize_codex_web.md
020a.__chat.create_prd.get
020z.__code.create_prd.md
050z.__code.prepare_backend_implementation.md
```

序号（`seq`）：三位顺序键；同一序号下的文件是分支备选（例如 `020`）。

变体（variant）：

- `a` — 默认 / 优先分支
- `z` — 可选 / 备选分支

### Web 来源（Figma Make vs Codex）

| 路径 | 前期步骤 | `010` |
|------|----------|-------|
| **Figma Make** | `001a`（`figm`）Web creation prompt → 导出到项目根 → 共用 `004` 布局 | `010a` 重构（+ 可选 `011a`）；排除 `007z` |
| **Codex** | 共用 `004` 布局（`sop/` 已就绪）→ `007z` 在 **`web/`** 下创建（提示词 + 规范） | `010z` 整理（+ 可选 `011z`）；排除 `001a` |

步骤 `004` **共用**。`010` 声明 `parent: 004a, 007z`（多父时图上有 join hub）。可选主题化 `011a`/`011z` 并入匹配的 `010` 变体。角色：`chat` ≈ ChatGPT，`code` ≈ Codex，`figm` ≈ Figma Make。

角色（role；前导下划线只为 `ls` 对齐，解析时忽略）：

- `shell` — shell / 项目操作（优先可执行 `*.sh`）
- `chat` — ChatGPT 式复制/粘贴（扩展名 `.get`）
- `figm` — Figma Make 复制/粘贴（扩展名 `.get`）
- `code` — Codex / 编程代理实现（扩展名 `.md`）

Shell 步骤用 `.sh`（以代码为主，说明写在注释里）。脚本以 `. sop-script`
开头，定义 `precheck()` / `main()`，并以 `sop_shell_entry "$@"` 结尾。
`precheck` 返回 `0` 表示可跑、非 0 表示跳过（构图时据此设初始 exclude）。
`sopwin` 以项目目录为 `cwd` 运行，并导出 `PATH`（含
`<pkgdatadir>/extension/bash`）、`SOP_PROJECT_DIR`、`SOP_DIR`、`SOP_STEP_ID`、
`SOP_LOGLEVEL`、`LOGLEVEL`、`SOP_PROGRESS_FIFO`、`SOP_SHELL_MODE`
（`run` / `precheck`）。脚本用 `set_progress 10%`（或 `30.78%`）报告**自身**
进度，不是整场 SOP 会话进度。Code 提示词步骤仍是 Markdown（`.md`）。发给
编程代理的正文用**普通任务语言**（在仓库里要建/改什么）——不要假定模型懂
SOP 步骤号、sopwin 或包路径选择；那些留在本 README。

Markdown / `.get` 步骤可选用 YAML frontmatter：

```text
---
extend: previous
---
```

- `extend: previous` / `extend: next` — 把本步骤并入前/后一个**同类型**步骤（`role` + 扩展名，例如都是 `code` + `.md`）。类型不一致则忽略。图上只显示合并后的锚点；提示词正文拼接，并去掉 YAML 头。例：纳入 `011` 时，`extend: previous` 会把它并入 `010`，图上仍是一步。

Chat 步骤用扩展名 `.get`。可选 RFC822 风格文件头（名称不分大小写），空行后是提示词正文。编辑器 modeline 等用 `Discard:` 写出，sopwin 会忽略。

```text
Discard: -*- mode: markdown -*-
Discard: vim: set ft=markdown :
Require-docs-source: chatgpt
Save-As: sop/PRD.md
File-Link: inode
Parse: multi-parts
Interaction: none
Append-To: sop/TUC.md from TUC*.md (delete)

# 提示词标题
...
```

- `Save-As` — 把保存的回答同时写入/链接到该项目相对路径（自动创建父目录）。若粘贴回答为空，则改用已下载附件（多个时 `file.ext` → `file1.ext`、`file2.ext`…）。
- `File-Link` — `default`/`auto`（ext2/3/4 上用 inode，否则复制）、`none`（复制）、`inode`（硬链接）或 `sym`（符号链接）
- `Parse` — 逗号分隔的格式；当前 `multi-parts` 会把多部分回答拆到 `sop/<seq>/` 下的 `partNN`
- `Interaction` — `none`（默认：只保存）或 `select`（保存后弹出渲染/分片选择）
- `Append-To` — `dest from Pattern [(delete)]`；拖放/暂存附件若匹配 `Pattern`（如 `TUC*.md`），Accept 时合并进 `dest`；`(delete)` 删除源文件
- 正文标记 — `<select title="…">` / `<option>…`（运行前择一）；`<optional title="…">…</optional>`（运行前是否纳入）；`<input title="…">…</input>`（运行前多行自由文本；标签内为默认值）；`\response` 展开为最近一次 Chat 回答
- YAML / shell `# parent:` — 图上父步骤短 id（`001a`、`004a`）；默认=上一序号全部变体。步骤写**多个** parent 时改写为共享 **join hub**（`hub1`…；相同父集合复用）。只有 hub 保留多父；步骤只保留单父。Hub 的父节点**纵向排列**，再扇出到各子节点。
- `Discard` — sopwin 忽略（编辑器 modeline、备注等）。modeline 放在文件头**最上方**。
- `Require-Any` / `Require-None` / `Require-<enum>` — suite `schema.json` 配置门控。
  文档起草用枚举 **docs-source**（默认 `chatgpt`）：chat `.get` 要求 `chatgpt`；
  code `*z` 恢复步骤要求 `restore`；`provided` 两者都排除（文档已在磁盘上）。

运行 chat 步骤时，sopwin 调用 `sop/AGENTS` 里的 `chat` 代理（默认：`sopwin sopdlg --paste`）。这是伪代理对话框：复制提示、采集回复，Accept 时应用 `Save-As` / `Append-To`，并把回答存到 `sop/<seq>/`（`seq` 去掉前导 0）。正文可在代理运行前使用 `\response` 与 `<select>`。

## WorldMan 架构

WorldMan 模块类似轻量微服务：

- 每个应用既可**完全独立运行**，也可与对等应用**集成**。
- 独立模式：应用自带共享基础数据的**精简本地定义**（用户、联系人等）。普通业务应用通常只需一张小表存联系人姓名+电话。
- 集成模式：同一逻辑实体变成**不透明引用**（cuid2 id），通过对等应用 API 解析——不是跨模块库表外键。专用联系人应用可以把联系人建得更完整；消费方仍只保存自己需要的引用。
- 主数据主键使用 **`cuid(2)`**，以便独立与集成部署下 id 保持稳定。

标准包布局（目录职责保持稳定；**运行时技术栈以 PRD 为准**）：

```text
prisma/            # schema、migrations、seed（cuid2 ids）— 或 PRD 选定的 ORM/数据层
backend/           # API 服务 — 默认 Fastify + TypeScript，/api/v1
web/               # 前端 — 默认 Vite + React（不强制 SPA）
web-e2e/           # 浏览器 e2e — 默认 Playwright
mobile/            # 可选 Expo / mobile-web
mobile-e2e/        # 可选
sop/               # 构建/重构期的工作 PRD、TODO、TUC/NTC/ECS
docs/              # 建成态文档（api.md 等）
docker/            # 基于 zephyr-docker 定制的镜像
i-local/           # 内置单节点 docker 本地实例 + 韵味快捷方式
i-medium/          # 内置中小规模 docker compose 集群 + 韵味快捷方式
worldman.json      # name、portBase、masterData、references、…
```

**技术选型：** 以上默认为常见起点。步骤 `020` 在 `sop/PRD.md` 中记录 backend / web / ORM / 包管理器选择。后续步骤（`010`、`050`–`080`、e2e）**服从 PRD** — 当 PRD 明确选用仍符合布局与端口/身份契约的等价方案时，不要强行改回 Fastify、Vite、React、Prisma 或 pnpm。

### 项目 `sop/` 工作区

复杂构建/重构时，在 `<projectdir>/sop/` 下维护活文档：

- `status` — 当前流程状态；`location=` 为活动步骤 id（自动更新；打开项目时从此恢复）
- `template-version` — 所用 WorldMan 流程包的 `suite=` + `version=` 钉（`010` 写出；升级时对照 suite `CHANGELOG.md` / `RETROFIT-zh_CN.md`）
- `TODO.md` — 任务清单；随构建/重构推进同步条目状态
- `PRD.md` — 产品需求（施工期权威）
- `TUC.md` — 测试用例参考集
- `NTC.md` — 反用例 / 负面测试
- `ECS.md` — 边界场景
- `design-inventory.md` — UI 基线（路由、页签、chrome、mock 来源）；在 `010` **结构工作之前**写出；后续步骤不得静默丢掉条目
- `seed-coverage.md` — mock/demo → `prisma/seed.ts` 对等矩阵 + 差异记录；`040` 写出，`080` 门控
- `theme-default.md` — 主题 `default` token 映射与未改动的字体；纳入 `011` 时写出（两种 web 来源皆可）
- `figma-archive/` — Figma 路径：由 `004` 保留的轻量导出脚手架（`.figma`、`src/imports`、代理文档）。**权威 Figma 原件**放在本产品树之外；Figma 跑法下 `004` 把 `.git` 改名为 `<origin-basename>.git`，并在 `.gitignore` 加入 `*.git`，防止代理用当前仓库 reset，同时保留可恢复的旧 git 目录。

用户给出复杂提示时，尽快把候选测试提取或整理进 `TUC.md`、`NTC.md`、`ECS.md`。后续 Playwright e2e 与工具类/支撑类抽取，应以这些 `sop/` 文档为输入。

### 设计保真

- **Figma Make（`001a` → `004a` → `010a`）** — 导出是视觉与导航基线，不是可随便扔掉的脚手架。Figma 有自己的规则；WorldMan 规范主要在 `010a` 落地。
- **Codex（`004a` → `007z` → `010z`）** — 清单（+ `007z` 编写规范）是基线；无 Figma 归档。

`004` 之后各步骤的硬性规则：

1. **先建清单** — 步骤 `010` 必须在拆分文件或移动路由**之前**写出 `sop/design-inventory.md`。列出每条路由、每个页签/表格面、主要界面外壳、对话框/sheet、mock/demo 数据来源与大致行数/实体数，以及 **字体与字族栈**。
2. **禁止静默丢弃** — 删除或合并已列出的路由、页签、表格列集或对话框，必须更新清单并写明理由。“清理”“简化”或“PRD 里还没有”本身不够。
3. **PRD 服从 UI 结构** — 对导航结构而言，`sop/design-inventory.md` 优先于臆测的“噪音”过滤。只有清单本身标为 `dead`/`scaffold` 的死脚手架控件，才可降级。
4. **mock 保留到 seed 对等** — 不要用空 API 响应替换 demo 数据。步骤 `040` 优先从 `web/` mock 机械提取；seed 与设计基线有分歧时写出 seed **差异记录**（mock 可疑时含 `figma-suspect`）；步骤 `080` 在删除 mock 前必须复核 `sop/seed-coverage.md`（含 media↔text 配对）。
5. **主题化用 `vibe-themes`；`default` = 产品外观** — 可选 `011` 增加
   `vibe-themes` 以及按栈的 `vibe-themes-react` / `vibe-themes-vue` 做切换器、
   把当前 UI 颜色映射到主题 id `default`，并放置仅图标的语言+主题控件（顶栏右
   上或导航左下）。现成色板只作切换器选项。映射写在 `sop/theme-default.md`。

### `web/` 目录职责

这些是**职责**，不是强制路径名。在**默认** Vite + React 树下常对应
`web/src/pages|features|components|…`。若 PRD 选用其他前端栈，在惯用路径下保留
相同职责（不强制 SPA；App Router 的 `app/` 可承担路由边界）：

| 职责 | 默认常见路径 | 含义 |
|------|--------------|------|
| 路由边界 | `pages/` | 每个可导航屏一个模块，供路由器与路由冒烟测试 |
| 功能模块 | `features/` | 页面专属 UI、状态与领域分块 |
| 共享 UI | `components/` | 跨路由/功能复用的 UI |
| 共享支撑 | `hooks/`、`services/`、`lib/` | 共享非视觉支撑 |

仅当真实页面主体在功能模块下时，才允许薄的路由边界再导出。**不要**把完整页面实现堆在共享 UI 下，却让路由入口只剩空再导出。

### SOP 驱动的提交

见 [`CHECKPOINT.md`](./CHECKPOINT.md)。在步骤**进行过程中**随工作演进提交（不要在步骤结束时一次性倾倒）。SOP 驱动的主题以 `[sopNNN]` 开头（当前活动步骤序号，例如 `[sop010]`、`[sop200]`）。

部署方式：直接跑进程、Apache/Nginx 反代，或容器化（bridge / 发布端口）。

## 模块 `name`（必需）

`worldman.json` 的 `"name"` 是**端口 / 模块 id**，不是展示标题。

由项目**代号**（通常是项目根目录名——与文档标题里的**代码**相同，如
`CM-Ballet`）推导：

1. 取代号字符串。
2. 去掉一切非 ASCII 字母/数字的字符（只留 `A–Z` `a–z` `0–9`）。
3. 再全部转成小写。

示例：

| 代号（目录 / 代码） | `name` |
|---------------------|--------|
| `CM-Ballet` | `cmballet` |
| `CM-Makeup` | `cmmakeup` |
| `CM_Aesthetics` | `cmaesthetics` |

凡需要 WorldMan id 的地方都用这个 `name`（`worldman.json` 的 `"name"`、
`wm port -n …`，以及若约定一致的 schema/库短名）。
**不要**自造连字符形式（`classmate-ballet`）、带空格的标题，或族名前缀 slug——除非**代号本身**就是那种字符串。

`"title"` 仍用可读名（如 `ClassMate Ballet`）；浏览器 `<title>` 用
`{族} | {代码} | {标题}`（步骤 `010`）。

## 端口分配

用推导出的 `name` 计算模块基准端口 `N`：

```bash
wm port -n cmballet
# 同一哈希：
naan -pwm cmballet
```

（`wm port -n` / `worldman port -n` 实际执行 `naan -pwm <name>`。）

`N` 范围为 `0..1999`（`naan` 的 `wm` 配置：SHA-1 mod 2000）。写入
`worldman.json` 的 `"portBase"`。仅在运维明确指定时才用 `wm port NUM` / `-p`
覆盖；**禁止**随便编一个 `portBase`。

规则：对每个 HTTP 监听端口 `P`，对应 HTTPS 端口为 `P+1`；**例外**是 bridge 下 web 的经典端口对 `80`/`443`。

| 服务 | 直接 HTTP | 直接 HTTPS | Apache/发布 HTTP | Apache/发布 HTTPS | Bridge（容器内） |
|------|-----------|------------|------------------|-------------------|------------------|
| backend | `2000+N` | `2001+N` | `6000+N` | `6001+N` | `3000` / `3001` |
| web | `4000+N` | `4001+N` | `8000+N` | `8001+N` | `80` / `443` |
| mobile-web | `14000+N` | `14001+N` | `18000+N` | `18001+N` | `9000` / `9001` |

提交的源码中不要留下无关默认监听口（如 `5173` 等）。

## 本 SOP 的设计取舍

- **Web 来源：** Figma Make（`001a` → `004a` → `010a`）或 Codex（`004a` → `007z` → `010z`）。步骤 `004` 共用；`010` 汇合 `004a`/`007z`。
- **Figma 路径：** `001a`（`figm`）把提示词拷给 Figma Make；操作者把导出放回项目根；`004` 收进 `web/`；轻量脚手架可落到 `sop/figma-archive/`；**权威 Figma 原件保留在本树之外**。Figma 跑法下 `004` **把 `.git` 改名为 `<origin-basename>.git`**（忽略 `*.git`），防止代理通过当前仓库 reset 回原始导出。
- **Codex 路径：** `004` 准备单体仓库与 `sop/`；`007z` 在 `web/` 下创建前端（规范 + 提示词 + 默认 Tailwind）；`010z`（+ 可选 `011z`）整理。
- 设计保真优先于机会主义清理：清单（`010`）→ 在 PRD/schema/seed/集成中尊重 → 最终审计（`150`）对照同一清单。优先用清单 + 路由/页签冒烟，而不是昂贵的视觉回归/截图门控（token 成本）。
- SOP 驱动的 git 提交（`CHECKPOINT.md`）在每个步骤中持续进行，前缀 `[sopNNN]`，使演进可 bisect。
- 步骤 `011`（主题化）是带 `extend: previous` 的可选内容：被纳入时，**sopwin 将其并入对应的 `010` 变体（`010a`/`010z`），图上仍是一步**。不要去掉 `extend` 去发明独立节点——可见的 **SOP 步骤数是产品契约的一部分**，完善包时不得随意增减 seq 编号。
- 同一序号下的 Chat（`*.get`）与 Code（`*.md`）轨是**备选**：运行时只选**其一**。有对话上下文时用 Chat；若项目已由其他路径推进、早期步骤无法重放且 Chat 上下文已丢失，则改用 Code。同一次构建中不要对同一序号跑两条轨。（`010a`/`010z` 是 `010` 的 web 来源 select；不用的路径排除 `001a` 或 `007z`。）
- `schema.prisma` 与 `seed.ts` 分开生成，避免输出过长，并用 seed 对领域模型做压力测试。
- Seed 优先**提取** web demo / mock 数据，而非发明新 demo 行；保持 media↔text 配对；记录差异（`matched` / `seed-enriched` / `figma-suspect` / …），而不是静默“修复”或整套替换；seed 生成不得静默改写 schema。
- 步骤 `011`（若纳入）依赖 `vibe-themes`，启动主题 `default`，并提供仅图标的
  语言+主题切换器；现成色板绝不能成为首次渲染主题。
- Seed 若在后端提示（`050`）之后跑，可选用请求修订：`prisma/request-for-refactor.md` 和/或 `sop/Backend amends.md`（经 `<optional>`）。步骤 `060` 合并二者并删除请求文件。
- 跨模块引用是标量 cuid2 字段 + API 查询，不是跨库 FK（除非明确要求）。
- 施工期工作文档放在 `sop/`（`PRD.md`、`TODO.md`、`TUC.md`、`NTC.md`、`ECS.md`、`design-inventory.md`、`seed-coverage.md`、`theme-default.md`）；构建/重构期间持续更新。
- 根 `package.json`（自步骤 `010`）持有运维脚本：`dev` / `dev:*`、`db:generate`、`db:migrate`（= deploy）、`db:migrate:dev`、`db:seed`、`e2e`。优先 `db:*`，勿再并存根上的 `prisma:*` 别名。
- 本 SOP 流程版本为 `suite/worldman/VERSION`（**`major.minor.patch`**），变更史在 `CHANGELOG.md`。改动本包流程时，须在同一改动中 bump VERSION **并**更新 changelog（见 `suite/README.md`、`.cursor/rules/suite-sop.mdc`）。步骤 `010` 把版本钉进项目的 `sop/template-version`。
- 本地化 demo 资源：Google / Google Fonts / gstatic / Facebook CDN 等**必须**经本地 HTTP 代理 `http://localhost:8118`。字体：优先复用 `$HOME/.cache/fonts` 或 `/usr/share/fonts` 中的同名字体；否则把原文件下载到 `web/assets/fonts/` 与 `$HOME/.cache/fonts/{truetype|opentype|woff}/…`——不要因 CDN 失败就换别的字族。
- 后端 API 测试与 Playwright E2E 必须拆卸自己创建的行；步骤 `140` 在套件跑完后还要清理共享库里的残留测试污染。
- `web-e2e/workflows.md` 靠后生成，以便综合 `sop/` 下的 PRD/TUC/NTC/ECS、schema、seed 场景与后端设计。
- `docs/api.md` 在后端实现/集成之后编写，作为建成态 API 合同。
- Playwright 覆盖顺序：路由冒烟 → 工作流 → 交互控件审计 → 跨产物覆盖审计；路由冒烟必须覆盖 `design-inventory.md` 中每个未丢弃的路由。
