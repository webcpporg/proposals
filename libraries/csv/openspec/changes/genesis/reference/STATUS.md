# csv reference status

19 December 2026. Local draft. The [reference](source/) holds the headers, the tests, the
examples with their transcripts, the guide and the benchmark.

| Lane | Tests, exceptions on | Tests, exceptions off | Examples, each mode |
|---|---:|---:|---:|
| Apple Clang 21.0.0, Xcode SDK 27.3, arm64, debug | 64/64 | 65/65 | 6/6 |
| GCC 14.2, Linux arm64 (Docker), debug | 64/64 | 65/65 | 6/6 |
| Clang 18.1.3, Linux arm64 (Docker), debug | 64/64 | 65/65 | 6/6 |
| WASIp2, wasi-sdk 34.0 (Clang 23.1.0), Wasmtime 47.0.3, debug | 64/64 | 65/65 | 6/6 |
| Emscripten 6.0.11, Node, debug | 64/64 | 65/65 | 6/6 |
| WASIp3, wasi-sdk 34.0 (Clang 23.1.0), Wasmtime 47.0.3, debug | 64/64 | 65/65 | 6/6 |

Every lane ran `b2 exception-handling=on,off variant=debug libs/csv/test libs/csv/example`
with Config, Wire, Codecs and Secure. Counts are B2 registrations (runs, compile checks,
compile-fail checks and the headers-alone checks), not scenarios; the extra registration
without exceptions is the `config_no_exceptions` check. Every lane reported zero compiler
warnings.

The library headers, the tests and the examples are clean under the superproject's clang-tidy
configuration with wasi-sdk 34's clang-tidy 23.1.0 for the host target, formatted with its
clang-format, and pass the lint rules licence, raw-rules, doc-comments, doc-code-spans,
bare-throw, octal-escapes, include-boundaries, jam-comments, fluent chains, returns `*this` and
em dash. The guide renders with Asciidoctor at failure level INFO and passes the superproject's
documentation check; the MrDocs reference was not generated locally.

Release measurements (Apple M5 Max, Apple Clang 21, `-O3`) are in
[the benchmark](source/bench/README.md).

Pending: MSVC (14.5 x64 and arm64), Chrome and Firefox lanes; the MrDocs reference;
Linux and WebAssembly timings; the owner decisions O1 to O8 of the design.
