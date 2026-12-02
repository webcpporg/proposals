## MODIFIED Requirements

### Requirement: Library: Macros only, header-only, no namespace
The library SHALL be header-only and, but for one internal header, macros only, as Boost.Config is: `<webcpp/config.hpp>` and `<webcpp/version.hpp>` MUST declare no namespace, no type and no function, and the one header that declares names, `<webcpp/detail/timing_guard.hpp>`, MUST declare them in `webcpp::detail` alone. It needs Boost's headers and nothing to build or link, and its macros are the collection's own, `WEBCPP_*` (never `WEBCPP_CONFIG_*`), where every other library's are `WEBCPP_<LIBRARY>_*`. Its include guards are `WEBCPP_CONFIG_HPP` for `<webcpp/config.hpp>`, `WEBCPP_VERSION_HPP` for `<webcpp/version.hpp>` and `WEBCPP_DETAIL_TIMING_GUARD_HPP` for `<webcpp/detail/timing_guard.hpp>`. It is webcpp's own and ports nothing. Its sources are C++20-compatible and carry the Boost Software License, Version 1.0 notice "Copyright (c) 2026 WebCpp.org".

#### Scenario: A header declares no name but macros
- **WHEN** `<webcpp/config.hpp>` and `<webcpp/version.hpp>` are read
- **THEN** they contain only preprocessor directives and comments, with no `namespace`, `struct`, `class`, `enum`, `using`, variable or function, and neither includes `<webcpp/detail/timing_guard.hpp>`

#### Scenario: A program that includes only config links nothing
- **WHEN** a program includes `<webcpp/config.hpp>` and `<webcpp/detail/timing_guard.hpp>`, constructs a `webcpp::detail::timing_guard`, and is built with only `/webcpp/config//config`
- **THEN** it compiles and links without any library of config's own on every target, since config builds nothing

### Requirement: Library: The two public headers
The library SHALL ship exactly two public headers, `include/webcpp/config.hpp` and `include/webcpp/version.hpp`, named as Boost's `<boost/config.hpp>` and `<boost/version.hpp>` are, and one internal header, `include/webcpp/detail/timing_guard.hpp`, which webcpp's libraries include and a program's interface never names. `<webcpp/version.hpp>` MUST lie outside `webcpp/config/` and compile alone as the first include of a translation unit. `<webcpp/config.hpp>` MUST include `<boost/config.hpp>` and `<webcpp/version.hpp>`, so that a program that includes it has Boost.Config's macros and webcpp's version too. `<webcpp/detail/timing_guard.hpp>` MUST include `<webcpp/config.hpp>` first.

#### Scenario: config.hpp brings Boost.Config and the version
- **WHEN** a translation unit includes only `<webcpp/config.hpp>`
- **THEN** `BOOST_CONFIG_HPP`, `WEBCPP_VERSION` and `WEBCPP_LIB_VERSION` are defined (`test/exceptions_test.cpp` stops with "`<webcpp/config.hpp>` does not include `<boost/config.hpp>`" otherwise)

#### Scenario: version.hpp compiles alone
- **WHEN** `test/version_test.cpp` includes `<webcpp/version.hpp>` first and alone
- **THEN** it compiles, since `version.hpp` needs no other header

#### Scenario: The timing guard's header compiles first
- **WHEN** a translation unit includes `<webcpp/detail/timing_guard.hpp>` first and alone
- **THEN** it compiles, and `WEBCPP_VERSION` is defined after it

### Requirement: Library: Names the macros reserve
The library SHALL reserve the macro families `WEBCPP_HAS_*`, `WEBCPP_LIB_*`, `WEBCPP_NO_*`, `WEBCPP_TARGET_*`, `WEBCPP_VERSION*` and `WEBCPP_DETAIL_*` to itself, and the namespace `webcpp::detail`, and the tests' macros are `WEBCPP_TEST_*`. Consequently no webcpp library MUST be named `target`, `has`, `no`, `lib`, `version`, `detail` or `test`, alone or followed by an underscore and more (`has_x`, in any case), since its `WEBCPP_<NAME>_*` macros would meet config's or the tests'. The documentation page says so (`doc/introduction.adoc`), and the superproject's tooling refuses such a name (`tools/doc/libraries.py`).

#### Scenario: The page names the reserved words
- **WHEN** the introduction of the page is read
- **THEN** it says that no library's name is `target`, `has`, `no`, `lib`, `version`, `detail` or `test`, alone or followed by an underscore and more

#### Scenario: A reserved library name is refused
- **WHEN** a library under `libs/` named `has_x`, `version` or `detail` is added to the superproject
- **THEN** the superproject's documentation tooling stops with "a library is not named ..." (a check of the superproject, not of config)

## ADDED Requirements

### Requirement: Timing guard: one guard for every webcpp library
`<webcpp/detail/timing_guard.hpp>` SHALL declare `webcpp::detail::timing_guard`, `webcpp::detail::cpu_has_dit()` and `webcpp::detail::dit_is_set()`, the only DIT guard of webcpp: every webcpp library that sets DIT (crypto, hash, codecs) MUST use it and hold no copy. An engaged guard (`timing_guard{}` or `timing_guard{true}`) MUST set PSTATE.DIT for its scope when the CPU has FEAT_DIT and DIT is clear, and clear it on destruction only when it set it; a guard that finds DIT set MUST leave it set; a disengaged guard (`timing_guard{false}`) MUST do nothing. The guard MUST NOT be copyable or movable, MUST NOT change another thread's DIT, and MUST NOT execute a DIT instruction on a CPU without FEAT_DIT. `cpu_has_dit()` MUST be read once per process.

#### Scenario: Guards nest across libraries
- **WHEN** a test constructs three engaged guards nested, as crypto inside hash inside codecs would, with a disengaged one between them, on a CPU with DIT and DIT clear
- **THEN** DIT is set inside every level, still set after each inner guard ends, and clear after the outermost ends

#### Scenario: A program that set DIT keeps it
- **WHEN** a thread sets DIT itself and calls a guarded function
- **THEN** DIT is set after the call

### Requirement: Timing guard: the targets it covers
The guard SHALL act, and `WEBCPP_DETAIL_TIMING_COVERED` SHALL be defined, on arm64 under Apple's systems (FEAT_DIT from `sysctlbyname("hw.optional.arm.FEAT_DIT")`), under Linux and Android (`HWCAP_DIT` of `AT_HWCAP`), and under Windows with `_M_ARM64` and not `_M_ARM64EC` (FEAT_DIT from one read of the register under structured exception handling, an illegal instruction meaning absent; the register through `_ReadStatusReg` and `_WriteStatusReg`), with an `isb` after each write. On every other target the guard MUST be an empty class that executes no instruction, and `cpu_has_dit()` and `dit_is_set()` MUST return false.

#### Scenario: Windows on ARM64
- **WHEN** `timing_guard_windows_test` runs on the Windows 11 ARM64 lane with MSVC 14.3 and 14.5, with exceptions on and off
- **THEN** `cpu_has_dit()` is true on that CPU, DIT is set inside a guard, still set after the thread sleeps inside it, and clear after it

#### Scenario: WebAssembly
- **WHEN** the guard's tests run on wasip2, wasip3 and Emscripten
- **THEN** `std::is_empty_v<webcpp::detail::timing_guard>` holds and both functions return false

### Requirement: Timing guard: one seam for the tests
A macro `WEBCPP_DETAIL_TIMING_ENTERED(where)`, defined by a test alone before its first include, SHALL be run with the guard's `std::source_location` on every engaged guard's construction, before DIT is touched, on every target; a disengaged guard MUST NOT run it. Without the macro the constructor MUST take no source location, so that no function name or path reaches a program. The libraries' coverage tests MUST tell their own guards from others by the location's `file_name()`.

#### Scenario: A nested foreign guard
- **WHEN** crypto's test, with the seam defined, calls a guarded crypto function that calls a guarded hash function
- **THEN** the seam records the crypto function's guard first and the hash function's second, and the crypto coverage test, filtering by `webcpp/crypto/`, counts one

### Requirement: Timing guard: crypto and hash migrated
webcpp::crypto and webcpp::hash SHALL construct `webcpp::detail::timing_guard` in every function their `data-independent-timing` requirements name, hash with its `engaged` argument as before, and MUST NOT hold `detail/timing.hpp`, `WEBCPP_CRYPTO_DETAIL_TIMING_*` or `WEBCPP_HASH_DETAIL_TIMING_*`; their coverage, timing and constant-time tests MUST pass unchanged in what they check.

#### Scenario: No copy remains
- **WHEN** the superproject's tree is searched after the change
- **THEN** no file defines a class named `timing_guard` but `<webcpp/detail/timing_guard.hpp>`, and crypto's and hash's coverage tests pass on every lane
