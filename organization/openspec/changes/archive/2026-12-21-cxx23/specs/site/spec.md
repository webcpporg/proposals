## MODIFIED Requirements

### Requirement: Site: The C++ door
The page `cpp/` ("C++ for WebAssembly: Emscripten, WASI and wasmtime") SHALL teach getting started (install Boost, b2 and a C++23 compiler at the versions the README gives; `git clone --recursive https://github.com/webcpporg/webcpp`, `cd webcpp`, `b2 test`; a b2 project uses a library through `/webcpp/<name>//<name>`, CMake or a plain compiler uses the headers `b2 install --prefix=<dir>` copies), the three ways of building (native with `b2 test example`; WASI with `b2 toolset=clang-wasip2 testing.launcher=wasmtime test example` and wasip3; Emscripten with `b2 toolset=emscripten libs/<name>/test libs/<name>/example`; `b2 declared-targets -d0`), link the README's WebAssembly section and the documentation's index (`docs/`), and list every library of the catalogue with its page (`LibraryList`), never typing a library's name.

#### Scenario: The C++ door links every library
- **WHEN** the page renders with the catalogue
- **THEN** it links `../docs/` and `../libs/<key>/` for every library

### Requirement: Site: The queries the site answers
`seo/queries.json` SHALL list the searches the site answers, each `{"query": ..., "page": ...}` with a page of `pages/`, including "C++ for the web", "C++ in the browser" and "WebAssembly containers C++" (the home), "C++ WebAssembly libraries", "header-only C++23 libraries", "Emscripten C++ library", "C++ state machine XState" and "C++ Pratt parser" (`libraries/`), "WASI C++" and "C++ wasmtime" (`cpp/`), "C++ WebRTC", "C++ peer to peer browser", "use C++ from JavaScript" and "call JavaScript from C++" (`javascript/`), "llms.txt C++ libraries" (`ai/`) and "C++ examples in the browser" (`examples/`). A test MUST check that each query's words (less a, an, the, and, or, of, for, to, in, on, from, with, by) appear in its page's title, `<h1>` or description. Each library adds the queries of its field.

#### Scenario: A query the page never says
- **WHEN** a query's page has none of its words in the title, `<h1>` and description
- **THEN** `seo_test` fails naming the query and the word
