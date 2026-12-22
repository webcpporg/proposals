## MODIFIED Requirements

### Requirement: Library: Header-only library in its namespace
The library SHALL be header-only C++23, in namespace `webcpp::xstate`, with internals in `webcpp::xstate::detail`, public headers under `<webcpp/xstate/...>` and the two convenience headers `<webcpp/xstate.hpp>` and `<webcpp/xstate/actors.hpp>`, one header per responsibility, include guards `WEBCPP_XSTATE_<PATH>_HPP` (`WEBCPP_XSTATE_HPP`, `WEBCPP_XSTATE_ACTORS_ACTOR_SYSTEM_HPP`) and macros prefixed `WEBCPP_XSTATE_`; the one macro it defines is `WEBCPP_XSTATE_NO_EXCEPTIONS`, and the macros of its tests are prefixed `WEBCPP_TEST_` (`WEBCPP_TEST_XSTATE_FIXTURES`). Nothing of it is compiled on its own. The error category it reports is named `webcpp.xstate`, and the company and the site of the original (Stately, `stately.ai`) are named only where the text means them.

#### Scenario: A program uses the library without building it
- **WHEN** a b2 program names `/webcpp/xstate//xstate` and includes `<webcpp/xstate.hpp>`
- **THEN** it compiles and links with Boost.JSON's definitions as the only compiled part, since every header is self-contained

#### Scenario: The quick start program
- **WHEN** `example/xstate/qs_toggle.cpp` creates the toggle machine (`Inactive` and `Active`, the event `toggle` between them) and runs `initial_transition`, then `transition` twice
- **THEN** it prints `Value: "Inactive" (0 actions)`, `Value: "Active" (0 actions)` and `Value: "Inactive" (0 actions)`

### Requirement: Library: Build target and dependencies
`build.jam` SHALL declare `project /webcpp/xstate` and one alias `xstate` whose usage requirements are `<include>include`, `<library>/webcpp/xactor//xactor`, `<library>/boost//headers`, `<library>/webcpp/config//config` and `<library>/webcpp//boost_json`. The library needs a C++23 compiler, Boost 1.92 or newer (its headers, Boost.JSON and Boost.System; Boost.Asio is brought by xactor outside WASI), webcpp's configuration and, for the actor layer, webcpp::xactor. A program that uses the machine core alone depends on xactor in name only: no header of it is included. The library needs no thread and no compiled library of its own.

#### Scenario: One alias brings everything
- **WHEN** a program names `/webcpp/xstate//xstate`
- **THEN** the include paths of xstate, xactor, Boost and webcpp's configuration, and Boost.JSON's definitions compiled once per variant, reach its compile and link lines

#### Scenario: The quick start builds with a compiler alone
- **WHEN** `qs_toggle.cpp` is copied as `toggle.cpp` and built with `clang++ -std=c++20 -I libs/xstate/include -I libs/config/include toggle.cpp tools/boost_json.cpp -o toggle`
- **THEN** it builds and runs, `tools/boost_json.cpp` being the one translation unit that includes `<boost/json/src.hpp>`

### Requirement: Library: Targets
The library SHALL run natively (with any compiler that builds C++23: GCC 14 and 15, Clang 18 and 22, Apple Clang and MSVC 14.5 are the lanes of the continuous integration), on wasm32-wasip2 and on wasm32-wasip3 (the toolsets `clang-wasip2` and `clang-wasip3`, Clang of wasi-sdk, run by wasmtime), each with exceptions, as WebAssembly's exception handling. `test/Jamfile` and `example/Jamfile` MUST declare `webcpp.targets native wasip2 wasip3 ;`. The tests and the examples are built and run from the superproject's root with `b2 libs/xstate/test libs/xstate/example`, `b2 libs/xstate/test libs/xstate/example toolset=clang-wasip2 testing.launcher=wasmtime` and the same with `toolset=clang-wasip3`; b2 compares timestamps, so a result that counts is built from scratch with `b2 -a`. The two Boost.Test suites read their fixture files at run time, which a wasm program cannot without a directory its runtime opens, so they are built for the native target alone; every other test and every example runs on the three targets. On Linux, GCC and Clang build with libstdc++, so the lanes `clang-linux-18` and `clang-linux-22` run xstate with Clang on libstdc++. Emscripten is not a target of xstate's tests and examples.

#### Scenario: The same programs on WebAssembly
- **WHEN** `b2 libs/xstate/test libs/xstate/example toolset=clang-wasip2 testing.launcher=wasmtime` runs
- **THEN** every `webcpp.run` test, every `webcpp.compile` target and every example is built for wasm32-wasip2 and run by wasmtime, but `cases` and `actors_cases`

#### Scenario: Each lane records what b2 built
- **WHEN** a lane runs `b2 -a --dump-tests --out-xml=<lane>.xml toolset=<toolset> libs/xstate/test libs/xstate/example`
- **THEN** webcpp's `tools/report/report.py` merges the files of every lane into the test matrix at https://webcpporg.github.io/report/

### Requirement: Library: Metadata and licence
`meta/libraries.json` SHALL hold the key `xstate`, the name `xstate`, the authors `["R"]`, the maintainers `["R <github.overboard312@passmail.net>"]`, the description "A header-only port of XState's state machines and actors: machines read from XState's JSON config, stepped by XState's pure functions or run as actors on xactor.", the category `["State"]`, `cxxstd` `"23"` and `"port-of"` with the name `XState`, the language `TypeScript`, the version `5.33.2`, the url `https://github.com/statelyai/xstate` and the licence `MIT`. The code SHALL be under the Boost Software License 1.0 (`LICENSE_1_0.txt`) alone; `LICENSE-XSTATE.txt` is XState's MIT notice, unchanged, as XState 5.33.2 ships it, and the README names what derives from XState: the machine semantics, ported from XState's algorithms into `include/webcpp/xstate`; the test cases under `test/fixtures/`, transcribed from XState's tests; and the twins under `test/oracle/twins/` with the examples of `example/` that the page shares with XState's own documentation. That adds no licence to xstate's own code.

#### Scenario: The port is declared
- **WHEN** `meta/libraries.json` is read by the superproject's index
- **THEN** the index lists xstate with "XState 5.33.2" as what it ports, linked to its page

#### Scenario: The derived parts are named
- **WHEN** the README's section "What derives from XState" is read
- **THEN** it lists the three parts above and says that XState's licence adds none to xstate's own code
