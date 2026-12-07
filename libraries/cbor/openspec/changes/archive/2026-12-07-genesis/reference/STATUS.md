# CBOR reference implementation status

Reference completed 2026-12-06. All 14 implementation tasks are complete and committed, including the final review corrections in 8333a2d. The owner approved the design and reference implementation and requested formal submission and acceptance. That acceptance is recorded in [pull request #45](https://github.com/webcpporg/proposals/pull/45). Production integration is tracked below.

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

Start at source/README.md to build or inspect the completed reference. Continue production work in [webcpporg/cbor](https://github.com/webcpporg/cbor); source/ and patches/ preserve the accepted reference and its exact dependency bases. VALIDATION.md records the reference's measured platform results and reproduction commands. REVIEW.md and DECISIONS.md preserve its final review findings, corrections, decisions and remaining limitations.

The submission branch was cbor/reference. The proposal baseline was integrated from c92a2a5 without changing the CBOR source tree. No reference implementation task remains open. VALIDATION.md preserves the reference's original measurement scope, including the Windows runtime and visual documentation checks that were then unmeasured; production CI and the published-site checks below now cover those integration gates. Acceptance itself did not create or release the separate library repository.

The submission's Check and Agent skills workflows passed on d0f1657. Pull request #45 records the checks on the accepted revision and its integration state. The implementation criteria in CONTRIBUTING.md were met on 2026-12-07. The genesis is archived under changes/archive/2026-12-07-genesis, and all 32 approved requirements and scenarios are consolidated unchanged in the library's main specification. The accepted source tree and dependency patches remain preserved here.

## Production integration, 2026-12-07

- The library is integrated through [cbor #1](https://github.com/webcpporg/cbor/pull/1). The tested commit [e9fca29](https://github.com/webcpporg/cbor/tree/e9fca293e955db5f9d83d2619225cae2c5b33992) is an ancestor of main merge [27d776f](https://github.com/webcpporg/cbor/commit/27d776f3feda37c39a99d304a4017e864762e1b4), with the same tree. Both [PR CI](https://github.com/webcpporg/cbor/actions/runs/47776436701) and [main CI](https://github.com/webcpporg/cbor/actions/runs/47789454102) passed all ten platforms, documentation, Report and lint: 26 successful jobs and two conditional skips each.
- The codecs operation-boundary prerequisite is merged in [codecs #8](https://github.com/webcpporg/codecs/pull/8), with [main CI passing](https://github.com/webcpporg/codecs/actions/runs/47756443127). [Superproject #72](https://github.com/webcpporg/webcpp/pull/72) records it after the complete platform, lint, documentation and site CI passed.
- [Superproject #73](https://github.com/webcpporg/webcpp/pull/73) is merged as [6254678](https://github.com/webcpporg/webcpp/commit/6254678126d68049e013f140a00bebd31681e61c), registering CBOR, its design rules, documentation, and regressions for the public corpus and sanitizer commands. The merge tree is identical to tested head 236d09557c4754c6ad5de8884a189e297910d425. [Final PR CI](https://github.com/webcpporg/webcpp/actions/runs/47805026752) passed all ten platforms, every own lane, lint, tool regressions, documentation, Report and the complete site build: 189 successful jobs and three conditional skips. [Superproject main CI](https://github.com/webcpporg/webcpp/actions/runs/47827299084) passed 191 jobs with one conditional skip, including all ten platforms, all 153 own lanes, all twelve lint shards, all eight tool-test shards, documentation, Report, Site, Publish and Pages. Agent skills passed on both the PR and main.
- The complete integration CI exposed an unrelated Poly1305 WASIp2 measurement defect. Its isolated correction in [crypto #32](https://github.com/webcpporg/crypto/pull/32) is merged with both [PR CI](https://github.com/webcpporg/crypto/actions/runs/47804992107) and [main CI](https://github.com/webcpporg/crypto/actions/runs/47815905937) passing all 37 active jobs. It prepares inputs before timing, preserving the backend, sample count, statistical threshold and judge. The superproject pins the tested commit 922240dc6c94a7bf3a62418b0bebdaa3856b549f, an ancestor of crypto main with the same tree.
- The [predeclared paired diagnostic run](https://github.com/webcpporg/webcpp/actions/runs/47799095264) retained all 32 host-selection records and compared both implementations on five AMD EPYC 7763 hosts. One pair reproduced the original judge failure and candidate pass on the same host; four pairs were inconclusive because the original passed. All five candidates and their negative controls passed, and both positive-control seeds detected the planted timing difference on all five hosts. The final crypto commit changes only a build-file comment relative to this measured candidate.
- The development site was published through the existing main workflow. Website commit [87762a5](https://github.com/webcpporg/webcpporg.github.io/commit/87762a58ac10a56d964a00d54fc2b42cc31b80dc) identifies superproject 6254678, and its separate [Pages deployment](https://github.com/webcpporg/webcpporg.github.io/actions/runs/47855824559) passed. The public [catalogue](https://webcpporg.github.io/libraries/) includes CBOR, and the [guide and API reference](https://webcpporg.github.io/libs/cbor/) return HTTP 200 and identify that source commit. All 3141 same-page fragment links resolve to existing anchors. Browser checks passed catalogue-to-guide navigation, reference and DOM-mapping navigation, desktop and 390-CSS-pixel layouts without horizontal overflow, and empty error/warning console logs. Ten linked public pages returned HTTP 200.
- Metadata records implemented for 0.1.0, the version named by the superproject's pinned config header. This is the version in preparation; no release tag has been created.

Integration corrections preserve the approved API: they document configuration macros, register configuration checks, make the public corpus generator work on Python 3.9, and ensure sanitizer findings fail the verification commands. The first library main CI exposed MSVC compilation failures in sequence iteration and allocation instrumentation; cbor #1 corrected the constexpr branch and paired aligned allocation/deallocation, with regression checks. The 338 imported fixtures and their licenses remain unchanged. Local validation passed the ordinary tests and examples on native Clang/GCC, Emscripten and WASI Preview 2/3, all 18 runtime executables under ASan/UBSan, four fresh 50000-execution fuzz runs, corpus regeneration, lint, documentation and the complete development-site build. The library and superproject main CI and the public development-site verification are complete.
