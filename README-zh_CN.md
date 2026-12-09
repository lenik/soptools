# soptools

`soptools` 是面向项目构建的**标准作业程序（SOP）**运行器。它加载一组步骤文件，
引导你完成 shell 脚本、AI 提示采集（`.get`）以及 Code 实现提示，并在
wxWidgets 图形界面（`sopwin`）或控制台中跟踪分支选择与进度。

默认 SOP 套件用于构建 **WorldMan** 模块（web + backend + 可选 mobile）；web 可来自
Figma Make 或 Codex（`001a` / `004` / `007z`；`010` 变体）。
语言分支：`default`（英文）、`zh_CN`、`ja`。

## 功能

- **SOP 套件** — 位于 `suite/<名称>/<分支>/`，步骤支持 `a`/`z` 与角色
  `shell`/`chat`/`code`/`figm`（兼容旧名 `gpt`/`codex`/`figma`）
- **图形界面（`sopwin`）** — 流程图、步骤预览、Use… / Open… / Make /
  Execute·Get·Code / Run / Pause / Stop / Exit、可拆出的图与日志面板、状态栏反馈
- **子命令** — `open`（默认）、`run`、`sopdlg`（`copydlg` 别名）、`edit`、`version`
- **AGENTS** — 项目 `sop/AGENTS` 按角色配置外部代理；默认 chat/code 为
  `sopwin sopdlg`（fork 伪代理；主窗口保持可用并 busy 禁用部分控件）
- **Chat `.get` 流程** — 代理复制提示并采集回复；Save-As、Append-To（拖放匹配合并）、多分段、可选保存后选择
- **Markdown 交互** — `\response`（最近一次 chat 输出）、`<select>` 运行前选择、
  `<optional>` 运行前是否纳入、`<input>` 运行前自由文本；YAML/`# parent:` 短 id
  连边（多父 join hub）
- **Shell 步骤** — 在项目目录执行，扩展 `PATH`，经进度 FIFO 驱动进度条
- **持久化** — 位置与排除项写入项目 `sop/status`
- **变体** — `-l/--variant` 选择套件子目录；未指定时由 locale 自动选
  `default` / `zh_CN` / `ja`。**查看 → 变体** 在当前套件内切换（locale 也是变体）
- **SOP 编辑器** — `sopwin edit SOPDIR`

## SOP 套件

见 [`suite/README.md`](suite/README.md)。当前自带：

### worldman

短提示英文变体：`sopwin -lsimple …`。`common/` 步骤始终合并进当前变体；
提示里 `${suitedir}` 等会在复制到剪贴板时展开。

```text
suite/worldman/
    common/     # 始终加载（如 shell 004）
    default/    # 英文（完整提示）
    simple/     # 英文（短提示）
    zh_CN/      # 简体中文
    ja/         # 日文
    themes/     # catalog/ + minor|vibe|country → 000 复制到 sop/themes/
    webdesign/  # 共享设计说明（${suitedir}/webdesign）
```

大致内容：Figma 布局重构并播种 `sop/themes/`（000）、web 重构与资源本地化
（010）、按分组 web 色板主题化与切换（011）、PRD（020）、Prisma schema/seed
（030–040）、后端设计/实现/测试（050–070）、前后端对接与 API 文档（080–090）、
E2E workflows（100）、冒烟/Playwright（110–120；**120 合并**散落的
TUC/NTC/ECS/TODO 并修订 workflows）、最终审计（150）。

## 依赖

- C++17、Meson、Ninja
- wxWidgets 3.2（GTK）开发包
- pkg-config、gettext、asciidoctor
- GUI 需要图形显示（否则用 `--console`）

## 构建

```bash
sudo apt install meson ninja-build g++ pkg-config asciidoctor \
  wx3.2-headers libwxgtk3.2-dev libglib2.0-dev libx11-dev gettext

meson setup build
meson compile -C build
meson test -C build
```

GUI 二进制为 `build/sopwin`（打包后也可能叫 `soptools` / `sopwin`）。

打包检查用暂存安装：

```bash
DESTDIR=$PWD/stage meson install -C build
```

### 开发用符号链接

不打包也可把安装前缀指回本树：

```bash
ninja -C build install-symlinks
# …
ninja -C build uninstall-symlinks
```

会将 `sopwin`、手册、bash 补全、`suite/` 与 `extension/` 链接到配置的前缀
（默认 `/usr`），便于改 SOP 后立刻再跑。

## 用法

```bash
sopwin [选项] [项目目录]
# 安装为 soptools 时：
soptools [选项] [项目目录]
```

| 选项 | 含义 |
|------|------|
| `-s, --suite NAME` | `suite/` 下的套件名（默认 `worldman`） |
| `-l, --variant NAME` | 套件变体（`simple`、`zh_CN` 等；默认由 LANG 决定） |
| `-o, --origin STEP` | 起点 / Home 复位步骤（`020`、`20`、`020a`…） |
| `-S, --sop-dir DIR` | 显式 SOP 目录（覆盖套件 / 变体） |
| `-g, --gui` | 强制 GUI |
| `-c, --console` | 仅控制台 |
| `-C, --chdir DIR` | 显式项目目录（不向上查找父级 `.git`） |
| `-v` / `-q` | 增加 / 减少日志 |
| `-h` / `--version` | 帮助 / 版本 |

未指定 `-l` 时，变体（`default` / `zh_CN` / `ja`）由 `LANG` / `LC_ALL` /
`LC_MESSAGES` 决定（除非使用 `-S`）。

示例：

```bash
./build/sopwin -C ~/src/my-app
./build/sopwin -lsimple -C ~/src/my-app
./build/sopwin -lzh_CN -C ~/src/my-app
./build/sopwin -S suite/worldman/ja -c -C ~/src/my-app
```

GUI **配置 → 变体** 在当前套件内切换 `default` / `simple` / `zh_CN` / `ja`
（配置键为 `<suite>-<variant>`）。**Win+Shift+Home** 复位到 `-o` 起点
（或第一步）。

### 快捷键（GUI）

| 按键 | 作用 |
|------|------|
| `Alt+F` / `Alt+P` / `Alt+V` / `Alt+H` | 打开 文件 / 流程 / 查看 / 帮助 |
| `Ctrl+O` / `Ctrl+S` | Open…（项目位置）/ 保存状态 |
| `Ctrl+U` | Use…（打开 SOP） |
| `F7` / `F8` / `F9` | Back / Make / Pause |
| `F5` | Run 自动跑 |
| `Ctrl+Enter` | Execute / Get / Code 当前步 |
| 流程 → **Batch mode** | 安静 Make：不弹窗，发桌面通知。Code 复制提示；chat 把回复文件放到 `/tmp/incoming` 后再 Make |
| `Win+Shift+F8` | 全局 Make（系统级；Batch 时安静） |
| `Win+Shift+F7` | 全局 Back（系统级；发通知） |
| `F2` / `Ctrl+;` | 切换图 / 日志 |
| `Ctrl+D` / `Ctrl+H` | Design 模式 / 显示全部隐藏节点 |
| `Ctrl+E` / `Ctrl+I` | 显示 excluded / 显示 ignored |
| `F1` | 快捷键说明 |
| 图：滚轮 | 纵向平移 |
| 图：`Ctrl+滚轮` | 缩放 |

## SOP 命名

```text
<seq><variant>.<_padded_role>.<title>.(md|sh|get)
```

例：`004a._shell.ensure_layout.sh`、`020a.__chat.create_prd.get`、
`060a.__code.implement_backend.md`。

- **seq** — 三位序号，分支共享
- **variant** — `a` 默认，`z` 备选
- **role** — 前导下划线仅为对齐；有效角色为 `shell` / `chat` / `code` / `figm`

各分支 `suite/worldman/{default,zh_CN,ja}/README.md` 有 WorldMan 架构、chat
头字段与 shell 进度说明。

## 目标项目中的布局

运行时读写：

```text
<project>/
  sop/
    status          # location=、排除、分支（自动保存）
    AGENTS          # 可选：角色 → 代理命令行
    <seq>/          # chat 响应、分段、下载、代理 prompt/response
    TODO.md …       # 后续步骤产生的工作文档
  …                 # backend/、web/、prisma/ 等由 SOP 创建
```

仍可读 `.config/sopwin/` 下的旧状态文件。

## Shell 步骤环境

Shell 步骤通常以 `. sop-script` 开头，并必须定义：

- `precheck()` — 执行条件；返回 `0` 表示可跑，非 0 表示不跑（构图时据此设初始 exclude）
- `main()` — 实际工作
- 末尾调用 `sop_shell_entry "$@"`

sopwin 提供：

- 工作目录 = 项目目录
- `PATH` 含 `<prefix>/share/soptools/extension/bash`（或源码 `extension/bash`）
- `SOP_PROJECT_DIR`、`SOP_DIR`、`SOP_STEP_ID`、`SOP_LOGLEVEL`、`LOGLEVEL`、
  `SOP_PROGRESS_FIFO`、`SOP_SHELL_MODE`（`run` 或 `precheck`）、
  `SOP_SAVE_AS`、`SOP_APPEND_TO`、`SOP_PARSE`、`SOP_FILE_LINK`、
  `SOP_PARENT_DISPLAY`

脚本用 `set_progress 10%` 报告**自身**进度（非整条 SOP）。GUI 进度条跟该 FIFO。

### 下载被墙资源（SOP 010）

Figma 外链（Google Fonts、Facebook CDN 等）在中国大陆可能不可达。SOP 010 要求
经 HTTP 代理 `http://localhost:8118`（`http_proxy` / `https_proxy` 或 curl
`--proxy`）下载，并把真实资源放进 `web/assets/`，不要用假图替代。

## 仓库结构

| 路径 | 作用 |
|------|------|
| `src/` | 引擎、模型、工具、GUI（`gui/`）、控制台（`ui/`） |
| `suite/` | SOP 套件（`worldman/{default,zh_CN,ja}/` 等） |
| `extension/bash/` | SOP 脚本 PATH 辅助（`sop-script`） |
| `man/` | AsciiDoc 手册（含各语言脚手架） |
| `po/` | gettext 目录 |
| `tests/` | 引擎 / 项目测试 |
| `debian/`、`packaging/` | 发行元数据 |

## 打包 / 版本

- 版本来自 `debian/changelog`（pre-commit 写入 `VERSION`）。changelog 用 `dch`；
  已打 tag 的固化段落勿改。
- 仅在明确要求时做 Release（`zfr lint` / `zfr publish`）。

## 许可证

Copyright (C) 2026 Lenik <soptools@bodz.net>

采用 **AGPL-3.0-or-later**。全文见 `LICENSE`。
