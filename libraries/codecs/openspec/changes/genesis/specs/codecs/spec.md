## ADDED Requirements

### Requirement: Library: header-only targets, names and headers
The library SHALL be header-only C++20 in namespace `webcpp::codecs` (with `webcpp::codecs::formats`, `webcpp::codecs::tokens` and `webcpp::codecs::detail`), with public headers under `<webcpp/codecs.hpp>` and `<webcpp/codecs/...>`, macros prefixed `WEBCPP_CODECS_`, include guards `WEBCPP_CODECS_<PATH>_HPP` and the error category `webcpp.codecs`. Every public header MUST include `<webcpp/codecs/config.hpp>` first, which includes `<webcpp/config.hpp>` first and defines `WEBCPP_CODECS_NO_EXCEPTIONS` exactly when `WEBCPP_HAS_EXCEPTIONS` is not defined or a developer defines it. `build.jam` MUST declare the target `/webcpp/codecs//codecs` (the headers, Boost's headers, `/webcpp/config//config` and `/webcpp/secure//secure`) and the target `/webcpp/codecs//percent` (`codecs` and `/webcpp//boost_url`). Errors of the data and of the configuration SHALL be values (`result` with `codecs::error`) in every build, and the library SHALL throw nothing of its own; with exceptions available, an allocator's exception MUST propagate unchanged out of the functions that allocate, which MUST NOT be `noexcept`, and every other function MUST be `noexcept` (conditionally on the code of a part, a transformer or a format copy it runs, where it runs one); the library MUST compile and work without exceptions, an allocator's failure then following the build's handler with no handling added by codecs. codecs' headers MUST read results with `unsafe_value()`; a program that reads codecs' results through `value()`, `operator*` or `operator->` with exceptions off links `/webcpp//throw_exception`, which the page MUST say. Every header MUST build with `<windows.h>` included before or after it.

#### Scenario: A program that encodes hex builds no compiled library
- **WHEN** a Jamfile reads `exe app : app.cpp /webcpp/codecs//codecs ;` and `app.cpp` includes `<webcpp/codecs/hex.hpp>` and encodes and decodes a digest
- **THEN** it builds and runs on native, wasip2, wasip3 and Emscripten, with exceptions on and off, and Boost.URL is not built

#### Scenario: percent needs its own target
- **WHEN** a program includes `<webcpp/codecs/percent.hpp>` and names `/webcpp/codecs//percent`
- **THEN** it builds and links Boost.URL as webcpp::lexical does, on every target

### Requirement: Core: the core header depends on nothing and registers no format
`<webcpp/codecs.hpp>` SHALL declare the contract (`codec`, `value_codec`, `stream_codec`, `is_secret`, `fixed_byte_storage`, the concepts, the sizes, the buffer, token and typed forms, the tokens, `text`, `bytes`, the secret result types and their `codecs::pmr` aliases, `error`, `over`, the transformer concepts `one_shot_transformer` and `stream_transformer`, `flow`, `step`, `pipe`, `drain`, `buffered`, `encoder`, `decoder`, `capacity` and `secret_operation`) and include no format header, no other webcpp library's header but config's and webcpp::secure's, and no compiled library's header. A format SHALL be reachable only through its own header, so that a program that names `codecs::formats::hex` without including `<webcpp/codecs/hex.hpp>` does not compile because the name is undeclared. This is the library's recorded departure from chapter 3's convenience header, by the owner's decision.

#### Scenario: A forgotten format header
- **WHEN** a translation unit includes only `<webcpp/codecs.hpp>` and calls `codecs::encode(codecs::formats::base64, bytes)`
- **THEN** compilation stops at the undeclared name `base64`

### Requirement: Core: errors are values
Every function that can fail SHALL return `boost::system::result<T>`. The enumeration `codecs::error` MUST be a `boost::system` error code enumeration with the fixed values `invalid_character = 1`, `invalid_length = 2`, `invalid_padding = 3`, `checksum_mismatch = 4`, `invalid_prefix = 5`, `mixed_case = 6`, `output_too_small = 7` and `input_too_long = 8`, never reused, in a category named `webcpp.codecs` with a fixed identity and no mutable state, each value with a message; an input with several faults of its data MUST report the one with the lowest value, and a fault of the format's configuration MUST be checked first and win over every data error, a fault of the format's encode (`encode_fault`) coming next, before the size check. Three orders stand outside the lowest-value rule, each because what is checked first is public: base58's bound faults come first (an input or a text past its bound is the only fault reported, and a decoded payload past the bound is reported after the text's characters and length and before its checksum); the armor's structure comes first (its boundaries, `invalid_prefix`, then its lines, `invalid_length`, then base64's faults of the payload by the lowest value); and `over`'s decode reports the outer link's error before the inner link's. A value codec MAY return an error code of its own library's category.

#### Scenario: Every value has its message
- **WHEN** a test makes the `error_code` of each value and reads `message()` and `category().name()`
- **THEN** each message is non-empty and distinct and the name is `webcpp.codecs`, with exceptions on and off

### Requirement: Contract: codec for bytes and text
`codecs::codec<Format>` SHALL be declared and not defined by the core; a format header MUST specialize it for its format's type with `constant_time`, the constexpr bounds `max_encoded_size(std::size_t)` and `max_decoded_size(std::size_t)` that hold for every option of the format, `encoded_size(format, input)` (exact), `decoded_size(format, text)` (exact, the whole text checked), `encode(format, input, std::span<char>)` and `decode(format, text, std::span<std::uint8_t>)`, each `noexcept`, each taking D3's parameter types (`std::span<std::uint8_t const>`, `std::string_view`, `std::span<char>`, `std::span<std::uint8_t>`) and never a deduced one; the core MAY pass an input of static size as a view that converts to them implicitly and `noexcept`. Every public operation of the core MUST be written over these functions alone. A codec MAY add three kinds of optional function, each of another signature stopping the build: overloads of `encoded_size`, `decoded_size`, `encode` or `decode` taking `detail::secret_tag` first, which the core MUST call in a secret operation (their result types the same as the functions without the tag); `static constexpr std::optional<error> configuration_fault(format) noexcept`, which the core MUST call first in every form, before any size check and any data, a stream transformer reporting its fault from its first call and every call after, `reset` included; and `static constexpr std::optional<error> encode_fault(format, std::span<std::uint8_t const>) noexcept`, which the core MUST call in every encode form after `configuration_fault`, before its own size check and before any token is prepared or any result made. The bounds MUST saturate at `SIZE_MAX`, an input whose bound saturates MUST be refused with `input_too_long` before it is read, and a size with no error channel (the codec's `encoded_size`, `codecs::encoded_size`, a transformer's `output_size`) MUST be `SIZE_MAX` for an input every encode refuses for its size and 0 for one refused for a fault of the configuration or of the encode.

#### Scenario: A format of the test's own
- **WHEN** a test specializes `codec` for a format type of its own that writes each byte as two letters `a` to `p`
- **THEN** `encode`, `decode`, the sizes, every token, the default results and `over` work with it as with `formats::hex`

#### Scenario: An encode the format refuses prepares no token
- **WHEN** 3 bytes are encoded with `formats::bech32` (no human-readable part) and 60 bytes with `formats::bech32("bc")`, into Boost.URL's `assign_to` and `append_to`, codecs' tokens and a token of the program's own
- **THEN** the first is `invalid_prefix` and the second `input_too_long`, whatever the input's size, no token is prepared and every string reads as before; `encoded_size` gives 0 for the first and `SIZE_MAX` for the second

### Requirement: Contract: value_codec for typed values
`codecs::value_codec<Format, Value>` SHALL be declared and not defined by the core; a library MUST be able to specialize it for a format and a type it owns with `output` (`output_kind::bytes` or `output_kind::text`), optionally `secret` and a static `max_encoded_size`, `encoded_size(format, value)`, `encode(format, value, output_span)` and `decode(format, input) -> result<Value>`, encoding only, decoding only, or both, and MAY add overloads of `encoded_size`, `encode` and `decode` taking `detail::secret_tag` first, which the core MUST call in a secret operation, `over` included. Its errors MUST reach the caller unchanged.

#### Scenario: A typed value round-trips
- **WHEN** a test specializes `value_codec` for a format of its own and a type holding a 16-bit number written as two big-endian bytes, then calls `codecs::encode(format, value)` and `codecs::decode<Type>(format, bytes)`
- **THEN** the encoding is `bytes<2>` (the value codec states `max_encoded_size = 2`) and the decode gives the value back

### Requirement: Contract: concepts and the compile-time refusal
The concepts `codecs::format<F>`, `codecs::encodable<V, F>` and `codecs::decodable<V, F>` SHALL hold as follows: `format<F>` when `F` is copyable with a `static constexpr` `name` that converts to `std::string_view`; `encodable<V, F>` when `V` is a byte input and `codec<F>` is specialized, or `value_codec<F, V>` is specialized with `encode`; `decodable<V, F>` when `V` is a byte result the core builds and `codec<F>` is specialized, or `value_codec<F, V>` is specialized with `decode`. A call with any other pair MUST stop the build in a `static_assert` whose requirement, `detail::converts<Value, Format>`, names the format's type in full (a C++20 message is a literal and cannot hold `F::name`) and whose message says that the format does not convert this type and to include the format's header or to specialize `value_codec`.

#### Scenario: A pair that does not exist
- **WHEN** a program calls `codecs::decode<std::chrono::seconds>(codecs::formats::hex, text)`
- **THEN** compilation stops with a message whose requirement names `webcpp::codecs::formats::hex_t` and which says that the format does not convert this type

### Requirement: Operations: sizes
`codecs::encoded_size(format, input)` SHALL return the exact size of what `encode` writes for `input`, and `codecs::max_decoded_size(format, text)` a bound on what `decode` writes for `text`, computed from the text's size alone. Both MUST be constexpr where the format and the input are constant expressions, the input's bytes are `std::uint8_t` or `unsigned char` and the input is not secret; of a secret input `encoded_size` MUST hold the timing guard and run the format's secret arithmetic.

#### Scenario: The exact size and the bound
- **WHEN** `encoded_size(formats::base64, "foob"-as-bytes)` and `max_decoded_size(formats::base64, "Zm9vYg==")` are evaluated in a `static_assert`
- **THEN** they are 8 and 6, and `decode` writes 4 bytes

### Requirement: Operations: buffer forms
`codecs::encode(format, input, std::span<char> output)` and `codecs::decode(format, text, std::span<std::uint8_t> output)` SHALL write into the caller's buffer (a value codec of bytes encodes into a `std::span<std::uint8_t>`) and return `result<std::size_t>`, the number of elements written; an output shorter than the exact size MUST be refused with `output_too_small`, and on every error nothing MUST be written. Neither form MUST allocate, except over an `over` whose intermediate is on the heap, whose buffer forms allocate through `over`'s allocator and are not `noexcept`.

#### Scenario: A short buffer
- **WHEN** 32 bytes are encoded in hex into a `std::span<char>` of 63 characters
- **THEN** the result is `output_too_small` and the buffer is unchanged

### Requirement: Operations: tokens
`codecs::encode(format, input, token = {})` and `codecs::decode(format, text, token = {})` SHALL return `result<typename Token::result_type>`. A text token MUST be accepted when it has `result_type`, `prepare(n)` returning `char*` and `result()`, so that Boost.URL's `string_token::return_string`, `append_to` and `assign_to` work unchanged; a byte token likewise with `prepare` returning a pointer to a one-byte element. The core MUST call `prepare` at most once, with the exact size, after every check of the input has passed, then `result` once; a token's `static constexpr std::size_t capacity` MUST be compared before `prepare` (`output_too_small`), and a token's `static constexpr bool secret` MUST make the operation secret. `codecs::tokens` MUST provide `automatic` (the default), `return_string`, `append_to(s)`, `assign_to(s)`, `fixed<N>` and `secret`, each serving both directions. `append_to` and `assign_to` MUST accept any `std::basic_string<char, Traits, Allocator>` and, for decode, any `std::vector<std::uint8_t, Allocator>`, using that container's allocator; `return_string` and `secret` MUST also be callable with an allocator, whose heap result is built with it. When a value codec fails after `prepare`, or the outer link of an `over` with a heap intermediate refuses, codecs' own tokens MUST be restored: `append_to` put back as it was, `return_string` giving nothing, and `assign_to` untouched, since it MUST convert into a scratch first (in place when the static bound is at most 4096 elements, else from its container's allocator, wiped in a secret operation) and copy into its container only on success; a token of the program's own is left as `prepare` made it.

#### Scenario: Boost.URL's token
- **WHEN** a program calls `codecs::encode(codecs::formats::hex, bytes, boost::urls::string_token::append_to(text))`
- **THEN** the hex is appended to `text`, and the same call with an invalid decode leaves `text` unchanged

#### Scenario: A pmr string token
- **WHEN** a program encodes 32 bytes in hex with `codecs::tokens::append_to(text)` where `text` is a `std::pmr::string` over an arena resource, and with `codecs::tokens::return_string(std::pmr::polymorphic_allocator<char>{&arena})`
- **THEN** both texts are the hex, the second is a `std::pmr::string`, and the arena records every allocation while the global `operator new` counts none

#### Scenario: A fixed token too small
- **WHEN** 40 bytes are encoded in base64 with `tokens::fixed<54>{}`
- **THEN** the result is `output_too_small` and no `prepare` is called

#### Scenario: assign_to keeps its target when a value codec fails
- **WHEN** a value codec that fails after its output is prepared encodes into `tokens::assign_to(text)` where `text` holds "kept"
- **THEN** the result is the value codec's error and `text` still reads "kept"

### Requirement: Operations: the default result
With no token, `encode` SHALL return `codecs::text<M>` (or `codecs::bytes<M>` for a value codec of bytes) when the input's size is known at compile time (`std::array`, a byte array, `std::span<T, N>`, `text<N>`, `bytes<N>`, a type with a static `size()` that converts to a fixed-extent span) or the value codec states `max_encoded_size`, `M` being the format's bound, and `std::string` or `std::vector<std::uint8_t>` otherwise; `decode` SHALL return `bytes<M>` for a text of static size and `std::vector<std::uint8_t>` otherwise. `text<N>` and `bytes<N>` MUST hold their elements in place with an actual size, compare by content, convert on an lvalue to `std::string_view` and `std::span<std::uint8_t const>`, and refuse the conversion of an rvalue at compile time.

#### Scenario: A digest's hex with no heap
- **WHEN** a `std::array<std::uint8_t, 32>` is encoded with `codecs::encode(codecs::formats::hex, digest)` and decoded back from the result
- **THEN** the types are `result<text<64>>` and `result<bytes<32>>`, the bytes equal the digest, and a counting `operator new` counts nothing

#### Scenario: A run-time input
- **WHEN** a `std::vector<std::uint8_t>` is encoded in base64 with no token
- **THEN** the result is `result<std::string>`

### Requirement: Operations: typed decode
`codecs::decode<Value>(format, input)` SHALL return `result<Value>` for every `Value` that is `decodable` with the format: a value codec's type, `std::string`, `std::vector<std::uint8_t>`, `std::array<std::uint8_t, N>` (exactly `N` bytes, else `invalid_length`), `bytes<N>` and `secret_bytes<N>` (up to `N` bytes, else `output_too_small`), `secret_byte_vector`, and a type whose `fixed_byte_storage<T>` a library specializes. The untyped overloads MUST NOT be chosen when a type argument is given explicitly.

#### Scenario: A key from hex into a fixed array
- **WHEN** `codecs::decode<std::array<std::uint8_t, 32>>(codecs::formats::hex, text)` is called with 64 hex digits and then with 62
- **THEN** the first gives the 32 bytes and the second `invalid_length`

### Requirement: Secrecy: the trait, the format and the types
`codecs::is_secret<T>` SHALL be false unless a library specializes it, and `is_secret_v<T>` read it through `std::remove_cvref_t`. An operation MUST be secret when the value's `is_secret_v` is true, the value codec's `secret` is true, the token's `secret` is true, or the requested type of a typed decode is secret. A secret operation MUST return `secret_text<N>` or `secret_bytes<N>` (in place, move-only, wiped on destruction and on move, copied only by `clone()`) when the size is bounded at compile time and `secret_string` or `secret_byte_vector` (on the heap, move-only, wiped before the memory is freed) otherwise, and MUST wipe every buffer of the library's that held its bytes, every wipe by `secure::erase_secret`; a buffer here is memory the library owns or passes by pointer, not a scalar it returns by value (a decoder's `std::optional<std::uint8_t>`, a character local). A secret operation into an explicit token that is not secret (`return_string`, `fixed<N>`, `append_to`, `assign_to`, a Boost.URL token) MUST run guarded with the format's secret arithmetic and return the token's own `result_type`, every token the core makes being wiped when abandoned and where its result is cut to the written size; only `tokens::automatic` and `tokens::secret` give the secret result types. The core MUST specialize `is_secret` and `fixed_byte_storage` for `secure::secret<N>`. `secret_string` and `secret_byte_vector` MUST be the `std::allocator` aliases of `basic_secret_string<Allocator>` and `basic_secret_byte_vector<Allocator>`, and `codecs::pmr::secret_string` and `codecs::pmr::secret_byte_vector` their `std::pmr::polymorphic_allocator` aliases.

#### Scenario: A secret type encodes to a wiped text
- **WHEN** a test specializes `is_secret` for a 32-byte type of its own and encodes it in hex with no token
- **THEN** the result is `secret_text<64>`, and after its destruction its storage reads zero through the test seam

#### Scenario: secure's secret is secret
- **WHEN** a program encodes a `secure::secret<32>` in hex with no token, and decodes 64 hex digits with `codecs::decode<secure::secret<32>>(codecs::formats::hex, text)`
- **THEN** the first result is `secret_text<64>`, the second a `secure::secret<32>`, both operations are secret and neither uses the heap

#### Scenario: Decode follows the requested type
- **WHEN** a program decodes 64 hex digits with `codecs::decode<codecs::secret_bytes<32>>(codecs::formats::hex, text)`
- **THEN** the operation is secret, its temporaries are wiped and no heap is used

### Requirement: Composition: over
`codecs::over<Outer, Inner>` SHALL be a format whose encode encodes with `Inner` and then with `Outer`, and whose decode decodes with `Outer` and then with `Inner`; `Inner` MAY be a codec or a value codec's format, `Outer` MUST be a codec, text feeding `Outer` as bytes. Its `name` MUST be `Outer`'s, `" over "` and `Inner`'s; it MUST be constructible from values by class template argument deduction; it MUST be constant time when every link is and secret when any link's operation is; its intermediate MUST be held in place when its bound is known at compile time (with no cap; the stack it costs is documented), MUST otherwise come from `over`'s allocator (a third template parameter, `std::allocator<std::uint8_t>` by default, deduced from `over{outer, inner, allocator}`), and MUST be wiped when the chain is secret, each link's secret arithmetic running in a secret chain. With a heap intermediate its exact sizes, its encode and decode and the core's buffer forms over it run the inner link into the intermediate, allocate and MUST NOT be `noexcept`; with a static bound they MUST be `noexcept` and allocate nothing. A fault of a link's configuration MUST be the chain's, the outer link's first, before any data; a fault of a link's encode MUST be the chain's before any `prepare`, the inner link's always and the outer link's on an intermediate in place (with a heap intermediate the outer link's is found by its encode, after `prepare`, codecs' tokens being restored). `over` MUST stay one-shot.

#### Scenario: Hex over base64
- **WHEN** 16 bytes are encoded with `codecs::over{codecs::formats::hex, codecs::formats::base64}` and decoded back
- **THEN** the text is the hex of the base64 text, the bytes come back, and nothing is allocated

### Requirement: Format: hex
`<webcpp/codecs/hex.hpp>` SHALL declare `formats::hex`, writing lower case by default and upper case with `formats::hex(formats::letter_case::upper)`. Decode MUST accept either case, mixed included, and refuse an odd length with `invalid_length` and any other character with `invalid_character`.

#### Scenario: RFC 4648's base16
- **WHEN** the inputs of RFC 4648 section 10 are encoded with `hex(letter_case::upper)`
- **THEN** each text is the RFC's, and each decodes back, in either case

### Requirement: Format: base32 and base32hex
`<webcpp/codecs/base32.hpp>` SHALL declare `formats::base32` (RFC 4648 section 6) and `formats::base32hex` (section 7), each writing padding by default and none with `padding::omitted`, encoding in upper case. Decode MUST accept either case, require the padding the option says (`invalid_padding`, which a text of a valid length with its `=` out of place, `MZXW6Y==`, also is), refuse a length no encoding has (`invalid_length`), any other character (`invalid_character`) and non-zero trailing bits (`invalid_padding`).

#### Scenario: RFC 4648's vectors
- **WHEN** the inputs of RFC 4648 section 10 are encoded with `base32` and `base32hex`, padded and unpadded
- **THEN** each text is the RFC's (its padding removed for the unpadded form), and each decodes back

### Requirement: Format: base58
`<webcpp/codecs/base58.hpp>` SHALL declare, in `codecs::formats`, `template <std::size_t MaximumBytes, base58_alphabet Alphabet, base58_checksum Checksum = no_checksum> struct basic_base58`, the concept `base58_alphabet` (a type with `static constexpr std::string_view characters`), the alphabets `bitcoin_alphabet`, `ripple_alphabet` and `flickr_alphabet`, `struct no_checksum {}`, the concept `base58_checksum` (`no_checksum`, or a type with `static constexpr std::size_t size` and `static void compute(std::span<std::uint8_t const> payload, std::span<std::uint8_t, size> out) noexcept`), the types `base58_bitcoin_t`, `base58_ripple_t` and `base58_flickr_t` (each `basic_base58<100, ...>` of its alphabet, with no checksum), their objects `base58_bitcoin`, `base58_ripple` and `base58_flickr`, and `formats::base58`, which is `base58_bitcoin`. `basic_base58` MUST stop the build in a `static_assert` when its alphabet's `characters` are not 58 distinct characters. Its `maximum_bytes` MUST be `MaximumBytes`, the payload's bound without the checksum, and its `maximum_characters` MUST be derived from it, the length of the longest encoding of `maximum_bytes` plus `Checksum::size` bytes (137 for 100 bytes with no checksum). Encode MUST write each leading zero byte as the alphabet's first character. Decode MUST refuse any character outside the alphabet with `invalid_character`. An input longer than `maximum_bytes` and a text longer than `maximum_characters` MUST be refused with `input_too_long` by their length, before any read, and a decode whose payload would be longer than `maximum_bytes` MUST be refused with `input_too_long`, after the text's characters and length and before its checksum. Every instance MUST keep its scratch in place, sized by its template, so that its sizes are exact, `noexcept` and allocation-free. With a checksum, encode MUST append `Checksum::compute(payload)`, and decode MUST split the last `Checksum::size` decoded bytes off, recompute the checksum of the rest, compare the two with `secure::constant_time_equal` and give the payload without the checksum, refusing a mismatch with `checksum_mismatch` and fewer decoded bytes than `Checksum::size` with `invalid_length`. codecs MUST define no checksum algorithm. Code derived from Bitcoin Core's MUST ship with Bitcoin Core's MIT notice, `LICENSE-BITCOIN.txt`.

#### Scenario: Bitcoin Core's vectors
- **WHEN** every pair of Bitcoin Core's `base58_encode_decode.json` of at most 100 bytes is encoded and decoded with `formats::base58`, and every pair, its 256-byte input included, with `basic_base58<256, bitcoin_alphabet>{}`
- **THEN** each text and each byte string is the file's, and the 256-byte input and its 348-character text are `input_too_long` through `formats::base58`

#### Scenario: The default's bound and a larger instance
- **WHEN** 101 bytes are encoded with `formats::base58` and with `basic_base58<1024, bitcoin_alphabet>{}`, and 138 characters and 137 `z` characters (101 bytes) are decoded with `formats::base58`
- **THEN** `formats::base58` refuses each with `input_too_long`, and the larger instance encodes the 101 bytes and decodes its text back to them

#### Scenario: An alphabet of the program's own
- **WHEN** a program defines a type whose `characters` are Bitcoin's alphabet reversed and encodes and decodes with `basic_base58<100, that type>{}`, and another program defines an alphabet of 58 characters with one repeated and names `basic_base58<100, that type>`
- **THEN** the first round-trips, its text being Bitcoin's with each character replaced by the character of the same digit, and the second stops the build with a message saying an alphabet is 58 distinct characters

#### Scenario: A checksum as the third parameter
- **WHEN** a test defines a 4-byte checksum type of its own and encodes and decodes with `basic_base58<100, bitcoin_alphabet, that type>{}`, a payload as public bytes and a `secure::secret<32>` payload as a secret operation
- **THEN** each text is `formats::basic_base58<104, bitcoin_alphabet>`'s encoding of the payload followed by its checksum, each decodes back to the payload alone, a changed character is `checksum_mismatch` in both operations, and a text of fewer than 4 decoded bytes is `invalid_length`

#### Scenario: base58 streams only through buffered
- **WHEN** a program passes `codecs::encoder(codecs::formats::base58)` to `codecs::drain`, and then streams `codecs::buffered(codecs::encoder(codecs::formats::basic_base58<256, codecs::formats::bitcoin_alphabet>{}))` over the file's inputs in chunks
- **THEN** the first stops the build with a message naming `codecs::buffered`, and the second gives the file's texts

### Requirement: Format: base64 and base64url
`<webcpp/codecs/base64.hpp>` SHALL declare `formats::base64` (RFC 4648 section 4, padding written by default) and `formats::base64url` (section 5, padding omitted by default), each taking the other padding by option. Decode MUST be canonical: it refuses whitespace, line breaks and the other alphabet's characters (`invalid_character`), padding against the option and non-zero trailing bits (`invalid_padding`), and a length no encoding has (`invalid_length`).

#### Scenario: RFC 4648's vectors and the URL alphabet
- **WHEN** RFC 4648 section 10's inputs are encoded with `base64` and with `base64url`, and the bytes `0xfb 0xff` are encoded with both
- **THEN** the texts are the RFC's, `+/8=` and `-_8`, and each decodes back

#### Scenario: A non-canonical text
- **WHEN** `Zh==` is decoded with `base64`
- **THEN** the result is `invalid_padding`, since its trailing bits are not zero

### Requirement: Format: bech32 and bech32m
`<webcpp/codecs/bech32.hpp>` SHALL declare, in `codecs::formats`, `enum class bech32_variant : unsigned char { bech32 = 1, bech32m = 2 }` (BIP-173's and BIP-350's checksum constants), the data tags `bech32_bytes` and `bech32_words`, `template <bech32_variant Variant, std::size_t MaximumLength = 90, class Data = bech32_bytes> class basic_bech32`, `bech32_t` and `bech32m_t` (its instances of 90 characters over bytes) with their objects `formats::bech32` and `formats::bech32m`, `bech32_parts<Data, MaximumLength>`, `append_words_from_bytes` and `bytes_from_words`. A format MUST be configured by a call with a human-readable part held in the format value, and `.words()` MUST give the same format over `bech32_words`. `basic_bech32` MUST stop the build in a `static_assert` when `MaximumLength` is below 8. With `bech32_bytes` the data MUST be bytes regrouped into 5-bit groups with zero padding as BIP-173's `convertbits`; with `bech32_words` each element MUST be one 5-bit value written and read as it is, a value above 31 refused on encode with `invalid_character`. Encode MUST write lower case and refuse a missing or invalid human-readable part with `invalid_prefix`, a missing part, a text past `MaximumLength` and a word above 31 being the codec's `encode_fault`, found before any token is prepared. Decode MUST refuse mixed case (`mixed_case`), a human-readable part other than the format's or outside 1 to 83 characters of 33 to 126 (`invalid_prefix`), a bad checksum (`checksum_mismatch`), a text past `MaximumLength` (`input_too_long`), a character outside the alphabet (`invalid_character`) and, over bytes, more than 4 padding bits or non-zero padding bits (`invalid_padding`). Every form of bech32 MUST allocate nothing: its scratch, its stream decoder's hold and its results are in place, sized from `MaximumLength`. `codecs::decode<F::parts_type>(format, text)` with no human-readable part in the format MUST accept any and yield `human_readable_part` and `data`. `bytes_from_words(words, out)` MUST regroup 5-bit values into bytes, refusing a value above 31 (`invalid_character`), more than 4 padding bits or a non-zero one (`invalid_padding`) and a short output (`output_too_small`). codecs MUST NOT apply segwit's rules (versions, program sizes, networks' prefixes) nor parse Lightning's fields.

#### Scenario: BIP-173's and BIP-350's lists
- **WHEN** every valid string of BIP-173 is decoded with `bech32` and every valid string of BIP-350 with `bech32m`, and every invalid string of both with its format
- **THEN** every valid string passes the checksum and case checks; each whose data regroup into bytes with at most 4 zero padding bits decodes and encodes back to its lower-case form, the others (BIP-350's 82 `l` characters) are refused with `invalid_padding`; and every invalid one is refused with the error the test's table maps its reason to

#### Scenario: Segwit addresses in words mode
- **WHEN** each valid segwit address of BIP-173 (version 0) and BIP-350 is encoded from its scriptPubKey as the version word followed by `append_words_from_bytes(program)`, with `formats::bech32(prefix).words()` for version 0 and `formats::bech32m(prefix).words()` above, and decoded back
- **THEN** each text is the address in lower case, its words give back the version and, through `bytes_from_words`, the program; and a word of 32 is refused with `invalid_character`

#### Scenario: A version as a byte is another text
- **WHEN** BIP-350's Taproot address `bc1p0xlxvlhemja6c4dqv22uapctqupfhlxm9h8z3k2e72q4k9hcz7vqzk5jj0` is encoded in words mode (the word 1, then the program's words) and in bytes mode (the byte 0x01, then the program)
- **THEN** the words mode gives the address and the bytes mode a different text

#### Scenario: The stream decoder holds until the checksum
- **WHEN** a valid bech32 text is sent to `codecs::decoder(formats::bech32("bc"))` one character at a time, receiving after each, and then the same text with its last character changed
- **THEN** every receive before `flush` gives zero bytes; after `flush` the first gives the data and the second `checksum_mismatch` with no byte ever delivered

#### Scenario: A Lightning invoice through a larger instance
- **WHEN** BOLT 11's first example invoice is decoded by `basic_bech32<bech32_variant::bech32, 2048>{}("lnbc").words()`, one-shot and through its stream decoder, and by `formats::bech32("lnbc").words()`
- **THEN** the larger instance gives the invoice's words, the first seven reading the example's timestamp, and `formats::bech32` reports `input_too_long`, its stream having delivered nothing

#### Scenario: A maximum length below the shortest text
- **WHEN** a program names `basic_bech32<bech32_variant::bech32, 7>`
- **THEN** the build stops with a message saying a bech32 maximum length is at least 8 characters

#### Scenario: A Nostr public key
- **WHEN** 32 bytes are encoded with `formats::bech32("npub")`
- **THEN** the text starts with `npub1`, is 63 characters long and decodes back with the same format

### Requirement: Format: armor (RFC 7468)
`<webcpp/codecs/armor.hpp>` SHALL declare `formats::armor`, configured by a call with a label of up to 64 characters held in the format value, whose encode writes `-----BEGIN <label>-----`, the padded base64 of its input bytes in lines of 64 characters with the last shorter, and `-----END <label>-----`, each line ended by a line feed (RFC 7468's strict form). Decode MUST accept lines ended by a line feed or by a carriage return and a line feed, the last line ending optional, and refuse explanatory text outside the boundaries, RFC 1421's headers, whitespace in a line, a base64 line longer than 64 characters or shorter before the last (`invalid_length`), a missing or malformed boundary, an END label other than the BEGIN label, a label other than the format's (`invalid_prefix`), and base64's own errors, in this order: a fault of a boundary (`invalid_prefix`: explanatory text before or after the boundaries, a first or last line that is no boundary, an END label other than the BEGIN label, a label empty, over 64 characters, outside RFC 7468's grammar or other than the format's), then a fault of the lines (`invalid_length`: a payload line longer than 64 characters or short before the last, an empty line, RFC 1421's headers, a space added to a line), then base64's faults of the payload's symbols by the lowest value (a space in place of a symbol or on the last line is `invalid_character`). Exactly one armor MUST be decoded: two armors back to back are `invalid_length`. The armor of no bytes MUST be the two boundary lines. Encoding with no label MUST be refused with `invalid_prefix` before any token is prepared. `codecs::decode<formats::armor_parts>(formats::armor, text)` with no label in the format MUST accept any label and yield `label` and `data`. The armor MUST compose: `over<armor, Inner>` armors the output of any bytes format.

#### Scenario: OpenSSL's PEM
- **WHEN** a P-256 public key's SPKI DER is encoded with `formats::armor("PUBLIC KEY")` natively
- **THEN** the text is byte for byte what OpenSSL's `PEM_write_bio` writes for the same DER and label, and it decodes back to the DER

#### Scenario: RFC 7468's examples and the wrong label
- **WHEN** each example of RFC 7468 is decoded with `armor` configured with its label, and the certificate example with `armor("PUBLIC KEY")`
- **THEN** each gives its DER, and the last is refused with `invalid_prefix`

### Requirement: Format: percent over Boost.URL
`<webcpp/codecs/percent.hpp>` SHALL declare `formats::percent`, which is `percent(boost::urls::unreserved_chars, boost::urls::encoding_opts{})`, and `percent(char_set, options)` for any Boost.URL `CharSet` and `encoding_opts`. Its encode MUST give what `boost::urls::encode` gives and its sizes what `boost::urls::encoded_size` and `boost::urls::decoded_size` give, and its decode what `boost::urls::decode` gives, byte for byte, Boost.URL's errors becoming `invalid_character` for a bad hex digit and `invalid_length` for a truncated escape, a truncated escape with a bad digit (`%g`) being `invalid_character`, the lower value. `%` MUST always be escaped, whatever the `CharSet` holds (Boost.URL's precondition). A caller's input and output of its decode MUST NOT overlap (Boost.URL promises nothing of overlapping buffers); hex, base32 and base64 MAY decode in place. Only this header of the library MUST include a Boost.URL header.

#### Scenario: Boost.URL as the oracle
- **WHEN** random byte strings are encoded and decoded with `percent(unreserved_chars)`, `percent(pchars)` and `percent(pchars, encoding_opts(true))` (a space as a plus)
- **THEN** every text and every byte string equals Boost.URL's own functions' on the same input

### Requirement: Constant time: hex, base32, base64, bech32 and armor always, base58 when secret
The encode and decode of `hex`, `base32`, `base32hex`, `base64`, `base64url`, `bech32`, `bech32m` and `armor`, in their one-shot and stream forms, SHALL, on every call, and of `base58` when the operation is secret (a secret input or a secret destination), index no table by a data byte and branch on no data byte; decode MUST accumulate its verdict over the whole input and report it once, and a secret `base58` MUST run a number of operations that depends on the input's length alone. Only the input's length, the output's length, the format's options, bech32's human-readable part, the armor's structure (its line endings, the optional final line ending, the boundary lines and their positions, and the label) and the result's success MAY be public; the armor's decoder MAY branch on its structure, and only its base64 payload's symbols MUST be decoded in constant time. `codec<F>::constant_time` MUST be true for the always constant-time formats and false for the others, and `codec<formats::basic_base58<...>>::constant_time_when_secret` MUST be true for every instance; a secret base58 decode with a checksum MUST compare it with `secure::constant_time_equal` inside the engaged guard. On arm64 a secret operation MUST set DIT for its duration and restore the thread's state after it through `secure::timing_guard`, engaged only when the operation is secret. The masks MUST be webcpp::secure's constant-time blocks, and a verdict branched on by design MUST pass through `secure::declassify` first; the library MUST hold no timing guard, wipe or constant-time primitive of its own.

#### Scenario: memcheck sees no secret-dependent access
- **WHEN** the constant-time lane marks the input undefined and runs encode and decode of each always constant-time format, and base58's secret encode and decode, under memcheck
- **THEN** no conditional jump and no address depends on it, while the planted table-indexed hex is reported

#### Scenario: A chunked stream under memcheck
- **WHEN** the constant-time lane marks the input undefined and streams each always constant-time format's encoder and decoder, made with `codecs::secret_operation`, in chunks of fixed public sizes
- **THEN** no conditional jump and no address depends on the input in any `send`, `receive` or `flush`, except the declassified verdict after `flush`

#### Scenario: dudect judges
- **WHEN** dudect measures hex, base32, base64, bech32 and armor decode, and base58's secret decode of a fixed length, with two classes of input natively
- **THEN** each case's |t| stays below the threshold, its A/A control too, and the planted leak exceeds it

#### Scenario: A secret operation sets DIT through secure
- **WHEN** a test defines secure's seam (`WEBCPP_SECURE_TIMING_ENTERED`) and encodes a secret type in hex, then encodes public bytes in hex
- **THEN** the seam records one guard entered for the secret call, in codecs' function, and none for the public call

### Requirement: Allocation: no heap where the size is known
The buffer forms, the fixed results (`text<N>`, `bytes<N>`, `tokens::fixed<N>`), the secret fixed results and `over` with a static bound SHALL allocate nothing, on every format, percent included; and every call of a native stream transformer, `pipe`, `drain` and `buffered` with a capacity SHALL allocate nothing once it is constructed.

#### Scenario: A counting operator new
- **WHEN** `allocation_test` replaces every form of `operator new` with a counter and runs each of these forms on each format
- **THEN** the counter is zero after every call, on every target

#### Scenario: Streams allocate nothing
- **WHEN** `allocation_test` streams each native format's encoder and decoder, a `pipe` of two of them, `drain`, `each(..., capacity<N>)` and `buffered(..., capacity<N>)` over 1 MiB of random bytes in random chunks
- **THEN** the counter is zero after construction

### Requirement: Tests: vectors, fuzzing and lanes
The library's tests SHALL include RFC 7468's examples with OpenSSL's PEM as the armor's oracle, RFC 4648 section 10's vectors, BIP-173's and BIP-350's lists, Bitcoin Core's `base58_encode_decode.json` (read at run time from the superproject's submodule `third_party/libs/bitcoin`, never copied into the library, CODING-GUIDELINES chapter 10), Boost.URL's functions as the oracle of `percent`, the contract's tests (every token, Boost.URL's tokens, the default results' types, typed decodes, `over`, the concepts and the compile-time refusals), the allocation test, the wipe tests, the own lane `constant-time` (memcheck, MemorySanitizer where crypto runs it, dudect with an A/A control, a planted leak that must fail, over every constant-time format and base58's secret operations) and the own lane `fuzz`, one target per decoder (the armor's included) and one for `over`, each asserting no crash, no heap in the buffer form, that what it encodes decodes back to the same bytes, that what decodes encodes back to the same text for the formats whose decode is canonical (case folded where decode takes either case; the armor after normalising its line endings; percent against Boost.URL's `decode`; `over` by bytes alone), and that the stream form, split where a prefix the fuzzer controls chooses, gives the one-shot form's bytes and error; the stream tests (every format's stream equal to its one-shot form for every chunking, the protocol's states, a failing call writing nothing, configuration faults first, `pipe`, `drain`, `each`, `buffered`, the guards nesting in a secret pipe), the toy non-byte transformer test, and the allocator tests (an arena resource, a wiping-checking allocator). Every test MUST run on native, wasip2, wasip3 and Emscripten with its `_no_exceptions` twin, and on MSVC and Apple clang as the other libraries.

#### Scenario: A fuzzed base64 decoder
- **WHEN** the fuzz target of `base64` runs for its bounded time from the vectors' corpus
- **THEN** no input crashes, the buffer form allocates nothing, every accepted text encodes back to itself and every chunking of it gives the one-shot form's bytes and error

### Requirement: Interoperation: a library registers its formats
A library SHALL be able to register a format of its own, a codec or a value codec, in a header of its own, with no change to codecs, and to mark its secret types with `is_secret` and its fixed byte types with `fixed_byte_storage`; such a format MUST work with every operation, token and `over` as codecs' own formats do.

#### Scenario: A base58 checksum of hash's kind
- **WHEN** a header outside codecs declares a 4-byte checksum type and a format `base58_with_checksum`, `basic_base58<100, bitcoin_alphabet, that type>` (the form of webcpp::hash's `hash::formats::base58_with_checksum` over its double SHA-256, what Bitcoin calls Base58Check), and a program includes it
- **THEN** `codecs::encode(base58_with_checksum, payload)` and `codecs::decode(base58_with_checksum, text)` work, a bad checksum is refused with `checksum_mismatch`, and a program that does not include that header does not see the name

### Requirement: Documentation: the page
The library SHALL have its page under `libs/codecs/doc/`, built by `b2 doc`: what codecs is, one section per format (what it is, an example, its pitfalls: base58's quadratic cost, its bound (100 bytes for `formats::base58`, a larger instance named by `basic_base58<N, Alphabet>`, its scratch in place), an alphabet of a program's own, its checksum parameter (webcpp::hash's `base58_with_checksum` is what Bitcoin calls Base58Check) and its constant time only when secret, bech32's maximum length (a template parameter, a larger instance for Lightning), its words mode (a word is a 5-bit value, not a machine word; a segwit version is a word, never a byte) and what it leaves to webcpp::bitcoin, percent's `CharSet`, the armor's strict form), the tokens with Boost.URL's, the default and fixed results, secrecy, composition, streams (the two concepts, the flow, the borrowed input, `pipe`, `drain`, `buffered`, which formats stream natively), allocators (the `codecs::pmr` aliases and the tokens with an allocator), writing a format (`codec`, `value_codec`, `is_secret`, `fixed_byte_storage`, `stream_codec`), writing a transformer of other data, and the changelog, every example built and run in the lanes.

#### Scenario: The examples run
- **WHEN** the lanes build `libs/codecs/example`
- **THEN** every example of the page builds and runs on every target its Jamfile declares

### Requirement: Contract: two transformer concepts for any data
`codecs::one_shot_transformer<T>` SHALL hold when `T` is movable, has `input_type` and `output_type` that are cv-unqualified object types of any kind, and has `transform(std::span<input_type const>, std::span<output_type>)` returning `result<std::size_t>`. `codecs::stream_transformer<T>` SHALL hold when `T` has the same types and `send(std::span<input_type const>)` and `receive(std::span<output_type>)` returning `result<step>`, `flush()` returning `result<flow>` and a `noexcept` `reset()`. Neither concept MAY require bytes, characters, constant time, secrecy, a category tag, a virtual function or a format. `transform` MUST write all of its output or nothing. Constant time MAY be stated by an optional `static constexpr bool constant_time`, read by `is_constant_time_v`, and secrecy by `is_secret`.

#### Scenario: A toy media transformer satisfies the contract
- **WHEN** a test defines `struct packet` and `struct frame` (an index and four pixel values, no byte or character type as the element), a stream transformer `packet` to `frame` that keeps state, gives zero, one or two frames per packet and holds one frame back until the next packet or `flush`, and a one-shot transformer `frame` to `std::uint8_t`
- **THEN** `static_assert` sees the first satisfy `stream_transformer` and the second `one_shot_transformer`; `codecs::pipe(codecs::pipe(packets_to_frames, codecs::each(frame_to_bytes)), codecs::encoder(codecs::formats::hex))` compiles, and streaming five packets through it gives the hex of the frames' bytes in the expected order

#### Scenario: Types refuse a wrong pipe
- **WHEN** a program calls `codecs::pipe(codecs::encoder(codecs::formats::hex), packets_to_frames)`
- **THEN** compilation stops with a message that names `char` and `packet` and says that the first transformer's output is not the second's input

### Requirement: Contract: the flow state and the stream protocol
`codecs::flow` SHALL be an enumeration with `needs_input`, `output_pending` and `finished`, and `codecs::step` a struct of `count` and `flow`; a flow state MUST never be reported as an error. A stream transformer MUST start in `needs_input`; `send` MUST accept input only in `needs_input` and otherwise return `{0, state}`; accepted input MUST be borrowed until the transformer next reports `needs_input` or `finished`, or is reset or destroyed; `receive` MUST write at most its span's size and return the count and the state; `flush` MUST end the input, and after it nothing MUST be accepted until `reset`. A fault of the data MUST be reported once, after `flush`, by the first call that has processed the whole input, and MUST be the error the one-shot form gives for the same input (`each`, whose items are independent, reports an item's error with that item); a call that reports a data error MUST write nothing in that call, the verdict running over everything still borrowed before the tail is written, and held carries MUST be wiped when the operation is secret; a fault of the format's configuration (a bad human-readable part, a bad label, a bad option) MUST be checked before any data and MUST win over every data error, in the one-shot and the stream forms; a fault of the format's configuration alone MUST be reported by the first call; after an error every call MUST return it until `reset`, and the bytes delivered before it are no result, the caller's to discard (and wipe, in a secret operation). A padded base64 or base32 decoder MUST hold the bytes of a group's places that can be `=` in the last group until the next character or `flush`, so that the padding's layout is never declassified before the verdict. `reset` MUST return the transformer to `needs_input` with nothing borrowed or pending.

#### Scenario: Send while output is pending
- **WHEN** 64 bytes are sent to `codecs::encoder(codecs::formats::hex)`, then 4 more before any receive
- **THEN** the first send returns `{64, output_pending}`, the second `{0, output_pending}`, and after receiving until `needs_input` the second send is accepted

#### Scenario: Every chunking equals the one-shot form
- **WHEN** each vector of each streaming format is split into every two and three chunks, and into chunks of one element, and received through output spans of one element and of 1024
- **THEN** the concatenated output equals the one-shot `encode` or `decode`, and each invalid vector gives the one-shot form's error, after `flush`

#### Scenario: The call that fails writes nothing
- **WHEN** a base64 decoder is sent 4000 valid characters and drained, then sent 96 characters whose last is `*`, flushed, and received into a span of 1024 bytes
- **THEN** the earlier receives delivered the valid bytes but the at most two bytes of the last group the padded decoder holds until the next character, and the receive after `flush` returns `invalid_character` with the span unchanged

#### Scenario: A configuration fault wins
- **WHEN** a text with an invalid character and a bad checksum is decoded, one-shot and as a stream, with `formats::bech32` configured with a human-readable part of 84 characters
- **THEN** both forms report `invalid_prefix` before reading any data, by the stream's first call

#### Scenario: After the end and after an error
- **WHEN** a program sends to a finished hex encoder, and calls `receive` twice on a hex decoder whose `flush` reported `invalid_character`
- **THEN** the send returns `{0, finished}`, both receives return `invalid_character`, and after `reset` the decoder decodes a valid text

### Requirement: Composition: pipe, drain, each and buffered
`codecs::pipe(first, second)` SHALL take two stream transformers and return a stream transformer of `first`'s input type to `second`'s output type, compiling only when `first`'s `output_type` is compatible with `second`'s `input_type` (the same type, or both one-byte character or byte types, as D19's rule says), with an in-place intermediate of `default_capacity_v` elements or `capacity<N>`; a one-shot argument MUST stop the build with a message naming `codecs::each` and `codecs::buffered`. `codecs::drain(transformer, sink)` SHALL receive until `needs_input` or `finished`, call the sink, a template parameter, with each piece, and return the state or the first error (the sink's included). `codecs::each(transformer)` SHALL make any one-shot transformer a stream transformer that applies it to each input element as a whole unit, accumulating nothing, accepting one element a send, never writing from two items in one receive, counting delivered items in `completed_items()`, reporting an item's error with that item, and holding one item's output when the caller's span is short and delivering it over several receives (`output_pending`; a short span MUST never be an error); its in-place form `each(transformer, capacity<N>)` MUST require `T` to declare `max_output_size` as a constant expression and `N >= T::max_output_size(1)`, stopping the build with a message naming the fix otherwise, and MUST allocate nothing; with no constant `max_output_size` only the allocator form MUST exist, growing as `buffered`'s output does. `codecs::buffered(transformer)` SHALL make any one-shot transformer a stream transformer that accumulates until `flush`, in place with `capacity<N>` (an input past `N` reported as `input_too_long` at `flush`) or on the heap through an allocator (`std::allocator` by default), allocating only in `send` and `flush`, its heap form's construction only copying the allocator and `noexcept`. `each` and `buffered` over a format's transformer MUST report its configuration fault from their first call and after `reset`. A pipe MUST NOT be copyable, and MUST NOT be moved between a `receive` that reports `output_pending` and the next call that reports `needs_input` or `finished` unless it has reported an error (its second part may borrow the intermediate); the streams of `encoder(over{...})` and `decoder(over{...})` are such pipes and keep that window. None of them MAY use a virtual call or `std::function`.

#### Scenario: A stream over equals the one-shot over
- **WHEN** 1000 random bytes are streamed through `codecs::pipe(codecs::encoder(codecs::formats::base64), codecs::encoder(codecs::formats::hex))` in chunks of 7 and drained into a `std::string`
- **THEN** the text equals `codecs::encode(codecs::over{codecs::formats::hex, codecs::formats::base64}, bytes)`

#### Scenario: Per item: a stream of frames becomes a stream of images
- **WHEN** a test's one-shot transformer turns one toy `frame` into one toy `image` object, and five frames are streamed through `codecs::each(frame_to_image)` into a span of one `image` at a time; and the toy `frame` to `std::uint8_t` transformer (a variable number of bytes a frame) is streamed through `codecs::each(frame_to_bytes, codecs::capacity<64>)` into spans of 3 bytes
- **THEN** the first gives five images in order, each `receive` giving one; the second gives each frame's bytes with no receive mixing two frames and `completed_items()` counting 1 to 5 at the boundaries; neither allocates, and `flush` after the last item gives `finished` at once

#### Scenario: Accumulating: base58 over byte chunks
- **WHEN** 40 bytes are sent to `codecs::buffered(codecs::encoder(codecs::formats::base58), codecs::capacity<64>)` in chunks of 7, then flushed and drained
- **THEN** every receive before `flush` gives nothing, the text after `flush` equals the one-shot base58, and no allocation is counted

#### Scenario: A sink's error stops the drain
- **WHEN** `drain` calls a sink that returns an error at its second piece
- **THEN** `drain` returns that error and the sink is not called again

### Requirement: Streams of the formats: encoder and decoder
`codecs::encoder(format)` and `codecs::decoder(format)` SHALL return a transformer of `std::uint8_t` to `char` (and back) that is a `one_shot_transformer` for every format with a codec, and also a `stream_transformer` when the format's header specializes `codecs::stream_codec<Format>`: hex, base32, base32hex, base64, base64url, percent, armor, bech32 and bech32m. base58 MUST NOT stream natively and MUST stream through `buffered`. bech32's stream decoder MUST hold the raw characters in place and deliver nothing until `flush` has found the separator (the last `1`) and verified the checksum, with a hold of the format's `MaximumLength` characters by default (90 for `formats::bech32`) and `capacity<N>`, counting characters and at most the stream codec's `maximum_hold` (bech32's `MaximumLength`), for another, a larger `N` stopping the build in one `static_assert` before the decoder type is named; a longer text is read by a larger instance of `basic_bech32`. `encoder(over{outer, inner})` and `decoder(over{outer, inner})` MUST be a one-shot transformer always and a stream transformer, through an inner pipe, when both links stream natively. `codecs::encoder(format, codecs::secret_operation)` MUST make the transformer secret. The one-shot `encode` and `decode` MUST be unchanged.

#### Scenario: A file in base64 with no heap
- **WHEN** a program reads a file in 4096-byte chunks into one buffer, sends each chunk to `codecs::encoder(codecs::formats::base64)` and drains into a fixed output span before reading the next
- **THEN** the text equals the one-shot encoding of the whole file and no allocation is counted

#### Scenario: Armor as a stream
- **WHEN** a DER is streamed through `codecs::encoder(codecs::formats::armor("PUBLIC KEY"))` in chunks of 5 bytes, and the result through `codecs::decoder(codecs::formats::armor)`
- **THEN** the text equals the one-shot armor, byte for byte, and the decoder gives the DER and `label()` "PUBLIC KEY" after `flush`

### Requirement: Streams: no heap, secrecy and constant time
A native stream transformer SHALL keep only its minimal pending state, read the caller's input and write the caller's output, and allocate nothing; `pipe`, `drain`, and `each` and `buffered` with a capacity MUST allocate nothing either. A secret stream transformer MUST be move-only, MUST hold an engaged `secure::timing_guard` in each call, nesting with its parts' guards, and MUST wipe its pending state, bech32's hold, `pipe`'s intermediate and `buffered`'s storage with `secure::erase_secret` on `reset`, on destruction and in the moved-from object; `drain` MUST wipe its own buffer before returning when the transformer is secret. A format's stream form MUST be constant time exactly when its one-shot form is, with chunk sizes public.

#### Scenario: Guards nest in a secret pipe
- **WHEN** a test defines secure's seam and streams secret bytes through `codecs::pipe(codecs::encoder(codecs::formats::base64, codecs::secret_operation), codecs::encoder(codecs::formats::hex, codecs::secret_operation))`, and through `codecs::each` and `codecs::buffered` over secret parts
- **THEN** every secret link's operations run with DIT set, the guards nest, and the count of engaged guards returns to zero after each call

#### Scenario: A secret stream's state is wiped
- **WHEN** a test streams 31 secret bytes into `codecs::encoder(codecs::formats::base64, codecs::secret_operation)` (leaving one byte pending), then moves it, resets the target and destroys both
- **THEN** the pending state reads zero through the test seam after the move (in the source), after `reset` and after destruction, and every call ran with DIT set and left the count of engaged guards at zero

### Requirement: Allocators: only what allocates takes one
The library SHALL be allocator-aware in the standard library's style: the heap results, `basic_secret_string<Allocator>`, `basic_secret_byte_vector<Allocator>`, `buffered<T, Allocator>`, `each<T, Allocator>` and `over`'s heap intermediate MUST take an allocator, used through `std::allocator_traits` (rebinding, construction, propagation on copy, move and swap); the typed decode into a heap type MUST accept a trailing allocator. The native stream transformers, `pipe`, `drain`, `each` and `buffered` in place, `text<N>`, `bytes<N>`, the secret fixed results, the buffer forms and base58 (its scratch in place; its decode into a token allocates only through the token) MUST take none. With no allocator, `std::allocator` MUST be used and every approved spelling MUST keep its meaning. When an allocator fails, its exception MUST propagate unchanged out of the allocating function, which is not `noexcept`, with exceptions; without them the build's handler decides (owner decision 24). A heap secret type, a secret `buffered`, a secret `each` and a secret `over` intermediate MUST wipe every byte with `secure::erase_secret` before `deallocate`, including the old buffer when they grow, with any allocator.

#### Scenario: An arena receives every allocation
- **WHEN** a test gives a recording `std::pmr::monotonic_buffer_resource`-backed arena to `tokens::return_string`, `append_to` of a `std::pmr::vector<std::uint8_t>`, `codecs::pmr::secret_byte_vector`, `codecs::decode<std::pmr::vector<std::uint8_t>>(formats::base64, text, allocator)`, `buffered` over base58, `each` over a frame-to-bytes transformer with no constant `max_output_size`, `over{formats::hex, formats::base58, allocator}` and a base58 decode into a pmr token
- **THEN** the arena records each allocation and the global `operator new` counts none

#### Scenario: A secret type's buffers are wiped before deallocate, also on growth
- **WHEN** a counting allocator that checks every byte reads zero at `deallocate` backs a `basic_secret_byte_vector` decoded from 64 hex digits, then appended to past its capacity twice, then destroyed; and the same with a `basic_secret_string`
- **THEN** the allocator counts three deallocations for each, every buffer reads zero when it is returned, and none is returned unwiped

#### Scenario: An allocator that throws leaks nothing
- **WHEN** in a build with exceptions, an allocator that throws on its Nth allocation, for every N up to the number of allocations of the operation, backs `tokens::return_string(allocator)` and `tokens::append_to` of a string holding "kept", `tokens::secret(allocator)`, a `basic_secret_byte_vector` growing past its capacity, `buffered` and `each` with the allocator, `over`'s heap intermediate and base58's decode into a token, each on a secret operation where the form allows one
- **THEN** the allocator's own exception reaches the caller unchanged; the token's string still reads "kept" and a grown secret vector its old bytes; every secret buffer the operation had allocated reads zero when it is deallocated; and the stream, after `reset`, converts a valid input

#### Scenario: Without exceptions every allocating form compiles
- **WHEN** the `_no_exceptions` twins build the allocator tests' allocating forms (the heap results and tokens, the heap secret types, `buffered` and `each` with an allocator, `over`'s heap intermediate, base58's token decode) and run them with an allocator that succeeds
- **THEN** they compile with no exception handling of codecs' own, run as in the exceptions build, and every function outside the allocating forms is `noexcept`

#### Scenario: The approved spelling is unchanged
- **WHEN** a program written against the approved API (no allocator anywhere) is compiled
- **THEN** its result types are `std::string`, `std::vector<std::uint8_t>`, `secret_string` and `secret_byte_vector`, which are `basic_secret_string<std::allocator<char>>` and `basic_secret_byte_vector<std::allocator<std::uint8_t>>`
