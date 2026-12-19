# Wire reference status

18 December 2026. Local draft. The [reference](source/) holds the core headers, the core tests
(`schema`, `events`, headers alone) and the cross-format conformance suite (`test/conformance`).

| Lane | Scope | Exceptions on | Exceptions off |
|---|---|---:|---:|
| Apple Clang 21.0.0, Xcode SDK 27.3, arm64 | core | 19/19 | 19/19 |
| WASIp2, wasi-sdk 34.0 (Clang 23.1.0), Wasmtime 47.0.3 | core | 19/19 | 19/19 |
| Emscripten 6.0.11, Node | core | 19/19 | 19/19 |
| Apple Clang 21.0.0 | conformance milestone (Bencode, CBOR) | 1/1 | 1/1 |

The four new formats, the remaining lanes (GCC 14 and Clang 18 on Linux for the core, WASIp3,
MSVC, Chrome, Firefox), documentation and benchmarks are pending. Counts are executions of
registrations, not scenarios.
