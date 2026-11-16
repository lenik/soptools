# NTC — Negative / anti cases

| ID | Case | Expect |
|----|------|--------|
| NTC-01 | GET `/api/v1/contacts/missing` | 404 `{ error: { code: NOT_FOUND } }` |
| NTC-02 | POST `/api/v1/upload` without body | 400 BAD_REQUEST |
| NTC-03 | Admin restore with empty file | 400 |
| NTC-04 | Admin reset without confirm flag | 400 |
| NTC-05 | Live self-check with DB down | `db.ping` fail; `ok=false` |
