# worldman / simple

Short-prompt English variant of WorldMan. Same step ids, parents, and
`Require-*` gates as `default/`; checklist-sized bodies.

```bash
sopwin -lsimple -C /path/to/project
# or
sopwin --variant simple -C /path/to/project
```

Full prose: omit `-l` (locale auto) or use `-ldefault` / `-lzh_CN`.
Shared shell `004` comes from `../common/`. `webdesign/` is a sibling
(`${suitedir}/webdesign`). Theming: `vibe-themes` +
`vibe-themes-react`/`vue` in `011`.
