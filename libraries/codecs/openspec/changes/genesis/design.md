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

**Non-goals:** streaming (an encoder fed in pieces; a later change if a consumer needs it);
MIME's line-wrapped base64 (76 columns); RFC 7468's explanatory text and RFC 1421's headers
around an armor; base58check and crypto's key formats, which are their libraries' follow-ups; ASN.1 in general; the migration of trystero, document, hash and crypto,
each a change of its own library.

**Anti-goals:** a format registered by the core header; a format reachable without its header; a
heap allocation where the size is known at compile time; a secret in an unwiped buffer of the
library's; a table lookup or a branch on secret data in hex, base32, base64, bech32 or the armor, or in
base58 when the operation is secret; a timing guard, a wipe, a secret type or a constant-time
primitive of codecs' own (webcpp::secure's, owner decision 14).

## Owner decisions (2026-11-24, binding)

1. **Purpose.** One vocabulary for converting bytes and typed values to and from text or bytes
   across webcpp, instead of each library's own encode and decode. trystero's `text.hpp` and
   document's byte policies migrate later, in follow-ups.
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
   composition, `codecs::over<Outer, Inner>`.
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
   header depends on Boost.URL, as webcpp::lexical already does).
6. **Constant time, always, for hex, base64 and bech32**: no table lookup indexed by a secret
   (libsodium's `sodium_bin2hex` and `sodium_bin2base64` as the reference), tested on the
   constant-time lane (ctgrind and dudect) as crypto is.
7. **Not in codecs:** base58check is webcpp::hash's (`<webcpp/hash/base58check.hpp>`,
   `hash::formats::base58check`, double SHA-256). webcpp::crypto registers its key formats
   (`crypto::formats::spki`, `pkcs8`, `der`, `raw` with its point forms, `pem(...)`) through
   `value_codec` in each curve's formats header; `crypto::encode` and `crypto::decode` no longer
   exist. Both are follow-up changes of those libraries.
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

## Decisions

### D1. The library, its targets and its headers

Namespace `webcpp::codecs`, with `codecs::formats`, `codecs::tokens` and `codecs::detail`;
macros `WEBCPP_CODECS_*`; include guards `WEBCPP_CODECS_<PATH>_HPP`; the error category
`webcpp.codecs`; `<webcpp/codecs/config.hpp>`, included first by every public header, which
includes `<webcpp/config.hpp>` first and defines `WEBCPP_CODECS_NO_EXCEPTIONS` by chapter 6's
rule. No function of the library throws.

```
include/webcpp/codecs.hpp            the core: the contract, the tokens, the results, the errors, over
include/webcpp/codecs/config.hpp
include/webcpp/codecs/hex.hpp        formats::hex
include/webcpp/codecs/base32.hpp     formats::base32, formats::base32hex
include/webcpp/codecs/base58.hpp     formats::base58
include/webcpp/codecs/base64.hpp     formats::base64, formats::base64url
include/webcpp/codecs/bech32.hpp     formats::bech32, formats::bech32m, bech32_parts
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
human-readable part, 83 characters).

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

### D6. The sizes

`encoded_size(format, input)` is the exact size of the text (or the bytes, for a value codec of
bytes); `max_decoded_size(format, text)` a bound that needs no pass over the text (it is
`codec<F>::max_decoded_size(text.size())`). A program that wants the exact decoded size decodes
into a token, which does the full pass (D8); `codec<F>::decoded_size` stays the format author's
function and not a free function (builder's call, B4), since the owner's list of free functions
has the bound alone.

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
  does. Every check of the input is done before `prepare`: a failure leaves the token untouched,
  and nothing fails after `prepare`. The token forms return `result<typename T::result_type>`;
- a token may declare `static constexpr std::size_t capacity`, which the core compares with the
  exact size before `prepare`, refusing with `output_too_small`, and `static constexpr bool
  secret`, which makes the operation secret (D10).

codecs' own tokens are tags of `codecs::tokens` that the core turns into the concrete token for the
direction (text for `encode`, bytes for `decode`), builder's call B6: one name serves both
directions.

| Token | encode gives | decode gives |
| --- | --- | --- |
| `tokens::automatic` (the default, `= {}`) | the default result (D9) | the default result (D9) |
| `tokens::return_string` | `std::string` | `std::string` holding the bytes |
| `tokens::append_to(s)` | appends to the `std::string` `s` | appends to `s`, a `std::string` or `std::vector<std::uint8_t>` |
| `tokens::assign_to(s)` | assigns to `s` | assigns to `s` |
| `tokens::fixed<N>` | `text<N>` | `bytes<N>` |
| `tokens::secret` | `secret_text<N>` or `secret_string` | `secret_bytes<N>` or `secret_byte_vector` |

`append_to` and `assign_to` return a reference to their string, as Boost.URL's do. `tokens::secret`
gives the fixed form when the bound is known at compile time, as the default does. The default
token's name, `automatic`, is builder's call B7.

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
  type's name);
- wipes every buffer of the library's that held its bytes: `over`'s intermediate (D11), a value
  codec's scratch, a decode's temporaries;
- holds the timing guard (D12).

Every wipe is `secure::erase_secret` (volatile stores, then a signal fence): the in-place secret
results erase their storage, the heap ones erase their bytes before the memory is freed, and the
temporaries are erased before they go. The core specializes `is_secret` and `fixed_byte_storage`
for `secure::secret<N>`, so that `encode(formats::hex, key)` of a `secure::secret<32>` gives a
`secret_text<64>` and `decode<secure::secret<32>>(formats::base64, text)` is a secret operation
with no heap. codecs includes no other webcpp library but config and secure (owner decision 14).

### D11. Composition: `over<Outer, Inner>`

`codecs::over<Outer, Inner>` is a format: encoding encodes with `Inner`, then encodes that output
with `Outer`; decoding decodes with `Outer`, then decodes that output with `Inner`. `Inner` is a
codec or a value codec's format; `Outer` is a codec (text is read as bytes when it feeds
`Outer`). Its `name` is `Outer::name` then `" over "` then `Inner::name`; CTAD builds it from
values, `codecs::over{formats::base64, crypto::formats::der}`. A chain is constant time when every
link is, secret when any link's operation is. The intermediate is held in place when its bound is
known at compile time and on the heap otherwise, and wiped when the chain is secret. PEM is
`over<armor, der>`: the armor writes base64 itself (D13), and crypto's `pem(spki)` becomes
`over{formats::armor("PUBLIC KEY"), crypto::formats::spki}` in its follow-up (owner decision 13).

### D12. Constant time

hex, base32, base32hex, base64, base64url, bech32, bech32m and the armor are constant time on
every call; base58 is constant time when the operation is secret (owner decisions 6 and 11).

Each of the first computes its alphabet by arithmetic on masks, never by indexing a table with a data
byte, and never branches on a data byte; decoding accumulates an error mask over the whole input
and reports it once at the end, so the position of a bad character is not revealed (only its
kind). What is public: the input's length, the format's options, bech32's human-readable part, the
armor's label and line structure (a function of the length alone) and the result's success. bech32's checksum (BIP-173's `polymod`) replaces its conditional XOR by a
mask. libsodium's `sodium_bin2hex`, `sodium_hex2bin`, `sodium_bin2base64` and `sodium_base642bin`
are the reference for the arithmetic.

These formats are constant time on every call, secret or not; the cost is a few operations a byte.
base32's 5-bit groups are computed with the same masks as base64's 6-bit groups.

base58, secret: the conversion runs over the whole input whatever its value, a fixed number of
limb operations for the input's length (no early exit at the most significant non-zero limb, no
skip of leading zeros), and its alphabet is computed by masks; the count of leading zero bytes is
found by a mask scan. The output's length depends on the value (leading zeros and magnitude),
which is inherent to base58: that length is public, as the text itself is. base58, not secret:
Bitcoin Core's algorithm, quadratic, with its early exits. `codec<formats::base58_t>::constant_time`
is false; the base58 codec has a second flag, `constant_time_when_secret`, true, which the
constant-time lane reads (builder's call B24).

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
- **base58** (`base58.hpp`): `formats::base58`, `base58_alphabet::bitcoin` by default, `ripple`
  and `flickr` by option (builder's call B14: the alphabets in use). Leading zero bytes are leading
  first-alphabet characters, as Bitcoin Core's `EncodeBase58`. The conversion is quadratic in the
  length; codecs sets no cap (builder's call B15), and the page says to check a length before
  decoding text from outside. Decoding into a token runs the conversion twice, the first time to
  count (D8's exact size), since base58's inputs are short.
- **base64** (`base64.hpp`): `formats::base64` (section 4, `padding::written` by default) and
  `formats::base64url` (section 5, `padding::omitted` by default, as JOSE and document's policy
  write it), each with the other padding by option (builder's call B16: the defaults). Decode is
  canonical: no line break, no whitespace, no character of the other alphabet, padding as the
  option says, zero trailing bits.
- **bech32** (`bech32.hpp`): `formats::bech32` and `formats::bech32m`, configured with a
  human-readable part, `formats::bech32("bc")`, held in the format value (up to 83 characters,
  in place, so the format never dangles; builder's call B17), and a `maximum_length`, 90 by default
  as BIP-173 says and settable for Lightning's invoices and Nostr's NIP-19 (builder's call B18).
  The data are bytes, regrouped into 5-bit groups with zero padding as BIP-173's `convertbits`
  does, and checked strictly on decode (at most 4 padding bits, all zero; `invalid_padding`).
  Decode refuses mixed case (`mixed_case`), a human-readable part other than the format's
  (`invalid_prefix`), a bad checksum (`checksum_mismatch`), a text past `maximum_length`
  (`input_too_long`), a human-readable part outside 1 to 83 characters of 33 to 126
  (`invalid_prefix`). Encoding writes lower case. The typed decode
  `decode<formats::bech32_parts>(formats::bech32, text)` with no human-readable part in the format
  accepts any and yields both: `bech32_parts{human_readable_part, data}` (a `text<83>` and a
  `std::vector<std::uint8_t>`). The public name is `human_readable_part`, spelled out (BIP-173's
  "hrp" is an abbreviation), builder's call B19. A witness version and a segwit address are the
  caller's (or a later value codec's), not this format's.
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

### D14. Errors

`codecs::error` is a `boost::system` error code enumeration with fixed values, never reused:
`invalid_character = 1`, `invalid_length = 2`, `invalid_padding = 3`, `checksum_mismatch = 4`,
`invalid_prefix = 5`, `mixed_case = 6`, `output_too_small = 7`, `input_too_long = 8`
(builder's call B21: the eighth, the owner's "..."). An input with several faults reports the
one with the lowest value (B23). Its category is named `webcpp.codecs`, has a
fixed identity and no mutable state, and every value has a message. The buffer forms refuse an
output shorter than the exact size with `output_too_small` and write nothing on any error.

### D15. Tests

- **Vectors:** RFC 7468's examples and, natively, OpenSSL's `PEM_write_bio` of the same DER as
  the armor's oracle; RFC 4648 section 10 for base16 (hex, upper case), base32, base32hex and base64;
  base64url and the unpadded forms derived from them; BIP-173's and BIP-350's valid and invalid
  strings (checksums, mixed case, human-readable parts, lengths, padding); Bitcoin Core's
  `src/test/data/base58_encode_decode.json`, copied into `test/data/` with its MIT notice; for
  percent, Boost.URL's own functions on the same inputs (random bytes and every `CharSet` Boost.URL
  names) and the examples of Boost.URL's documentation.
- **Contract:** every token of D8, Boost.URL's three tokens, the default results of D9 (their
  types checked with `std::is_same_v`), the typed decodes, `over` (hex over base64 and back, a
  value codec of the test's own under base64, a secret chain), the concepts' answers and the
  refusals' messages (compile-fail tests).
- **Allocation:** a counting `operator new` sees zero allocations for the buffer forms, the fixed
  results, `tokens::fixed<N>`, the secret fixed results and `over` with a static bound, on every
  format, percent included.
- **Wiping:** a secret result's storage, `over`'s intermediate and a decode's temporaries read zero
  after destruction, through a test seam as secure's wipe tests do; a `secure::secret<N>` encodes to
  and decodes from every format as a secret operation.
- **Constant time:** the own lane `constant-time` (`test/constant_time/`): memcheck with the
  secret marked undefined (ctgrind) over hex, base32, base64, bech32 and armor encode and decode
  and base58's secret operation, MemorySanitizer
  where crypto runs it, dudect natively with its A/A control, and a planted leak (a table-indexed
  hex) that must fail, as webcpp::crypto's lane. The lane marks secrets and reads the checkers'
  shadow with the test support secure's genesis writes for itself; whether codecs includes it from
  secure, keeps a copy or includes a shared place waits for the owner's decision (O5).
- **Fuzzing:** the own lane `fuzz`, one target per decoder (hex, base32, base32hex, base58, base64,
  base64url, bech32, bech32m, percent, armor) and one over `over`, each asserting no crash, no heap in the
  buffer form, and that what decodes encodes back to the same text (case folded where decode
  takes either case), seeded with the vectors and run for a bounded time.

### D16. Lanes, documentation, measurements

Every test runs on native (clang and gcc 15), wasip2, wasip3 and Emscripten, each with its
`_no_exceptions` twin; MSVC 14.3 and 14.5 and Apple clang as the other libraries; the own lanes
`constant-time` and `fuzz`; the lint. The page (`doc/`): what codecs is, one section per format (an
example, its pitfalls: base58's cost, bech32's length, percent's `CharSet`), tokens with
Boost.URL's, secrecy, composition, writing a format (`codec`, `value_codec`, `is_secret`,
`fixed_byte_storage`), and the changelog. No measurement in this genesis (builder's call B22); a
later table is built from release builds only.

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
- **B14, B15:** base58's alphabets are Bitcoin's, Ripple's and Flickr's; no cap on its length.
- **B16:** base64 pads by default, base64url does not.
- **B17, B18, B19:** bech32 holds its human-readable part in place, defaults `maximum_length` to
  90, and spells the name out as `human_readable_part`.
- **B20:** percent's errors map to `invalid_character` and `invalid_length`.
- **B21:** the eighth error value is `input_too_long`.
- **B22:** no measurement in the genesis.
- **B23:** when an input has several faults, the error reported is the one with the lowest value
  of `codecs::error`, so that the verdict does not depend on where the faults are (D12, D14).
- **B24:** base58 states `constant_time_when_secret` beside `constant_time` (D12).
- **B25:** the armor holds a label of up to 64 characters in place (D13).
- **B26:** the armor writes line feeds and reads line feeds or carriage return and line feed (D13).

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
- [base58 is quadratic] -> documented; a caller checks the length of outside text; the fuzz
  target bounds its input.
- [crypto's approved `formats` change specifies `crypto::encode`, `crypto::decode` and
  `crypto::encoded<N, Form>`] -> the owner's decisions 7 and 13 replace them; crypto's change is
  revised onto codecs when its work starts, after codecs (owner decision 10).

## Migration Plan

Nothing to migrate in codecs: it is new. webcpp::secure lands first (owner decision 14). The owner creates `webcpporg/codecs` and adds the
submodule; the library is built on its own branch and the superproject's, verified on every local
lane, and merged with one CI at the end. Then, each a change of its own library: hash's
base58check, crypto's formats over `value_codec`, trystero's and document's encoders over codecs.

## Open Questions

The owner answered O1 to O4 on 2026-11-24 (owner decisions 10 to 13). One stays open:

- **O5 (owner, pending):** where the constant-time lane's marks and the guard's seam recorder that
  codecs' tests use live. secure's genesis writes its own in secure's `test/support/` and leaves the
  shared place open (secure's O1), pending the owner's decision on the superproject's
  `tools/node-test` and its `webcpp::test` namespace (renamed, or a library of its own); codecs'
  tests follow that decision.
