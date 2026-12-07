# Tasks

Each task points to its section in `reference/plan.md`.

## 1. Tests

- [x] 1.1 The vectors and the checks: `test/support/quic_rfc9001_vectors.hpp` and
  `test/support/quic_rfc9001.hpp` (plan: Task 1)
- [x] 1.2 The three programs and their Jamfile lines, seen failing first, then passing on every
  lane (plan: Task 2)
- [x] 1.3 The capability table's evidence, regenerated (plan: Task 3)

## 2. Delivery

- [x] 2.1 Local verification: the programs on native, wasip2, wasip3, Emscripten; the macOS lint
  and the Linux lint; the MSVC lane once (plan: Task 4)
- [x] 2.2 The pull requests (crypto, proposals), their CI, the merges; the superproject's gitlink. Done 2026-12-04: crypto#24 merged through crypto#27 (`36d1279`), the gitlink in webcpp#65 (`cb0bf50`), main's CI green (run 47372798914).
  after webcpp#65 (plan: Task 5)
