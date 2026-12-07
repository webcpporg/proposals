## Why

Every webcpp library that turns bytes into text writes its own encoder. webcpp::trystero has
`to_hex`, `from_hex`, `base64_encode` and `base64_decode` in
`libs/trystero/include/webcpp/trystero/protocol/text.hpp`; webcpp::document has its `base64` and
`base64url` byte policies in `libs/document/include/webcpp/document/traits.hpp`; webcpp::crypto's
`formats` change gives keys and signatures an `encode` and a `decode` of their own, and its PEM an
armor of its own; webcpp::hash will need base58check for Bitcoin's addresses and keys. Each copy
has its own error values, its own buffer rules, its own idea of padding and case, and none of them
is constant time where it carries a secret.

There is no library to reuse. Boost has no general codec library: `boost/algorithm/hex.hpp`
(hex only, iterators, exceptions), Boost.Serialization's base64 dataflow iterators, a `detail`
base64 inside Boost.Beast, and Boost.URL's percent-encoding, which is the one good model (a
size function, a buffer form and a token form, `encoded_size`, `encode`, `decode`). WG21 has no
`std::base64` proposal. Outside Boost, cppcodec (header-only, one class per variant),
@scure/base (composable coders, the noble family's) and RustCrypto's `der` (`Encode` and `Decode`
traits a type implements) each solve part of it.

On 2026-11-24 the owner decided that webcpp gets one vocabulary for converting bytes and typed
values to and from text or bytes: a core header that defines the contract and depends on nothing,
one header per format, results through tokens as Boost.URL's, no heap where the size is known at
compile time, secrecy carried by the types, and constant time where secrets pass. He approved the
design the same day, and answered its open questions: codecs comes before crypto's `formats`
change; base32 is constant time too, and base58 when the operation is secret; the DIT guard is
shared by crypto, hash and codecs; and RFC 7468's armor is a codecs format. Later the same day he
placed that guard, with the wipe, the secret type and the constant-time building blocks, in a new
library, webcpp::secure, instead of webcpp::config, and codecs builds on it.

On 2026-11-25 the owner made the core the conversion contract of all of webcpp: a one-shot and a
stream transformer of any input type to any output type (FFmpeg's send and receive model), generic
enough that a later webcpp::media implements it unchanged, composed by types alone (`pipe`), with
native streaming for every text format that can stream, no heap in a stream's processing loop,
and constant time and secrecy carried over to the stream forms. The same day he made codecs
allocator-aware in the standard library's style, with `std::pmr` aliases, only where it allocates.

On 2026-11-26 the owner made base58 a template over its bound, its alphabet and its checksum
(owner decisions 25 and 26): a bound in the type keeps base58's sizes exact, `noexcept` and
allocation-free, an alphabet is a type a program may define, and a checksum is a policy type, so
that webcpp::hash can give Bitcoin's Base58Check without codecs depending on hash. The same day
he made bech32 a template over its variant, its maximum length and its data (owner decision 27),
so that a Lightning invoice is read by a larger instance with no heap and a segwit address is
built from 5-bit words; segwit's rules stay outside codecs, for a future webcpp::bitcoin.

## What Changes

- **New library `webcpp::codecs`**, of webcpp's own design, header-only C++20,
  `/webcpp/codecs//codecs`, repository `webcpporg/codecs` (the owner creates it), submodule
  `libs/codecs`, BSL-1.0.
- **The core, `<webcpp/codecs.hpp>`**, with no dependency beyond Boost's headers,
  `/webcpp/config//config` and `/webcpp/secure//secure`, registering no format:
  - the specialization points `codecs::codec<Format>` (bytes to text and back) and
    `codecs::value_codec<Format, Value>` (a typed value to bytes or text and back);
  - the concepts `codecs::format<F>`, `codecs::encodable<V, F>` and `codecs::decodable<V, F>`;
  - `encoded_size(format, input)` (exact) and `max_decoded_size(format, text)` (a bound);
  - the buffer forms `encode(format, input, std::span<char> output) -> result<std::size_t>` and
    `decode(format, text, std::span<std::uint8_t> output) -> result<std::size_t>`;
  - the token forms `encode(format, input, token = {})` and `decode(format, text, token = {})`;
  - the typed form `decode<Value>(format, input) -> result<Value>`;
  - the tokens of `codecs::tokens`: `append_to`, `assign_to`, `fixed<N>`, `secret` and
    `return_string`, under a contract that a Boost.URL `StringToken` also satisfies;
  - `codecs::error`, an error code enumeration in the category `webcpp.codecs`
    (`invalid_character`, `invalid_length`, `invalid_padding`, `checksum_mismatch`,
    `invalid_prefix`, `mixed_case`, `output_too_small`, `input_too_long`);
  - composition, `codecs::over<Outer, Inner>` (PEM is the armor over DER), with an optional
    allocator for its heap intermediate;
  - the conversion contract, for any data: the concepts `codecs::one_shot_transformer<T>`
    (`input_type`, `output_type`, `transform(input, output)`) and `codecs::stream_transformer<T>`
    (`send`, `receive`, `flush`, `reset`, over spans of elements), the flow state `codecs::flow`
    (`needs_input`, `output_pending`, `finished`) and `codecs::step`, apart from the errors;
  - stream composition by types: `codecs::pipe(a, b)`, `codecs::drain(t, sink)`, and the two
    adapters of a one-shot transformer, `codecs::each` (per item) and `codecs::buffered`
    (accumulating until `flush`);
  - `codecs::encoder(format)` and `codecs::decoder(format)`, a format's transformer (one-shot always,
    stream where the format streams natively, through the specialization point
    `codecs::stream_codec<Format>`).
- **The default result** when no token is passed: when the input's size is known at compile time
  (`std::array`, `std::span<T, N>`, `secure::secret<N>`, a fixed-size typed value) a fixed-capacity
  result with no heap, `codecs::text<N>` or `codecs::bytes<N>` (a capacity, an actual size, a view
  as `std::string_view` or `std::span`); otherwise `std::string` or `std::vector<std::uint8_t>`.
- **Secrecy in the types.** An output is secret when `codecs::is_secret_v<Value>` is true (a trait
  codecs specializes for `secure::secret<N>` and any library for its own secret types) or when
  `value_codec<F, V>::secret` is true (a format that writes a secret, as PKCS#8 of a key pair).
  Secret outputs are `codecs::secret_text<N>` and `codecs::secret_bytes<N>` (no heap, wiped on
  destruction), or `codecs::secret_string` and `codecs::secret_byte_vector` (heap, wiped) when the
  size is known only at run time, every wipe by `secure::erase_secret`. Decoding follows the
  requested type: `decode<secure::secret<32>>` is secret.
- **Allocators where codecs allocates**, in the standard library's style: the heap results, the
  heap secret types (`basic_secret_string<Allocator>`, `basic_secret_byte_vector<Allocator>`, with
  `codecs::pmr::secret_string` and `codecs::pmr::secret_byte_vector`, wiped before every
  `deallocate`, growth included), `buffered`, `each` and `over`'s heap intermediate (base58's
  scratch is in place); tokens over any `std::basic_string` or `std::vector<std::uint8_t>` allocator and
  `tokens::return_string(allocator)`. No allocator given: `std::allocator`, and the API is as
  approved.
- **Seven format headers, in namespace `codecs::formats`**, each included only by the program that
  uses it, so that a forgotten header is an undeclared name:
  - `<webcpp/codecs/hex.hpp>`: `hex`, lower or upper case;
  - `<webcpp/codecs/base32.hpp>`: `base32` and `base32hex` (RFC 4648 sections 6 and 7), padding
    optional;
  - `<webcpp/codecs/base58.hpp>`: `basic_base58<MaximumBytes, Alphabet, Checksum>`, a template
    over its bound, its alphabet (a type: Bitcoin's, Ripple's, Flickr's or a program's own) and an
    optional checksum (a policy type; codecs defines no algorithm); `base58` is Bitcoin's alphabet
    up to 100 bytes with no checksum, and a larger bound is named by its instance;
  - `<webcpp/codecs/base64.hpp>`: `base64` and `base64url` (RFC 4648 sections 4 and 5), padding
    optional;
  - `<webcpp/codecs/bech32.hpp>`: `basic_bech32<Variant, MaximumLength, Data>`, a template over
    the checksum's variant, the maximum length and the data (bytes, or 5-bit words for segwit
    addresses and Lightning), everything in place; `bech32` and `bech32m` (BIP-173, BIP-350, 90
    characters, bytes) with their human-readable part; decoding yields the human-readable part and
    the data; helpers between bytes and words;
  - `<webcpp/codecs/percent.hpp>`: `percent`, an adapter over Boost.URL's `encoded_size`,
    `encode` and `decode` that takes any Boost.URL `CharSet` (`unreserved_chars`, `pchars`, ...)
    and `boost::urls::encoding_opts`; the only header that depends on Boost.URL, as
    webcpp::lexical already does, through its own target `/webcpp/codecs//percent`;
  - `<webcpp/codecs/armor.hpp>`: `armor(label)`, RFC 7468's strict textual encoding (the
    boundaries, base64 in lines of 64), composable (`over<armor, der>` is PEM); decoding yields the
    label and the data.
- **Streams of the formats**: hex, base32, base32hex, base64, base64url, percent and the armor
  stream natively; bech32 and bech32m encode as a stream and decode holding the data until the
  checksum passes; base58 streams through `buffered`. A stream allocates nothing, wipes its pending
  state when secret, and is constant time exactly when its format is.
- **Constant time, always, for hex, base32, base64, bech32 and the armor, and for base58 when the
  operation is secret**: no table lookup indexed by a secret and no branch on one (libsodium's
  `sodium_bin2hex` and `sodium_bin2base64` are the reference), tested on a constant-time lane
  (memcheck's client requests and dudect, with a planted leak that must fail) as webcpp::crypto's.
  The arithmetic is built on webcpp::secure's constant-time blocks (`secure::constant_time`), a
  verdict branched on by design passes through `secure::declassify`, and a secret operation sets
  arm64's DIT through `secure::timing_guard`; codecs keeps no guard, wipe or constant-time
  primitive of its own.
- **Tests**: RFC 7468's examples and OpenSSL's PEM as the armor's oracle; RFC 4648 section 10's
  vectors; BIP-173's and BIP-350's valid and invalid lists;
  Bitcoin Core's base58 vectors; Boost.URL's own functions as the oracle of `percent`; a counting
  `operator new` that proves the buffer, fixed and secret fixed forms allocate nothing; the
  constant-time lane; a fuzz target per decoder; every stream equal to its one-shot form for every
  chunking; a toy non-byte transformer (packets and frames) that satisfies the concepts and pipes
  into a text format; an arena memory resource that receives every allocation and an allocator
  that checks secret buffers are wiped before `deallocate`; every lane, with exceptions on and off.
- **Documentation**: the library's page, one section per format (what it is, an example, its
  pitfalls), a chapter on tokens (Boost.URL's tokens included), one on streams, one on allocators,
  one on writing a format, one on writing a transformer of other data, and the changelog.

Not in this change, and stated as its consumers: webcpp::trystero's and webcpp::document's own
encoders move to codecs; webcpp::hash gives base58 its double SHA-256 checksum,
`hash::formats::base58_with_checksum` (what Bitcoin calls Base58Check), over codecs'
`basic_base58`; webcpp::crypto registers its key formats
(`crypto::formats::spki`, `pkcs8`, `der`, `raw` with its point forms) through `value_codec` in
each curve's formats header, PEM being `over<armor, der>`, and `crypto::encode` and
`crypto::decode` no longer exist. Each is a change of that library, written after this one is accepted.
Also not in this change: webcpp::media (audio, video and photos over FFmpeg, libwebp or
WebCodecs), a later library that implements this contract, and an `async_transcode` helper over
asio's or cobalt's sources and sinks, a possible later change.

## Capabilities

### New Capabilities

- `codecs`: webcpp::codecs, the codec contract (`codec`, `value_codec`, the concepts, the sizes,
  the buffer, token and typed forms, the tokens, the fixed and secret results, the errors,
  composition), webcpp's conversion contract (the one-shot and stream transformer concepts, the
  flow, `pipe`, `drain`, `each`, `buffered`, `encoder`, `decoder`), allocators, the seven formats
  and their streams, constant time for hex, base32, base64, bech32 and the armor and
for base58's secret operations, with their build,
  tests, lanes and documentation.

### Modified Capabilities

None.

## Impact

- **Kind:** own (`"port-of": null`): webcpp's own design. `percent` is an adapter over Boost.URL's
  percent-encoding and follows Boost.URL's behaviour exactly; every other format is written by
  webcpp from its RFC or BIP. Repository `webcpporg/codecs` (created by the owner),
  checked out as the submodule `libs/codecs`, BSL-1.0, "Copyright (c) 2026 WebCpp.org".
- **Implementation:** built and verified on every local lane on 2026-11-30, on the branch
  `codecs/genesis` of `webcpporg/codecs` (`9e1baee`) and of the superproject (`c703e6e`), and
  merging (`reference/STATUS.md`, with the rulings made during the implementation). The library's repository, its `build.jam`
  (`/webcpp/codecs//codecs` and `/webcpp/codecs//percent`), `include/webcpp/codecs.hpp`,
  `include/webcpp/codecs/*.hpp`, tests, the constant-time and fuzz lanes, examples, `doc/`, and
  the superproject's pointer, `CODING-GUIDELINES.md` chapter 17's entry and the index page.
- **Dependencies:** Boost 1.92's headers (System's `result` and `error_code`, Core's
  `lightweight_test` in tests), `/webcpp/config//config` and `/webcpp/secure//secure` (the timing
  guard, `erase_secret`, `secret<N>`, `declassify` and the constant-time blocks), which is built
  before codecs; Boost.URL 1.92 through
  `/webcpp//boost_url` for `percent.hpp` alone. For tests: RFC 4648, BIP-173 and BIP-350's
  vectors, Bitcoin Core's `base58_encode_decode.json` (MIT, read from the superproject's submodule
  `third_party/libs/bitcoin`; `LICENSE-BITCOIN.txt` for base58's code derived from Bitcoin Core's), valgrind and dudect
  as webcpp::crypto's constant-time lane uses them, a fuzzing engine as crypto's fuzz targets use.
- **Status:** approved by the owner on 2026-11-24 (`decided`) and revised by his decisions of
  2026-11-25 (the conversion contract, streams, allocators) and 2026-11-26 (base58 as a template
  over its bound, alphabet and checksum; bech32 as a template over its variant, length and data); `accepted` on 2026-11-26 once
  `reference/plan.md` carried the plan's code, which `tools/proposals.py` requires of an
  `accepted` proposal; `implementing` on 2026-11-30, built and verified locally, merging.
- **Other proposals:** `libraries/secure`'s genesis comes first (the shared DIT guard, erase,
  secret and constant-time blocks); `libraries/config`'s change `timing-guard`, which this genesis
  first named, is withdrawn. Follow-up changes, none of them part of this genesis, after codecs: `libraries/trystero`
  (its `protocol/text.hpp` encoders replaced by codecs), `libraries/document` (its byte policies
  over codecs' base64 and base64url), `libraries/hash` (its base58 checksum,
  `hash::formats::base58_with_checksum`, which makes hash depend on codecs) and `libraries/crypto` (its `formats` change, approved on
  2026-11-22, revised when its work starts so that its formats register through `value_codec`,
  PEM is `over<armor, der>`, and `crypto::encode` and `crypto::decode` are removed; `crypto::secret<N>` is gone, moved to `secure::secret<N>`, for which codecs itself specializes
  `codecs::is_secret`).
