# Contact Demo — PRD（中文）

## 意图

最小的 **完整** WorldMan 模块，演示 1.0.0 合同，并作为演化 `wmm` / specs 的
**参考基座**。领域：Contact 主数据（人/组织轻量模型，含电话、邮箱、标签）。

## 角色

- 操作者 — 本地使用 Contacts UI 与 Admin 控制台。
- Agent / `wmm` — 对本树做 lint / ize。

## 能力

| 区域 | 行为 |
|------|------|
| Contacts | 列表（`limit`/`offset`/`q`/`sort`）、详情 `/contacts/:id`、创建/补丁/软删 |
| Tags | 标签列表 |
| Health | `/live`、`/ready`、`/api/v1/self-check` |
| Version | `/api/v1/version` 读取 Debian changelog（`en` / `zh_CN`） |
| Upload | SHA-1 内容寻址 `POST /api/v1/upload` |
| Admin | 项目信息、重启 backend、重置库（±seed）、迁移、备份/还原、Prisma Studio |

## 非目标（本 demo）

- Mobile / Expo
- Auth / IAM
- 完整 CRM（雇员、交易画像）

## 架构说明

- 独立微服务风格；Postgres schema `demo`。
- 端口来自 `worldman.json` `portBase` 369（dev backend 2369，web 4369）。
- 具有推广意义或架构合理的改动应吸收进 `wmm` 与 `docs/spec*.md`
  （见 `.cursor/rules/demo-evolution.mdc`）。
