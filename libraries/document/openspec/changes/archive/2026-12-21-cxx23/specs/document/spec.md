## MODIFIED Requirements

### Requirement: Library: Header-only library in its namespace
The library SHALL be header-only C++23, in namespace `webcpp::document`, with internals in `webcpp::document::detail`, public headers under `<webcpp/document/...>` (one per responsibility), macros prefixed `WEBCPP_DOCUMENT_` (test-only macros `WEBCPP_TEST_DOCUMENT_`) and include guards `WEBCPP_DOCUMENT_<PATH>_HPP` (`WEBCPP_DOCUMENT_HPP`, `WEBCPP_DOCUMENT_DETAIL_HEAP_HPP`). It ports nothing (`"port-of": null` in `meta/libraries.json`): its evidence is JavaScript itself, run as an oracle in Node. The examples and the page write the namespace as `namespace wd = webcpp::document;`.

#### Scenario: A program uses the library without building it
- **WHEN** a b2 program names `/webcpp/document//document` and includes `<webcpp/document.hpp>`
- **THEN** it compiles, and only the compiled parts of Boost.JSON and Boost.Charconv (which `build.jam` names) are built for it

#### Scenario: The namespace alias of the examples
- **WHEN** `example/document_quick_start.cpp` writes `namespace wd = webcpp::document;` and calls `wd::parse`
- **THEN** it names `webcpp::document::parse`

### Requirement: Repo: Files of a webcpp library
The repository SHALL hold `build.jam`, `LICENSE_1_0.txt` (the Boost Software License, Version 1.0), `README.md` (the pitch, the minimal example with its output, building and testing through the superproject, documentation, license), `AGENTS.md` (what is specific to document: webcpp's own, Node as its oracle, the core never throws, the JavaScript API, one image, the cautions and the page), `.gitattributes` (`* text=auto eol=lf`, `*.bat text eol=crlf`, `*.input -text`), `.gitignore` (`doc/html/`, `node_modules`, `.node-modules/`), `meta/libraries.json` (`"key": "document"`, `"name": "document"`, `"authors": ["R"]`, `"description": "A JSON document for C++23 that behaves as JavaScript does, in one relocatable image."`, `"category": ["Data structures", "Parsing"]`, `"maintainers": ["R <github.overboard312@passmail.net>"]`, `"cxxstd": "23"`, `"port-of": null`), `.github/workflows/ci.yml` (the superproject's reusable workflow `webcpporg/webcpp/.github/workflows/library.yml@main` with `library: document`, on push to main, pull requests and dispatch, with `contents: read` and no cancellation of a run on main), the directories `include/`, `test/`, `example/`, `doc/`, `bench/` and `js/`. Every new source file (`.hpp .cpp .mjs .py .jam .yml .adoc`, `Jamfile`, `build.jam`) opens with the licence notice, "Copyright (c) 2026 WebCpp.org" and the Boost Software License, with `//` for C++, JavaScript and AsciiDoc and `#` for Jam, Python and YAML. Commits are authored as `R`, with no trailer of any kind.

#### Scenario: The maintainer
- **WHEN** `meta/libraries.json` is read
- **THEN** its only maintainer is `R <github.overboard312@passmail.net>`, the address the superproject's AGENTS.md gives
