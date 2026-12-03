# Tasks

Run in codecs' `one-verb` stream after its Task 6, merged right after codecs, the superproject
moving both gitlinks together (design R14). Each task writes its tests first and leaves crypto
green. The plan is `reference/plan.md`.

## 1. PEM through codecs and the error past the bound

- [x] 1.1 Every PEM decode through codecs' `over` in place, `detail::decode_pem` and its helpers removed, secp256k1's key pair decode with a resource on codecs' typed decode of its armor; every input past a pair's bound `input_too_long`, the tests that change listed by name; a largest-valid-input test per pair; `noexcept` asserted per pair (D4, D5, R7 to R13; plan Task C1)

## 2. The declaration, the label and the members

- [x] 2.1 One `codecs::value_formats` declaration for crypto's types with D3's sentences and the PEM armor's reason, `codecs::format_list` for crypto's lists, `pem_t` on `basic_armor` with its exact capacities, the members on codecs' verbs, `codecs::check_conversion` in the key pair decode with a resource; the message tests and their MSVC twins (D1 to D3, R2 to R6; plan Task C2)

## 3. One verb

- [x] 3.1 Every caller of libs/crypto on `codecs::encode` and `codecs::decode`; `crypto::encode` and `crypto::decode` deleted with no alias, two message tests pinning it (D1, R1; plan Task C3)

## 4. The page

- [x] 4.1 The guide, the errors page's tables, the README, `doc/tables/crypto.json` and its generated files, the changelog's source entry (D6; plan Task C4)

## 5. The delivery

- [ ] 5.1 Delivered by codecs' `one-verb` plan, its Tasks 7 and 8: crypto's pull request after codecs', the superproject's with both gitlinks
