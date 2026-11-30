## Context

webcpp converts bytes to text in four places today, each its own way:

- webcpp::trystero, `libs/trystero/include/webcpp/trystero/protocol/text.hpp`: `to_hex` and
  `base64_encode` return a `std::pmr::string`, `from_hex` and `base64_decode` a
  `std::optional<bytes>`; no error value says what was wrong, and the tables are indexed by the
  data.
- webcpp::document, `libs/document/include/webcpp/document/traits.hpp`: the byte policies
  `base64` (RFC 4648 with padding, the default) and `base64url` (section 5, without padding), with
  their own alphabet constant.
- webcpp::crypto's `formats` change (approved 2026-11-22, not built): `crypto::encode(format,
  value)` and `crypto::decode<T>(format, input)` with the format as a value, a fixed result
  `crypto::encoded<N, Form>`, a PEM armor of crypto's own.
- webcpp::hash has no base58check yet; Bitcoin's addresses, WIF keys and BIP-32 extended keys need
  it.

The prior art (checked by the owner): Boost has no general codec library. `boost/algorithm/hex.hpp`
is hex alone, over iterators, failing by exception; Boost.Serialization's base64 is a chain of
dataflow iterators without padding; Boost.Beast's base64 is in `detail`; Boost.URL's
percent-encoding (`encoded_size`, `encode` into a buffer or a `StringToken`, `decoded_size`,
`decode`) is the model this library follows. WG21 has no `std::base64` proposal. cppcodec gives one
class per variant with a fixed set of output types; @scure/base composes small coders
(`chain(radix2(5), alphabet(...), join(''))`); RustCrypto's `der` lets a type implement `Encode`
and `Decode`, which is `value_codec` here.

## Goals / Non-Goals

**Goals:** one contract for every conversion of bytes or typed values to and from text or bytes
in webcpp; formats as values, each in its own header; results through tokens that interoperate
with Boost.URL; no heap when sizes are known at compile time; secrecy carried by the types and
honoured by every buffer the library touches; constant time where a secret passes through hex,
base32, base64, bech32 or the armor, and through base58 when the operation is secret; errors as values; every target webcpp builds for.
The conversion contract of all of webcpp (owner decisions 15 and 16): a one-shot transformer and
a stream transformer of any input type to any output type, which codecs' formats implement and a
later library of other data (webcpp::media) implements unchanged; native streaming for every text
format that can stream, composed by types alone.

**Non-goals:** webcpp::media (audio, video, photos over FFmpeg, libwebp or WebCodecs), a later
and separate library that implements this contract; nothing in this change is written for it
beyond the contract's generality and a test with a toy non-byte transformer (owner decision 15);
an asynchronous helper (`async_transcode` over asio's or cobalt's sources and sinks), a possible
later change (owner decision 21); streaming of typed values (`value_codec`), which are whole;
MIME's line-wrapped base64 (76 columns); RFC 7468's explanatory text and RFC 1421's headers
around an armor; base58's double SHA-256 checksum (what Bitcoin calls Base58Check, webcpp::hash's
`base58_with_checksum`, owner decision 26) and crypto's key formats, which are their libraries' follow-ups;
segwit's rules over bech32 (version 0 in bech32 and 1 and above in bech32m, the valid program
sizes, the networks' prefixes) and Lightning's invoice fields, a future webcpp::bitcoin's (owner
decision 27); ASN.1 in general; the migration of trystero, document, hash and crypto,
each a change of its own library.

**Anti-goals:** a format registered by the core header; a format reachable without its header; a
heap allocation where the size is known at compile time; a secret in an unwiped buffer of the
library's; a table lookup or a branch on secret data in hex, base32, base64, bech32 or the armor, or in
base58 when the operation is secret; a timing guard, a wipe, a secret type or a constant-time
primitive of codecs' own (webcpp::secure's, owner decision 14); a heap allocation, a virtual call
or a `std::function` in a stream transformer's processing loop; a concept that assumes bytes,
characters, constant time or secrecy; a category tag (encoder, decoder) on a transformer.

## Owner decisions (2026-11-24, binding)

1. **Purpose.** One vocabulary for converting bytes and typed values to and from text or bytes
   across webcpp, instead of each library's own encode and decode. trystero's `text.hpp` and
   document's byte policies migrate later, in follow-ups. (Widened by decision 15: the core's
   contract is webcpp's conversion contract for any data, not bytes and text alone.)
2. **The core header `<webcpp/codecs.hpp>`** has no dependencies and registers no format. It holds
   `codec<Format>` (bytes to and from text), `value_codec<Format, Value>` (a typed value to and
   from bytes or text), the concepts `format<F>`, `encodable<V, F>` and `decodable<V, F>`,
   `encoded_size(format, input)`, `max_decoded_size(format, input)`, the buffer forms
   `encode(format, input, std::span<char> out) -> result<std::size_t>` and `decode(format, text,
   std::span<std::uint8_t> out) -> result<std::size_t>`, the token forms `encode(format, input,
   token = {})` and `decode(format, text, token = {})`, the typed `decode<Value>(format, input) ->
   result<Value>`, the tokens of `codecs::tokens` (`append_to`, `assign_to`, `fixed<N>`, `secret`,
   `return_string`) whose contract a Boost.URL `StringToken` also satisfies, `codecs::error`
   (`invalid_character`, `invalid_length`, `invalid_padding`, `checksum_mismatch`,
   `invalid_prefix`, `mixed_case`, `output_too_small`, ...) as an error code enumeration, and
   composition, `codecs::over<Outer, Inner>`. (Extended by decisions 15 to 18: the core also
   holds the two transformer concepts, the flow state, `pipe`, `drain`, `buffered`, `encoder` and
   `decoder`; every item above is unchanged.)
3. **The default result** (option B): a fixed-capacity, no-heap `codecs::text<N>` or
   `codecs::bytes<N>` when the input's size is known at compile time (`std::array`,
   `std::span<T, N>`, `crypto::secret<N>`, fixed-size typed values), with a capacity `N` and an
   actual size, as a `static_vector`, converting to `std::string_view` or `std::span`; otherwise
   `std::string` or `std::vector<std::uint8_t>`.
4. **Secrecy.** An output is secret when `codecs::is_secret_v<Value>` is true (a type-level trait a
   library specializes; crypto does for `crypto::secret<N>`) or when `value_codec<F, V>::secret` is
   true (format-level, as PKCS#8 of a key pair). Secret outputs are `secret_text<N>` and
   `secret_bytes<N>` (no heap, wiped on destruction), or `codecs::secret_string` (heap, wiped) when
   the size is known only at run time. Decoding follows the requested type.
5. **Formats in `codecs::formats`, one header each,** included only by whoever uses them:
   `hex.hpp` (`hex`, lower or upper), `base32.hpp` (`base32`, `base32hex`, a padding option, RFC
   4648 sections 6 and 7), `base58.hpp` (`base58`, Bitcoin's alphabet by default), `base64.hpp`
   (`base64`, `base64url`, a padding option, RFC 4648 sections 4 and 5), `bech32.hpp` (`bech32`,
   `bech32m` with their human-readable part, BIP-173 and BIP-350; decoding yields the
   human-readable part and the data), `percent.hpp` (`percent{CharSet, encoding_opts}`, an adapter
   over Boost.URL's `encoded_size`, `encode` and `decode` taking any Boost.URL `CharSet`; only this
   header depends on Boost.URL, as webcpp::lexical already does). (base58 becomes a template over
   its bound and its alphabet by decision 25, and over its checksum by decision 26;
   `formats::base58` keeps Bitcoin's alphabet. bech32 becomes a template over its variant, its
   maximum length and its data by decision 27; `formats::bech32` and `formats::bech32m` stay.)
6. **Constant time, always, for hex, base64 and bech32**: no table lookup indexed by a secret
   (libsodium's `sodium_bin2hex` and `sodium_bin2base64` as the reference), tested on the
   constant-time lane (ctgrind and dudect) as crypto is.
7. **Not in codecs:** base58check is webcpp::hash's (`<webcpp/hash/base58check.hpp>`,
   `hash::formats::base58check`, double SHA-256). webcpp::crypto registers its key formats
   (`crypto::formats::spki`, `pkcs8`, `der`, `raw` with its point forms, `pem(...)`) through
   `value_codec` in each curve's formats header; `crypto::encode` and `crypto::decode` no longer
   exist. Both are follow-up changes of those libraries. (Decision 26 names hash's format
   `hash::formats::base58_with_checksum`: codecs' `basic_base58` with hash's double SHA-256
   checksum as its third parameter.)
8. **Tests:** RFC 4648 section 10, BIP-173 and BIP-350's vectors, Bitcoin Core's base58 vectors,
   Boost.URL's own behaviour for percent; a counting `operator new` test proving the no-heap forms;
   constant-time tests; a fuzz target per decoder.
9. **Conventions:** the repository's library conventions (the Boost Software License, b2, the
   lanes, the documentation page, CODING-GUIDELINES, public names spelled out except an
   algorithm's proper name), as hash's and crypto's genesis followed them.

## Owner answers to the open questions (2026-11-24, binding)

10. **Order (O1):** codecs comes before crypto's `formats` change, which is revised onto codecs
    when its work starts (not in this genesis).
11. **More constant time (O2):** base32 is constant time always, as hex, base64 and bech32;
    base58 is constant time when the operation is secret (a secret input or a secret
    destination, D10). This widens decision 6.
12. **One DIT guard (O3):** the guard moves into webcpp::config, shared by crypto, hash and codecs,
    by config's change `timing-guard`, which lands before codecs is implemented. codecs uses
    config's guard and keeps no copy. (Its placement is superseded by decision 14: the guard is
    webcpp::secure's, and config's change is withdrawn.)
13. **The armor (O4):** RFC 7468's textual encoding is a codecs format, `formats::armor(label)`, in
    its own header `<webcpp/codecs/armor.hpp>`, composable; crypto's `pem(spki)` becomes
    `over<armor, der>` in its `formats` change. This narrows decision 7: crypto registers DER and
    its other key formats, not the armor.

## Owner decision on webcpp::secure (2026-11-24, later the same day, binding)

14. **codecs builds on webcpp::secure.** The DIT guard, crypto's `erase_secret` and `secret<N>`,
    the declassify marker and the constant-time building blocks are a new library,
    webcpp::secure (`libraries/secure/openspec/changes/genesis/`), on which crypto, hash and codecs
    depend; config stays macros only, and its change `timing-guard` is withdrawn. codecs uses
    `secure::timing_guard` (engaged for secret operations only), `secure::erase_secret` for every
    wipe, `secure::secret<N>` as the fixed secret value it specializes `is_secret` and
    `fixed_byte_storage` for, `secure::declassify` before a verdict it branches on, and
    `secure::constant_time`'s blocks for its arithmetic on masks; it keeps none of its own. This
    replaces decision 12's placement and the mentions of `crypto::secret<N>` in decisions 3 and 4.

## Owner decisions (2026-11-25, binding)

15. **The conversion contract of all of webcpp.** The core `<webcpp/codecs.hpp>` defines the
    contract every conversion in webcpp implements, generic enough that a later, separate library
    (webcpp::media: audio, video and photos, over backends such as FFmpeg, libwebp and WebCodecs)
    implements the same concepts without changing them. Media is not in this change and not a
    focus now (a non-goal), but the concepts assume no bytes and no characters (an input or output
    type may be any type, a compressed packet or a decoded frame), assume neither constant time
    nor secrecy (those stay optional traits of codecs' text formats), allow one input to produce
    zero or many outputs (B-frames) and allow stateful transformers. This widens decision 1.
16. **Two concepts.** `one_shot_transformer<T>` (`input_type`, `output_type`,
    `transform(input, output)` returning a `result`) and `stream_transformer<T>` (`send(input)`,
    `receive(output)`, `flush()`, `reset()`), FFmpeg's `send_packet` and `receive_frame` model. The
    flow state (more input needed, more output pending, finished) is reported apart from
    `codecs::error`, since it is not an error. The exact shapes are the design's (D17, D18): one
    concept pair for every kind of data, not one per kind.
17. **No encoder or decoder category tags.** Composition is made safe by types alone:
    `codecs::pipe(a, b)` compiles only when `a`'s `output_type` is compatible with `b`'s
    `input_type`. The core also gives `codecs::drain(t, sink)` and `codecs::buffered<T>`, an
    adapter that makes any one-shot transformer a stream transformer (it accumulates until
    `flush`). The one-shot `over<Outer, Inner>` stays.
18. **Streams of the text formats.** `codecs::encoder(format)` and `codecs::decoder(format)` build
    stream transformers for the text formats; the one-shot `encode` and `decode` are unchanged.
19. **Native streaming:** hex, base32 and base32hex, base64 and base64url, percent and the armor.
    base58 does not stream natively (a whole-number conversion) and streams through `buffered`.
    bech32 encodes as a stream; its decoder holds its output until `flush`, so that nothing is
    delivered before the checksum is verified (its inputs are at most about 90 characters by
    default, under a settable maximum). (That maximum is a template parameter by decision 27.)
20. **No heap in the processing loop.** A stream transformer keeps only its minimal pending state
    and writes into buffers the caller provides. In a secret operation the pending state is wiped
    by `secure::erase_secret` on `reset`, on destruction and on move; chunk boundaries are public.
    Each format's constant-time properties carry over to its stream form.
21. **Async stays out of the core.** A conversion is CPU work; asynchrony comes from the sources and
    sinks (asio, cobalt). An `async_transcode` helper is a possible later change and a non-goal
    here.
22. **Conventions.** Names spelled out, snake_case, webcpp's style; errors through `result` with
    an `error_code`, never a status type; no virtual call and no `std::function` in the hot path.
23. **Allocator-aware, in the standard library's style, with pmr aliases.** Only what allocates
    takes an allocator: the heap results (`std::string` and `std::vector<std::uint8_t>`), the heap
    secret types, `buffered<T>`, `over<Outer, Inner>`'s unbounded intermediate and base58's decode
    into a token. The native stream transformers, `text<N>`, `bytes<N>` and the buffer forms
    allocate nothing and take none. `append_to` and `assign_to` accept any
    `std::basic_string<char, Traits, Allocator>` and `std::vector<std::uint8_t, Allocator>` (so
    `std::pmr::string` works); the returning tokens (`return_string`, the heap form of `secret`)
    take an optional allocator, `tokens::return_string(std::pmr::polymorphic_allocator<char>{&arena})`.
    The heap secret types become templates, `basic_secret_string<Allocator>` and
    `basic_secret_byte_vector<Allocator>`; `secret_string` and `secret_byte_vector` are their
    `std::allocator` aliases and `codecs::pmr::secret_string` and `codecs::pmr::secret_byte_vector`
    their `std::pmr::polymorphic_allocator` aliases. Every byte is wiped by `secure::erase_secret`
    before the allocator gets the memory back, the old buffer included when the container grows,
    with any allocator (an arena's included). `buffered<T, Allocator>` and `over`'s intermediate
    take an allocator; propagation follows the standard library (`std::allocator_traits`). With no
    allocator given, `std::allocator` is used and the approved API does not change. Why: webcpp's
    libraries (trystero, idna, lexical, pratt) use `std::pmr`; a template `Allocator` parameter
    serves `std::pmr` and static allocators alike with no virtual call, which a
    `std::pmr::memory_resource*` alone would not (the zero-overhead guideline); the future media
    library follows the same pattern (pools for frames and packets). (The coordinator relayed it as
    the owner's ninth decision of 2026-11-25; it is numbered 23 here, after decisions 15 to 22.)
    This extends decisions 2 and 4 and D8 to D11, D13 and D19 (D22). (Decision 25 takes base58's
    decode off this list: its scratch is in place, sized by its template, and its decode into a
    token allocates only through the token.)
24. **Exceptions follow chapter 6 as written** (settles O7). Every library compiles and works in a
    build without exceptions, but a library is not barred from throwing when exceptions are
    available; D1's "no function of the library throws" was stricter than the owner meant and is
    replaced. For codecs: data and configuration errors stay values (`result` with
    `codecs::error`) in both builds, as the API's choice. With exceptions, an allocator's exception
    (`std::bad_alloc`, or whatever the user's allocator throws) propagates out of codecs
    unchanged, as the standard library's containers' do; the functions that may allocate are
    therefore not `noexcept`, and every other function stays `noexcept`. The strong guarantee
    where it is cheap: a token is untouched by a failed operation (D8), and a secret buffer is
    wiped on the way out, so that the exception leaks no secret. Without exceptions, an allocator
    failure follows the build's handler (`boost::throw_exception`'s, or the allocator's own), as
    the standard containers' does; codecs adds no handling. No throwing convenience API is added.

## Owner decisions (2026-11-26, binding)

25. **base58 is a template over its bound and its alphabet** (answers the plan's question Q1 and
    replaces its ruling R6's fixed ceiling). `codecs::formats` declares
    `template <std::size_t MaximumBytes, base58_alphabet Alphabet, base58_checksum Checksum = no_checksum> struct basic_base58`
    (the third parameter is decision 26's; the name spelled out, `basic_` as in `basic_string`).
    Its `maximum_bytes` is `MaximumBytes`; its `maximum_characters` is derived from it, never a
    second parameter, so that no inconsistent pair exists: the exact length of the longest
    encoding of `MaximumBytes` bytes, ceil(MaximumBytes * log(256) / log(58)), which the
    leading-zero rule (one character a leading zero byte) never exceeds. An alphabet is a type
    with `static constexpr std::string_view characters`, 58 distinct characters (a
    `static_assert` checks it), so that its tables are built at compile time and a program can
    define its own; codecs gives `bitcoin_alphabet`, `ripple_alphabet` and `flickr_alphabet`. The
    run-time `base58_alphabet` enumeration and the `base58(alphabet)` option are gone. The named
    instances are `base58_bitcoin_t`, `base58_ripple_t` and `base58_flickr_t`, each
    `basic_base58<100, ...>` of its alphabet, with the objects `base58_bitcoin`, `base58_ripple`
    and `base58_flickr`; `formats::base58` is `base58_bitcoin`, the default: Bitcoin's alphabet up
    to 100 bytes, which covers Bitcoin's addresses (25 bytes), WIF keys (38), BIP-32 extended keys
    (82), Solana's keys (up to 64) and IPFS's CIDv0 (34). A caller who needs more names it,
    `basic_base58<16384, bitcoin_alphabet>{}`. Every instance keeps its scratch in place, sized by
    its template, so that the contract holds for each (exact sizes, `noexcept`, no heap); past
    `maximum_bytes` or `maximum_characters` every operation is `input_too_long`, checked before
    any read. The public path is Bitcoin Core's algorithm and the secret path the constant-time
    one, as planned. This changes B15, D13 and D22 (base58's decode takes no allocator), and
    narrows decisions 5 and 23.
26. **base58's checksum is its third template parameter** (extends decision 25). In
    `template <std::size_t MaximumBytes, base58_alphabet Alphabet, base58_checksum Checksum = no_checksum> struct basic_base58`,
    `base58_alphabet` is the concept an alphabet type satisfies (the enumeration of that name
    being gone), and `MaximumBytes` counts the payload without the checksum; `maximum_characters`
    is derived from the payload's bound plus the checksum's size. codecs defines
    `struct no_checksum {}` and the concept `base58_checksum`, satisfied by `no_checksum` or by a
    type with `static constexpr std::size_t size` and
    `static void compute(std::span<std::uint8_t const> payload, std::span<std::uint8_t, size> out) noexcept`,
    which must be constant time, since it runs on secrets. codecs knows no checksum algorithm: it
    depends on config and secure alone, and hash registers into codecs, so codecs never depends on
    hash. With a checksum, encode appends `compute(payload)`; decode converts, splits the checksum
    off, recomputes it and compares the two with `secure::constant_time_equal` (inside the engaged
    guard when the operation is secret), and returns the payload without the checksum;
    `checksum_mismatch` on a mismatch, `invalid_length` when the decoded bytes are fewer than the
    checksum's size. The named instances have no checksum. The double SHA-256 checksum and
    `hash::formats::base58_with_checksum`, which is
    `basic_base58<100, bitcoin_alphabet, hash::checksums::double_sha256>` and what Bitcoin calls
    Base58Check, belong to hash's follow-up change, not to codecs (this renames decision 7's
    `hash::formats::base58check`); the page says so. codecs' own tests use a checksum of the
    tests' own as the third parameter.
27. **bech32 is a template over its variant, its maximum length and its data** (replaces B18's
    run-time `maximum_length`). `enum class bech32_variant : unsigned char { bech32 = 1, bech32m = 2 }`
    names the checksum's constant (BIP-173's and BIP-350's). Two data tags: `struct bech32_bytes {}`,
    the default, bytes regrouped from 8 bits to 5 with zero padding and the padding checked
    strictly on decode (`invalid_padding`), and `struct bech32_words {}`, each element a 5-bit
    value from 0 to 31 used as it is (a value above 31 on encode is `invalid_character`; no padding
    to check). The name "words" is the owner's choice, the term of bitcoinjs's bech32 package; the
    page says that a word here is a 5-bit value, not a machine word.
    `template <bech32_variant Variant, std::size_t MaximumLength = 90, class Data = bech32_bytes> class basic_bech32`:
    the maximum length is a template parameter, so that the scratch, the stream decoder's hold and
    the results are in place with no heap, and a text past it is `input_too_long`. The
    human-readable part stays a run-time value held in place (a `text<83>`, 1 to 83 characters of
    33 to 126; an invalid one is a fault of the configuration, `invalid_prefix`, before any data),
    set by `operator()(std::string_view)`; a default-constructed format decodes any prefix;
    `.words()` returns the same format with `Data = bech32_words`. The names: `bech32_t` and
    `bech32`, `bech32m_t` and `bech32m` (90 characters, bytes); a Lightning invoice's length is
    reached by naming a larger instance, `basic_bech32<bech32_variant::bech32, 2048>`.
    `template <class Data> struct bech32_parts` holds the `text<83>` human-readable part and the
    data in place, sized from the maximum length, for the typed decode. `bech32.hpp` also gives
    `append_words_from_bytes(Words&, std::span<std::uint8_t const>)` (BIP-173's `convertbits`
    from 8 to 5, zero padding) and
    `result<std::size_t> bytes_from_words(std::span<std::uint8_t const> words, std::span<std::uint8_t> out) noexcept`
    (from 5 to 8, at most 4 padding bits, all zero, else `invalid_padding`; `output_too_small`).
    Unchanged: lower-case output, the `mixed_case` refusal, the prefix check, the variant's
    checksum, constant time always (decision 6), the native stream encoder, and the decoder that
    holds its output until `flush`, its capacity in characters. Outside codecs, for a future
    webcpp::bitcoin: version 0 in bech32 and 1 and above in bech32m, the valid program sizes, the
    networks' prefixes, the parsing of Lightning's fields. This changes B18, D13 and D20.

## The owner's rulings during the implementation (2026-11-26 to 2026-11-30, binding)

Two rulings of the owner, relayed while the plan was built, change what this design says; the
decisions below carry them, each marked "changed 2026-11-30, as built". The controller's rulings
and the pre-flight's findings (F1 to F28), which change no owner decision, are listed one line
each, with what each costs if wrong, in `reference/STATUS.md`, section "Rulings during
implementation".

- **No two-word naming rule (2026-11-26).** Locals and parameters need not be named with two
  words; hash's `user_globals` test is not applied to codecs, and the pre-flight's F15 is
  withdrawn. The renames already made stay. A parameter that hides a member still fails the
  library's own MSVC `/W4 /WX` build (C4458), so the call operators of the configured formats name
  their parameters `chosen_*` (F14).
- **`tokens::assign_to` leaves its target untouched (2026-11-26).** When a value codec fails after
  `prepare`, the string or vector of `assign_to` reads as it did: the core converts into a scratch
  first, in place when the static bound is at most 4096 elements and from the target's allocator
  otherwise, assigns (by one copy that keeps the target's capacity) only on success, and wipes the
  scratch in a secret operation (D8). A token of the program's own keeps the documented limit.

## Decisions

### D1. The library, its targets and its headers

Namespace `webcpp::codecs`, with `codecs::formats`, `codecs::tokens` and `codecs::detail`;
macros `WEBCPP_CODECS_*`; include guards `WEBCPP_CODECS_<PATH>_HPP`; the error category
`webcpp.codecs`; `<webcpp/codecs/config.hpp>`, included first by every public header, which
includes `<webcpp/config.hpp>` first and defines `WEBCPP_CODECS_NO_EXCEPTIONS` by chapter 6's
rule. Errors of the data and of the configuration are values (`result` with `codecs::error`)
in every build; codecs throws nothing of its own. With exceptions available, an allocator's
exception propagates out of the functions that allocate (D22), which are not `noexcept`; every
other function is `noexcept`. The library compiles and works without exceptions, chapter 6's rule
as written (owner decision 24, which replaces this paragraph's earlier "no function of the
library throws"). Changed 2026-11-30, as built: codecs' own headers read a result with
`unsafe_value()` and never call `value()`, but Boost.System's `result` checks `value()`,
`operator*` and `operator->` through `boost::throw_exception`, so a program that reads codecs'
results that way with exceptions off links `/webcpp//throw_exception` (webcpp's handler), as the
page says; codecs' own targets need nothing of it. Every header spells `(std::min)`,
`(std::max)` and `(std::numeric_limits<T>::max)()`, so that a program that includes
`<windows.h>` before or after codecs builds (crypto's rule; a test of each order runs on MSVC).

```
include/webcpp/codecs.hpp            the core: the contract, the tokens, the results, the errors, over,
                                     the transformer concepts, flow, pipe, drain, buffered, encoder, decoder
include/webcpp/codecs/config.hpp
include/webcpp/codecs/hex.hpp        formats::hex
include/webcpp/codecs/base32.hpp     formats::base32, formats::base32hex
include/webcpp/codecs/base58.hpp     formats::basic_base58, its alphabets and checksum concepts, base58
include/webcpp/codecs/base64.hpp     formats::base64, formats::base64url
include/webcpp/codecs/bech32.hpp     formats::basic_bech32, bech32, bech32m, bech32_parts, the word helpers
include/webcpp/codecs/percent.hpp    formats::percent (Boost.URL)
include/webcpp/codecs/armor.hpp      formats::armor, armor_parts (RFC 7468)
include/webcpp/codecs/detail/...     the operations (the wipe and the constant-time blocks are secure's)
```

`build.jam` declares two targets: `codecs` (`<include>include`, Boost's headers, config's
target and secure's, `/webcpp/secure//secure`) and `percent` (`codecs` plus `<library>/webcpp//boost_url`, as chapter 10 says a library
that needs Boost.URL names it). A program that includes `percent.hpp` names
`/webcpp/codecs//percent`; one that does not never builds Boost.URL.

**A recorded departure from chapter 3's convenience header.** `<webcpp/codecs.hpp>` is the core and
includes no format header: owner decision 2 makes it register nothing, and owner decision 5 makes a
forgotten format header an undeclared name. Chapter 3 lets a convenience header leave out a header
that brings a heavy dependency; this one leaves out all seven for a different reason, which the
library's entry in chapter 17 records with the owner's decision. There is no `formats.hpp` that
includes them all (builder's call, B1).

### D2. Formats are values

A format is a value of a copyable type with a `static constexpr std::string_view name`, passed
first, as webcpp::crypto's formats are (`crypto::raw(crypto::compressed)`). Each format header
declares an `inline constexpr` object for each name, of a type `<name>_t`, and a format with
options is configured by calling it, which returns a configured copy:

```cpp
namespace formats = webcpp::codecs::formats;
codecs::encode(formats::hex, digest);                               // lower case
codecs::encode(formats::hex(formats::letter_case::upper), digest);
codecs::encode(formats::base64url(formats::padding::written), key);
codecs::encode(formats::bech32("npub"), public_key_bytes);
codecs::encode(formats::percent(boost::urls::pchars), segment);
```

Builder's call (B2): the call-to-configure shape, rather than aggregates with designated
initializers, so that crypto's formats and codecs' read alike, and a configured format is still a
constant expression where its arguments are.

### D3. `codec<Format>`: bytes to text and back

`codec<Format>` is a class template the core declares and never defines; a format header
specializes it for its format's type. A specialization has:

```cpp
template <> struct codec<formats::hex_t> {
    // True when encode and decode run in constant time (D12).
    static constexpr bool constant_time = true;
    // A bound on the text of `input_size` bytes, over every option of the format; constexpr.
    static constexpr std::size_t max_encoded_size(std::size_t input_size) noexcept;
    // A bound on the bytes of `text_size` characters; constexpr.
    static constexpr std::size_t max_decoded_size(std::size_t text_size) noexcept;
    // The exact size of the text this format writes for `input`.
    static std::size_t encoded_size(formats::hex_t const& format, std::span<std::uint8_t const> input) noexcept;
    // The exact size of the bytes `text` decodes to, the whole text checked.
    static result<std::size_t> decoded_size(formats::hex_t const& format, std::string_view text) noexcept;
    static result<std::size_t> encode(formats::hex_t const& format, std::span<std::uint8_t const> input,
                                      std::span<char> output) noexcept;
    static result<std::size_t> decode(formats::hex_t const& format, std::string_view text,
                                      std::span<std::uint8_t> output) noexcept;
};
```

Every public function of the core is written once over this contract; a format writes only these
six functions. `max_encoded_size` and `max_decoded_size` are the bounds the fixed results take
their capacity from, so they are constexpr in the size alone (bech32's bound counts the longest
human-readable part, 83 characters, and stops at its `MaximumLength`, owner decision 27).

A format that streams natively also specializes a second point, `stream_codec<Format>` (D20);
`codec<Format>` is unchanged by the streaming decisions and stays the one-shot contract every
format writes.

Changed 2026-11-30, as built (plan ruling R3, pre-flight F17 and the controller's rulings of
Tasks 7, 11 and 24): the six functions stay the contract, and four things are added to it.

- **The parameter types are D3's, never deduced.** Each function takes
  `std::span<std::uint8_t const>` for the bytes read, `std::string_view` for the text read and
  `std::span<char>` or `std::span<std::uint8_t>` for the output. The core gives the bytes or the
  text of an input whose type states its size (`std::array`, `text<N>`) as a
  `detail::bounded_bytes<N>` or a `detail::bounded_text<N>`, a view that converts to those types
  implicitly and `noexcept`, so that a codec's `noexcept` reaches the operation; the view is no
  range, so a function template that deduced its parameter would get the view and could not read
  it. `over` is the one codec that takes the views, to read the bound they state. A test keeps a
  program's codec of exactly D3's signatures working over a `std::array` input in the buffer,
  default and token forms.
- **The secret overloads (plan ruling R7).** A format whose arithmetic differs when the operation
  is secret (base58's) adds overloads of `encoded_size`, `decoded_size`, `encode` or `decode`
  whose first parameter is `detail::secret_tag`, the one name of `detail` a format's header
  names; the core calls them in a secret operation when they exist, and the function without the
  tag otherwise. A value codec's `encoded_size`, `encode` and `decode` take it alike (the
  controller's ruling of Task 7, so that a value codec under `over` made secret by a token runs
  its secret arithmetic). An overload whose result type differs from the function without the
  tag, or whose parameters the core's arguments do not convert to, stops the build.
- **The configuration hook.** A format that has a configuration (a human-readable part, a label,
  an option that can be wrong) adds
  `static constexpr std::optional<error> configuration_fault(Format const&) noexcept`. The core
  calls it first in every form, before any size check and any data, and returns its error
  unchanged, so that a fault of the configuration wins over every data error (B23); a stream
  transformer asks it when it is made and reports it from its first call and every call after,
  `reset` included, and never builds the stream codec with it. bech32 and the armor implement it;
  a codec without it is of a format with no configuration. A non-static hook, or one of another
  signature, stops the build.
- **The encode hook.** A format whose encode refuses an input that its decode has nothing to say
  of (bech32 with no human-readable part, a text past its longest or a word above 31 in words
  mode; the armor with no label) adds
  `static constexpr std::optional<error> encode_fault(Format const&, std::span<std::uint8_t const>) noexcept`.
  The core calls it in every encode form after `configuration_fault` and before its own size
  check, so that the fault does not depend on the input's size, and before any token is prepared
  or any result made; a hook that reads the input checks the input's size itself, and reads
  secret bytes in constant time, the verdict declassified once. `over` forwards its links' hooks
  (D11).
- **The sizes of a refused input.** The bounds saturate at `SIZE_MAX`, which means "does not
  fit": every form refuses an input whose bound saturates with `input_too_long` before it reads
  it, and a format's output size of `SIZE_MAX` is `input_too_long` before the capacity check and
  before `prepare`. A size with no error channel (the codec's `encoded_size`, the core's
  `codecs::encoded_size`, a transformer's `output_size`) keeps one rule for an input the encode
  refuses: `SIZE_MAX` when it is refused for its size, 0 when it is refused for a fault of the
  configuration or of the encode. bech32's `encoded_size` is `SIZE_MAX` for a text past its
  `MaximumLength`.

### D4. `value_codec<Format, Value>`: typed values

`value_codec<Format, Value>` is declared and never defined in the core; a library specializes it
for a format and a type it owns, in the header that defines the pair (crypto's in each curve's
formats header). A specialization has:

```cpp
template <> struct value_codec<crypto::formats::pkcs8_t, crypto::curves::p256::keypair> {
    static constexpr codecs::output_kind output = codecs::output_kind::bytes;  // or text
    static constexpr bool secret = true;                    // optional; false when absent
    static constexpr std::size_t max_encoded_size = 138;    // optional; a fixed result when present
    // Format and Value below are the specialization's two arguments.
    static std::size_t encoded_size(Format const&, Value const&) noexcept;
    static result<std::size_t> encode(Format const&, Value const&, std::span<std::uint8_t> output) noexcept;
    static result<Value> decode(Format const&, std::span<std::uint8_t const> input) noexcept;
};
```

A text-output value codec writes into `std::span<char>` and reads `std::string_view`; the buffer
form of `encode` takes a `std::span<std::uint8_t>` for a value codec of bytes, a `std::span<char>`
for everything else. A value
codec may encode only, or decode only (`encodable` and `decodable` look at each function). The
errors a value codec returns are any `error_code` (crypto's own category for an invalid key); the
core adds none of its own to them. Builder's call (B3): `output_kind` names the direction's
element, so that `over` and the default result know whether a value's encoding is text or bytes.

### D5. The concepts and the refusal

- `format<F>`: `std::copyable<F>` and `F::name` converts to `std::string_view`.
- `encodable<V, F>`: `format<F>` and either `V` is a byte input (D7) and `codec<F>` is
  specialized, or `value_codec<F, V>` is specialized with `encode` and `encoded_size`.
- `decodable<V, F>`: `format<F>` and either `V` is a byte result the core builds (`std::string`,
  `std::vector<std::uint8_t>`, `std::array<std::uint8_t, N>`, `bytes<N>`, `secret_bytes<N>`,
  `secret_byte_vector`, or a type of `fixed_byte_storage`, D9) and `codec<F>` is specialized, or
  `value_codec<F, V>` is specialized with `decode`.

A call with a pair that is neither stops the build in a `static_assert` in the core whose message
names the format's `name`, says that the format does not convert this type, and says to include
the format's header or to specialize `value_codec`. A format whose header was not included is not
reached at all: its name is undeclared.

Changed 2026-11-30, as built (plan ruling R2, pre-flight F1 to F3): a C++20 `static_assert`
message is a literal and cannot hold `F::name`, so the refusal names the format through its
requirement, `detail::converts<Value, Format>`, which clang's "static assertion failed due to
requirement" line prints with the format's type in full (`webcpp::codecs::formats::hex_t`); the
literal says "this format does not convert this type; include the format's header, or specialize
webcpp::codecs::value_codec for the format and the type". The core declares the empty namespace
`codecs::formats`, so that a forgotten header is "no member named 'base64' in namespace
'webcpp::codecs::formats'". Every entry point that refuses (the default, token and typed forms of
`encode` and `decode`, `encoded_size`, `drain`, `pipe`, `encoder`, `decoder`) is constrained at
most on `format<F>` and refuses in its body, and the refusals are tested by message cases (clang's
`-verify`), with a compile-fail twin of each built where the message case is not (gcc, MSVC,
Emscripten).

These three concepts are about formats. The two transformer concepts, `one_shot_transformer<T>`
and `stream_transformer<T>`, are about objects that convert, and know nothing of formats (D17);
a format becomes a transformer through `encoder` and `decoder` (D20).

### D6. The sizes

`encoded_size(format, input)` is the exact size of the text (or the bytes, for a value codec of
bytes); `max_decoded_size(format, text)` a bound that needs no pass over the text (it is
`codec<F>::max_decoded_size(text.size())`). A program that wants the exact decoded size decodes
into a token, which does the full pass (D8); `codec<F>::decoded_size` stays the format author's
function and not a free function (builder's call, B4), since the owner's list of free functions
has the bound alone.

Changed 2026-11-30, as built: `encoded_size` has no error channel, and gives `SIZE_MAX` for an
input every `encode` refuses for its size and 0 for one refused for a fault of the configuration
or of the encode (D3). It is a constant expression where the format and the input are, the
input's bytes are `std::uint8_t` or `unsigned char` (not `char` or `std::byte`) and the input is
not secret; of a secret input it holds the
timing guard and runs the format's secret arithmetic, as the buffer encode does (D10).

### D7. Inputs

A byte input is anything `std::span<std::uint8_t const>` is made from, `char`, `unsigned char`
and `std::byte` elements included; a text input is anything `std::string_view` is made from, a
contiguous range of `char` included. The input's size is known at compile time when the type has
a static extent: `std::array<T, N>`, `T[N]` (a byte array; a string literal is read as a
`std::string_view`, its size not static, builder's call B5), `std::span<T, N>`, `text<N>` and
`bytes<N>` (their capacity), and any type with a `static constexpr std::size_t size()` that
converts to `std::span<std::uint8_t const, size()>`, which is `secure::secret<N>`'s shape.
`codecs::static_input_size_v<T>` gives that size, or `std::dynamic_extent`.

### D8. Tokens

The token contract is Boost.URL's, so that `boost::urls::string_token::return_string`,
`append_to` and `assign_to` work as given:

- a **text token** `T` has `typename T::result_type`, `t.prepare(n)` returning `char*` to `n`
  characters, and `t.result()` convertible to `result_type`;
- a **byte token** is the same with `prepare` returning a pointer to an element of one byte
  (`char`, `unsigned char`, `std::uint8_t` or `std::byte`), so a Boost.URL token also receives
  decoded bytes as a `std::string`;
- the core calls `prepare` at most once, with the exact size, then `result` once, as Boost.URL
  does. Every check of the input is done before `prepare`: a failure leaves the token untouched
  (an allocator's exception thrown by a returning token's `prepare` too, owner decision 24),
  and nothing of codecs' own fails after `prepare` (a value codec's error and the outer link of a
  heap `over` can, below). The token forms return `result<typename T::result_type>`;
- a token may declare `static constexpr std::size_t capacity`, which the core compares with the
  exact size before `prepare`, refusing with `output_too_small`, and `static constexpr bool
  secret`, which makes the operation secret (D10).

codecs' own tokens are tags of `codecs::tokens` that the core turns into the concrete token for the
direction (text for `encode`, bytes for `decode`), builder's call B6: one name serves both
directions.

| Token | encode gives | decode gives |
| --- | --- | --- |
| `tokens::automatic` (the default, `= {}`) | the default result (D9) | the default result (D9) |
| `tokens::return_string`, `tokens::return_string(allocator)` | `std::string`, or `std::basic_string<char, std::char_traits<char>, A>` | the same, holding the bytes |
| `tokens::append_to(s)` | appends to `s`, any `std::basic_string<char, Traits, A>` | appends to `s`, such a string or any `std::vector<std::uint8_t, A>` |
| `tokens::assign_to(s)` | assigns to `s` | assigns to `s` |
| `tokens::fixed<N>` | `text<N>` | `bytes<N>` |
| `tokens::secret`, `tokens::secret(allocator)` | `secret_text<N>`, or `basic_secret_string<A>` | `secret_bytes<N>`, or `basic_secret_byte_vector<A>` |

`append_to` and `assign_to` return a reference to their string, as Boost.URL's do, and use the
string's own allocator; `std::pmr::string` and `std::pmr::vector<std::uint8_t>` work (owner
decision 23). `return_string` and `secret` take an optional allocator, rebound to their element
through `std::allocator_traits`; with none, `std::allocator`. `tokens::secret` gives the fixed form
when the bound is known at compile time, as the default does, and then ignores the allocator. A
token that allocates exposes `get_allocator()`, as a standard container does; no operation of
codecs reads it (base58's scratch is in place, owner decision 25). The default token's name, `automatic`, is builder's call B7.

Changed 2026-11-30, as built. **The order of the checks**, which every token shares: a fault of
the format's configuration, then a fault of the format's encode (D3's hooks), then every other
check of the input (a saturating bound is `input_too_long`, a text is checked whole), then the
token's `capacity` against the exact size (`output_too_small`), then one `prepare` with the exact
size, the conversion and one `result`. Two failures can still come after `prepare`: a value
codec's own error from its `encode`, and the outer link of an `over` with a heap intermediate,
whose fault is found by its encode (D11). For both, codecs' own tokens are restored: `append_to`
is put back as it was, `return_string` builds nothing the caller sees, and `assign_to`
converts into a scratch first and copies it into its container only on success (the owner's
ruling of 2026-11-26: the scratch in place when the static bound is at most 4096 elements, from
the container's allocator otherwise, wiped and released at once in a secret operation), so its
container is untouched; a token of the program's own is left as `prepare` made it, as documented.
A decode into a token converts twice when the format's exact size needs the conversion (base58's
`decoded_size` and then its `decode`, both in place), the core's uniform order.

### D9. The default result and the fixed results

With no token, `encode` gives, by D7 and D4:

| The input | Not secret | Secret |
| --- | --- | --- |
| bytes of static size `N` | `text<codec<F>::max_encoded_size(N)>` | `secret_text<...>` |
| a value whose value codec has `max_encoded_size` | `text<M>` or `bytes<M>` by `output` | `secret_text<M>` or `secret_bytes<M>` |
| anything else | `std::string` or `std::vector<std::uint8_t>` | `secret_string` or `secret_byte_vector` |

and `decode` gives `bytes<codec<F>::max_decoded_size(N)>` for a text of static size `N` (a
`text<N>` from an earlier `encode` round-trips with no heap), `std::vector<std::uint8_t>`
otherwise; a decode is secret only through its token or its requested type (D10).

`text<N>` and `bytes<N>` hold `N` elements in place and a size; they are regular types, compare
by content, have `size()`, `data()`, `static constexpr capacity()`, `view()` (a `std::string_view`
or a `std::span<std::uint8_t const>`) and convert implicitly to that view on an lvalue; the
conversion of an rvalue is deleted, as `secure::secret`'s is, so that no view dangles. Their bytes
past `size()` are zero. Builder's call B8: the members' names.

Typed decode into fixed byte types (`decodable`, D5): `std::array<std::uint8_t, N>` requires
exactly `N` bytes (`invalid_length`); `bytes<N>` and `secret_bytes<N>` take up to `N`
(`output_too_small`). A library's own fixed secret type joins by specializing
`codecs::fixed_byte_storage<T>` with its size and a function giving the writable span (codecs
itself does for `secure::secret<N>` through its `writable()`, owner decision 14), builder's call B9.

Typed decode into a heap type takes any allocator (owner decision 23): `decode<V>(format, input)`
for `V` a `std::basic_string<char, Traits, A>`, a `std::vector<std::uint8_t, A>`, a
`basic_secret_byte_vector<A>` or a `basic_secret_string<A>`, and `decode<V>(format, input,
allocator)` to pass the allocator, the result constructed with it (a default-constructed `A`
otherwise, so `decode<std::pmr::vector<std::uint8_t>>` uses the default memory resource).

### D10. Secrecy

`codecs::is_secret<T>` is a trait, false by default, that a library specializes for its secret
types; `is_secret_v<T>` reads it through `std::remove_cvref_t`. An operation is secret when the
value's `is_secret_v` is true, the value codec's `secret` is true, the token's `secret` is true,
or the requested type of a typed decode is secret (`is_secret_v`, or `secret_bytes<N>`,
`secret_byte_vector`). A secret operation:

- returns a secret result type: `secret_text<N>`, `secret_bytes<N>` (in place, move-only, wiped on
  destruction and on move by volatile stores, copied only by `clone()`) or `secret_string`,
  `secret_byte_vector` (on the heap, move-only, wiped before the memory is freed, never through
  `std::basic_string`, whose small buffer an allocator cannot wipe; builder's call B10, the bytes
  type's name). The heap types are the `std::allocator` aliases of `basic_secret_string<Allocator>`
  and `basic_secret_byte_vector<Allocator>`, with `codecs::pmr::secret_string` and
  `codecs::pmr::secret_byte_vector` over `std::pmr::polymorphic_allocator` (owner decision 23,
  D22); they wipe every byte before the allocator gets memory back, on destruction, on
  `shrink_to_fit`, and the old buffer when they grow;
- wipes every buffer of the library's that held its bytes: `over`'s intermediate (D11), a value
  codec's scratch, a decode's temporaries;
- holds the timing guard (D12).

Every wipe is `secure::erase_secret` (volatile stores, then a signal fence): the in-place secret
results erase their storage, the heap ones erase their bytes before the memory is freed, and the
temporaries are erased before they go. The core specializes `is_secret` and `fixed_byte_storage`
for `secure::secret<N>`, so that `encode(formats::hex, key)` of a `secure::secret<32>` gives a
`secret_text<64>` and `decode<secure::secret<32>>(formats::base64, text)` is a secret operation
with no heap. codecs includes no other webcpp library but config and secure (owner decision 14).

Changed 2026-11-30, as built (the controller's rulings of Tasks 6 and 20):

- **A secret operation into an explicit token that is not secret** (`return_string`, `fixed<N>`,
  `append_to`, `assign_to`, a Boost.URL token) runs guarded, with the format's secret arithmetic,
  and returns the token's own `result_type`, since the caller chose the token: only
  `tokens::automatic` and `tokens::secret` give the secret result types above. Every token the core
  makes (the returning token, `fixed<N>`, the tail `append_to` added) is wiped when it is abandoned
  and where a result is cut to its written size, and the library's own intermediates are wiped as
  always; what the caller's string then holds is the caller's to erase.
- **The sizes and the buffer encode of a secret input are secret too**: `encoded_size` and
  `encode(format, input, span)` of a secret value hold the guard and run the secret arithmetic.
- **What a wipe covers.** The wipe rule covers the memory buffers the library owns or passes by
  pointer (scratches, intermediates, carries, holds, error masks, token buffers); a scalar
  returned by value (a decoder's `std::optional<std::uint8_t>`, a character or digit local) is not
  a buffer of the library's and is not wiped.

### D11. Composition: `over<Outer, Inner>`

`codecs::over<Outer, Inner>` is a format: encoding encodes with `Inner`, then encodes that output
with `Outer`; decoding decodes with `Outer`, then decodes that output with `Inner`. `Inner` is a
codec or a value codec's format; `Outer` is a codec (text is read as bytes when it feeds
`Outer`). Its `name` is `Outer::name` then `" over "` then `Inner::name`; CTAD builds it from
values, `codecs::over{formats::base64, crypto::formats::der}`. A chain is constant time when every
link is, secret when any link's operation is. The intermediate is held in place when its bound is
known at compile time and on the heap otherwise, and wiped when the chain is secret. The heap
intermediate comes from `over`'s allocator: `over<Outer, Inner, Allocator = std::allocator<std::uint8_t>>`,
`over{outer, inner, allocator}` by class template argument deduction, the allocator held in the
format value and used for nothing else (owner decision 23, D22); `over<Outer, Inner>` as approved
is unchanged. PEM is
`over<armor, der>`: the armor writes base64 itself (D13), and crypto's `pem(spki)` becomes
`over{formats::armor("PUBLIC KEY"), crypto::formats::spki}` in its follow-up (owner decision 13).

`over` stays one-shot (owner decision 17), and its stream counterpart is `pipe` (D19).
`codecs::encoder(over{outer, inner})` returns a `format_encoder` like every other format (D20): a
one-shot transformer always, whose `transform` is `over`'s encode, and also a stream transformer,
through a `pipe(encoder(inner), encoder(outer))` it holds, when both links are codecs that stream
natively; `decoder` likewise, through `pipe(decoder(outer), decoder(inner))`. An `over` with a
value codec's format has no transformer (D20), and one with a link that does not stream natively
has the one-shot transformer alone (coordinator ruling, B43).

Changed 2026-11-30, as built (plan ruling R3, pre-flight F17, the controller's rulings of Tasks 7,
11 and 24):

- **Where the intermediate lives.** In place, in the frame of each function of `over`, whenever
  its bound is known at compile time (the input's type states its size, or the value codec states
  `max_encoded_size`), with no cap: the spec's "`over` with a static bound allocates nothing"
  binds, and the cost, an array of the middle bound in each level of a chain of chains, is
  documented. On the heap, from `over`'s allocator, for an input of a dynamic extent; a caller
  with a large static input who wants the heap passes a view of a dynamic extent, which is the
  only way to the heap intermediate (no allocator form names it).
- **The heap intermediate allocates in every form.** `over`'s exact `encoded_size` and
  `decoded_size` run the inner link into the intermediate (R3), so with a heap intermediate the
  sizes, `encode` and `decode` allocate and are not `noexcept`, and so are the core's buffer forms
  over such an `over`, the one allocating buffer form (F17; refusing the buffer form was rejected,
  since `over{hex, base58}` would have none). With a static bound every form is `noexcept` and
  allocates nothing.
- **Secret chains** run each link's secret arithmetic: a value-codec `over` made secret by its
  token calls the value codec's `secret_tag` overloads (D3) and wipes its intermediate.
- **The order of a chain's faults.** A fault of a link's configuration is the chain's, the outer
  link's first, before any data of either link, in every form and in the chain's streams. A fault
  of a link's encode (`encode_fault`) is the chain's before any `prepare`: the inner link's always,
  and the outer link's on the intermediate when the intermediate is in place, which the chain finds
  by running the inner link into it; with a heap intermediate the outer link's is found by its
  encode after `prepare` (a `noexcept` probe cannot allocate), and codecs' tokens are restored
  (D8). A data error of a decode is the outer link's first, then the inner link's, an exception
  to the lowest-value rule (B23): the outer link's text is read before the inner link's bytes
  exist.
- **A chain's streams** are a `piped` of the links' streams and keep `piped`'s move window (D19).

### D12. Constant time

hex, base32, base32hex, base64, base64url, bech32, bech32m and the armor are constant time on
every call; base58 is constant time when the operation is secret (owner decisions 6 and 11).

Each of the first computes its alphabet by arithmetic on masks, never by indexing a table with a data
byte, and never branches on a data byte; decoding accumulates an error mask over the whole input
and reports it once at the end, so the position of a bad character is not revealed (only its
kind). What is public: the input's length, the format's options, bech32's human-readable part, the
armor's structure and the result's success. The armor's structure is public (coordinator ruling,
B45): its line endings (a line feed, or a carriage return and a line feed), the optional final
line ending, the boundary lines and their positions, and the label, which RFC 7468 makes a public
type marker; the armor's decoder may branch on that structure, and only the symbols of its base64
payload are decoded in constant time. bech32's checksum (BIP-173's `polymod`) replaces its conditional XOR by a
mask. libsodium's `sodium_bin2hex`, `sodium_hex2bin`, `sodium_bin2base64` and `sodium_base642bin`
are the reference for the arithmetic.

These formats are constant time on every call, secret or not; the cost is a few operations a byte.
base32's 5-bit groups are computed with the same masks as base64's 6-bit groups.

base58, secret: the conversion runs over the whole input whatever its value, a fixed number of
limb operations for the input's length (no early exit at the most significant non-zero limb, no
skip of leading zeros), and its alphabet is computed by masks; the count of leading zero bytes is
found by a mask scan. The output's length depends on the value (leading zeros and magnitude),
which is inherent to base58: that length is public, as the text itself is. base58, not secret:
Bitcoin Core's algorithm, quadratic, with its early exits. For every instance of `basic_base58`,
`codec<formats::basic_base58<...>>::constant_time` is false; the base58 codec has a second flag,
`constant_time_when_secret`, true, which the constant-time lane reads (builder's call B24). With a
checksum (owner decision 26), a secret operation computes it with the policy's `compute`, constant
time by the concept's contract, and compares it with `secure::constant_time_equal` inside the
engaged guard; that verdict passes through `secure::declassify` before the branch that reports
`checksum_mismatch`.

On arm64 a secret operation also sets DIT for its duration through secure's timing guard
(`secure::timing_guard`, owner decisions 12 and 14), engaged only when the operation is secret, as
hash engages it only for a keyed call.

The masks are secure's (`secure::constant_time`, owner decision 14): `is_in_range_mask` and
`select` map a 4, 5 or 6-bit value to its character and back, `lookup` reads base58's and bech32's
alphabets and bech32's generator whole, `select_bytes` and `less_mask` serve secret base58's limb
arithmetic, and every mask passes through `value_barrier`. A decode's accumulated error mask is
passed to `secure::declassify` before the one branch that reports it, so the constant-time lane
reports every other branch on the input and not that one; the lane defines
`WEBCPP_SECURE_CT_VALGRIND` or `WEBCPP_SECURE_CT_MSAN` as crypto's does. percent is not constant
time.

The stream forms keep every property above (owner decision 20, D21): each call's work depends on
the sizes of its spans and of the pending state alone, the error mask is accumulated across every
call and reported once, after `flush`, through `secure::declassify`, and a secret stream holds an
engaged guard in each of its calls. Chunk boundaries (the sizes of the spans a caller passes) are
public, as the input's length is.

Changed 2026-11-30, as built (the controller's ruling of Task 16): where `=` sits in a padded
base64 or base32 text is data, public only for a valid text's last group, so it is never
declassified group by group. The one-shot decoder computes the byte count by masks and
declassifies it once, after the verdict, and writes under the public guard `index < count`. A
padded stream decoder holds the bytes of a group's places that can be `=` in the last group (the
third and fourth of base64, at most two bytes; the fourth, fifth, seventh and eighth of base32)
until the next character shows the group is not the last, or until `flush`, which
declassifies the final count with the verdict; an unpadded decoder delivers as it reads, any `=`
being a fault. The armor's decoder reads its payload through base64's.

### D13. The formats

- **hex** (`hex.hpp`): `formats::hex`, `letter_case::lower` by default, `upper` by option. Decode
  takes either case, mixed included (builder's call B12), refuses an odd length
  (`invalid_length`) and any other character (`invalid_character`).
- **base32** (`base32.hpp`): `formats::base32` (section 6's alphabet) and `formats::base32hex`
  (section 7's), `padding::written` by default for both, `padding::omitted` by option. Encode
  writes upper case; decode takes either case (builder's call B13), refuses padding when it is
  omitted and requires it when written (`invalid_padding`), refuses a length no encoding has
  (`invalid_length`) and non-zero trailing bits (`invalid_padding`), RFC 4648 section 3.5's
  canonical form.
- **base58** (`base58.hpp`, owner decisions 25 and 26): `formats::basic_base58<MaximumBytes,
  Alphabet, Checksum = no_checksum>`. `Alphabet` is a type that satisfies the concept
  `base58_alphabet`, its `static constexpr std::string_view characters` 58 distinct characters
  (a `static_assert` in `basic_base58` says so), from which the tables are built at compile time;
  codecs gives `bitcoin_alphabet`, `ripple_alphabet` and `flickr_alphabet` (builder's call B14:
  the alphabets in use), and a program may define its own. `Checksum` satisfies the concept
  `base58_checksum`: `no_checksum`, or a type with `static constexpr std::size_t size` and a
  `noexcept`, constant-time `static void compute(std::span<std::uint8_t const> payload,
  std::span<std::uint8_t, size> out)`; codecs defines no checksum algorithm. `maximum_bytes` is
  `MaximumBytes`, the payload's bound without the checksum; `maximum_characters` is derived from
  it, never given: the length of the longest encoding of `maximum_bytes` plus the checksum's
  size, ceil(n * log(256) / log(58)) for n bytes, which the leading-zero rule never exceeds (137
  for 100 bytes). `base58_bitcoin`, `base58_ripple` and `base58_flickr` (of the types
  `base58_bitcoin_t`, `base58_ripple_t` and `base58_flickr_t`) are the instances of 100 bytes with
  no checksum, and `formats::base58` is `base58_bitcoin`; a caller who needs more names an
  instance, `basic_base58<16384, bitcoin_alphabet>{}`. Leading zero bytes are leading
  first-alphabet characters, as Bitcoin Core's `EncodeBase58`. The conversion is quadratic in the
  length, and the bound caps it (builder's call B15, changed by owner decision 25): an input past
  `maximum_bytes` or a text past `maximum_characters` is `input_too_long`, refused by its public
  length before any read (it is then the only fault reported), and a decode whose payload would
  be longer than `maximum_bytes` is `input_too_long` too, the result's length being public (D12).
  Every operation works in an in-place scratch sized by the template for the larger of the two
  bounds, so that the contract holds for every instance: exact sizes, `noexcept`, no heap; the
  scratch is wiped when the operation is secret, and a decode into a token allocates only through
  the token. With a checksum, encode appends `compute(payload)`; decode converts, splits the last
  `size` bytes off, recomputes the checksum of the rest and compares the two (D12), and gives the
  payload without the checksum: `checksum_mismatch` when they differ, `invalid_length` when fewer
  than `size` bytes were decoded. Bitcoin's Base58Check is webcpp::hash's
  `hash::formats::base58_with_checksum`, this template with hash's double SHA-256 checksum (owner
  decisions 7 and 26), not codecs'. base58 does not stream natively (every output digit depends on
  the whole input); it streams through `buffered` (owner decision 19, D20).
- **base64** (`base64.hpp`): `formats::base64` (section 4, `padding::written` by default) and
  `formats::base64url` (section 5, `padding::omitted` by default, as JOSE and document's policy
  write it), each with the other padding by option (builder's call B16: the defaults). Decode is
  canonical: no line break, no whitespace, no character of the other alphabet, padding as the
  option says, zero trailing bits.
- **bech32** (`bech32.hpp`, owner decision 27): `formats::basic_bech32<Variant, MaximumLength =
  90, Data = bech32_bytes>`, `Variant` a `bech32_variant` (`bech32` for BIP-173's checksum
  constant, `bech32m` for BIP-350's), `MaximumLength` the longest text in characters (a
  `static_assert` refuses one below 8, the shortest text: a one-character human-readable part, the
  separator and the six checksum characters; this replaces the plan's run-time check of a bad
  `maximum_length`), `Data` the data tag. `formats::bech32` and `formats::bech32m` (of the types
  `bech32_t` and `bech32m_t`) are the instances of 90 characters, as BIP-173 says, over bytes; a
  Lightning invoice or a longer NIP-19 form is read by a larger instance,
  `basic_bech32<bech32_variant::bech32, 2048>{}("lnbc")` (builder's call B18, changed by owner
  decision 27). The human-readable part is configured by a call, `formats::bech32("bc")`, and held
  in the format value (up to 83 characters, in place, so the format never dangles; builder's call
  B17). With `bech32_bytes` (the default) the data are bytes, regrouped into 5-bit groups with zero
  padding as BIP-173's `convertbits` does, and checked strictly on decode (at most 4 padding bits,
  all zero; `invalid_padding`). With `bech32_words` (`formats::bech32("bc").words()`) each element
  is one 5-bit value, a word, written and read as it is: a value above 31 on encode is
  `invalid_character`, and there is no padding to check. Decode refuses mixed case (`mixed_case`),
  a human-readable part other than the format's (`invalid_prefix`), a bad checksum
  (`checksum_mismatch`), a text past `MaximumLength` (`input_too_long`), a human-readable part
  outside 1 to 83 characters of 33 to 126 (`invalid_prefix`, a fault of the configuration when it
  is the format's, checked before any data). Encoding writes lower case. Every bound, the scratch
  and the results are in place, sized from `MaximumLength`: no form of bech32 allocates. The typed
  decode `decode<formats::bech32_t::parts_type>(formats::bech32, text)` with no human-readable part
  in the format accepts any and yields both: `bech32_parts<Data, MaximumLength>{human_readable_part,
  data}` (a `text<83>` and the data in place; the owner's `bech32_parts<Data>` takes
  `MaximumLength` as a second parameter, 90 by default, since its data is sized from it, and each
  format names its own as `parts_type`). The public name is `human_readable_part`, spelled
  out (BIP-173's "hrp" is an abbreviation), builder's call B19. `append_words_from_bytes(words,
  bytes)` appends `convertbits` from 8 to 5 with zero padding to any container with `push_back`,
  and `bytes_from_words(words, out)` regroups from 5 to 8 (`invalid_character` above 31,
  `invalid_padding` for more than 4 padding bits or a non-zero one, `output_too_small`), so that a
  segwit address is a version word followed by `append_words_from_bytes(program)` in words mode.
  Writing the version as a byte in bytes mode gives another text, the pitfall the page names. The
  segwit rules (which variant for which version, the program sizes, the networks' prefixes) and
  Lightning's fields are outside codecs, a future webcpp::bitcoin's (owner decision 27). Its
  stream encoder writes as it goes; its stream decoder holds the raw characters until `flush`
  verifies the checksum (owner decision 19, D20).
- **percent** (`percent.hpp`): `formats::percent` is `percent(boost::urls::unreserved_chars,
  boost::urls::encoding_opts{})`, and `percent(char_set, options)` takes any Boost.URL `CharSet`
  and `encoding_opts`. `encoded_size` and `encode` call `boost::urls::encoded_size` and
  `boost::urls::encode`; `decode` calls `boost::urls::decoded_size` and `boost::urls::decode`, so
  the result is Boost.URL's, byte for byte, and Boost.URL's errors map to `invalid_character` (a
  bad hex digit) and `invalid_length` (a truncated escape), builder's call B20. As Boost.URL's
  `decode`, it does not check that unescaped characters are in the `CharSet`.
- **armor** (`armor.hpp`, RFC 7468): `formats::armor` configured with a label,
  `formats::armor("PUBLIC KEY")`, held in the format value (up to 64 characters of RFC 7468's
  `label` grammar, in place; builder's call B25). Its input is the bytes (the DER), not base64: it
  writes `-----BEGIN <label>-----`, the base64 of the bytes (RFC 4648 section 4, padded) in lines
  of 64 characters with the last line shorter, and `-----END <label>-----`, each line ended by a
  line feed, the strict form of RFC 7468 section 3 (`stricttextualmsg`), which is what OpenSSL
  writes. Decode reads the strict form, each line ended by a line feed or a carriage return and a
  line feed, the final line ending optional (builder's call B26); it refuses explanatory text
  before or after the boundaries, RFC 1421's headers, whitespace inside a line and a line of base64
  longer than 64 or short before the last (`invalid_length`), a missing or malformed boundary, an
  END label other than the BEGIN label, or a label other than the format's (`invalid_prefix`), and
  base64's own errors as base64 does. The typed decode `decode<formats::armor_parts>(formats::armor,
  text)` with no label in the format accepts any and yields `armor_parts{label, data}` (a
  `text<64>` and a `std::vector<std::uint8_t>`). Encoding with no label is `invalid_prefix`. Its
  bound counts the longest label. Composable: `over<armor, Inner>` armors any bytes format's output
  (`over{formats::armor("PRIVATE KEY"), crypto::formats::pkcs8}`), and `armor` is secret when its
  input is, as every link (D11).

Changed 2026-11-30, as built (the controller's rulings of Tasks 13 to 21 and 24):

- **Decoding in place.** hex, base32 and base64 write byte `i` only after the characters it comes
  from are read, so their decode may write into the text's own storage; base58, bech32, the armor
  and percent ask that input and output do not overlap (percent's decode is Boost.URL's, which
  promises nothing of overlapping buffers). This is each format's promise, not the core's.
- **base32's padding.** A text of a valid length with its padding out of place (`MZ======`,
  `MZXW6Y==`, runs of 2, 5, 7 or 8 `=`) is `invalid_padding`; a length no encoding has is
  `invalid_length` (the plan's "invalid_length" for those runs was corrected).
- **base58's bound faults come first.** An input past `maximum_bytes` or a text past
  `maximum_characters` is `input_too_long` by its public length before any read, and then the only
  fault; a decoded payload past `maximum_bytes` is found after the conversion by the result's
  public length, and reported after the text's characters and length and before its checksum. This
  is an exception to the lowest-value rule (B23). base58's public path derives from Bitcoin Core's,
  so the library ships `LICENSE-BITCOIN.txt`, Bitcoin Core's MIT notice, named by `base58.hpp`
  (pre-flight F22); hex and base64 are written from the mask algorithm over secure's blocks,
  libsodium cited as reference only.
- **bech32's encode faults** (no human-readable part, a text past `MaximumLength`, a word above
  31 in words mode) are its `encode_fault` (D3), found in every form before any `prepare`; its
  `encoded_size` is `SIZE_MAX` past `MaximumLength` and 0 with no human-readable part. Its stream
  codec publishes `maximum_hold = MaximumLength` (D20).
- **percent's `%`** is always removed from the `CharSet`, Boost.URL's precondition: a `%` is
  written `%25` whatever the set holds. A truncated escape holding a non-hex digit (`%g`) is
  `invalid_character`, the lowest value, in both forms (pre-flight F26).
- **The armor's errors, in their order** (an exception to B23, since the structure is public and
  is read before the payload): a fault of a boundary, `invalid_prefix` (explanatory text before
  or after the boundaries, a first line that is no BEGIN line, a last line that is no END line
  with the BEGIN line's label, a label empty, over 64 characters, outside RFC 7468's grammar or
  other than the format's); then a fault of the lines, `invalid_length` (a payload line longer
  than 64 characters or short before the last, an empty line, RFC 1421's headers and their empty
  line, a space added to a line); then base64's own faults over the payload's symbols, the lowest
  value first (a space in place of a symbol, or on the last line, `invalid_character`). Exactly one
  armor is decoded: two armors back to back are one text whose payload holds the first END and the
  second BEGIN lines, `invalid_length`. The armor of no bytes is the two boundary lines, as
  OpenSSL's `PEM_write_bio` writes. A label given to the call that is no label is a fault of the
  configuration, `invalid_prefix` before anything is read; encoding with no label is the armor's
  `encode_fault`.

### D14. Errors

`codecs::error` is a `boost::system` error code enumeration with fixed values, never reused:
`invalid_character = 1`, `invalid_length = 2`, `invalid_padding = 3`, `checksum_mismatch = 4`,
`invalid_prefix = 5`, `mixed_case = 6`, `output_too_small = 7`, `input_too_long = 8`
(builder's call B21: the eighth, the owner's "..."). An input with several faults reports the
one with the lowest value (B23), a fault of the format's configuration winning over them all, and
then a fault of the format's encode (D3); base58's bound faults, the armor's structure and the
outer link of an `over` decode come before the lowest-value rule (B23's exceptions, changed
2026-11-30, as built). Its category is named `webcpp.codecs`, has a
fixed identity and no mutable state, and every value has a message. The buffer forms refuse an
output shorter than the exact size with `output_too_small` and write nothing on any error.

The streaming decisions add no error value (owner decision 16): a stream's flow state
(`codecs::flow`, D18) is not an error and is never an `error_code`. A stream reports the error the
one-shot form reports for the same whole input, B23 included; a stream receive never reports
`output_too_small`, since it writes what fits. A transformer of another library (a media
backend's) returns its own category's codes, as a value codec may (D4).

Allocation failure is not a `codecs::error` (owner decision 24): with exceptions, the allocator's
exception propagates unchanged out of the functions that allocate (D22); without them, the build's
handler decides, as for the standard containers. A data or configuration error is never an
exception, in either build.

### D15. Tests

- **Vectors:** RFC 7468's examples and, natively, OpenSSL's `PEM_write_bio` of the same DER as
  the armor's oracle; RFC 4648 section 10 for base16 (hex, upper case), base32, base32hex and base64;
  base64url and the unpadded forms derived from them; BIP-173's and BIP-350's valid and invalid
  strings (checksums, mixed case, human-readable parts, lengths, padding), and their segwit
  addresses built and read in words mode; BOLT 11's example invoice through a 2048-character
  instance (owner decision 27); Bitcoin Core's
  `src/test/data/base58_encode_decode.json`, read at run time from the superproject's submodule
  `third_party/libs/bitcoin` through the test-data target `bitcoin_base58_vectors` (changed
  2026-11-30, as built: plan ruling R8, CODING-GUIDELINES chapter 10's "never copied into a
  library: it is a submodule", over this line's earlier "copied into `test/data/` with its MIT
  notice"); for
  percent, Boost.URL's own functions on the same inputs (random bytes and every `CharSet` Boost.URL
  names) and the examples of Boost.URL's documentation.
- **Contract:** every token of D8, Boost.URL's three tokens, the default results of D9 (their
  types checked with `std::is_same_v`), the typed decodes, `over` (hex over base64 and back, a
  value codec of the test's own under base64, a secret chain), the concepts' answers and the
  refusals' messages (compile-fail tests).
- **Allocators:** an arena `std::pmr::memory_resource` that records each allocation receives
  every allocation of `tokens::return_string(std::pmr::polymorphic_allocator<char>{&arena})`,
  `append_to` and `assign_to` of `std::pmr::string` and `std::pmr::vector<std::uint8_t>`,
  `codecs::pmr::secret_string`, `codecs::pmr::secret_byte_vector`, a typed decode with an
  allocator, `buffered` and `over`'s heap intermediate given the arena, and base58's token decode
  (through the token alone, owner decision 25),
  while the global `operator new` counts none; the allocator propagation of the allocating types
  follows `std::allocator_traits` (a non-propagating allocator stays on move assignment); and every
  approved spelling without an allocator compiles to `std::allocator`'s types.
- **Streams:** for every format's stream encoder and decoder, and `buffered` over base58, the
  concatenated output equals the one-shot form's and the error is the one-shot's (B23), for every
  split of each vector into two and three chunks, for chunks of one element, for output spans of
  one element, and for random chunkings of random inputs; bech32's decoder delivers nothing before
  `flush` and nothing after a bad checksum; the protocol's states (a send refused while output is
  pending, a send and a flush after `finished`, every call after an error, `reset` from each
  state); `pipe` (hex over base64 as a stream equals `over` one-shot), `drain` with each kind of
  sink, `each` and `buffered` in place and with an allocator, `encoder(over{...})`; a call that
  reports a data error writes nothing in that call (B44); a configuration fault wins over data
  faults in both forms (B23).
- **The guard in a secret pipe:** with secure's seam defined, a `pipe` of two secret streams (and
  `each` and `buffered` over secret parts) runs every secret link's operations with DIT set, the
  guards nesting as secure's do (an inner guard finds DIT set and leaves it); the test asserts
  that, and that the count of engaged guards returns to zero after each call, rather than a count
  of one guard a call.
- **A non-byte transformer:** the test's own `packet` and `frame` structs (no byte, no character),
  a stream transformer that turns each packet into zero, one or two frames and holds one frame
  back (a B-frame's reordering), a one-shot transformer from a frame to bytes and one from a frame
  to the test's own `image` object; all satisfy the concepts; `pipe` of the frame source into
  `each(frame to bytes)` into `encoder(hex)` builds and gives the expected text, item by item;
  `each(frame to image)` turns a stream of frames into a stream of images, one element each, with
  no allocation; and `pipe(encoder(hex), the packet transformer)` stops the
  build with D19's message (a compile-fail test). This test is the contract's proof that media
  can implement it unchanged (owner decision 15).
- **Allocation:** a counting `operator new` sees zero allocations for the buffer forms, the fixed
  results, `tokens::fixed<N>`, the secret fixed results and `over` with a static bound, on every
  format, percent included; and for every native stream's `send`, `receive`, `flush` and `reset`,
  `pipe`, `drain` and `buffered` in place, after construction.
- **Wiping:** a secret result's storage, `over`'s intermediate and a decode's temporaries read zero
  after destruction, through a test seam as secure's wipe tests do; a `secure::secret<N>` encodes to
  and decodes from every format as a secret operation; a counting allocator that checks each
  buffer reads zero at `deallocate` sees every heap secret type's buffers wiped, on destruction and
  on every growth, with `std::allocator`'s interface and through `codecs::pmr` over a recording
  memory resource; a secret stream's pending state (bech32's
  hold included), `pipe`'s intermediate, `drain`'s buffer and `buffered`'s storage read zero after
  `reset`, after destruction and in the moved-from object after a move.
- **Constant time:** the own lane `constant-time` (`test/constant_time/`): memcheck with the
  secret marked undefined (ctgrind) over hex, base32, base64, bech32 and armor encode and decode,
  one-shot and stream (chunked at fixed, public boundaries), and base58's secret operation,
  MemorySanitizer
  where crypto runs it, dudect natively with its A/A control, and a planted leak (a table-indexed
  hex) that must fail, as webcpp::crypto's lane. The lane marks secrets and reads the checkers'
  shadow with test support of its own, in codecs' `test/support/` (the marks and the seam
  recorder), as secure keeps its own, to move when webcpp::core lands (O5, answered).
- **Fuzzing:** the own lane `fuzz`, one target per decoder (hex, base32, base32hex, base58, base64,
  base64url, bech32, bech32m, percent, armor) and one over `over`, each asserting no crash, no heap in the
  buffer form, and that what decodes encodes back to the same text (case folded where decode
  takes either case), seeded with the vectors and run for a bounded time. Each decoder's target
  also splits its input at points the fuzzer chooses and asserts that the stream form gives the
  one-shot form's bytes and error.

Changed 2026-11-30, as built (plan rulings R5 and R8, pre-flight F8, F10, F15, F20 and F24, the
controller's rulings of Tasks 14, 15 and 18):

- **The armor's oracle.** OpenSSL's `PEM_write_bio` runs natively on clang and gcc
  (`/webcpp/third_party//openssl`, test only; not on MSVC), and the PEM files it wrote are kept in
  `test/data/armor/`, so that every lane compares against them. BIP-173's, BIP-350's, RFC 4648's,
  RFC 7468's and BOLT 11's vectors are written in the tests with their source cited.
- **Every chunking, and random chunkings.** Every vector is split exhaustively; random inputs go
  over every chunking for the first 40 and over random chunkings beyond them (a fixed seed, both
  span sizes, public and secret).
- **The fuzz round trip** is the byte round trip always (`decode(encode(bytes)) == bytes`, and the
  one-shot and stream forms give the same bytes and error); text equality (case folded) only for
  the formats whose decode is canonical (hex, base32, base32hex, base64, base64url, base58, bech32
  and bech32m, re-encoded with the decoded human-readable part); the armor after normalising CRLF
  to LF and a missing final line feed, with the decoded label; percent against Boost.URL's
  `decode`, and `encode(decode(text))` decoding to the same bytes; `over{hex, hex}` by bytes only.
  The stream split comes from a prefix of the input the fuzzer controls (a seed: an empty send,
  chunks and spans of 1 to 16). The targets are one per decoder plus `base58_with_checksum`,
  bech32's words mode and `over`, whose heap intermediate runs over a checking `std::pmr`
  resource that poisons freed blocks. Every target is also a replay program on every lane over
  its corpus and 4096 fixed inputs.
- **The constant-time lane's programs.** The dudect program is `dudect_formats`, which the judge
  reads. Its planted leak, `dudect_planted`, is an early-exit hex validation of 64 characters
  inside a `secure::timing_guard`, as secure's and crypto's planted leaks are, so that it is found
  on every CPU the lane runs on; memcheck and MemorySanitizer keep the table-indexed planted hex.
  The stream paths are made with `codecs::secret_operation`. MSVC's arm64 run covers the timing
  and secret tests at debug, and dudect runs natively on the Mac (arm64, DIT) and on Linux, never
  as an MSVC release build.
- **No `user_globals` test** (the owner's ruling of 2026-11-26); `windows_h_before` and
  `windows_h_after` build the headers with `<windows.h>` on either side (D1).

### D16. Lanes, documentation, measurements

Every test runs on native (clang and gcc 15), wasip2, wasip3 and Emscripten, each with its
`_no_exceptions` twin; MSVC 14.3 and 14.5 and Apple clang as the other libraries; the own lanes
`constant-time` and `fuzz`; the lint. The page (`doc/`): what codecs is, one section per format (an
example, its pitfalls: base58's cost and its bound, bech32's length, percent's `CharSet`), tokens with
Boost.URL's, secrecy, composition, streams (the two concepts, the flow, the borrowed input,
`pipe`, `drain`, `buffered`, which formats stream natively, errors after `flush`), writing a
format (`codec`, `value_codec`, `is_secret`, `fixed_byte_storage`, `stream_codec`), writing a
transformer of other data (the toy frame test as the example), and the changelog. No measurement in this genesis (builder's call B22); a
later table is built from release builds only.

### D17. The conversion contract: two transformer concepts

A transformer is an object that converts elements of one type into elements of another. Its
`input_type` and `output_type` are any cv-unqualified object types: a byte, a character, a
compressed packet, a decoded frame. Every transfer, in both concepts, is a contiguous span of
elements, read from the caller's input and written into the caller's output, with a count:

```cpp
namespace webcpp::codecs {

template <class T>
concept one_shot_transformer =
    detail::transformer_types<T> &&   // std::movable<T>; input_type and output_type cv-unqualified object types
    requires(T& transformer,
             std::span<typename T::input_type const> input,
             std::span<typename T::output_type> output) {
        { transformer.transform(input, output) } -> std::same_as<result<std::size_t>>;
    };

template <class T>
concept stream_transformer =
    detail::transformer_types<T> &&
    requires(T& transformer,
             std::span<typename T::input_type const> input,
             std::span<typename T::output_type> output) {
        { transformer.send(input) } -> std::same_as<result<step>>;      // D18
        { transformer.receive(output) } -> std::same_as<result<step>>;
        { transformer.flush() } -> std::same_as<result<flow>>;
        { transformer.reset() } noexcept -> std::same_as<void>;
    };

}
```

`result<T>` is `boost::system::result<T>`, its error an `error_code` of any category (codecs' own,
or a backend's). `transform` converts the whole input at once: it writes everything and returns
the count, or writes nothing and returns an error (`output_too_small` when the output is short, as
D14's buffer forms); it may keep state between calls (a media encoder's context), since it takes
the transformer by non-const reference. A byte transformer and an object transformer are the same
shape: hex's encoder is `std::uint8_t` to `char` and moves hundreds of elements a call; a video
decoder is `packet` to `frame` and is called with a span of one (`std::span{&packet, 1}`), its
caller's frame being the one FFmpeg's `receive_frame` fills. A type may add overloads of its own
(a single `input_type const&`, for instance); the concepts require the span forms alone.

Optional members, read by the core when present and never required: `max_output_size(std::size_t
input_size)`, a bound, constexpr where it can be, and `output_size(input)`, the exact size, used by
`buffered` (D19); `static constexpr bool constant_time`, read through
`codecs::is_constant_time_v<T>`, false when absent. A transformer is secret when
`codecs::is_secret_v<T>` is true (D10's trait, which the core specializes for its own secret
transformers and a library may specialize for its). Nothing in the concepts assumes bytes,
characters, constant time or secrecy (owner decision 15).

The two concepts are independent: a type may satisfy one or both (D20's format transformers are
one-shot always and stream where the format streams natively). The helper `transformer_types` is
in `detail`, so that the public contract is the one pair (owner decision 16).

Alternatives rejected, recorded because the owner asked for the shapes to be decided here:

- **`receive(output_type&)`, one object a call.** For an object transformer a span of one is the
  same call. For bytes, `output_type` would have to be a chunk: either a view of the transformer's
  own buffer (which breaks "writes into buffers the caller provides", owner decision 20, and
  dangles at the next call) or an owning chunk (a heap allocation a call). Elements in spans serve
  both with no cost.
- **One concept pair per kind of data** (a byte stream and an object stream). `pipe`, `drain` and
  `buffered` would need each pairing, and a transformer that crosses kinds (a frame to bytes, a
  media encoder) belongs to neither. One pair over element types has no such boundary.
- **A combined step, `transform(input, output) -> {consumed, produced, status}`** (zlib's, iconv's,
  encoding_rs's). One call fewer for bytes, but owner decision 16 names FFmpeg's model, in which a
  decoder accepts a packet and then yields frames over several calls, and a combined step makes
  every caller pass an empty input or output to express one side alone.

### D18. The flow state and the stream protocol

```cpp
namespace webcpp::codecs {

enum class flow : unsigned char {
    needs_input = 1,     // everything accepted is processed: send more, or flush
    output_pending = 2,  // output is waiting: receive
    finished = 3,        // flushed and every output received: reset to start again
};

struct step {
    std::size_t count;   // elements accepted by send, or written by receive
    codecs::flow flow;   // the state after the call
};

}
```

The flow is a value beside the result, never an `error_code` (owner decision 16): "receive
again" and "send more" are the normal course of a stream. The protocol, FFmpeg's:

- A transformer starts in `needs_input`.
- **`send(input)`** in `needs_input` accepts a prefix of `input` (codecs' formats accept all of it)
  and returns how many elements it accepted, with `output_pending`, or with `needs_input` when what
  it accepted was absorbed into its pending state and produced nothing yet. In any other state it
  accepts nothing and returns `{0, state}`: `output_pending` means receive first and send the same
  input again (FFmpeg's `EAGAIN`), `finished` means the stream ended (FFmpeg's `EOF`); after `flush`
  nothing is accepted until `reset`.
- **The input is borrowed.** The elements `send` accepted stay the caller's, alive and unchanged,
  until the transformer next reports `needs_input` or `finished`, or is reset or destroyed. The
  transformer reads them during `receive`, so that it converts straight from the caller's input
  into the caller's output with no copy and no buffer of its own (owner decision 20). A
  transformer that copies what it needs (a media backend that references a packet) may release it
  sooner; the rule binds the caller.
- **`receive(output)`** writes up to `output.size()` elements and returns how many, with
  `output_pending` (more is waiting; the span was filled), `needs_input` (everything accepted is
  processed; more needs more input or `flush`) or `finished` (flushed, and every output delivered).
  An empty span returns `{0, state}`. A transformer may produce zero, one or many outputs from one
  input, and output after later inputs (B-frames).
- **`flush()`** ends the input; what is still borrowed is processed by the receives that follow. It
  returns `output_pending` while output remains and `finished` when none does. A second `flush`
  returns the state.
- **Errors.** A fault of the data is reported once, after `flush`, by the first call that has
  processed the whole input: `flush` itself when nothing was still borrowed, otherwise the
  `receive` that reaches the end. It is the error the one-shot form reports for the same whole
  input (D14, B23). A call that reports a data error writes nothing in that call (coordinator
  ruling, B44): the first call that processes the end of the input (`flush`, or the `receive` that
  follows it while input is still borrowed) runs the verdict over everything still borrowed before
  it writes, so the tail's output is held back until the verdict passes; the carries it holds
  meanwhile are wiped when the operation is secret. A fault of the format's configuration (a bad
  human-readable part, a bad label, a bad option), which depends on nothing secret, is checked
  before any data, by the first call, and wins over every data error, in the stream form as in
  the one-shot form (coordinator ruling, B23). After an error every call returns it until `reset`,
  and nothing more is delivered. Output delivered by earlier calls is the caller's to discard, and
  to wipe in a secret operation; bech32's decoder holds everything, so it delivers nothing before
  its verdict (D20). `each` (D19), whose
  items are independent, reports an item's error with that item instead, by the `receive` that
  transforms it.
- **`reset()`** returns the transformer to `needs_input` with nothing borrowed, nothing pending and
  no error; in a secret operation it wipes the pending state (D21). A moved-from transformer is in
  the state `reset` leaves.

The protocol is FFmpeg's without naming it, so that webcpp::media (a non-goal here, owner decision
15) wraps `avcodec_send_packet` and `avcodec_receive_frame` with no change to codecs. The wrapper
maps FFmpeg's codes onto the contract:

| FFmpeg | The wrapper's stream transformer |
| --- | --- |
| `avcodec_send_packet` returns 0 | `send` returns `{1, output_pending}` |
| `avcodec_send_packet` returns `AVERROR(EAGAIN)`: read output first | `send` returns `{0, output_pending}` |
| `avcodec_receive_frame` returns 0 | `receive` returns `{1, output_pending}` |
| `avcodec_receive_frame` returns `AVERROR(EAGAIN)`: send more input | `receive` returns `{0, needs_input}` |
| `avcodec_receive_frame` returns `AVERROR_EOF`: fully flushed | `receive` returns `{0, finished}` |
| `avcodec_send_packet(context, nullptr)`: enter draining | `flush()` |
| `avcodec_send_packet` returns `AVERROR_EOF` after draining began | `send` returns `{0, state}` (`output_pending` or `finished`) |
| `avcodec_flush_buffers` | `reset()` |
| any other negative `AVERROR` | an error of the wrapper's own category |

FFmpeg reports "read output first", "send more input" and "finished" through error codes;
codecs keeps them in `flow` and leaves `result`'s error for real faults (owner decision 16).
WebCodecs' `decode` and output callback, and libwebp's incremental decoder, map the same way.

Changed 2026-11-30, as built: the bytes a decoder delivered before an error are not a result, and
the caller discards them (wipes them, in a secret operation); every format's decoder documents it.
The padded base64 and base32 decoders hold the bytes of a group's last places until the next
character or `flush` (D12), so a stream that has delivered less than the text seems to give is
waiting, not stuck. A fault of the configuration is found when the transformer is made and is
reported by every call from the first, `reset` included, since `reset` keeps the configuration.

A typical loop, with `drain` (D19):

```cpp
auto encoder = codecs::encoder(codecs::formats::base64);
for (std::span<std::uint8_t const> chunk : chunks) {
    if (auto sent = encoder.send(chunk); !sent) return sent.error();  // accepts all: codecs' formats do
    if (auto drained = codecs::drain(encoder, write_to_socket); !drained)
        return drained.error();                       // stops at needs_input: the chunk is free again
}
if (auto flushed = encoder.flush(); !flushed) return flushed.error();
return codecs::drain(encoder, write_to_socket);       // stops at finished
```

### D19. Composition by types: `pipe`, `drain`, `each`, `buffered`

No transformer carries an encoder or decoder tag (owner decision 17); what composes is decided by
`input_type` and `output_type` alone. Two element types are compatible when they are the same, or
when both are one-byte character or byte types (`char`, `unsigned char`, which is
`std::uint8_t`, and `std::byte`), which are viewed as each other with no copy, as `over` reads text
as bytes (D11). The rule is `detail::compatible_elements<From, To>`.

- **`codecs::pipe(first, second)`** takes two stream transformers by value and returns
  `codecs::piped<First, Second, Capacity>`, a stream transformer of `First::input_type` to
  `Second::output_type`. It compiles only when `First::output_type` is compatible with
  `Second::input_type`; otherwise a `static_assert` in the core names both types and says that the
  first's output is not the second's input. `send` goes to `first`; `receive` moves `first`'s
  output into an in-place intermediate of `Capacity` elements, sends it to `second` (which borrows
  it until it reports `needs_input`) and receives `second`'s output into the caller's span, as
  often as the span has room; `flush` flushes `first`, and `second` once `first` is finished;
  `reset` resets both; the first error of either is the pipe's. `pipe(a, b, c)` is
  `pipe(pipe(a, b), c)`. The pipe is secret when either part is, constant time when both are.
  `Capacity` is `codecs::default_capacity_v<Element>` (512 bytes of elements, at least one), or
  `pipe(first, second, codecs::capacity<N>)`.
- **`codecs::drain(transformer, sink)`** receives until the transformer reports `needs_input` or
  `finished`, calls `sink(std::span<output_type const>)` with each non-empty piece and returns
  `result<flow>`, the state it stopped at. The sink is a template parameter called directly (no
  `std::function`), returning `void` or `result<void>`; a sink's error stops the drain and is
  returned. The pieces go through an in-place buffer of `default_capacity_v` elements, or
  `capacity<N>`, or a span the caller passes as the third argument; drain's own buffer is wiped
  before it returns when the transformer is secret.
- **`codecs::buffered(transformer)`** makes any one-shot transformer a stream transformer of the
  same types: `send` copies what it accepts into its storage (so it never borrows, and returns
  `needs_input`), `flush` runs `transform` over the whole input into its output storage, and
  `receive` delivers that output. In place, `buffered(transformer, codecs::capacity<N>)` holds `N`
  input elements and `T::max_output_size(N)` output elements, which `T` must state as a constant
  expression; an input past `N` is accepted, counted and reported at `flush` as `input_too_long`.
  On the heap, `buffered(transformer)` or `buffered(transformer, allocator)` (the class is
  `buffered<T, Allocator = std::allocator<typename T::input_type>>`, the in-place form being
  `buffered<T, capacity_t<N>>`; the allocator is rebound for the output through
  `std::allocator_traits`, owner decision 23) grows its input storage as it accepts, wiping the
  old buffer before it is returned when secret, and sizes its output by `output_size` or
  `max_output_size` when `T` states one, otherwise by doubling while `transform` reports
  `output_too_small`; `reset` wipes when secret and keeps the memory for the next stream. It is
  the only transformer of codecs that may allocate, and only in `send` and `flush`: a conversion
  that cannot stream has the whole input as its minimal state (owner decision 20), and owner
  decision 23 gives that heap form its allocator.
  It is secret when `T` is, and its storage is wiped as D21 says.

- **`codecs::each(transformer)`** makes a one-shot transformer a stream transformer that applies it
  to each input element on its own, as a whole unit: a decoded video frame to a WebP image, the
  stream of frames becoming a stream of images, with nothing accumulated. `send` accepts one
  element at a time (`{1, output_pending}`, borrowed until the item is delivered); `receive`
  transforms the borrowed item straight into the caller's span when `T` states
  `max_output_size(1)` and the span has that room, and otherwise into its own storage for one
  item's output, delivered in pieces; `flush` has nothing to gather and returns `finished` once the
  last item is received. A `receive` never writes from two items, and `completed_items()` counts the
  items fully delivered, so a caller whose output is bytes (a WebP file a frame) sees each
  boundary; an output of one object an item (an image type) sees it as one element. An item's
  error is reported by the `receive` that transforms it (D18). A caller's short span is never an
  error: `each` holds the item's output and delivers it over several receives, returning
  `output_pending` (coordinator ruling, B46). That storage is in place,
  `each(transformer, capacity<N>)` (`each<T, capacity_t<N>>`), which requires `T` to declare
  `max_output_size` as a constant expression and `N >= T::max_output_size(1)`, a `static_assert`
  naming the fix (declare `max_output_size`, raise `N`, or pass an allocator) otherwise, and then
  allocates nothing; or from an allocator, `each(transformer, allocator)`
  (`each<T, Allocator = std::allocator<typename T::output_type>>`, owner decision 23), the only
  form for a `T` with no constant `max_output_size`, which grows as `buffered`'s output does
  (by `output_size` or `max_output_size` when stated, otherwise by doubling while `transform`
  reports `output_too_small`).
  It is secret when `T` is, and wipes its item storage as D21 says.

`each` and `buffered` are the two meanings of "a one-shot transformer as a stream", per item and
accumulating, and are two names rather than one adapter with a policy (builder's call B42): they
differ in what an element is (a unit or a piece of one input), in when an error is reported (with
its item, or after `flush`), in what they store (one item's output, or the whole input and
output) and in what they cost, and the name at the call site says which one the code pays for. A
policy parameter (`codecs::as_stream<T, codecs::per_item>`) would put two contracts behind one
name and let a default hide the accumulation.

`pipe` composes stream transformers only: a one-shot argument stops the build with a message that
names `codecs::each` and `codecs::buffered`, so that buffering the whole input is always written in the code
(builder's call B31). Two one-shot format links compose as before with `over` (D11).

Changed 2026-11-30, as built (the controller's rulings of Tasks 9 to 12, 19 and 24):

- **`piped`'s move window.** `second` may borrow the intermediate (D18), so a pipe is not
  copyable and must not be moved between a `receive` that reports `output_pending` and the next
  call that reports `needs_input` or `finished`, unless it has reported an error (it then calls
  `second` no more until `reset`); a `BOOST_ASSERT` checks it. Every other move takes the parts and
  the intermediate's elements `second` has not taken, and leaves the moved-from pipe as `reset`
  does. The precondition reaches the public factories through `encoder(over{...})` and
  `decoder(over{...})`, whose streams are such pipes (D11, D20), and their references say so.
  `piped` checks the compatibility of its elements itself, so that a `piped<A, B, N>` named
  directly is refused as `pipe` is; a pipe's calls are `noexcept` when its parts' are.
- **`drain`** returns `output_too_small` when output is pending and its buffer takes none of it.
- **`each` and `buffered` over a format's transformer** report that transformer's configuration
  fault from their first call, as the transformer does, and keep it after `reset`.
- **The in-place forms' refusals.** `capacity<0>` stops the build; `buffered(t, capacity<N>)`
  stops the build when `T::max_output_size(N)` saturates; `each` in place requires `N >=
  T::max_output_size(1)` (B46). A static `max_output_size` is read at the capacity it is asked for
  (`has_constant_max_output_size<T, N>`); a transformer whose bound depends on its object (a
  configured format) is sized at run time by the heap form's rule.
- **The heap forms' construction is `noexcept`**: it copies the allocator, which
  `[allocator.requirements]` forbids to throw; only `send`, `receive` and `flush` allocate (D22).

### D20. The formats as transformers: `encoder`, `decoder`, `stream_codec`

`codecs::encoder(format)` and `codecs::decoder(format)` (owner decision 18) return
`codecs::format_encoder<Format, Options>` and `codecs::format_decoder<Format, Options>`, the core's
classes over a format's codec. The encoder's `input_type` is `std::uint8_t` and its `output_type`
`char`; the decoder's are the reverse.

- Each is a `one_shot_transformer` always: `transform` is `codec<F>::encode` (or `decode`) into the
  buffer, with `max_output_size` and `output_size` from `codec<F>`'s sizes (D3, D6).
- Each is also a `stream_transformer` when the format's header specializes
  `codecs::stream_codec<Format>`, declared and never defined by the core, as `codec` is:

  ```cpp
  template <> struct stream_codec<formats::hex_t> {
      template <stream_options Options> class encoder;  // a stream_transformer, std::uint8_t to char,
      template <stream_options Options> class decoder;  // constructed from formats::hex_t const&
  };
  struct stream_options { bool secret = false; std::size_t capacity = 0; };  // a structural type
  ```

  The core's class holds the format's stream state and forwards the four calls; its stream members
  are constrained on that specialization, so a format without one gives a one-shot transformer.
- `codecs::encoder(format, codecs::secret_operation)` makes the transformer secret (D21): a stream
  of byte spans carries no secrecy in its type, so the caller says it, as `tokens::secret` says it
  for a one-shot result (D8). `codecs::decoder(format, codecs::capacity<N>)` sets the hold of a
  format whose decoder holds (bech32's, in characters, B47); for any other format it stops the
  build. Both arguments
  may be given, in either order.
- base58 has no `stream_codec` (no instance of `basic_base58` has one): `codecs::encoder(formats::base58)` is one-shot, and
  `codecs::buffered(codecs::encoder(formats::base58))` streams it (owner decision 19). Passing the
  one-shot transformer to `pipe` or `drain` stops the build with the message naming `buffered`.
- A value codec's format has no transformer: typed values are whole. `encoder` of one stops the
  build with a message that says so.
- `encoder(over{outer, inner})` and `decoder(over{outer, inner})` are `format_encoder` and
  `format_decoder` of the `over` format, one-shot always and streaming through an inner `pipe` of
  the links when both stream natively (D11, B43).

Each native stream converts as its one-shot form does, with the minimal pending state below and
nothing else (the caller's input is borrowed, D18):

| Format | The encoder holds | The decoder holds |
| --- | --- | --- |
| hex | one character of a pair the output had no room for | one digit of a pair, the error mask |
| base32, base32hex | up to 4 bytes of a group, up to 8 characters not yet received | up to 7 characters of a group, the padding seen, the error mask |
| base64, base64url | up to 2 bytes of a group, up to 4 characters not yet received | up to 3 characters of a group, the padding seen, the error mask |
| percent | up to 2 characters of an escape not yet received | up to 2 characters of an escape, the lowest error seen |
| armor | its place in the boundary lines (from the format's label), the column, base64's encoder state | its place in a line and a boundary, the label compared so far, the column, base64's decoder state, the error mask |
| bech32, bech32m | its place in the human-readable part and separator, up to 4 bits of a group, the checksum's state, the 6 checksum characters at `flush` | the hold of raw characters, the case seen, the error mask |

- **percent** has no streaming function in Boost.URL; its stream form applies the same `CharSet`
  and `encoding_opts` character by character, and its tests take Boost.URL's one-shot functions as
  the oracle on every chunking (D15).
- **armor** writes `-----BEGIN <label>-----` from its first output, the base64 lines as it goes, and
  the last line with the END boundary at `flush`. Its decoder with no label in the format accepts
  any, and gives it by `label()` after a successful `flush`, as `armor_parts` does.
- **bech32**'s encoder writes the human-readable part and the data as it goes and the checksum at
  `flush`. Its decoder holds the raw characters in place until `flush` and delivers nothing before
  the checksum is verified (owner decision 19): the separator is the last `1` of the text and the
  checksum covers the human-readable part, so neither is known before the end. At `flush` it finds
  the separator, checks the human-readable part, the characters and the checksum, then regroups
  the data into bytes (or delivers the words, in words mode) and delivers them. So for bech32
  `capacity<N>` counts characters, the one place where a capacity is not in elements of the output
  (coordinator ruling, B47). The default hold is the format's `MaximumLength` characters, 90 for
  `formats::bech32` (owner decision 27); `decoder(format, codecs::capacity<N>)` holds `N`, which
  may not exceed `MaximumLength` (a `static_assert`: a larger hold could hold nothing the format
  accepts), and Lightning's invoices and NIP-19's longer forms are read by a larger instance. A
  text past the smaller of the format's `MaximumLength` and the hold is `input_too_long`, reported
  at `flush` with the other faults (B23). With no human-readable part in the format the decoder accepts any and gives it by
  `human_readable_part()` after a successful `flush`.

Changed 2026-11-30, as built (the controller's rulings of Tasks 11, 12, 16 and 18):

- **`maximum_hold`.** A stream codec whose decoder holds (`static constexpr bool holds = true`)
  may publish `static constexpr std::size_t maximum_hold`, the longest hold (bech32's is its
  `MaximumLength`). `decoder(format, capacity<N>)` checks `N` against it first, in one
  `static_assert` with the format's message, before the decoder type is named, so that a hold
  too large stops the build with one error; the class's own `static_assert` stays as a backstop.
- **The table's base32 and base64 rows**: a padded decoder also holds the bytes of a group's
  places that can be `=` in the last group until the next character or `flush` (D12).
- **Secret transformers** (`secret_operation`) of a format are move-only, hold the engaged guard
  around each call and wipe their state as D21 says; their one-shot `transform` runs the format's
  secret arithmetic, so that `buffered(encoder(base58, secret_operation), capacity<N>)` is
  base58's constant-time stream.
- **A configured link inside `over`'s stream** reports its configuration fault from the chain's
  first call (D11, D18).

### D21. Streams: memory, secrecy and constant time

- **No heap** (owner decision 20): every native stream transformer, `pipe`, `drain`, and `each`
  and `buffered` with a capacity allocate nothing in any call; their state is in place and the
  conversion reads the caller's input and writes the caller's output. The counting `operator new`
  checks it (D15).
- **No virtual call and no `std::function`** (owner decision 22): `pipe` and `buffered` hold their
  parts by value and `drain` calls its sink as a template parameter; nothing is type-erased.
- **Secrecy.** A transformer is secret when it was built with `secret_operation`, or when a part of
  it is (`pipe`, `each`, `buffered`). A secret transformer is move-only, as the secret results are (D10);
  each of its calls holds an engaged `secure::timing_guard`, which nests with its parts' guards
  (a `pipe`'s call holds its own and its secret links hold theirs, as secure's guards nest); and its pending state (the carries,
  the error mask, bech32's hold, `pipe`'s intermediate, `buffered`'s storage) is wiped by
  `secure::erase_secret` on `reset`, on destruction, and in the moved-from object on a move.
  `drain`'s buffer is wiped before `drain` returns.
- **Constant time** carries over (owner decision 20, D12): in each call the work depends on the
  sizes of the spans and of the pending state, which are functions of the chunk sizes, and these
  are public, as the input's length is; no table is indexed and no branch taken on a data element;
  the error mask is accumulated across all calls and passed to `secure::declassify` once, before
  the single branch that reports it after `flush` (D18). A stream form is constant time exactly
  when its format's one-shot form is (`is_constant_time_v`); `buffered` over a secret base58
  encoder runs base58's secret conversion at `flush`.

### D22. Allocators

Owner decision 23, in the standard library's style:

```cpp
namespace webcpp::codecs {
template <class Allocator = std::allocator<char>>         class basic_secret_string;
template <class Allocator = std::allocator<std::uint8_t>> class basic_secret_byte_vector;
using secret_string      = basic_secret_string<>;
using secret_byte_vector = basic_secret_byte_vector<>;
namespace pmr {
using secret_string      = basic_secret_string<std::pmr::polymorphic_allocator<char>>;
using secret_byte_vector = basic_secret_byte_vector<std::pmr::polymorphic_allocator<std::uint8_t>>;
}
template <one_shot_transformer T, class Storage = std::allocator<typename T::input_type>> class buffered;
template <one_shot_transformer T, class Storage = std::allocator<typename T::output_type>> class each;
    // Storage: an allocator (the heap form), or capacity_t<N> (in place, no allocator; buffered(t, capacity<N>))
template <format Outer, class Inner, class Allocator = std::allocator<std::uint8_t>>      struct over;

namespace tokens {
return_string_t<> return_string;                                   // std::string
template <class Allocator> auto return_string(Allocator const&);   // std::basic_string<char, std::char_traits<char>, Allocator>
template <class Traits, class Allocator> auto append_to(std::basic_string<char, Traits, Allocator>&);
template <class Allocator> auto append_to(std::vector<std::uint8_t, Allocator>&);  // decode only
// assign_to: the same two overloads
secret_t<> secret;                                                 // secret_text<N> or secret_string
template <class Allocator> auto secret(Allocator const&);          // secret_text<N> or basic_secret_string<Allocator>
}
// typed decode into a heap type: decode<V>(format, input) and decode<V>(format, input, allocator)
}
```

(`return_string` and `secret` are each an object that is also callable with an allocator, so that
the approved spelling `tokens::return_string` stays a value; builder's call B40.)

- **Only what allocates takes an allocator.** The heap results, the heap secret types, `buffered`,
  `each` (when an item's output outgrows its storage) and
  `over`'s heap intermediate. base58 takes none: its scratch is in place, sized by its template
  (owner decision 25). The native stream transformers, `pipe`, `drain`, `text<N>`, `bytes<N>`, the
  secret fixed results and the buffer forms allocate nothing and take none.
- **The standard library's rules.** An allocator is used through `std::allocator_traits`: rebound
  to the element it allocates, constructed and destroyed through it, and propagated on copy, move
  and swap as `propagate_on_container_copy_assignment`, `..._move_assignment` and `..._swap` say;
  `get_allocator()` on every allocating type; a move between unequal allocators that do not
  propagate copies the bytes into the target's memory and wipes the source's.
- **Wiping with any allocator.** A heap secret type, `buffered` when secret and `over`'s secret
  intermediate erase every byte with `secure::erase_secret` before `deallocate`, including the old
  buffer when they grow and when an arena would never reuse it, so that no allocator, a
  monotonic arena included, is handed a buffer holding a secret.
- **When an allocator fails** (owner decision 24, closing O7). With exceptions, its exception
  propagates out of codecs unchanged. The functions that may allocate are not `noexcept`: the
  token and typed forms whose result is a heap type, `basic_secret_string` and
  `basic_secret_byte_vector`'s growing members and copies by `clone()`, `buffered` and `each` with
  an allocator (`send`, `receive` and `flush`), `over`'s exact sizes, encode and decode with a
  heap intermediate, and the core's buffer forms over such an `over` (plan ruling R3, pre-flight
  F17), and the returning tokens' `prepare`. (Changed 2026-11-30, as built, by the controller's
  rulings of Tasks 10 and 24, which read owner decision 24 literally: "allocating functions not
  `noexcept`, every other `noexcept`". The heap forms' construction of `buffered` and `each` was
  on this list and is `noexcept`: it copies the allocator, which may not throw; `over`'s sizes and
  buffer forms joined it. Where a function runs a part's code, its `noexcept` is conditional on
  that part's: `piped` on its parts' calls, `each` and `buffered` on `T`'s `transform`, the
  factories on the format's copy.)
  Every other function, the buffer forms, the native streams, `pipe`, `drain`, and `each` and
  `buffered` in place included, stays `noexcept`. The guarantees: a token is untouched by a failed
  operation (D8); a heap secret type's growth keeps the old buffer whole until the new one exists,
  so a failed growth leaves the value as it was; a `send` to `buffered` or `each` that throws
  accepts nothing and leaves the stream as it was; a `flush` or `receive` that throws leaves the
  stream valid and resettable; and every secret buffer the failed operation held (a temporary, an
  intermediate, the new buffer of a growth) is wiped by `secure::erase_secret` on the way out,
  through a scope guard, so the exception leaks no secret. Without exceptions, the failure follows
  the build's handler (`boost::throw_exception`'s, or the allocator's own), as the standard
  containers' does; codecs adds no handling, adds no throwing convenience API, and puts nothing
  behind `WEBCPP_CODECS_NO_EXCEPTIONS` for it.
- **No allocator given, nothing changes.** Every default is `std::allocator`, and every approved
  spelling compiles and means what it meant.
- **The heap secret types, as built** (changed 2026-11-30, the controller's ruling of Task 5):
  their default constructor is not `explicit` and a separate `explicit` constructor takes the
  allocator, as the standard containers after LWG 2193; they have a member `swap` and a free
  `swap` that exchange the allocators when `propagate_on_container_swap` says so, and otherwise
  require equal allocators, the standard containers' precondition, which their reference states;
  their elements (`char`, `std::uint8_t`) are written in place with no call of the allocator's
  `construct`, as `std::basic_string` does. A growth allocates the new buffer before it touches
  the old one, so a failed allocation leaves the value as it was with no scope guard to run.
- **Why** (recorded from the owner): webcpp's libraries (trystero, idna, lexical, pratt) use
  `std::pmr`; a template `Allocator` parameter serves `std::pmr::polymorphic_allocator` and static
  allocators alike with no virtual call, which a `std::pmr::memory_resource*` alone would not
  (the zero-overhead guideline); webcpp::media will follow the same pattern for its pools of
  frames and packets, and the transformer concepts need nothing for it, since a transformer that
  allocates takes its allocator in its own constructor.

## Builder's calls

Settled while reading the genesis as a builder would; the plan may change them without returning
to the owner.

- **B1:** no `formats.hpp` that includes every format; a program includes what it names.
- **B2:** formats are `inline constexpr` values configured by a call, as crypto's (D2).
- **B3:** a value codec states its output's kind with `output_kind` (D4).
- **B4:** `codec<F>::decoded_size` is the format author's, not a free function (D6).
- **B5:** a string literal is a `std::string_view`, its size not static (D7).
- **B6:** codecs' tokens are tags turned into the direction's concrete token (D8).
- **B7:** the default token is `tokens::automatic` (D8).
- **B8:** `text<N>` and `bytes<N>`'s members, `view()` and the deleted rvalue conversion (D9).
- **B9:** `fixed_byte_storage<T>` lets a library's fixed type be a decode's target (D9).
- **B10:** the heap bytes type is `secret_byte_vector`, beside the owner's `secret_string` (D10).
- **B11:** secure's timing guard is engaged for secret operations only (D12).
- **B12, B13:** hex and base32 decode either case.
- **B14:** base58's alphabets are Bitcoin's, Ripple's and Flickr's (types since owner decision 25,
  `bitcoin_alphabet`, `ripple_alphabet` and `flickr_alphabet`).
- **B15 (changed by owner decision 25):** was "no cap on its length"; base58's bound is its
  template's `MaximumBytes`, 100 for the named instances, `maximum_characters` derived from it,
  `input_too_long` past either (D13).
- **B16:** base64 pads by default, base64url does not.
- **B17, B19:** bech32 holds its human-readable part in place and spells the name out as
  `human_readable_part`.
- **B18 (changed by owner decision 27):** was "defaults `maximum_length` to 90", a run-time value;
  the maximum length is `basic_bech32`'s template parameter `MaximumLength`, 90 for
  `formats::bech32` and `formats::bech32m`, a larger instance named by the caller (D13).
- **B20:** percent's errors map to `invalid_character` and `invalid_length`.
- **B21:** the eighth error value is `input_too_long`.
- **B22:** no measurement in the genesis.
- **B23:** when an input has several faults of its data, the error reported is the one with the
  lowest value of `codecs::error`, so that the verdict does not depend on where the faults are
  (D12, D14). A fault of the format's configuration (a bad human-readable part, a bad label, a bad
  option) is checked before any data, in the one-shot and the stream forms, and wins over every
  data error; the lowest-value rule orders data errors only (coordinator ruling, 2026-11-25).
  Changed 2026-11-30, as built: a fault of the format's encode (`encode_fault`, D3) comes next,
  before the size check, whatever the input's size; and three orders stand outside the
  lowest-value rule, each because what is checked first is public: base58's bound faults (an
  input or text past the bound is the only fault reported; a decoded payload past the bound comes
  after the characters and the length and before the checksum), the armor's structure (its
  boundaries, `invalid_prefix`, then its lines, `invalid_length`, then base64's faults of the
  payload by the lowest value; D13 gives the exact mapping), and `over`'s decode (the outer
  link's error, then the inner link's).
- **B24:** base58 states `constant_time_when_secret` beside `constant_time` (D12).
- **B25:** the armor holds a label of up to 64 characters in place (D13).
- **B26:** the armor writes line feeds and reads line feeds or carriage return and line feed (D13).

Added with the owner's decisions of 2026-11-25:

- **B27:** every transfer of both concepts is a span of elements with a count, for bytes and for
  objects alike, rather than `receive(output_type&)` or a concept pair per kind of data (D17).
- **B28:** `send` borrows its input until the transformer reports `needs_input`, so that a native
  stream converts from the caller's input to the caller's output with no buffer of its own (D18).
- **B29:** a fault of the data is reported once, after `flush`, and is the one-shot form's error;
  a fault of the configuration alone, at the first call (D18).
- **B30:** the names `flow` (`needs_input`, `output_pending`, `finished`) and `step` (`count`,
  `flow`), one struct for `send` and `receive` (D18).
- **B31:** `pipe` takes stream transformers only; a one-shot link is lifted by `each` or `buffered`
  in the caller's code (D19).
- **B32:** the default in-place capacity of `pipe`'s intermediate and `drain`'s buffer is 512
  bytes of elements, at least one element; the plan may tune it from release measurements (D19).
- **B33:** one tag, `codecs::capacity<N>`, sets every in-place size: `pipe`, `drain`, `buffered`
  and bech32's hold (D19, D20).
- **B34:** `buffered` has a heap form beside the in-place one, allocating in `send` and `flush`
  only (D19), which owner decision 23 confirms by giving it an allocator.
- **B35:** `encoder(format)` and `decoder(format)` return one type per format that is a one-shot
  transformer always and a stream transformer when the format streams natively, rather than a
  second pair of names for the one-shot objects (D20).
- **B36:** a stream is made secret by the tag `codecs::secret_operation` (D20, D21).
- **B37:** the second specialization point `stream_codec<Format>`, with `encoder` and `decoder`
  templates over a structural `stream_options` (D20).
- **B38:** the concepts' shared requirements and the compatibility of element types are in
  `detail`; secrecy of a transformer reuses `is_secret`, constant time is an optional member read
  by `is_constant_time_v` (D17, D19).
- **B39:** bech32's and the armor's stream decoders give the human-readable part and the label by
  a member after a successful `flush` (D20).
- **B40:** `tokens::return_string` and `tokens::secret` stay values and become callable with an
  allocator; the typed decode takes the allocator as a trailing argument (D8, D9, D22). Its third
  clause, base58's token decode taking its scratch from the token's `get_allocator()`, is gone:
  that scratch is in place (owner decision 25).
- **B41:** `over`'s allocator is a third, defaulted template parameter held in the format value,
  deduced from `over{outer, inner, allocator}` (D11, D22).
- **B42:** two adapters, `each` (per item) and `buffered` (accumulating), rather than one with a
  policy (D19).
- **B43:** `encoder(over{...})` and `decoder(over{...})` are a format's transformer like any other,
  streaming through an inner `pipe` (D11, D20; coordinator ruling, 2026-11-25).
- **B44:** a call that reports a data error writes nothing in that call; the verdict runs over the
  remaining borrowed input before the tail is written (D18; coordinator ruling, 2026-11-25).
- **B45:** the armor's structure and label are public; only its base64 payload is decoded in
  constant time (D12; coordinator ruling, 2026-11-25).
- **B46:** `each` in place requires a constant `max_output_size` and `N >= max_output_size(1)`;
  otherwise only the allocator form exists; a short span is never an error (D19; coordinator
  ruling, 2026-11-25).
- **B47:** bech32's stream decoder holds raw characters, its `capacity<N>` counts characters, and
  its default hold is 90, the format's default `maximum_length` (D20; coordinator ruling,
  2026-11-25). Since owner decision 27 the default hold is the format's `MaximumLength`.

## Risks / Trade-offs

- [codecs cannot be built before webcpp::secure lands] -> secure is small and ordered first
  (owner decision 14); codecs' first task checks that secure's target and headers are there.
- [A secret base58 is slower than Bitcoin Core's] -> it runs the whole quadratic conversion with no
  early exit, only for secret operations; base58's secrets (WIF, extended keys) are under 100
  bytes.
- [Constant-time hex and base64 are slower than table lookups] -> a few operations a byte,
  measured by libsodium for years; the formats a program uses for bulk public data (percent,
  base58) are not affected.
- [A fixed result's capacity is a bound, larger than the text for options that shorten it
  (base64 without padding)] -> a handful of bytes in place; the size is exact.
- [Boost.URL's tokens receive decoded bytes as a `std::string`] -> that is Boost.URL's model for
  every result; codecs' own tokens give `std::vector<std::uint8_t>`.
- [base58 is quadratic] -> its bound caps the cost a text from outside can force (100 bytes and 137
  characters for `formats::base58`, owner decision 25); a caller who names a larger instance takes
  its cost and its scratch in place, on the stack, which the page says; the fuzz target runs past
  the bound.
- [A program's base58 checksum is not constant time] -> the concept checks its shape and
  `noexcept`, not its timing; the page says that `compute` runs on secrets and must be constant
  time, and hash's double SHA-256 is (owner decision 26).
- [crypto's approved `formats` change specifies `crypto::encode`, `crypto::decode` and
  `crypto::encoded<N, Form>`] -> the owner's decisions 7 and 13 replace them; crypto's change is
  revised onto codecs when its work starts, after codecs (owner decision 10).
- [A caller reuses a buffer that a stream still borrows] -> the rule is one sentence (D18), every
  example drains after each send, `drain` stops exactly when the input is free again, and the page
  says it first; the fuzz and stream tests reuse one buffer between sends to catch a transformer
  that keeps a view too long.
- [A stream decode of bad text runs to the end before failing, and its earlier output is invalid]
  -> the price of a verdict that reveals no position (D12); the page says to discard, and to wipe
  in a secret operation, what was received before an error; bech32, whose output callers trust
  most, holds everything until its checksum passes.
- [The contract is proven against a toy frame, not a real media backend] -> the toy covers what
  owner decision 15 names (non-byte types, zero or many outputs, held frames, a state, a pipe into
  a text format); a gap media finds later is a revision of the contract, decided by the owner.
- [`buffered`'s heap form allocates] -> only in `send` and `flush`, never in `receive`, and the
  in-place form exists for every codecs format; with an arena allocator it does not touch the
  global heap (owner decision 23).

## Migration Plan

Nothing to migrate in codecs: it is new. webcpp::secure lands first (owner decision 14). The owner creates `webcpporg/codecs` and adds the
submodule; the library is built on its own branch and the superproject's, verified on every local
lane, and merged with one CI at the end. Then, each a change of its own library: hash's
base58 checksum (`base58_with_checksum`), crypto's formats over `value_codec`, trystero's and document's encoders over codecs.

## Open Questions

The owner answered O1 to O4 on 2026-11-24 (owner decisions 10 to 13), and O5 the same day:

- **O5 (answered by the owner, 2026-11-24):** where the constant-time lane's marks and the guard's
  seam recorder that codecs' tests use live. The move of `webcpp::test` to a library of its own,
  webcpp::core, is deferred to a later session; until then codecs, like secure, keeps its own
  constant-time marks and seam recorder in its `test/support/`, to move when webcpp::core lands.

- **O7 (answered by the owner, 2026-11-25, owner decision 24):** what happens when an allocator
  fails. With exceptions its exception propagates out of codecs unchanged, the functions that
  allocate are not `noexcept`, a token is untouched and every secret buffer is wiped on the way
  out; without exceptions the build's handler decides. D1, D8, D14 and D22 say so.

- **Q1 of the plan (answered by the owner, 2026-11-26, owner decisions 25 and 26):** base58's
  bound. base58 is `basic_base58<MaximumBytes, Alphabet, Checksum>`, 100 bytes for
  `formats::base58`, its scratch in place, `input_too_long` past its bound; its alphabet a type,
  its checksum a policy type. B15, D12, D13 and D22 say so.

No question stays open.
