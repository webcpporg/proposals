# Editable CBOR reference

The owner accepted the design and reference on 2026-12-17. The local results below describe the submitted snapshot. The library and superproject track the integration separately.

## Integration

The [acceptance](https://github.com/webcpporg/proposals/pull/53) precedes [the browser provisioning change](https://github.com/webcpporg/webcpp/pull/82) and [the library implementation](https://github.com/webcpporg/cbor/pull/2). The first library revision after the snapshot names the intermediate values in the parser and tests to satisfy the project's lint rules. The native and browser measurements were regenerated and the four browser tests passed locally again.

## Reconstruct the change

- Apply the [source overlay](source/) to a clean `webcpporg/cbor` checkout at `27d776f3feda37c39a99d304a4017e864762e1b4`. It contains the 70 new or modified files, with no deletions. Its tree matches local commit `e8a9c5df60924f411ccfdd0a02618ac20b3457cd`.
- On `webcpporg/webcpp` at `fe6c56028143a4901e2781f652287047a20e6b9e` apply [the CI changes](superproject.patch) with `git apply --unidiff-zero` and point `libs/cbor` at the library change. The patch and gitlink reproduce local commit `6fd0a1bf3d720706931020b8160b586993634600`. Use the actual merged CBOR commit for public integration.
- Both tree comparisons were verified in temporary Git indexes. The implementation owns its wire format. No comparison library is linked into WebCPP.

See the [interface review](spec.md), [plan](plan.md), [allocation and migration decisions](../design.md), [user guide](source/doc/editable.adoc) and [Boost.JSON integration](source/doc/boost-json.adoc).

## Validation

The WebCPP report tool accepted the eight ordinary B2 configurations plus the Emscripten browser lane. It reported 694 passing cells across 91 rows. The 125 inapplicable cells are outside the respective target or lane. The rows comprise 58 compile checks, 22 test programs, 7 checked examples and 4 browser drives. The same case can run under several configurations.

| Environment | Evidence |
| --- | --- |
| Native Apple Clang 21, macOS arm64 | 58 compile checks, 22 programs and 7 examples per configuration. The Boost.Interprocess program explicitly requires exceptions in both invocations. |
| WASI Preview 2 and Preview 3 | 58 compile checks, 21 programs and 7 examples per configuration with wasi-sdk 34 and Wasmtime. |
| Emscripten 6.0.11 | 58 compile checks, 21 programs and 7 examples per configuration under Node. |
| Chrome for Testing 156.0.8078.4 and Firefox 148.0.2 | All four exception-on/off drives passed the 338-fixture acceptance program and additional DOM checks. The WebAssembly digest agrees between engines in each exception mode. Firefox ran in the pinned Linux image, Chrome on macOS. |
| Native sanitizers | Value, conversion, DOM wire, interprocess and Windows macro tests passed under ASan and UBSan. The expanded DOM LibFuzzer target completed 50,000 executions with seed 1511506096. |
| Superproject | All 48 matrix tests passed in six shards. Emscripten used Python 3.14. The affected Python files passed Pyright. |
| Documentation | The generated API reference and HTML passed the source and rendered checks. Chromium layout checks at 390, 768 and 1440 pixels detected no page overflow or unresolved internal anchors. |

The [native comparison](source/doc/benchmarks.adoc) gives 68 paired time and allocation measurements with [raw samples](source/tools/benchmark/samples.json). The [browser comparison](source/doc/browser.adoc) uses cborg and cbor-x with [per-engine reports](source/research/browser/). Both result tables reproduced byte for byte from the recorded inputs. Native requested-byte peaks, Wasm allocator occupancy and Chrome retained heap are different measurements. Firefox supplies no corresponding JavaScript heap sample.

## Scope

CBOR syntax, typed structure and exact numeric conversions are covered. Key trust decisions and protocol validation belong to applications. The relocation test moves a shared-memory image between buffers under one process and ABI. No cross-ABI portability, Windows runtime execution or performance threshold is claimed.
