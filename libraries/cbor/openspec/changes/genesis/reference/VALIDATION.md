# CBOR reference verification

Measured on 2026-12-06. The independent whole-branch review is complete and all
four Important findings have been corrected and verified. No review finding
remains open. This report records local reference verification; the current
submission and acceptance state is recorded in STATUS.md and the proposal metadata.

## Final implementation checks

| Check | Measured result |
| --- | --- |
| Native Clang 21 and GCC 15, exceptions on/off | 72 executable runs, 156 standalone-header compiles, 16 fuzz-target compiles and 12 example comparisons passed |
| Emscripten 6.0.11, exceptions on/off | 36 executable runs, 78 standalone-header compiles, 8 fuzz-target compiles and 6 example comparisons passed |
| WASI Preview 2 and Preview 3, exceptions on/off | 72 executable runs, 156 standalone-header compiles, 16 fuzz-target compiles and 12 example comparisons passed |
| Native ASan/UBSan | All 18 executable tests passed after the final corrections |
| LibFuzzer with ASan/UBSan | Four targets completed 50000 executions each, 200000 total, seed 1511506096, using Clang 23.1.2 |
| Whole-tree lint | All rules and 218 translation units passed; compilation database contains 481 commands |
| Codecs dependency regressions | Ten selected targets passed with exceptions on/off |
| Dependency patch applicability | Both patches apply cleanly to their documented bases |
| Documentation | MrDocs, source checks and rendered HTML checks passed after the final corrections |
| OpenSpec 1.10.0 | Strict validation passed in all 17 roots |
| Proposal tools | 18 tool tests passed; delivery check: 27 proposals, zero problems |
| Corpus regeneration | Check mode confirms all 338 generated fixtures |

The platform matrix rebuilds from scratch with B2. There are 18 test executables,
39 independently compiled headers, three executable examples and four compile-only
fuzzer entries per configuration. The ten configurations therefore account for
180 executable runs, 390 standalone-header compiles, 40 fuzz-target compiles and
30 output comparisons. These execution counts are not counts of independent
imported test vectors. The authoritative source tree and its tested build copy
were checked byte-for-byte across all 110 source-tree files.

## Acceptance accounting

- 81 fixtures from the CBOR WG RFC 8949 Appendix A directory.
- 135 additional fixtures from the CBOR WG RFC 8949 good/bad files.
- 122 fixtures from QCBOR's malformed-input header, with all optional fixture groups selected.
- Total: 338 imported fixtures, 166 accepted and 172 rejected by the selected defaults.
- Three structurally valid upstream depth cases intentionally exceed the default depth of 64.
- 2449 proper truncation prefixes.
- 6252 bipartitions, 338 bytewise deliveries and 676 multipart deliveries: 7266 transport variants.
- Every imported fixture, including rejected input, participates in all three delivery strategies.
- Transport checks compare completed semantic traces and full diagnostics, including physical offsets and paths.
- 68 common-domain fixtures independently checked through both Boost.JSON and document.
- All 65536 binary16 payload patterns are exercised.
- 21460 deterministic mutation/random cases exercise bounded reader agreement.

See [source/research/corpus-manifest.json](source/research/corpus-manifest.json) for
immutable source pins, licenses, original bytes, expectations and deliberate
policy differences.

This is not an import of every upstream test suite. The current corpus does not
import jsoncons, TinyCBOR, WebAuthn, COSE, CWT or Jade suites. No external CBOR
implementation is used as a runtime backend.

## Fuzz surfaces

| Target | Exercised behavior | Input bound |
| --- | --- | --- |
| readers | Structural validation, cursor, incremental parser and lazy-root validation | 4096 bytes |
| semantics | Known tags, definite/fragmented/nested tag 24, duplicate-key policies, deterministic profiles and physical error positions | 1024 bytes |
| encoder | 34 operation choices, bounded sinks and key workspace, container/string transitions, sticky first errors, reset and successful-output validation | 1024 operation bytes |
| dom | Boost.JSON plus default and JavaScript document mappings, strict materialization, exact numbers, date modes, diagnostics, encoding and successful conversion stability | 1024 bytes |

Each target uses explicit resource limits. The runner seeds each surface with the
338 imported fixtures plus six directed inputs and retains logs and crash inputs.
These finite fuzz runs are additional evidence, not exhaustive input coverage.

## Final review

[REVIEW.md](REVIEW.md) records each finding, its failing regression and its
correction. The changes cover date-range checks before narrowing, accounted
fragment mapping, missing fuzz surfaces and incomplete parser partition coverage.
The date finding was reproduced at the internal formatter; the public document
API already rejects the widest epochs. No second independent review was performed;
the correction pass was verified by the author through regressions, the full
suite, the platform matrix and sanitizers. No Minor findings were deferred.

## Reproduction

Place source/ at libs/cbor in the pinned superproject and apply patches/ as its
README describes. Configure the same B2 toolsets, unset CPATH, CPLUS_INCLUDE_PATH
and C_INCLUDE_PATH, then run:

```sh
b2 -a toolset=clang,gcc-15 exception-handling=on,off libs/cbor/test libs/cbor/example
b2 -a toolset=emscripten exception-handling=on,off libs/cbor/test libs/cbor/example
b2 -a toolset=clang-wasip2,clang-wasip3 testing.launcher=wasmtime exception-handling=on,off libs/cbor/test libs/cbor/example
b2 libs/cbor/doc
python3 libs/cbor/tools/import_corpus.py --check
python3 libs/cbor/tools/verify.py --webcpp . --dependencies . --sanitize all
python3 libs/cbor/tools/verify.py --webcpp . --dependencies . --no-exceptions all
python3 libs/cbor/tools/fuzz.py --webcpp . --dependencies . --boost <boost-include> --compiler <clang-with-libfuzzer> --output <fresh-fuzz-results>
```

Use a fresh fuzz output directory for a run from the recorded initial seeds.
Reusing a previous output directory adds its evolved corpus to the starting input.
Use the superproject's pinned formatter/analyzer for tools/lint/lint.sh.

Proposal validation uses OpenSpec 1.10.0, as pinned in repository CI. The installed
global OpenSpec 1.16.1 adds incompatible warnings and is not the declared
validation toolchain.

## Limits of the evidence

No Windows runtime build is claimed. Windows min/max macro compatibility is
covered by a native compile/run regression. Visual browser inspection of the
generated HTML was blocked by the browser's local-file access policy; generated
documentation passed automated checks, but visual rendering was not measured.

## Submission verification

Before submission on 2026-12-06, origin/main at c92a2a5 was integrated into the
proposal branch. Strict OpenSpec validation passed in all 20 current roots, the
18 proposal-tool tests passed, and the regenerated index and metadata check
reported 48 proposals with zero problems. The CBOR source tree is unchanged from
the verified reference at 39129ed, so the compiler, sanitizer and fuzz evidence
above applies to the submitted source. The original 17-root and 27-proposal counts
describe the earlier isolated proposal baseline, not the current repository.

The public submission at d0f1657 passed GitHub's
[Check workflow](https://github.com/webcpporg/proposals/actions/runs/47724086524)
and [Agent skills workflow](https://github.com/webcpporg/proposals/actions/runs/47724086573).
[Pull request #45](https://github.com/webcpporg/proposals/pull/45) records the latest
checks and acceptance integration state. The acceptance record changes proposal
metadata and documentation only; the verified C++ source is unchanged.
