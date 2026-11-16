# ECS — Edge cases

| ID | Scenario | Notes |
|----|----------|-------|
| ECS-01 | Soft-deleted contact | Excluded from list; detail 404 |
| ECS-02 | Port base override `-p` | Vite/env/i-local must stay coherent |
| ECS-03 | Backup during migrate | Prefer migrate then backup |
| ECS-04 | Restart under `tsx watch` | Process exit; watcher respawns |
| ECS-05 | Schema-only peer modules | Contact ids remain opaque cuid2 |
