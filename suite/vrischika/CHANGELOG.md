# Vrischika SOP changelog

Process pack version: see [`VERSION`](./VERSION) (`major.minor.patch`).

## 1.1.0 — 2026-12-09

- Bootstrap shell step uses required `precheck()` / `main()` + `sop_shell_entry`
  (`precheck` fails when `VRISCHIKA_TEMPLATE` is unset → initial exclude).

## 1.0.0 — 2026-11-09

- Initial suite packaging under `suite/vrischika/` (`default/` + `zh_CN/`).
- Adopt `VERSION` as `major.minor.patch` and this changelog for process history.
