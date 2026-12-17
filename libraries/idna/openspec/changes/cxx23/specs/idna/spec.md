## MODIFIED Requirements

### Requirement: Library: Header-only library in its namespace
The library SHALL be header-only C++23, in namespace `webcpp::idna`, with Punycode's functions in the nested namespace `webcpp::idna::punycode`, internals in `webcpp::idna::detail` (and its nested namespaces `detail::punycode`, `detail::utf8`, `detail::nfc`, `detail::context`, `detail::bidi` and `detail::tables`), public headers under `<webcpp/idna/...>` (one per responsibility), macros prefixed `WEBCPP_IDNA_` and include guards `WEBCPP_IDNA_<PATH>_HPP` (`WEBCPP_IDNA_HPP`, `WEBCPP_IDNA_CONFIG_HPP`, `WEBCPP_IDNA_DETAIL_PROCESS_HPP`). It ports nothing: `meta/libraries.json` has `"port-of": null`, and idna has no oracle, no twins and no "Differences" appendix; its conformance is Unicode's own test files.

#### Scenario: A program uses the library without building it
- **WHEN** a b2 program names `/webcpp/idna//idna` and includes `<webcpp/idna.hpp>`
- **THEN** it compiles and links without any library of idna's own being built, since every header is self-contained and the tables are `constexpr` data

#### Scenario: The library is not a port
- **WHEN** `meta/libraries.json` is read
- **THEN** it has `"key": "idna"`, `"name": "idna"`, `"cxxstd": "23"` and `"port-of": null`

### Requirement: Library: Repository files of a webcpp library
The repository SHALL hold `build.jam`, `meta/libraries.json` (key `idna`, name `idna`, `authors` `["R"]`, `maintainers` `["R <github.overboard312@passmail.net>"]`, `cxxstd` `"23"`, `"port-of": null`, category `["String"]`, and the description "IDNA2008 and UTS 46 for C++23: Punycode, ToASCII and ToUnicode, and label validity, over generated Unicode 17.0 tables."), `meta/include-boundaries.json`, `README.md`, `AGENTS.md` (only what is specific to idna, the superproject's rules applying), `LICENSE_1_0.txt`, `doc/` (the page, its sections, `mrdocs.yml`, `counts.py` and `Jamfile`), `tools/` (`generate_tables.py` and `unicode.json`), `test/`, `example/`, `.gitignore` (`doc/html/`), `.gitattributes` (`* text=auto eol=lf`, `*.bat text eol=crlf`) and `.github/workflows/ci.yml`, which calls the superproject's reusable workflow `webcpporg/webcpp/.github/workflows/library.yml@main` with `library: idna` on push to `main`, pull requests and manual dispatch, with `contents: read` permission and a concurrency group that never cancels a run on `main`.

#### Scenario: The CI is the superproject's
- **WHEN** `.github/workflows/ci.yml` is read
- **THEN** its one job `ci` uses `webcpporg/webcpp/.github/workflows/library.yml@main` with `library: idna`

#### Scenario: A newer pull request replaces an older run
- **WHEN** a second push reaches a pull request while its first run is going
- **THEN** the first run is cancelled (`cancel-in-progress` is true unless the ref is `refs/heads/main`)

### Requirement: Docs: README
`README.md` SHALL describe idna as a header-only library of internationalized domain names for C++23 over Unicode 17.0.0 tables, its default profile (UTS 46's mapping followed by IDNA2008's validity, the strict profile JSON Schema's `idn-hostname` asks for), the guarantees in one paragraph (errors as values, no allocation in the span forms, pmr for the string forms), the requirements (Boost's headers and webcpp's configuration, config, nothing to build or link), the quick start program with its output (included from `example/idna_quick_start.cpp` and `.expected`), how to build and test (`b2 libs/idna/test libs/idna/example`, and the toolsets `clang-wasip2`, `clang-wasip3` and `emscripten`), where the documentation is, the Unicode data notice and the licence.

#### Scenario: The README's output
- **WHEN** the README's quick start is run
- **THEN** it prints the three lines of `idna_quick_start.expected`
