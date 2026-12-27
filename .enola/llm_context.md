# Architecture Snapshot

## Repository Map

| Module | Language | Symbols | Exported |
|--------|----------|---------|----------|
| `.` | python | 29 | 28 |
| `kernel` | c | 518 | 436 |
| `mkfs` | c | 15 | 15 |
| `user` | c | 233 | 228 |

## Extraction Quality

- Files parsed: **77** / 290 seen (0 file(s) + 1 directory tree(s) skipped by ignore globs)
- Parse errors: 0

## Architecture Pattern

_No specific architecture pattern detected._

## Entry Points

- **main**: `grade.main` (grade.py)
- **main**: `kernel.main` (kernel/main.c)
- **main**: `mkfs.main` (mkfs/mkfs.c)
- **main**: `test-xv6.main` (test-xv6.py)
- **main**: `user.main` (user/cat.c)

## Dependency Rules

- `kernel` -> `kernel`
- `mkfs` -> `kernel`
- `user` -> `kernel`
- `user` -> `user`

## Critical Modules

| Module | Fan-In | Fan-Out | Criticality |
|--------|--------|---------|-------------|
| `kernel` | 284 | 187 | high |
| `user` | 28 | 121 | high |
| `mkfs` | 0 | 4 | low |

---

*Generated at 2026-12-27T14:50:44Z in 307.43269ms. 1175 facts, 153 insights.*
