# TUC — Test use cases

| ID | Title | Steps | Expect |
|----|-------|-------|--------|
| TUC-01 | List contacts | Open `/contacts` | Table renders; Alice Demo visible after seed |
| TUC-02 | Open detail | Click Alice | URL `/contacts/c_alice`; phones/emails shown |
| TUC-03 | About changelog | Open `/about` | Version from `/api/v1/version` |
| TUC-04 | Admin home | Open `/` | Redirects to `/admin`; shows name, portBase, versions |
| TUC-05 | Admin migrate | Click Run migrate | Success toast; schema applied |
| TUC-06 | Admin backup | Download backup | `.sql` file downloads |
| TUC-07 | Admin restore | Upload prior backup | Data restored |
| TUC-08 | Admin reset+seed | Reset with seed | Alice Demo present again |
| TUC-09 | Self-check | GET `/api/v1/self-check` | `ok` with `db.ping` |
