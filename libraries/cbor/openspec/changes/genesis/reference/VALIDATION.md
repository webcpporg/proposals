# CBOR reference verification

Measured on 2026-12-06. The implementation is awaiting the final independent review.
The formal OpenSpec proposal remains draft. No branch has been pushed or merged.

## Final implementation checks

| Check | Measured result |
| --- | --- |
| Native Clang 21 and GCC 15, exceptions on/off | 72 executable runs, 156 standalone-header compiles, 12 example comparisons passed |
| Emscripten 6.0.11, exceptions on/off | 36 executable runs, 78 standalone-header compiles, 6 example comparisons passed |
| WASI Preview 2 and Preview 3, exceptions on/off | 72 executable runs, 156 standalone-header compiles, 12 example comparisons passed |
| Native ASan/UBSan | All 18 executable tests passed |
| Separate exception-disabled runner | All 18 executable tests passed |
| LibFuzzer with ASan/UBSan | 50000 executions passed, seed 1511506096, max_len 4096 |
| Whole-tree lint | All rules and 215 translation units passed; compilation database contains 475 commands |
| Codecs dependency regressions | Ten selected targets passed with exceptions on/off |
| Dependency patch applicability | Both patches apply cleanly to their documented bases |
| Documentation | MrDocs, source checks and rendered HTML checks passed |
| OpenSpec 1.10.0 | Strict validation passed in all 17 roots |
| Proposal tools | 18 tool tests passed; delivery snapshot: 27 proposals, zero problems |
| Corpus regeneration | Check mode confirms all 338 generated fixtures |

The platform matrix rebuilds from scratch with B2. There are 18 test executables,
39 independently compiled headers, three executable examples and one compile-only
fuzzer entry per configuration. The ten configurations therefore account for
180 executable runs, 390 standalone-header compiles and 30 output comparisons.
These execution counts are not counts of independent imported test vectors.

## Acceptance accounting

- 81 fixtures from the CBOR WG RFC 8949 Appendix A directory.
- 135 additional fixtures from the CBOR WG RFC 8949 good/bad files.
- 122 fixtures from QCBOR's malformed-input header, with all optional fixture groups selected.
- Total: 338 imported fixtures, 166 accepted and 172 rejected by the selected defaults.
- Three structurally valid upstream depth cases intentionally exceed the default depth of 64.
- 2449 proper truncation prefixes and 2615 incremental transport split positions.
- 68 common-domain fixtures independently checked through both Boost.JSON and document.
- All 65536 binary16 payload patterns are exercised.
- 21460 deterministic mutation/random cases exercise bounded reader agreement.

See source/research/corpus-manifest.json for immutable source pins, licenses,
original bytes, expectations and deliberate policy differences.

This is not an import of every upstream test suite. The current corpus does not
import jsoncons, TinyCBOR, WebAuthn, COSE, CWT or Jade suites. The standalone
LibFuzzer run currently exercises structural validation, cursor, incremental parser
and lazy-root validation. Encoder, semantic-tag and DOM-specific fuzz breadth must
be assessed during the final review against spec.md section 21.

## Reproduction

Place source/ at libs/cbor in the pinned superproject and apply patches/ as its
README describes. Configure the same B2 toolsets and run:

```sh
b2 -a toolset=clang,gcc-15 exception-handling=on,off libs/cbor/test libs/cbor/example
b2 -a toolset=emscripten exception-handling=on,off libs/cbor/test libs/cbor/example
b2 -a toolset=clang-wasip2,clang-wasip3 testing.launcher=wasmtime exception-handling=on,off libs/cbor/test libs/cbor/example
b2 libs/cbor/doc
python3 libs/cbor/tools/import_corpus.py --check
python3 libs/cbor/tools/verify.py --webcpp . --dependencies . --sanitize all
python3 libs/cbor/tools/verify.py --webcpp . --dependencies . --no-exceptions all
```

Use the superproject's pinned formatter/analyzer for tools/lint/lint.sh.
Proposal validation uses OpenSpec 1.10.0, as pinned in the repository CI.
The installed global OpenSpec 1.16.1 adds incompatible warnings and is not the
declared validation toolchain.

## Limits of the evidence

No Windows runtime build is claimed. Windows min/max macro compatibility is
covered by a native compile/run regression. Visual browser inspection of the
generated HTML was blocked by the browser's local-file access policy; generated
documentation passed automated checks, but visual rendering was not measured.
