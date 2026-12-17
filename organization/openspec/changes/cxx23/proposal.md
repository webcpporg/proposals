## Why

The owner decided on 2026-12-16 that webcpp is C++23 and that MSVC 14.3 (Visual Studio 2022)
leaves the lanes. Until then every library was header-only C++20 and the Jamroot set `<cxxstd>20`.

The decision came out of the design of a library of cryptographic data structures, whose
integration with the standard library's ranges needs `std::ranges::to`, `std::from_range` and
`std::ranges::range_adaptor_closure`. In C++20 none of the three exists on any of webcpp's
toolchains: every one reports `__cpp_lib_ranges` 202110L, below the 202202L that announces the
closure base. The owner first said that the library would be C++23, and then, told that MSVC 14.3
has no `/std:c++23` (it knows only `/std:c++23preview` and `/std:c++latest`), decided to remove
that compiler from all of webcpp and to move the whole project to C++23.

## What Changes

- **The language.** The Jamroot sets `<cxxstd>23`, and gives MSVC the option `/std:c++23` itself,
  because b2 5.5.3's msvc toolset maps `<cxxstd>` 14, 17, 20 and `latest` alone to an option.
  Each library's `meta/libraries.json` says `"cxxstd": "23"`.
- **C++23 as every lane has it.** A library uses of C++23 only what the compiler and the standard
  library of every lane have. `CODING-GUIDELINES.md` chapter 4 lists what was measured missing on
  2026-12-16 (`reference/STATUS.md` here).
- **The lanes.** `msvc-14.3` is removed, and with it Asio's own lane
  `openssl-upstream-msvc-14.3`. The native lanes are GCC 14 and 15, Clang 18 and 22 on libstdc++,
  Apple Clang and MSVC 14.5.
- **Third-party sources keep their own standard where they need it.** Botan 3.14.1's sources do
  not all compile as C++23, so b2 compiles them as C++20; a consumer includes Botan's public
  headers as C++23.
- **What had to change in the libraries.** Examples named a helper `print`, which C++23's
  `std::print` now competes with: fourteen of crypto's, pratt's `pratt_calculator.cpp` and
  `pratt_double.cpp`, and document's `document_traits.cpp` rename it. No public interface and
  no behaviour of any library changes.
- **The lint as C++23.** Five of clang-tidy's checks apply only since C++23.
  `modernize-use-std-print` is turned off, for what `<print>` costs a WebAssembly program. The
  other four stay on, and the libraries meet them: `#elifdef`, `contains` on strings, lambdas
  without an empty parameter list and the ranges algorithms, in 171 files of the eighteen
  libraries, headers among them.
- **The site** says C++23 on its pages and in the search it answers
  ("header-only C++23 libraries").

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `organization`: the requirements "Superproject: The collection and its model", "Superproject:
  Prerequisites and pinned versions", "Build: One Jamroot, no library Jamroot", "Library:
  meta/libraries.json", "Library: The language and what a library builds on", "Tests: Lanes" and
  "CI: The lanes" are modified.
- `site`: the requirements "Site: The C++ door" and "Site: The queries the site answers" are
  modified.

## Impact

- **Kind:** the organization (the superproject's build, its lanes, its rules and its site).
- **Implementation:** the superproject, each library that changes and the site, on branches named
  `cxx23`; see `reference/STATUS.md` for what was built and run.
- **Status:** accepted by the owner's decision of 2026-12-16.
- **Other proposals:** the specifications of config, document, idna, lexical, pratt, trystero,
  wasi, xactor and xstate say "C++20" in requirements of their own, and xstate's names the
  `msvc-14.3` lane; from this decision they read C++23 and no such lane, and each is corrected by
  a change in its own root. Each root's `config.yaml` says C++23 with this change. The draft of
  binary_schema asks, as its open question O1, whether the superproject adopts C++23: it does.
