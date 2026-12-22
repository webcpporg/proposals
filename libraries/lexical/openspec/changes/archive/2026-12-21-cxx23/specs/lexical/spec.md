## MODIFIED Requirements

### Requirement: Library: Header-only library in its namespace
The library SHALL be header-only C++23, in namespace `webcpp::lexical`, with the rules and the two shared types in `webcpp::lexical::grammar`, internals in `webcpp::lexical::detail`, public headers under `<webcpp/lexical/...>` (one per responsibility), macros prefixed `WEBCPP_LEXICAL_` and include guards `WEBCPP_LEXICAL_<PATH>_HPP` (`WEBCPP_LEXICAL_HPP`, `WEBCPP_LEXICAL_DETAIL_UTF8_HPP`). It was named formats (`webcpp::formats`, `<webcpp/formats/...>`, `WEBCPP_FORMATS_`) until it was renamed lexical, because "formats" read as Boost.Format or `std::format`; no name of the old spelling MUST remain. Its API is version 0.1.0, still unreleased, and it ports nothing: its evidence is the RFCs it cites, its unit tests, the official JSON-Schema-Test-Suite run directly against its validators, and V8 for regular expressions.

#### Scenario: A program uses the library without building it
- **WHEN** a b2 program names `/webcpp/lexical//lexical` and includes `<webcpp/lexical.hpp>`
- **THEN** it compiles and links without any library of lexical's own being built, since every header is self-contained

#### Scenario: No name of the former library remains
- **WHEN** the headers and the documentation are searched for `webcpp::formats`, `webcpp/formats` and `WEBCPP_FORMATS_`
- **THEN** none is found

### Requirement: Library: Repository files of a webcpp library
The repository SHALL hold `build.jam`, `meta/libraries.json` (key `lexical`, name `lexical`, `cxxstd` `"23"`, `"port-of": null`, category `["Parsing", "String"]`, the description "Validators and Boost.URL grammar rules for the string formats of JSON Schema, for C++23."), `meta/include-boundaries.json`, `README.md`, `AGENTS.md` (only what is specific to lexical, the superproject's rules applying), `LICENSE_1_0.txt`, `doc/` (the page and `mrdocs.yml`), `.gitignore` (at least `doc/html/`, `node_modules` and `.node-modules/`), `.gitattributes` (`* text=auto eol=lf`, `*.bat text eol=crlf`) and `.github/workflows/ci.yml`, which calls the superproject's reusable workflow `webcpporg/webcpp/.github/workflows/library.yml@main` with `library: lexical` on push to `main`, pull requests and manual dispatch, with `contents: read` permission and a concurrency group that never cancels a run on `main`. `README.md` MUST show the format table, the quick start with its output, how to build and test, the documentation location and the Unicode data notice.

#### Scenario: The CI is the superproject's
- **WHEN** `.github/workflows/ci.yml` is read
- **THEN** its one job `ci` uses `webcpporg/webcpp/.github/workflows/library.yml@main` with `library: lexical`
