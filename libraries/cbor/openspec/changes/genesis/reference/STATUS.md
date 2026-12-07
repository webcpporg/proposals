# CBOR reference implementation status

Updated 2026-12-06. All 14 implementation tasks are complete and committed, including the final review corrections in 8333a2d. The owner approved the design and reference implementation and requested formal submission and acceptance. The OpenSpec change is accepted by that decision, recorded in [pull request #45](https://github.com/webcpporg/proposals/pull/45).

## Entry points

- [Library source and build instructions](source/README.md)
- [Core convenience header](source/include/webcpp/cbor.hpp)
- [User guide](source/doc/guide.adoc) and [examples](source/example/inspect.cpp)
- [Approved specification](spec.md) and [implementation plan](plan.md)
- [Measured verification](VALIDATION.md), [review corrections](REVIEW.md) and [decisions](DECISIONS.md)
- [Pinned acceptance corpus](source/research/corpus-manifest.json)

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
| 13. Pinned corpus, robustness and cross-target acceptance | Complete | a4458e4 and 8333a2d; 338 pinned fixtures, 2449 truncation prefixes and 7266 transport variants including rejected input |
| 14. Examples, documentation, lint and final review | Complete | 0587bfb and 8333a2d; 180 executable runs across ten configurations, 390 standalone-header compiles, 30 example comparisons, all 18 tests under ASan/UBSan, 200000 fuzz executions, 218 clean lint translation units and all four review findings corrected |

## Baseline

The isolated proposal checkout starts at 21fc1015121ea520ab57eedbfcf863c0fddc0874. All 18 repository proposal-tool tests passed before adding this change. Their deliberate malformed-fixture messages are expected test output.

## How to resume

Start at source/README.md to build or inspect the completed implementation. Production source belongs in source/; dependency changes are in patches/ with exact base commits. VALIDATION.md records the measured platform results and reproduction commands. REVIEW.md and DECISIONS.md preserve the final review findings, corrections, decisions and remaining limitations.

The submission branch is cbor/reference. The current proposal baseline was integrated from c92a2a5 without changing the CBOR source tree. No reference implementation task remains open; unmeasured Windows runtime and visual documentation checks are identified in VALIDATION.md. Publishing and accepting this proposal does not create or release the separate library repository.

The submission's Check and Agent skills workflows passed on d0f1657. Pull request #45 records the checks on the accepted revision and its integration state. The proposal remains open under changes/genesis because accepted is distinct from implemented in the library and superproject main branches; archival follows that later integration.
