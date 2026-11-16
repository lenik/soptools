# Contact Demo API

<!-- worldman-api-index -->
| Method | Path | Auth | Summary |
|--------|------|------|---------|
| GET | `/api/v1/live` | none | Liveness |
| GET | `/api/v1/ready` | none | Readiness |
| GET | `/api/v1/self-check` | none | Module self-check |
| GET | `/api/v1/version` | none | Version + changelog |
| GET | `/api/v1/contacts` | none | List contacts (`limit`,`offset`,`q`,`sort`) |
| GET | `/api/v1/contacts/:id` | none | Contact detail |
| POST | `/api/v1/contacts` | none | Create contact |
| PATCH | `/api/v1/contacts/:id` | none | Update contact |
| DELETE | `/api/v1/contacts/:id` | none | Soft-delete contact |
| GET | `/api/v1/tags` | none | List tags |
| POST | `/api/v1/upload` | none | SHA-1 content-addressed upload |
| GET | `/api/v1/admin/info` | none | Project / port / versions / DB |
| POST | `/api/v1/admin/backend/restart` | none | Exit for supervisor restart |
| POST | `/api/v1/admin/db/migrate` | none | `prisma migrate deploy` |
| POST | `/api/v1/admin/db/reset` | none | Reset (±seed); confirm + credentials |
| GET | `/api/v1/admin/db/backup` | none | `pg_dump` download |
| POST | `/api/v1/admin/studio/start` | none | Start Prisma Studio on demand |
| GET/WS | `/studio/` | none | Proxied Studio UI (loopback only upstream) |
<!-- /worldman-api-index -->

## Contacts

| Method | Path | Auth | Body | Notes |
|--------|------|------|------|-------|
| GET | `/api/v1/contacts` | none | | Query: limit, offset, q, sort |
| GET | `/api/v1/contacts/:id` | none | | 404 → `{ error: { code, message } }` |
| POST | `/api/v1/contacts` | none | `{ displayName, type?, notes? }` | |
| PATCH | `/api/v1/contacts/:id` | none | `{ displayName?, notes? }` | |
| DELETE | `/api/v1/contacts/:id` | none | | Soft delete |

## Tags

| Method | Path | Auth | Notes |
|--------|------|------|-------|
| GET | `/api/v1/tags` | none | Query: limit, offset, q |

## Upload

| Method | Path | Auth | Body |
|--------|------|------|------|
| POST | `/api/v1/upload` | none | `{ filename, contentBase64 }` → `{ data: { sha1, path } }` |

## Admin

| Method | Path | Auth | Body / notes |
|--------|------|------|--------------|
| GET | `/api/v1/admin/info` | none | Project name, portBase, versions, DB, studio status |
| POST | `/api/v1/admin/backend/restart` | none | Soft reload via `tsx watch` (utimes on entry) |
| POST | `/api/v1/admin/studio/start` | none | Start loopback Prisma Studio; UI at `/studio/` |
| POST | `/api/v1/admin/db/migrate` | none | `prisma migrate deploy` |
| POST | `/api/v1/admin/db/reset` | none | `{ confirm, seed?, database?, schema?, password? }` |
| GET | `/api/v1/admin/db/backup` | none | `pg_dump` SQL attachment |
| POST | `/api/v1/admin/db/restore` | none | `{ confirm, sql \| contentBase64 }` |
| * | `/studio/` | none | Proxied Studio (WebSocket supported); not :5555 |

## Health / meta

| Method | Path | Auth |
|--------|------|------|
| GET | `/live` | none |
| GET | `/ready` | none |
| GET | `/api/v1/self-check` | none |
| GET | `/api/v1/version` | none | Query `lang=en\|zh_CN` |
