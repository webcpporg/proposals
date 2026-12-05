# Tasks

Implemented after crypto's `formats` change (merged) and before crypto's `hpke`, with crypto's
change `one-verb` (`libraries/crypto/openspec/changes/one-verb/`) in the same stream (design R13,
R16). Each task writes its tests first. The plan is `reference/plan.md`.

## 1. The contract and over

- [x] 1.1 The decode bound in the value codec contract: `max_decode_input_size` read by the core and enforced on every direct path, public and secret, every caller's buffer (`input_too_long`, owner decision 29), the bounds' order checked at compile time with its message test, `in_place_scratch_limit` shared (D1, D3, R1, R2, R4, R5)
- [x] 1.2 `over` decodes a value in place under the decode bound: the middle bound of D2, the refusal of D3 before any intermediate, `noexcept` and no heap, the wipe on every path, the cap and the fallback unchanged (D2 to D5, R3 to R9, owner decision 30)

## 2. The own lanes

- [x] 2.1 The constant-time lane's path of a secret value through `over{armor, ...}` from a run-time text, and the fuzz target `over_value` with its corpus (D6, D7, R10, R11)

## 3. One verb

- [x] 3.1 A value type's formats declared: `value_formats`, `format_list`, `direction`, `check_conversion`; the refusal of D10 in every operation that converts a value, the buffer forms included, each refusal alone; the concepts following the declaration; the typed decode's sentences for an input of the wrong kind; the message tests (D9, D10, R17 to R22, R25, owner decision 31)
- [x] 3.2 The armor's label in its type: `formats::basic_armor<Label>`, its compile-time label check, its exact bound, its stream, `armor_t` unchanged (D11, R23, R24)

## 4. The page

- [x] 4.1 Composition's intermediate and errors, writing a format's value codec and its new section on declaring a value type's formats, the armor's `basic_armor`, allocators, the examples `over_value.cpp` and `value_formats.cpp` and `pem.cpp`'s new region, the changelog's lines (D8, R14)

## 5. crypto's follow-up, the superproject and the delivery

- [x] 5.1 crypto's `one-verb`: `crypto::encode` and `crypto::decode` removed, crypto's types declared to codecs with D3's reasons, `pem_t` on `basic_armor`, PEM through codecs in place, the over-long inputs' `input_too_long`, every caller, test, example and page migrated (crypto's change, its Tasks C1 to C4; design R13, R16)
- [x] 5.2 The superproject: both gitlinks in one pull request
- [x] 5.3 Every lane on the final head (native clang and gcc, wasip2, wasip3, Emscripten, the doc, MSVC 14.3 and 14.5 x64 debug, arm64 14.5's timing set for crypto, the constant-time and fuzz lanes of codecs and crypto, the macOS and Linux lints), pull requests in order (codecs, crypto, superproject, proposals), merges, one CI at the end. Done 2026-12-04: merged (webcpp#64 `fb1e021`), and main's CI green on `cb0bf50` (run 47372798914).
