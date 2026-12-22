## MODIFIED Requirements

### Requirement: Library: Header-only library in its namespace
The library SHALL be header-only C++23, with every name in the namespace `webcpp::xactor` (the
internals of `errors.hpp` in `webcpp::xactor::detail`), under `include/webcpp/`, and MUST need
nothing to build or link: no source file, no compiled Boost library. The code of the documentation
writes the names as `xactor::scheduler`, after `namespace xactor = webcpp::xactor;`.

#### Scenario: A program needs nothing compiled
- **WHEN** `example/xactor_quick_start.cpp` is compiled with `-std=c++20`, the include directories of xactor, of webcpp's configuration and of Boost 1.92, and no library
- **THEN** it compiles and links, and printing its output gives `delivered 7 messages` and `total 6, fuel left 94`

### Requirement: Library: Repository files of a webcpp library
The repository SHALL hold `README.md`, `AGENTS.md`, `LICENSE_1_0.txt` (Boost Software License 1.0),
`build.jam`, `meta/libraries.json`, `.gitignore` (`doc/html/`), `.gitattributes` (`* text=auto
eol=lf`, `*.bat text eol=crlf`) and `.github/workflows/ci.yml`; every header, source, test, example, Jam, AsciiDoc and workflow file begins with `Copyright (c)
2026 WebCpp.org` and the Boost licence notice (`README.md`, `AGENTS.md`, `test/CONVERSION.md` and
`meta/libraries.json` carry none).
`meta/libraries.json` MUST hold the key and name `xactor`, the authors `["R"]`, the description "A
header-only, deterministic actor system: actors that handle one message at a time, with fuel per
execution, timers and a lifecycle.", the category `["Concurrent"]`, the maintainer `R
<github.overboard312@passmail.net>`, `"cxxstd": "23"` and `"port-of": null`.

#### Scenario: The metadata
- **WHEN** `meta/libraries.json` is read
- **THEN** `key` is `xactor`, `cxxstd` is `23`, `port-of` is `null` and `category` is `["Concurrent"]`

### Requirement: Documentation: Introduction and requirements
The introduction SHALL state what an actor is, the three promises (the same input makes the same run;
every execution ends; time is the host's), and the requirements: a C++23 compiler, Boost's headers
1.92 or newer, webcpp's configuration, a definition of `boost::throw_exception` in a build without
exceptions (Boost defines it when exceptions are on), and nothing else. It MUST say that what an
actor system may add (a child's end reaching its parent, a registry of actors by name, the
inspection of what each actor does) is left to the program or to a library built on xactor.

#### Scenario: What is left out
- **WHEN** `doc/introduction.adoc` is read
- **THEN** it says that a child that must tell its parent that it ended sends it a message, to `turn.parent()`, in the turn it ends
