# Tasks

One stream, one implementer, tests first (design D1 to D3, R1 to R10). The plan is
`reference/plan.md`.

## 1. The shared implementation

- [x] 1.1 base32's detail templates take an alphabet type in place of `bool Hex`; the codec and the stream codec move to `detail/formats/base32_codec.hpp`; base32's tests pass unchanged but for the detail names (D1)

## 2. The format

- [x] 2.1 `zbase32_alphabet` by masks over its 32 symbols, `formats::zbase32`, its codec and stream codec; its tests against pkarr's vectors, the document's, a plain reference, every error and the streams (D2, D3, R1 to R5, R7 to R10)
- [x] 2.2 The `noexcept`, allocation and `<windows.h>` tests, the include boundaries and `meta/libraries.json`

## 3. The own lanes

- [x] 3.1 The constant-time lane's paths for z-base-32 and two dudect cases with their A/A controls; the fuzz target `zbase32` with its corpus (R6)

## 4. The page

- [x] 4.1 z-base-32's section in the formats chapter, the example `zbase32_pkarr.cpp`, the streams' and secrecy's lists, the changelog's line, the README

## 5. The superproject and the delivery

- [x] 5.1 Every lane locally (native clang and gcc, wasip2, wasip3, Emscripten, the doc, MSVC 14.3 and 14.5 x64 debug, the constant-time and fuzz lanes, the macOS and Linux lints); the pull requests of codecs and proposals, their CI green, merged
- [x] 5.2 After webcpp#65: the superproject's gitlink, `AGENTS.md`, `CODING-GUIDELINES.md` and the release notes in one pull request on the new `main`, its CI green, merged. Done 2026-12-04: carried by webcpp#65 (codecs at `85061b2`), its one CI green, merged as `cb0bf50`; main's CI green (run 47372798914).
