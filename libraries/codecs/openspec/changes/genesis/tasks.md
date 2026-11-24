# Tasks

Each task writes its tests first; the library builds and its tests pass on every local lane at the
end of every task. A plan with code goes in `reference/plan.md` when the proposal is accepted. The
owner's gates come first: the repository `webcpporg/codecs` and the submodule `libs/codecs`
(chapter 10's checklist, items 1 and 2); until then the library is a local repository at
`libs/codecs`. webcpp::secure (`libraries/secure/openspec/changes/genesis/`) is merged first:
codecs uses its guard, erase, secret and constant-time blocks (owner decision 14).

## 1. The library's skeleton

- [ ] 1.1 The repository's files (chapter 10's checklist, items 3 to 7): `meta/libraries.json` with `"port-of": null`, `build.jam` with `codecs` and `percent` (D1), `LICENSE_1_0.txt`, `README.md`, `AGENTS.md`, `.gitattributes`, `.gitignore`, `.github/workflows/ci.yml`, `test/Jamfile`, `example/Jamfile`, `doc/Jamfile` and `doc/changelog.adoc`; the index page's entry
- [ ] 1.2 `config.hpp` and its test three ways (exceptions, `WEBCPP_NO_EXCEPTIONS`, `WEBCPP_CODECS_NO_EXCEPTIONS`); `CODING-GUIDELINES.md` chapter 17's entry, with the convenience header's recorded departure (D1)
- [ ] 1.3 `codecs::error`, its category `webcpp.codecs` and each message's test (D14)

## 2. The core

- [ ] 2.1 `codec` and `value_codec` declared, the concepts, `static_input_size_v`, the compile-time refusal and its compile-fail tests, over a format of the test's own (D3, D4, D5, D7)
- [ ] 2.2 `encoded_size`, `max_decoded_size` and the buffer forms (D6)
- [ ] 2.3 `text<N>` and `bytes<N>`, the default results, the typed decode into the fixed byte types and `fixed_byte_storage` (D9)
- [ ] 2.4 The token contract and `codecs::tokens`; Boost.URL's three tokens in a test that names `/webcpp//boost_url` (D8)
- [ ] 2.5 Secrecy: `is_secret` and `fixed_byte_storage` with their specializations for `secure::secret<N>`, `secret_text<N>`, `secret_bytes<N>`, `secret_string`, `secret_byte_vector`, every wipe by `secure::erase_secret`, the wipe tests' seam, and `secure::timing_guard` engaged for secret operations, with its seam test (D10, D12)
- [ ] 2.6 `over<Outer, Inner>` with its deduction guide, the in-place and heap intermediates, the secret chain (D11)
- [ ] 2.7 The allocation test over the core with the test's own format (D15)

## 3. The formats

- [ ] 3.1 `hex.hpp`, constant time, RFC 4648 section 10's base16 vectors (D13, D12)
- [ ] 3.2 `base64.hpp`, `base64` and `base64url`, constant time, RFC 4648 section 10's vectors and the canonical refusals (D13, D12)
- [ ] 3.3 `bech32.hpp`, `bech32` and `bech32m`, constant time, `bech32_parts`, BIP-173's and BIP-350's lists (D13, D12)
- [ ] 3.4 `base32.hpp`, `base32` and `base32hex`, constant time, RFC 4648 section 10's vectors (D13, D12)
- [ ] 3.5 `base58.hpp`, the three alphabets, the secret constant-time conversion beside Bitcoin Core's, Bitcoin Core's vectors copied with their notice through both (D13, D12)
- [ ] 3.6 `percent.hpp` over Boost.URL, Boost.URL's functions as the oracle (D13)
- [ ] 3.7 `armor.hpp`, constant time, `armor_parts`, RFC 7468's examples, OpenSSL's PEM as the oracle natively, `over<armor, ...>` (D13, D12)
- [ ] 3.8 The allocation test over every format; the interoperation test of a format registered outside codecs (a base58check of the test's own)

## 4. The own lanes

- [ ] 4.1 The lane `constant-time` (`WEBCPP_SECURE_CT_VALGRIND`, `WEBCPP_SECURE_CT_MSAN`, the marks from where the owner's decision O5 puts them): memcheck with the secret undefined, MemorySanitizer where crypto runs it, dudect with its A/A control, the planted table-indexed hex that must fail, over hex, base32, base64, bech32, armor and base58's secret operations (D12, D15)
- [ ] 4.2 The lane `fuzz`: one target per decoder and one for `over`, the round-trip and no-heap assertions, the vectors as corpus, a bounded time (D15)

## 5. The documentation and the delivery

- [ ] 5.1 The page: one section per format, tokens, results, secrecy, composition, writing a format, the changelog; every example built and run (D16)
- [ ] 5.2 Full local verification on every lane (native clang and gcc 15, MSVC 14.3 and 14.5, wasip2, wasip3, Emscripten, the own lanes, the Linux lint), exceptions on and off; the review; pull requests the owner merges; one CI at the end
