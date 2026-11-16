# SOP themes

WorldMan SOP ships shared themes under
`soptools/suite/worldman/themes/`. Step `000` normally copies them into
`sop/themes/`. This demo keeps a pointer rather than vendoring the full
catalog; run the suite step or:

```bash
rsync -a /home/cursor/soptools/suite/worldman/themes/ sop/themes/
```

when exercising theme selection (step `011`).
