## MODIFIED Requirements

### Requirement: Library: Header-only library in its namespaces
The library SHALL be header-only C++23 (`"cxxstd": "23"`), with the engine's names in namespace `webcpp::pratt`, the calculator's in `webcpp::pratt::calc`, internals in `webcpp::pratt::detail` and `webcpp::pratt::calc::detail`, public headers under `<webcpp/pratt/...>` (one per responsibility), the one macro it defines prefixed `WEBCPP_PRATT_` and include guards `WEBCPP_PRATT_<PATH>_HPP` (`WEBCPP_PRATT_HPP`, `WEBCPP_PRATT_CONFIG_HPP`, `WEBCPP_PRATT_ERRORS_HPP`, `WEBCPP_PRATT_PARSER_HPP`, `WEBCPP_PRATT_CALCULATOR_HPP`). It ports nothing: `meta/libraries.json` has `"port-of": null`, and the library has no oracle, no twins and no "Differences" appendix; its page and the Doc Comments of its headers are what a change is checked against. Every source file MUST carry the notice "Copyright (c) 2026 WebCpp.org" under the Boost Software License, Version 1.0 (`LICENSE_1_0.txt`).

#### Scenario: A program uses the engine without building anything
- **WHEN** a b2 program names `/webcpp/pratt//pratt` and includes `<webcpp/pratt.hpp>`
- **THEN** it compiles and links without any library of pratt's own being built, since every header is self-contained

#### Scenario: The metadata says the library is not a port
- **WHEN** `meta/libraries.json` is read
- **THEN** it has key and name `pratt`, authors `["R"]`, category `["Parsing"]`, `"cxxstd": "23"`, maintainers `["R <github.overboard312@passmail.net>"]`, the description "A generic Pratt parser engine for C++23, with a decimal calculator built on it." and `"port-of": null`
