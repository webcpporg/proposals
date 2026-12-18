## MODIFIED Requirements

### Requirement: Site: Two ways into the repository
The site's `README.md` SHALL have a section for each of two readers and neither MUST send its reader through the other's tools. For JavaScript developers: Path 1, the examples and pages with npm alone (`OPENUI_TELEMETRY_DISABLED=1 npm ci`, `npm run dev`, `npm test`, `npm run typecheck`; `npm run dev` builds the pages with the fixture catalogue, serves them at http://127.0.0.1:8765/ and rebuilds on a change under `pages/`, `src/` or `assets/`, using the examples' wasm built in the superproject's `bin/site/` when present and otherwise the wasm the published preview serves, downloaded once into `build/dev/` and checked against the preview's `precache.json`); Path 2, the whole project, step by step for someone who has never built C++ (B2 5.6.2, Boost 1.93.0, node 26.7.0 and Python; Emscripten 6.0.11 from emsdk; MrDocs 2026.9.29; `~/user-config.jam` lines; `git clone --recursive https://github.com/webcpporg/webcpp` and `b2 site-serve`). For C++ developers: b2 alone (`b2 site`, `b2 site -sWEBCPP_SITE=release -sWEBCPP_SITE_VERSION=<version>`, `b2 site-serve`, `b2 /webcpp/site//test`), where the site's C++ will live (`app/`, `include/webcpp_site/`, `examples/`), and the prerequisites, node among them as one more tool b2 runs; npm's commands, `package.json` and the bundler are never named in this section. `test/readme_test.mjs` MUST keep this true: every npm command the README shows is an npm command or a script of `package.json`, every b2 command names a target the build declares, the C++ section names no npm, `package.json` or bundler, the JavaScript section has both paths, `dev` takes the examples' wasm from `bin/site` without the network when the superproject built it, otherwise downloads the preview's once checked against its `precache.json`, and refuses a downloaded wasm whose hash is not the one `precache.json` lists.

#### Scenario: A README command that is no script
- **WHEN** the README shows `npm run frobnicate`
- **THEN** `readme_test` fails

#### Scenario: A tampered wasm
- **WHEN** `dev` downloads a wasm whose SHA-256 differs from the preview's `precache.json`
- **THEN** it refuses it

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
