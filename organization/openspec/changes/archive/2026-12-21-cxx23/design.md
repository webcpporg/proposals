## Acceptance

The owner decided this on 2026-12-16, in two statements made during the design of a library of
cryptographic data structures: that the library would be taken to C++23, and then that MSVC 14.3
may be removed from all of webcpp and the whole project moved to C++23. This document records
what the decision changes and the choices its implementation made; those choices are marked as
the implementer's. On 2026-12-21, after the first CI of webcpporg/webcpp#84, the owner decided
that the Apple Clang lane moves to a newer runner rather than the code back to C++20's forms (D9).

## Context

webcpp was header-only C++20 since its genesis. The Jamroot set `<cxxstd>20` for every target, and
the CI built on ten lanes: GCC 14 and 15, Clang 18 and 22 on libstdc++, Apple Clang, MSVC 14.3 and
14.5, Emscripten, wasip2 and wasip3.

A probe on every toolchain (`reference/STATUS.md`) showed that the C++20 standard library has no
`std::ranges::to`, no `std::from_range` and no `std::ranges::range_adaptor_closure` anywhere, and
that C++23 gives the three on all nine remaining compilers. It also showed that MSVC 14.3 does not
know `/std:c++23`.

## Goals / Non-Goals

**Goals:** every library and every program of the tree compiled as C++23; the lanes reduced to
compilers that have an option for it; the rules and the pages saying so; no library's public
interface changed.

**Non-Goals:** adopting a C++23 feature in any existing library (a later change of that library's
does it); changing which other compilers are lanes, but for the Apple Clang lane's runner (D9);
changing a third-party pin.

## Decisions

### D1. C++23 for every library, set once in the Jamroot

The Jamroot's project requirement becomes `<cxxstd>23`. No library sets a standard of its own, as
before.

- **Why:** the owner's decision. One level for the collection keeps a library that includes
  another at the same level as it.
- **Alternative rejected by the owner's second statement:** C++23 for the new library alone, the
  Jamroot staying at C++20. Every library built on it would have been C++23 anyway.

### D2. MSVC 14.3 is not a lane

`tools/ci/matrix.py` drops `msvc-14.3`, and Asio drops its own lane `openssl-upstream-msvc-14.3`.

- **Why:** the owner's decision. MSVC 14.3 (cl 19.44) refuses `/std:c++23` as an unknown option;
  it accepts `/std:c++23preview` and `/std:c++latest`.
- **Alternative not taken:** keep 14.3 with `/std:c++23preview`. The probe programs pass with it,
  but it is a preview option of a compiler one version behind the other lane.

### D3. The Jamroot gives MSVC its option (implementer's choice)

b2 5.5.3, the version the CI pins, maps `<cxxstd>` 14, 17, 20 and `latest` to an MSVC option and
nothing for 23: with `<cxxstd>23` alone cl would compile as its default, C++14. The Jamroot adds
`<toolset>msvc,<cxxstd>23:<cxxflags>"/std:c++23"`.

- **Why conditional on `<cxxstd>23`:** a third-party target built as another standard (D5) must
  not receive two `/std:` options.
- **Alternative rejected:** `<cxxstd>latest`, which b2 maps to `/std:c++latest`. It names no
  standard, and moves with each compiler.

### D4. C++23 as every lane has it (implementer's choice)

A library uses of C++23 only what the compiler and the standard library of every lane have.
`CODING-GUIDELINES.md` chapter 4 holds the list measured on 2026-12-16.

- **Why:** the nine compilers do not implement the same C++23. libc++ (Apple Clang, wasi-sdk,
  Emscripten) lacks `std::generator`, `std::move_only_function` and several views; libstdc++ 14
  (the GCC 14 and Clang 18 lanes) lacks the standard containers' `std::from_range` constructors
  and `std::flat_map`.
- **Alternative rejected:** a list of allowed features. The lanes change faster than a list is
  kept; the rule is the lanes, and the list is what was measured.

### D5. Botan's sources are compiled as C++20 (implementer's choice)

Botan 3.14.1, pinned at `01af88c`, is C++20. With libc++ its
`src/lib/pk_pad/sig_padding/emsa_pssr/pssr.cpp` does not compile as C++23: a `std::unique_ptr` of
an incomplete `Botan::HashFunction` meets the destructor C++23 made constexpr. `tools/webcpp-botan.jam`
compiles Botan's sources with `<cxxstd>20`; a consumer includes Botan's public headers as C++23.

- **Why:** webcpp never modifies a third-party library, and a pin is the owner's to move.
- **Alternative left to the owner:** a later Botan release that compiles as C++23.

### D6. Examples that named a helper `print` rename it (implementer's choice)

With `<print>` reachable through the standard headers, a call `print(text, value)` in a program
finds `std::print` by argument-dependent lookup when an argument is of a standard type. With
Apple Clang, eleven of crypto's examples, pratt's `pratt_calculator.cpp` and `pratt_double.cpp`
and document's `document_traits.cpp` failed to compile, on an ambiguous call or on `std::print`
chosen. Their helper is now `print_hex` (in all fourteen crypto examples that had one, for one
name), `print_value` and `print_result`.

- **Why a rename:** the pages show these programs. A qualified call, or a signature changed to win
  overload resolution, would teach a reader something about overload resolution and nothing about
  the library.
- Other examples keep a helper named `print`; `reference/STATUS.md` says on which lanes they were
  built.

### D7. std::print stays out; the other C++23 checks are met (implementer's choice)

clang-tidy runs `modernize-*` and `readability-*` as errors, and five of their checks apply only
since C++23: 943 distinct places in the tree, 546 of them `modernize-use-std-print`.

- **`modernize-use-std-print` is turned off.** A program of one line, at `-O2`, goes from 5.7 KB
  with `printf` to 313 KB with `std::println` on Emscripten, and from 278 KB to 3.2 MB on wasip2,
  where with exceptions asked for it does not link as wasi-sdk gives it (`__cxa_throw` is
  undefined). The tests and the examples print with `printf`, and the size tables measure them.
- **The other four are met, not turned off:** `readability-use-concise-preprocessor-directives`,
  `readability-container-contains`, `readability-redundant-lambda-parameter-list` and
  `modernize-use-ranges`. They were applied with clang-tidy's own fixes, 171 files in the eighteen
  libraries. A check is off in webcpp only with a recorded reason, and none was found for these.
- **Alternative rejected:** turning the four off until each library adopts them. The lint would
  have stayed green with nothing to say when that would happen.
- **Generated files are changed through their generators:** crypto's `doc/tables/generate.py`
  writes `#elifdef`; beast's `prepare_browser.py` writes `contains`, and its
  `normalization.patch` carries the same 64 lines, so that the generator reproduces the tree.

### D8. One asio test posts a functor of its own (implementer's choice)

`libs/asio/test/run_family_test.cpp` posted `std::bind_front(&step, ...)`. In C++23 libstdc++ 14's
`std::bind_front` returns an object whose call operator deduces `this`, and clang 23, the
compiler of wasi-sdk 34 that the lint analyses with, cannot call it (`std::forward_like` fails to
substitute). The Linux lint did not compile the file; the compilers of the lanes do (Clang 18 and
22, GCC 14 and 15 were tried on it). The test posts `bound_step`, a function pointer and its
arguments.

- **Why not a lambda:** the handler posts itself, and the test goes through a function pointer so
  that `misc-no-recursion` sees no cycle.

### D9. The Apple Clang lane runs on macos-26

`tools/ci/matrix.py` runs the lane `clang-darwin-<version>` on the `macos-26` runner, whose
default Xcode 26.6 gives Apple Clang 21, in place of `macos-15`, whose Xcode 16.4 gives Apple
Clang 17. The lane is named after the version it reads: `clang-darwin-21`.

- **Why:** the owner's decision of 2026-12-21. The first CI of webcpporg/webcpp#84 failed ten
  programs on `clang-darwin-17` alone: clang-tidy's `modernize-use-ranges` had moved twelve calls
  of `std::iota` in examples and tests of codecs, crypto, hash and secure to `std::ranges::iota`,
  which Apple Clang 17's libc++ does not have; every other lane compiled them. Apple Clang 21 has
  it, and is the compiler D4's list was measured with. GitHub begins retiring its macOS 15 images
  on 2027-08-02.
- **Alternative rejected by the owner:** `std::iota` back, each call with a
  `NOLINT(modernize-use-ranges)` exemption: a lasting exception to the C++23 lint, for a compiler
  whose runner is being retired.
- **Consequence:** on macOS a library needs Apple Clang 21 (Xcode 26.6), which chapter 4 of
  `CODING-GUIDELINES.md` states. crypto's three message tests that say what a compiler's typo
  correction offers name Apple Clang 21 beside Clang 22, whose corrections it makes.

## Risks / Trade-offs

- A program that includes webcpp is compiled as C++23 from this change on. A user on a compiler
  without C++23 stays at the last release before it.
- Windows users on Visual Studio 2022 lose their lane. `/std:c++23preview` builds the probes
  there, and nothing in the tree forbids it, but no lane proves it.
- macOS users on Xcode 16 (Apple Clang 17) lose their lane (D9). In the first CI of
  webcpporg/webcpp#84 every header and every other program compiled with it, but no lane proves
  that from now on.
- Botan is linked across two standards: its objects are C++20, and a consumer reads its headers
  as C++23. hash's Botan tests pass that way on the lanes `reference/STATUS.md` lists; no other
  proof of agreement between the two readings is claimed.
