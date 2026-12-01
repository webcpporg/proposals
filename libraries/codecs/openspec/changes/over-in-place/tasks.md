# Tasks

Implemented after crypto's `formats` change merges and before crypto's `hpke`, with crypto's
change `pem-forward` (`libraries/crypto/openspec/changes/pem-forward/`) in the same stream
(design R13). Each task writes its tests first. The plan is `reference/plan.md`.

## 1. The contract and over

- [ ] 1.1 The decode bound in the value codec contract: `max_decode_input_size` read by the core and enforced on every direct path, public and secret, every caller's buffer (`input_too_long`, owner decision 29), the bounds' order checked at compile time with its message test, `in_place_scratch_limit` shared (D1, D3, R1, R2, R4, R5)
- [ ] 1.2 `over` decodes a value in place under the decode bound: the middle bound of D2, the refusal of D3 before any intermediate, `noexcept` and no heap, the wipe on every path, the cap and the fallback unchanged (D2 to D5, R3 to R9, owner decision 30)

## 2. The own lanes

- [ ] 2.1 The constant-time lane's path of a secret value through `over{armor, ...}` from a run-time text, and the fuzz target `over_value` with its corpus (D6, D7, R10, R11)

## 3. The page

- [ ] 3.1 Composition's intermediate and errors, writing a format's value codec, allocators, the example `over_value.cpp`, the changelog's line (D8, R14)

## 4. crypto's follow-up, the superproject and the delivery

- [ ] 4.1 crypto's `pem-forward`: `crypto::decode` of a PEM format forwards to codecs, `detail::decode_pem` removed, its tests and page (crypto's change, its Task P1; design R13)
- [ ] 4.2 The superproject: both gitlinks in one pull request
- [ ] 4.3 Every lane on the final head (native clang and gcc, wasip2, wasip3, Emscripten, the doc, MSVC 14.3 and 14.5 x64 debug, arm64 14.5's timing set for crypto, the constant-time and fuzz lanes of codecs and crypto, the macOS and Linux lints), pull requests in order (codecs, crypto, superproject, proposals), merges, one CI at the end
