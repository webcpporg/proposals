## MODIFIED Requirements

### Requirement: Library: Header-only library in its namespace
The library SHALL be header-only C++23, in namespace `webcpp::wasi::http` (the response, the main and the handler's public names), with what is not public in `webcpp::wasi::http::detail`, public headers under `<webcpp/wasi/...>` (one per responsibility) and `<webcpp/wasi.hpp>`, macros prefixed `WEBCPP_WASI_` (`WEBCPP_WASI_HTTP_` for the handler's) and include guards `WEBCPP_WASI_<PATH>_HPP` (`WEBCPP_WASI_HPP`, `WEBCPP_WASI_CONFIG_HPP`, `WEBCPP_WASI_HTTP_ENTRYPOINT_HPP`, `WEBCPP_WASI_HTTP_RESPONSE_HPP`). It is webcpp's own and ports nothing; it MUST NOT name a program or a library it was written for, and the lint's rule on the banned word holds that (guarantee 8 of the page). The files carry the notice "Copyright (c) 2026 WebCpp.org" and the Boost Software License 1.0 (`LICENSE_1_0.txt`).

#### Scenario: A program includes the whole library
- **WHEN** a component's source includes `<webcpp/wasi.hpp>` on wasip2 or wasip3 with the build's bindings and macro
- **THEN** it compiles, `webcpp::wasi::http::response` and the main's macros are declared, and `test/Jamfile`'s headers-alone test of that header passes

#### Scenario: The library stands alone
- **WHEN** the headers, the comments and the examples are read
- **THEN** they include only the standard library and the bindings wit-bindgen writes (the response and the configuration include only the standard library), and no header, comment or example names another webcpp library

### Requirement: Docs: The README's example is a test
The README SHALL open with `webcpp::wasi::http`'s description and a table of its four headers (`<webcpp/wasi.hpp>`, `<webcpp/wasi/http/entrypoint.hpp>`, `<webcpp/wasi/http/response.hpp>`, `<webcpp/wasi/config.hpp>`), its requirements (C++23, wasi-sdk 34, wit-bindgen 0.62.0 measured, the `wasi:http` WIT, a host such as wasmtime 47.0.3 measured), and the sections "A complete example", "Building with b2", "Your main", "The response", "What your build provides", "wasip3", "How a request flows", "Limits", "Building and testing", "Documentation" and "License". Its `main.cpp` and its answers MUST be copies of the region `main` of `example/http_hello.cpp` and of `example/http_hello.expected`, opened with `<!-- include::... -->` comments that doc-check compares; its world and its commands MUST be copies of `example/by_hand/p2/wit/world.wit` and of the region `p2` of `example/by_hand/build.sh`. A change to either changes the README in the same commit.

#### Scenario: The README drifts from the example
- **WHEN** `example/http_hello.expected` changes and the README's copy does not
- **THEN** doc-check fails

### Requirement: Project: Metadata, repository files and CI
The repository SHALL carry `meta/libraries.json` with `"key": "wasi"`, `"name": "wasi"`, `"authors": ["R"]`, the description "Header-only helpers for C++ built as WebAssembly components: the HTTP handler a component exports on wasip2 and wasip3, and the macros a program writes its main between.", `"category": ["System"]`, `"maintainers": ["R <github.overboard312@passmail.net>"]`, `"cxxstd": "23"` and `"port-of": null`; `LICENSE_1_0.txt`; `.gitattributes` (`* text=auto eol=lf`, `*.bat text eol=crlf`); `.clang-format` inheriting the superproject's (`BasedOnStyle: InheritParentConfig`) and naming the two macros of the main as a block's begin and end; and `.github/workflows/ci.yml`, which on push to `main`, on pull requests and on `workflow_dispatch` calls the superproject's reusable workflow `webcpporg/webcpp/.github/workflows/library.yml@main` with `library: wasi`, with `permissions: contents: read` and a concurrency group that never cancels a run on `main`. The `AGENTS.md` holds only what is specific to wasi and defers to the superproject's.

#### Scenario: The CI is the superproject's
- **WHEN** a commit is pushed to `main`
- **THEN** `ci.yml` builds it inside a checkout of webcpp on every lane wasi declares and on its own lanes, with the page, the lint and the test matrix
