# Tasks

Implemented after webcpp::codecs merges, with hash's `base58-with-checksum` change first in the
same stream (design D14, R31), and before phase 3 of webcpp::trystero's port of Trystero 0.27.
Each task writes its tests first; the library builds at the end of every task, and every caller of
a removed name moves in the task that removes it. The plan is `reference/plan.md`.

## 0. The hash side (hash's own change, `libraries/hash/openspec/changes/base58-with-checksum/`)

- [x] 0.1 `hash::checksums::double_sha256` and `hash::formats::base58_with_checksum` over codecs' `basic_base58`, the target `/webcpp/hash//base58_with_checksum`, Bitcoin Core's key_io vectors, the page and the superproject's registration (D14, R31)

## 1. The vocabulary, the policies and the signature types

- [x] 1.1 The scheme tags and `prehashed` into `crypto::signing_schemes`, the namespaces `crypto::formats`, `crypto::signing_schemes` and `crypto::verification_policies` declared; every caller moved (owner decision 16, D1, R26)
- [x] 1.2 `crypto::verification_policies`, the policy as every verification's second argument, each scheme's accepted list, the refusals and their message tests, `low_s_only` on P-256 and on `recover`, Ed25519's `strict` removed (owner decision 17, D9, R27, R28)
- [x] 1.3 `is_low_s()` and `low_s()` on the ECDSA signature types, the recoverable id's flip, the free `normalize_low_s` and `is_low_s` removed (owner decision 17, D10, R29)

## 2. The formats over codecs

- [x] 2.1 crypto on codecs: `<webcpp/crypto/formats.hpp>` with the tags, the point forms, `pem(inner)` over codecs' armor, `detail::all_formats`, `formats_of`, `forms_of`, `max_encoded_size` and the decode bound `max_decode_input_size` (equal today, owner decision 23), the verbs with crypto's check and its message tests, the in-place PEM decode, the stand-in text format that proves the room for JWK (D1, D2, D3, R17 to R25, R32)
- [x] 2.2 The fuzz lane on codecs' model, with the replay on every lane (R33)
- [x] 2.3 Ed25519: the value codecs of `raw`, `spki`, `pkcs8` and its signature's `raw`, `pem(F)` through them, the members; the old functions and constants removed; callers moved; the "builds without X" tests extended to the formats header; its fuzz targets (D4, D8, D11, R14)
- [x] 2.4 X25519: the same over uniform-types' typed keys; its old functions removed (D4, owner decision 13, R36)
- [x] 2.5 P-256: the same, the ECDSA signature's `raw` and `der`, `compressed()` and `formats::compressed` on every backend with the square root on BearSSL against Wycheproof's and OpenSSL's compressed points; `to_der`, `from_der`, `max_der_size` removed (D5, D6, R16, R34)
- [x] 2.6 secp256k1's typed `xonly_public_key`: `from_bytes`, `bytes()`, `<=>`, `verify`, `tweak_add`, `verify_tweak`, the key pair's `xonly_public_key()` and `xonly_parity()`, `public_key::xonly()` and MuSig2's aggregate key typed; the free `tweak_xonly` and the span `verify` removed (owner decision 18, D12, R30)
- [x] 2.7 secp256k1's formats: the point forms (uncompressed by default), `raw(xonly)` encoding and the x-only key's `raw`, the ECDSA signature's `raw` and `der`, the recoverable and Schnorr signatures' `raw`; the private `public_key::encoded<N>` renamed (D4, D5, D8)
- [x] 2.8 PEM's old home removed: `pem.hpp`, `crypto::pem`, `families::pem`, `/webcpp/crypto//pem-default`, the capability tables, `crypto.json` and the generated files rerun, the superproject's fixtures (D8, R23)
- [x] 2.9 The browser backend's stand-in: the private formats refused on a backend whose `asynchronous_backend_v` is true (D7)

## 3. The page, the generated files and the delivery

- [x] 3.1 The guide: the chapter on formats with its table generated from `detail::all_formats`, the before and after, the chapters on signing (schemes, policies, low S), secp256k1's x-only key, the errors page, the deferred JWK's chain; `crypto.json` and its generated files; the changelog's source entry
- [x] 3.2 The superproject: the gitlinks, the guidelines' dependency and roadmap lines, the fixtures
- [ ] 3.3 Every lane on the final head (native clang and gcc, Emscripten with node's WebCrypto, wasip2, wasip3, MSVC 14.3 and 14.5 x64 debug, arm64 14.5's DIT and timing tests, the constant-time lane, the fuzz lane, the Linux lint), pull requests in order (hash, crypto, superproject, proposals), merges, one CI at the end
- [ ] 3.4 webcpp::trystero's phase 3 told of the new names (its stream adapts)
