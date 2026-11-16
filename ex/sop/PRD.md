# Contact Demo — PRD

## Intent

Minimal **full** WorldMan module that demonstrates the 1.0.0 contract and doubles
as the **reference base** for evolving `wmm` / specs. Domain: Contact master data
(person/org light model with phones, emails, tags).

## Actors

- Operator — uses Contacts UI and Admin console locally.
- Agent / `wmm` — lints and izes against this tree.

## Capabilities

| Area | Behavior |
|------|----------|
| Contacts | List (`limit`/`offset`/`q`/`sort`), detail URL `/contacts/:id`, create/patch/soft-delete |
| Tags | List tags |
| Health | `/live`, `/ready`, `/api/v1/self-check` |
| Version | `/api/v1/version` reads Debian changelog (`en` / `zh_CN`) |
| Upload | SHA-1 content-addressed `POST /api/v1/upload` |
| Admin | Project info, restart backend, reset DB (±seed), migrate, backup/restore, Prisma Studio |

## Non-goals (this demo)

- Mobile / Expo
- Auth / IAM
- Full CRM (employees, trade profiles)

## Architecture notes

- Standalone microservice style; schema `demo` in Postgres.
- Ports from `worldman.json` `portBase` 369 (dev backend 2369, web 4369).
- Changes here that generalize should be absorbed into `wmm` + `docs/spec*.md`
  (see `.cursor/rules/demo-evolution.mdc`).
