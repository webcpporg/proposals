# Tasks

## 1. The build and the lanes (superproject)

- [x] 1.1 The Jamroot sets `<cxxstd>23` and, for MSVC at that standard, `/std:c++23`; the GCC 15 probe compiles as C++23
- [x] 1.2 `tools/ci/matrix.py` drops the lane `msvc-14.3` and its OpenSSL profile, and `tools/ci/matrix_test.py` pins the remaining lanes
- [x] 1.3 `tools/test/webcpp_jam_test.py` checks that every program sees C++23 on every target
- [x] 1.4 `tools/webcpp-botan.jam` compiles Botan's sources as C++20, and `tools/test/third_party_test.py` pins it
- [x] 1.5 The tools' helper programs and fixtures compile as C++23 and name build directories `cxxstd-23-iso`; the report's samples are recorded again
- [x] 1.6 `.clang-format` formats for C++23
- [x] 1.7 `.clang-tidy` turns `modernize-use-std-print` off with its measured reason

## 2. The libraries and the site

- [x] 2.1 Each library's `meta/libraries.json` says `"cxxstd": "23"`, and its README and pages say C++23
- [x] 2.2 pratt's and document's examples rename the helper that `std::print` collides with
- [x] 2.3 Asio drops its own lane `openssl-upstream-msvc-14.3`
- [x] 2.4 hash's and crypto's generated `llms.txt` are written again by their generators
- [x] 2.5 The site's pages, queries and tests say C++23

- [x] 2.6 Each library meets the four C++23 checks of clang-tidy, generated files through their generators
- [x] 2.7 asio's `run_family_test.cpp` posts a functor of its own in place of `std::bind_front`

## 3. The rules

- [x] 3.1 `CODING-GUIDELINES.md` chapter 4 states C++23 and what of it every lane has; chapter 14 states the lanes
- [x] 3.2 `AGENTS.md`, `README.md` and `CONTRIBUTING.md` state C++23 and the lanes

## 4. Verification

- [x] 4.1 Every library's tests and examples natively (Apple Clang, GCC 15 and GCC 14 on macOS), on wasip2, wasip3 and Emscripten
- [x] 4.1b MSVC 14.5 on every library (run here: crypto and hash on the final tree, eight small libraries before the last commits; every library in the CI of webcpporg/webcpp#84)
- [x] 4.2 The Linux lanes: GCC 14, Clang 18 and Clang 22 (the CI of webcpporg/webcpp#84)
- [x] 4.3 The lint, `b2 doc` and every `tools/**/*_test.py`
- [x] 4.4 The CI green on the superproject and on each library (webcpporg/webcpp#84, then every main on 2026-12-21)
- [x] 4.5 The Apple Clang lane on `macos-26`, Apple Clang 21 (design D9)

## 5. The specifications

- [x] 5.1 Write the proposal, the design, these tasks and the nine modified requirements
- [x] 5.2 Validate with `openspec validate --all --strict --no-interactive`, `tools/proposals.py readme`, `tools/proposals.py check` and `tools/proposals_test.py`
- [x] 5.3 A change in each root whose specification says C++20 in its own requirements: config, document, idna, lexical, pratt, trystero, wasi, xactor and xstate
