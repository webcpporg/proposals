# webcpp proposals

Every library of [webcpp](https://github.com/webcpporg/webcpp), and every change to one, begins
here as a proposal: an [OpenSpec](https://github.com/Fission-AI/OpenSpec) specification with its
design, its tasks and the reference code an implementer starts from. The organization's own
proposal, `organization`, says how webcpp is organized and how a library is built inside it; read
it before anything else.

[CONTRIBUTING.md](CONTRIBUTING.md) says how to propose a library or a change, and how a proposal
is decided.

## Layout

The organization and each library are OpenSpec roots of their own:

```
organization/openspec/            the superproject, its build, documentation, CI, releases, site
libraries/<name>/openspec/
  specs/<name>/spec.md            the library's specification as implemented
  changes/genesis/                the proposal of a new library, while it is open
  changes/<change>/               a proposal that changes an existing library
  changes/archive/<date>-<id>/    every proposal implemented, rejected or withdrawn
```

A new library is proposed by its `genesis`; a change to an existing library is a proposal of its
own, beside it. Every proposal holds `proposal.md` (why, what, impact), `design.md` (the
decisions), `tasks.md`, `specs/<capability>/spec.md` (the requirements, each with scenarios),
`.openspec.yaml` (its status and release) and `reference/` (the reference code, the original
specification and plan, and `STATUS.md`, where the work stands and how to resume it).

## Proposals

The table is written by `python3 tools/proposals.py readme` from every proposal's
`.openspec.yaml`, and the CI fails when it is not current. Release 0.1.0 is not tagged yet: a
proposal marked with it is implemented, in the superproject's `main`, and enters 0.1.0 when the
tag is placed.

<!-- proposals:begin -->
| Library | Proposal | Title | Kind | Status | Release | Decided | Implementation |
| --- | --- | --- | --- | --- | --- | --- | --- |
| organization | [genesis](organization/openspec/changes/archive/2026-10-07-genesis) | organization: the superproject, its build, its rules, its CI and its site | organization | implemented | 0.1.0 | 2026-10-07 | [code](https://github.com/webcpporg/webcpp/tree/c53f3f9) |
| organization | [boost-regex-target](organization/openspec/changes/boost-regex-target) | organization: Boost.Regex in one configuration, /webcpp//boost_regex | organization | draft |  |  |  |
| organization | [site-increments-4-5](organization/openspec/changes/site-increments-4-5) | organization: the site, increments 4 and 5 (trystero's JavaScript API and the cursors; the state machine, on the server, C++ calls the browser) | organization | accepted |  | 2026-10-10 |  |
| organization | [wasm-tools](organization/openspec/changes/wasm-tools) | organization: build and install the wasm bindings generator as a host tool | organization | accepted |  | 2026-11-03 | [code](https://github.com/webcpporg/webcpp) |
| organization | [agent-skills](organization/openspec/changes/archive/2026-10-13-agent-skills) | organization: agent skills in .agents/skills, in the proposals and the superproject | organization | implemented | 0.1.0 | 2026-10-13 | [code](https://github.com/webcpporg/webcpp/tree/5a441c1e90c5b242cf55c351edf6c79c37ef1f8d) |
| organization | [cobalt-target-names](organization/openspec/changes/archive/2026-11-14-cobalt-target-names) | organization: the build names Cobalt's targets only under /webcpp/cobalt | organization | implemented | 0.1.0 | 2026-11-14 | [code](https://github.com/webcpporg/webcpp/tree/eb0819805cb890b006ededef925115e4fdc54497) |
| organization | [coding-guidelines](organization/openspec/changes/archive/2026-10-28-coding-guidelines) | organization: CODING-GUIDELINES.md, the single source of the rules and the design decisions | organization | implemented | 0.1.0 | 2026-10-26 | [code](https://github.com/webcpporg/webcpp/tree/a4c770e07becaa32b840554512b37d96b4440d18) |
| organization | [contributor-identity](organization/openspec/changes/archive/2026-10-13-contributor-identity) | organization: every contributor commits under their own git identity | organization | implemented | 0.1.0 | 2026-10-13 | [code](https://github.com/webcpporg/webcpp/tree/9a268b7efa8a9b7eab8810bc024486288c689fab) |
| organization | [cxx23](organization/openspec/changes/archive/2026-12-21-cxx23) | organization: webcpp is C++23, and MSVC 14.3 leaves the lanes | organization | implemented | 0.1.0 | 2026-12-16 | [code](https://github.com/webcpporg/webcpp/tree/b32bf0f3b72e537ad979e6fab31d8b0f80a8d016) |
| asio | [genesis](libraries/asio/openspec/changes/genesis) | asio: Boost.Asio across native, browsers and WASI | wrapper | implementing |  | 2026-10-11 | [code](https://github.com/webcpporg/asio) |
| beast | [genesis](libraries/beast/openspec/changes/genesis) | beast: existing Boost.Beast applications on WASIp2, WASIp3 and Emscripten | wrapper | implementing |  | 2026-11-06 | [code](https://github.com/webcpporg/beast) |
| cbor | [genesis](libraries/cbor/openspec/changes/archive/2026-12-07-genesis) | cbor: native CBOR encoding, events and borrowed views | own | implemented | 0.1.0 | 2026-12-06 | [code](https://github.com/webcpporg/cbor/tree/e9fca293e955db5f9d83d2619225cae2c5b33992) |
| cbor | [editable-value](libraries/cbor/openspec/changes/editable-value) | cbor: editable CBOR documents and cross-platform measurement | own | accepted |  | 2026-12-17 | [code](https://github.com/webcpporg/cbor) |
| cobalt | [genesis](libraries/cobalt/openspec/changes/genesis) | cobalt: existing Boost.Cobalt applications on native, browsers and WASIp2/P3 | wrapper | implementing |  | 2026-11-06 | [code](https://github.com/webcpporg/cobalt) |
| codecs | [genesis](libraries/codecs/openspec/changes/genesis) | codecs: one contract for turning bytes and values into text and back, one header per format, tokens like Boost.URL | own | implementing |  | 2026-11-24 | [code](https://github.com/webcpporg/codecs) |
| codecs | [one-verb](libraries/codecs/openspec/changes/one-verb) | codecs: one verb for every library: a value type's formats declared to codecs, the armor's label in its type, over decoding a value in place | own | implementing |  | 2026-12-02 | [code](https://github.com/webcpporg/codecs) |
| codecs | [zbase32](libraries/codecs/openspec/changes/zbase32) | codecs: z-base-32, the format of pkarr's and iroh's keys, constant time and streaming, on base32's one implementation | own | implementing |  | 2026-12-01 | [code](https://github.com/webcpporg/codecs) |
| config | [genesis](libraries/config/openspec/changes/archive/2026-10-09-genesis) | config: webcpp's configuration, the target, exceptions and version every library includes first | own | implemented | 0.1.0 | 2026-10-09 | [code](https://github.com/webcpporg/config/tree/2fad162) |
| config | [cxx23](libraries/config/openspec/changes/archive/2026-12-21-cxx23) | config: C++23, by the organization's decision | own | implemented | 0.1.0 | 2026-12-16 | [code](https://github.com/webcpporg/config/tree/a70df41b1253671462c661d2315c69aae8173630) |
| config | [timing-guard](libraries/config/openspec/changes/archive/2026-11-24-timing-guard) | config: one DIT timing guard for every webcpp library, moved from crypto and hash, Windows on ARM64 covered | own | withdrawn |  | 2026-11-24 |  |
| crypto | [genesis](libraries/crypto/openspec/changes/genesis) | crypto: authenticated encryption, randomness and secp256k1 over C backends | wrapper | implementing |  | 2026-10-11 | [code](https://github.com/webcpporg/crypto) |
| crypto | [backend-concepts](libraries/crypto/openspec/changes/backend-concepts) | crypto: every backend capability an internal concept, the contract of the shipped backends | wrapper | proposed |  | 2026-11-22 |  |
| crypto | [foundation](libraries/crypto/openspec/changes/foundation) | crypto: the cryptographic foundation, every backend in full, one default per family and a browser backend | wrapper | accepted |  | 2026-11-14 |  |
| crypto | [api-gaps](libraries/crypto/openspec/changes/api-gaps) | crypto: the API gaps of version 0.2 closed, and dudect judged on hosted runners | wrapper | implementing |  | 2026-11-20 | [code](https://github.com/webcpporg/crypto) |
| crypto | [browser-backend](libraries/crypto/openspec/changes/browser-backend) | crypto: the browser's WebCrypto as a backend, keys that never leave it, synchronous forms that suspend, and Cobalt for readable asynchronous code | wrapper | implementing |  | 2026-11-30 | [code](https://github.com/webcpporg/crypto) |
| crypto | [data-independent-timing](libraries/crypto/openspec/changes/data-independent-timing) | crypto: the library sets arm64's DIT around every cryptographic operation | wrapper | implementing |  | 2026-11-20 | [code](https://github.com/webcpporg/crypto) |
| crypto | [formats](libraries/crypto/openspec/changes/formats) | crypto: one encode and one decode for every key and signature format, the format as a value | wrapper | implementing |  | 2026-11-22 | [code](https://github.com/webcpporg/crypto) |
| crypto | [hpke](libraries/crypto/openspec/changes/hpke) | crypto: HPKE (RFC 9180) composed from crypto's own primitives, readable names, the mode from the arguments | wrapper | implementing |  | 2026-11-23 | [code](https://github.com/webcpporg/crypto) |
| crypto | [one-verb](libraries/crypto/openspec/changes/one-verb) | crypto: codecs' verbs are crypto's: crypto::encode and crypto::decode removed, the check declared to codecs, PEM on a fixed label and decoded in place | wrapper | implementing |  | 2026-12-02 | [code](https://github.com/webcpporg/crypto) |
| crypto | [primitives](libraries/crypto/openspec/changes/primitives) | crypto: RFC 8439's raw ChaCha20 and Poly1305 as building blocks: the stream cipher on libsodium, BearSSL and OpenSSL, the single-use key authenticator on libsodium and OpenSSL | wrapper | implementing |  | 2026-11-23 | [code](https://github.com/webcpporg/crypto) |
| crypto | [rfc9001-tests](libraries/crypto/openspec/changes/rfc9001-tests) | crypto: RFC 9001 Appendix A's QUIC packet protection vectors as interop tests, on every AES-GCM backend, no QUIC API | wrapper | implementing |  | 2026-12-01 | [code](https://github.com/webcpporg/crypto) |
| crypto | [unified-sign](libraries/crypto/openspec/changes/unified-sign) | crypto: one sign and verify on every curve, the scheme always named, the key pair contract and four forms of each operation | wrapper | implementing |  | 2026-11-22 | [code](https://github.com/webcpporg/crypto) |
| crypto | [uniform-types](libraries/crypto/openspec/changes/uniform-types) | crypto: typed signatures, typed X25519 keys, and concepts for key pairs, AEADs and boxes | wrapper | implementing |  | 2026-11-22 | [code](https://github.com/webcpporg/crypto) |
| crypto | [bitcoin-crypto-provider](libraries/crypto/openspec/changes/archive/2026-12-15-bitcoin-crypto-provider) | crypto: AES, ChaCha20, Poly1305 and combined ChaCha20-Poly1305 on bitcoin_crypto | wrapper | implemented | 0.1.0 | 2026-12-14 | [code](https://github.com/webcpporg/crypto/tree/bcc6fb8749f0a009ab001e7b4cfb48df62a054b3) |
| document | [genesis](libraries/document/openspec/changes/archive/2026-10-12-genesis) | document: a JSON document for C++20 that behaves as JavaScript does, in one relocatable image | own | implemented | 0.1.0 | 2026-10-12 | [code](https://github.com/webcpporg/document/tree/ac29296) |
| document | [cxx23](libraries/document/openspec/changes/archive/2026-12-21-cxx23) | document: C++23, by the organization's decision | own | implemented | 0.1.0 | 2026-12-16 | [code](https://github.com/webcpporg/document/tree/12569fcbcef1d0d55febd1f0c94632a229546f33) |
| hash | [genesis](libraries/hash/openspec/changes/genesis) | hash: hashing and key derivation over Boost.Hash2 and C backends | wrapper | accepted |  | 2026-11-14 |  |
| hash | [hash-trees](libraries/hash/openspec/changes/hash-trees) | hash: ordered commitments, paths and proofs over caller storage | wrapper | draft |  |  | [code](https://github.com/webcpporg/hash) |
| hash | [base58-with-checksum](libraries/hash/openspec/changes/base58-with-checksum) | hash: Base58Check registered into codecs, over a double SHA-256 checksum | wrapper | implementing |  | 2026-11-26 | [code](https://github.com/webcpporg/hash) |
| hash | [data-independent-timing](libraries/hash/openspec/changes/data-independent-timing) | hash: the library sets arm64's DIT around every computation on a secret | wrapper | implementing |  | 2026-11-20 | [code](https://github.com/webcpporg/hash) |
| hash | [hkdf-pieces](libraries/hash/openspec/changes/hkdf-pieces) | hash: HKDF over input pieces, no cap on every backend and no heap on the synchronous ones, spelled-out names | wrapper | implementing |  | 2026-11-23 | [code](https://github.com/webcpporg/hash) |
| hash | [bitcoin-crypto](libraries/hash/openspec/changes/archive/2026-12-15-bitcoin-crypto) | hash: Bitcoin Core digests, MACs, HKDF and MuHash3072 through the bitcoin_crypto backend | wrapper | implemented | 0.1.0 | 2026-12-14 | [code](https://github.com/webcpporg/hash/tree/719948c9bf46577109b818af68e6156d67597b99) |
| idna | [genesis](libraries/idna/openspec/changes/archive/2026-10-09-genesis) | idna: internationalized domain names for C++20 | own | implemented | 0.1.0 | 2026-10-09 | [code](https://github.com/webcpporg/idna/tree/e2452e5) |
| idna | [cxx23](libraries/idna/openspec/changes/archive/2026-12-21-cxx23) | idna: C++23, by the organization's decision | own | implemented | 0.1.0 | 2026-12-16 | [code](https://github.com/webcpporg/idna/tree/9526f78a5abc196e10539ef3af427a004e361c56) |
| json_schema | [genesis](libraries/json_schema/openspec/changes/genesis) | json_schema: a JSON Schema validator for every dialect | own | draft |  |  |  |
| lexical | [genesis](libraries/lexical/openspec/changes/archive/2026-10-09-genesis) | lexical: the lexical forms of JSON Schema's string formats | own | implemented | 0.1.0 | 2026-10-09 | [code](https://github.com/webcpporg/lexical/tree/e286ca4) |
| lexical | [strategies](libraries/lexical/openspec/changes/strategies) | lexical: one entry point, strategies and Boost.Regex | own | draft |  |  |  |
| lexical | [cxx23](libraries/lexical/openspec/changes/archive/2026-12-21-cxx23) | lexical: C++23, by the organization's decision | own | implemented | 0.1.0 | 2026-12-16 | [code](https://github.com/webcpporg/lexical/tree/c104b3952608344cce47fe5ba0c6faa471706126) |
| pratt | [genesis](libraries/pratt/openspec/changes/archive/2026-10-08-genesis) | pratt: a generic Pratt parser engine for C++20, with a decimal calculator | own | implemented | 0.1.0 | 2026-10-08 | [code](https://github.com/webcpporg/pratt/tree/d78451b) |
| pratt | [cxx23](libraries/pratt/openspec/changes/archive/2026-12-21-cxx23) | pratt: C++23, by the organization's decision | own | implemented | 0.1.0 | 2026-12-16 | [code](https://github.com/webcpporg/pratt/tree/3a435dd782e046abfa9d912986dab62cc401fb15) |
| secure | [genesis](libraries/secure/openspec/changes/genesis) | secure: the side-channel and secret-in-memory primitives crypto, hash and codecs share (DIT guard, erase, secret, constant-time blocks), no algorithm | own | implementing |  | 2026-11-24 | [code](https://github.com/webcpporg/secure) |
| trystero | [genesis](libraries/trystero/openspec/changes/archive/2026-10-09-genesis) | trystero: serverless WebRTC rooms, wire compatible with Trystero | port of Trystero 0.26.0 | implemented | 0.1.0 | 2026-10-09 | [code](https://github.com/webcpporg/trystero/tree/160f431) |
| trystero | [bounded-json-parse](libraries/trystero/openspec/changes/bounded-json-parse) | trystero: bound the text and the objects a room parses | port of Trystero 0.26.0 | draft |  |  |  |
| trystero | [cxx23](libraries/trystero/openspec/changes/archive/2026-12-21-cxx23) | trystero: C++23, by the organization's decision | port of Trystero 0.26.0 | implemented | 0.1.0 | 2026-12-16 | [code](https://github.com/webcpporg/trystero/tree/d48e7902938c69ef82d5395b817706c9676254e9) |
| trystero | [shared-connection](libraries/trystero/openspec/changes/archive/2026-11-14-shared-connection) | trystero: one connection shared by the rooms of an app | port of Trystero 0.26.0 | implemented | 0.1.0 | 2026-10-11 | [code](https://github.com/webcpporg/trystero/tree/e9326e94c06cfa9ffdbd0a8d3c8d72b80b3b9b59) |
| wasi | [genesis](libraries/wasi/openspec/changes/archive/2026-10-08-genesis) | wasi: the HTTP handler a WebAssembly component exports, for C++ on wasip2 and wasip3 | own | implemented | 0.1.0 | 2026-10-08 | [code](https://github.com/webcpporg/wasi/tree/6e3c529) |
| wasi | [redesign](libraries/wasi/openspec/changes/redesign) | wasi: one namespace per WASI version, one entry point, target features and run scripts | own | accepted |  | 2026-10-09 |  |
| wasi | [wasm-bindgen](libraries/wasi/openspec/changes/wasm-bindgen) | wasm: evolve wasi into WebAssembly integration and generate C++ bindings | own | accepted |  | 2026-11-03 | [code](https://github.com/webcpporg/wasi) |
| wasi | [cxx23](libraries/wasi/openspec/changes/archive/2026-12-21-cxx23) | wasi: C++23, by the organization's decision | own | implemented | 0.1.0 | 2026-12-16 | [code](https://github.com/webcpporg/wasi/tree/575db0beba1499a629b88a5b89f099aa3ffc2052) |
| webrtc | [genesis](libraries/webrtc/openspec/changes/genesis) | webrtc: the W3C WebRTC API in Asio's model, native and in the browser | own | accepted |  | 2026-11-14 |  |
| xactor | [genesis](libraries/xactor/openspec/changes/archive/2026-10-07-genesis) | xactor: a deterministic actor system for C++20 | own | implemented | 0.1.0 | 2026-10-07 | [code](https://github.com/webcpporg/xactor/tree/62f3e77) |
| xactor | [cxx23](libraries/xactor/openspec/changes/archive/2026-12-21-cxx23) | xactor: C++23, by the organization's decision | own | implemented | 0.1.0 | 2026-12-16 | [code](https://github.com/webcpporg/xactor/tree/b937ab305090dd636a3e55e83bf7d5b7902bb644) |
| xstate | [genesis](libraries/xstate/openspec/changes/archive/2026-10-07-genesis) | xstate: XState's state machines and actors for C++20 | port of XState 5.33.2 (TypeScript, MIT) | implemented | 0.1.0 | 2026-10-07 | [code](https://github.com/webcpporg/xstate/tree/5299db2) |
| xstate | [cxx23](libraries/xstate/openspec/changes/archive/2026-12-21-cxx23) | xstate: C++23, by the organization's decision | port of XState 5.33.2 (TypeScript, MIT) | implemented | 0.1.0 | 2026-12-16 | [code](https://github.com/webcpporg/xstate/tree/2cc610ae3741d4e29269dd183aecf502ce39cf12) |
<!-- proposals:end -->

## Statuses

| Status | Meaning |
| --- | --- |
| draft | The specification is being written; it may lack reference code. |
| proposed | Submitted for a decision, with its reference code. |
| accepted | Accepted; not built yet. |
| implementing | Being built. |
| implemented | Merged into `main`, in its repository and in the superproject, with the CI green on GitHub; archived. |
| rejected | Decided against; archived. |
| withdrawn | Withdrawn by its author; archived. |

## Checking the repository

```
for root in organization libraries/*; do (cd "$root" && openspec validate --all --strict --no-interactive); done
python3 tools/proposals_test.py
python3 tools/proposals.py check
```

OpenSpec is `npm install --global @fission-ai/openspec@1.10.0`.

## License

Distributed under the [Boost Software License, Version 1.0](LICENSE_1_0.txt).
