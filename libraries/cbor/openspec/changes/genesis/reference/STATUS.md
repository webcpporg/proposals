# CBOR reference implementation status

Updated 2026-12-06. The owner approved spec.md and authorized complete implementation. The formal OpenSpec change remains draft while reference work is in progress.

## Progress

| Task | State | Evidence |
| --- | --- | --- |
| 1. Library foundation and owned diagnostics | Complete | 36ea893; native B2, five headers alone, exceptions on/off |
| 2. Wire headers, numeric representations and UTF-8 | Complete | 95d0dfc; native B2, eight headers alone, exceptions on/off, all 65536 binary16 payloads |
| 3. Bounded structural scanner and lazy item entry | Complete | dd98641; native B2, eleven headers alone, exceptions on/off |
| 4. Error-aware container and string iteration | Complete | 9642d59; native B2, fifteen headers alone, exceptions on/off |
| 5. Checked indexes and standard algorithms | Complete | a020a9a; native B2, sixteen headers alone, exceptions on/off and range concepts |
| 6. Incremental event parser and cursor | Complete | 8bb3798; native B2, twenty-one headers alone, exceptions on/off, parser ASan/UBSan |
| 7. Span/counting sinks and streaming encoder | Complete | 8c4b526; native B2, twenty-three headers alone, exceptions on/off, ASan/UBSan |
| 8. Deterministic profiles and key workspace | Complete | 4e70200; native B2, all tests without exceptions, profiles ASan/UBSan, all binary16 patterns |
| 9. Known tags, duplicate policies and embedded CBOR | Complete | f086c9a; native B2, all tests without exceptions, semantic ASan/UBSan, physical offsets through nested fragments |
| 10. Codecs value bridge, contexts and diagnostic entry hook | Complete | a6a7ebb; bridge exceptions on/off and ASan/UBSan; B2 plus ten codecs regression targets in both exception modes; pinned dependency patch |
| 11. Strict Boost.JSON adapter | Complete | 0431ec8; exceptions on/off, ASan/UBSan and native B2 |
| 12. Exact document adapter and explicit dates | Complete | b839fed; native B2, exceptions on/off, ASan/UBSan and exact mapping regressions |
| 13. Pinned corpus, robustness and cross-target acceptance | Complete | 338 pinned fixtures; 16 tests on Clang/GCC, Emscripten and WASI 2/3 with exceptions on/off; ASan/UBSan and 50000 fuzz runs |
| 14. Examples, documentation, lint and final review | In progress | Documentation, examples and final quality gates |

## Baseline

The isolated proposal checkout starts at 21fc1015121ea520ab57eedbfcf863c0fddc0874. All 18 repository proposal-tool tests passed before adding this change. Their deliberate malformed-fixture messages are expected test output.

## How to resume

Read spec.md, plan.md, the task checklist and this plan's local execution ledger. Resume the first uncompleted task. Production source belongs in source/. Dependency changes belong in patches/ with exact base commits. The table above records measured implementation and platform evidence; unmeasured platforms are not claimed.
