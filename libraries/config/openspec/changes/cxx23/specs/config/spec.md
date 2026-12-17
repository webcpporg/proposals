## MODIFIED Requirements

### Requirement: Library: Macros only, header-only, no namespace
The library SHALL be header-only and macros only, as Boost.Config is: it MUST declare no namespace, no type and no function, it needs Boost's headers and nothing to build or link, and its macros are the collection's own, `WEBCPP_*` (never `WEBCPP_CONFIG_*`), where every other library's are `WEBCPP_<LIBRARY>_*`. Its include guards are `WEBCPP_CONFIG_HPP` for `<webcpp/config.hpp>` and `WEBCPP_VERSION_HPP` for `<webcpp/version.hpp>`. It is webcpp's own and ports nothing. Its sources are C++23-compatible and carry the Boost Software License, Version 1.0 notice "Copyright (c) 2026 WebCpp.org".

#### Scenario: A header declares no name but macros
- **WHEN** `<webcpp/config.hpp>` and `<webcpp/version.hpp>` are read
- **THEN** they contain only preprocessor directives and comments, with no `namespace`, `struct`, `class`, `enum`, `using`, variable or function

#### Scenario: A program that includes only config links nothing
- **WHEN** a program includes `<webcpp/config.hpp>` and is built with only `/webcpp/config//config`
- **THEN** it compiles and links without any library of config's own, since config builds nothing

### Requirement: Library: Library metadata
`meta/libraries.json` SHALL describe the library with `"key": "config"`, `"name": "config"`, `"authors": ["R"]`, the description "webcpp's configuration, which every webcpp library includes first: the target a program is built for, whether webcpp has exceptions, and webcpp's version.", `"category": ["Miscellaneous"]`, `"maintainers": ["R <github.overboard312@passmail.net>"]`, `"cxxstd": "23"` and `"port-of": null`.

#### Scenario: The metadata is its own
- **WHEN** `meta/libraries.json` is read
- **THEN** `key` is `config`, `cxxstd` is `"23"` and `port-of` is `null`, since config is not a port
