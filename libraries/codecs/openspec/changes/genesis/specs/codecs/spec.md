## ADDED Requirements

### Requirement: Library: header-only targets, names and headers
The library SHALL be header-only C++20 in namespace `webcpp::codecs` (with `webcpp::codecs::formats`, `webcpp::codecs::tokens` and `webcpp::codecs::detail`), with public headers under `<webcpp/codecs.hpp>` and `<webcpp/codecs/...>`, macros prefixed `WEBCPP_CODECS_`, include guards `WEBCPP_CODECS_<PATH>_HPP` and the error category `webcpp.codecs`. Every public header MUST include `<webcpp/codecs/config.hpp>` first, which includes `<webcpp/config.hpp>` first and defines `WEBCPP_CODECS_NO_EXCEPTIONS` exactly when `WEBCPP_HAS_EXCEPTIONS` is not defined or a developer defines it. `build.jam` MUST declare the target `/webcpp/codecs//codecs` (the headers, Boost's headers, `/webcpp/config//config` and `/webcpp/secure//secure`) and the target `/webcpp/codecs//percent` (`codecs` and `/webcpp//boost_url`). No function of the library SHALL throw, with exceptions on or off.

#### Scenario: A program that encodes hex builds no compiled library
- **WHEN** a Jamfile reads `exe app : app.cpp /webcpp/codecs//codecs ;` and `app.cpp` includes `<webcpp/codecs/hex.hpp>` and encodes and decodes a digest
- **THEN** it builds and runs on native, wasip2, wasip3 and Emscripten, with exceptions on and off, and Boost.URL is not built

#### Scenario: percent needs its own target
- **WHEN** a program includes `<webcpp/codecs/percent.hpp>` and names `/webcpp/codecs//percent`
- **THEN** it builds and links Boost.URL as webcpp::lexical does, on every target

### Requirement: Core: the core header depends on nothing and registers no format
`<webcpp/codecs.hpp>` SHALL declare the contract (`codec`, `value_codec`, `is_secret`, `fixed_byte_storage`, the concepts, the sizes, the buffer, token and typed forms, the tokens, `text`, `bytes`, the secret result types, `error`, `over`) and include no format header, no other webcpp library's header but config's and webcpp::secure's, and no compiled library's header. A format SHALL be reachable only through its own header, so that a program that names `codecs::formats::hex` without including `<webcpp/codecs/hex.hpp>` does not compile because the name is undeclared. This is the library's recorded departure from chapter 3's convenience header, by the owner's decision.

#### Scenario: A forgotten format header
- **WHEN** a translation unit includes only `<webcpp/codecs.hpp>` and calls `codecs::encode(codecs::formats::base64, bytes)`
- **THEN** compilation stops at the undeclared name `base64`

### Requirement: Core: errors are values
Every function that can fail SHALL return `boost::system::result<T>`. The enumeration `codecs::error` MUST be a `boost::system` error code enumeration with the fixed values `invalid_character = 1`, `invalid_length = 2`, `invalid_padding = 3`, `checksum_mismatch = 4`, `invalid_prefix = 5`, `mixed_case = 6`, `output_too_small = 7` and `input_too_long = 8`, never reused, in a category named `webcpp.codecs` with a fixed identity and no mutable state, each value with a message; an input with several faults MUST report the one with the lowest value. A value codec MAY return an error code of its own library's category.

#### Scenario: Every value has its message
- **WHEN** a test makes the `error_code` of each value and reads `message()` and `category().name()`
- **THEN** each message is non-empty and distinct and the name is `webcpp.codecs`, with exceptions on and off

### Requirement: Contract: codec for bytes and text
`codecs::codec<Format>` SHALL be declared and not defined by the core; a format header MUST specialize it for its format's type with `constant_time`, the constexpr bounds `max_encoded_size(std::size_t)` and `max_decoded_size(std::size_t)` that hold for every option of the format, `encoded_size(format, input)` (exact), `decoded_size(format, text)` (exact, the whole text checked), `encode(format, input, std::span<char>)` and `decode(format, text, std::span<std::uint8_t>)`, each `noexcept`. Every public operation of the core MUST be written over these functions alone.

#### Scenario: A format of the test's own
- **WHEN** a test specializes `codec` for a format type of its own that writes each byte as two letters `a` to `p`
- **THEN** `encode`, `decode`, the sizes, every token, the default results and `over` work with it as with `formats::hex`

### Requirement: Contract: value_codec for typed values
`codecs::value_codec<Format, Value>` SHALL be declared and not defined by the core; a library MUST be able to specialize it for a format and a type it owns with `output` (`output_kind::bytes` or `output_kind::text`), optionally `secret` and a static `max_encoded_size`, `encoded_size(format, value)`, `encode(format, value, output_span)` and `decode(format, input) -> result<Value>`, encoding only, decoding only, or both. Its errors MUST reach the caller unchanged.

#### Scenario: A typed value round-trips
- **WHEN** a test specializes `value_codec` for a format of its own and a type holding a 16-bit number written as two big-endian bytes, then calls `codecs::encode(format, value)` and `codecs::decode<Type>(format, bytes)`
- **THEN** the encoding is `bytes<2>` (the value codec states `max_encoded_size = 2`) and the decode gives the value back

### Requirement: Contract: concepts and the compile-time refusal
The concepts `codecs::format<F>`, `codecs::encodable<V, F>` and `codecs::decodable<V, F>` SHALL hold as follows: `format<F>` when `F` is copyable with a `static constexpr` `name` that converts to `std::string_view`; `encodable<V, F>` when `V` is a byte input and `codec<F>` is specialized, or `value_codec<F, V>` is specialized with `encode`; `decodable<V, F>` when `V` is a byte result the core builds and `codec<F>` is specialized, or `value_codec<F, V>` is specialized with `decode`. A call with any other pair MUST stop the build in a `static_assert` whose message names the format's `name`, says that the format does not convert this type, and says to include the format's header or to specialize `value_codec`.

#### Scenario: A pair that does not exist
- **WHEN** a program calls `codecs::decode<std::chrono::seconds>(codecs::formats::hex, text)`
- **THEN** compilation stops with a message that names `hex` and says that it does not convert this type

### Requirement: Operations: sizes
`codecs::encoded_size(format, input)` SHALL return the exact size of what `encode` writes for `input`, and `codecs::max_decoded_size(format, text)` a bound on what `decode` writes for `text`, computed from the text's size alone. Both MUST be constexpr where the format and the input are constant expressions.

#### Scenario: The exact size and the bound
- **WHEN** `encoded_size(formats::base64, "foob"-as-bytes)` and `max_decoded_size(formats::base64, "Zm9vYg==")` are evaluated in a `static_assert`
- **THEN** they are 8 and 6, and `decode` writes 4 bytes

### Requirement: Operations: buffer forms
`codecs::encode(format, input, std::span<char> output)` and `codecs::decode(format, text, std::span<std::uint8_t> output)` SHALL write into the caller's buffer (a value codec of bytes encodes into a `std::span<std::uint8_t>`) and return `result<std::size_t>`, the number of elements written; an output shorter than the exact size MUST be refused with `output_too_small`, and on every error nothing MUST be written. Neither form MUST allocate.

#### Scenario: A short buffer
- **WHEN** 32 bytes are encoded in hex into a `std::span<char>` of 63 characters
- **THEN** the result is `output_too_small` and the buffer is unchanged

### Requirement: Operations: tokens
`codecs::encode(format, input, token = {})` and `codecs::decode(format, text, token = {})` SHALL return `result<typename Token::result_type>`. A text token MUST be accepted when it has `result_type`, `prepare(n)` returning `char*` and `result()`, so that Boost.URL's `string_token::return_string`, `append_to` and `assign_to` work unchanged; a byte token likewise with `prepare` returning a pointer to a one-byte element. The core MUST call `prepare` at most once, with the exact size, after every check of the input has passed, then `result` once; a token's `static constexpr std::size_t capacity` MUST be compared before `prepare` (`output_too_small`), and a token's `static constexpr bool secret` MUST make the operation secret. `codecs::tokens` MUST provide `automatic` (the default), `return_string`, `append_to(s)`, `assign_to(s)`, `fixed<N>` and `secret`, each serving both directions.

#### Scenario: Boost.URL's token
- **WHEN** a program calls `codecs::encode(codecs::formats::hex, bytes, boost::urls::string_token::append_to(text))`
- **THEN** the hex is appended to `text`, and the same call with an invalid decode leaves `text` unchanged

#### Scenario: A fixed token too small
- **WHEN** 40 bytes are encoded in base64 with `tokens::fixed<54>{}`
- **THEN** the result is `output_too_small` and no `prepare` is called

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
`codecs::is_secret<T>` SHALL be false unless a library specializes it, and `is_secret_v<T>` read it through `std::remove_cvref_t`. An operation MUST be secret when the value's `is_secret_v` is true, the value codec's `secret` is true, the token's `secret` is true, or the requested type of a typed decode is secret. A secret operation MUST return `secret_text<N>` or `secret_bytes<N>` (in place, move-only, wiped on destruction and on move, copied only by `clone()`) when the size is bounded at compile time and `secret_string` or `secret_byte_vector` (on the heap, move-only, wiped before the memory is freed) otherwise, and MUST wipe every buffer of the library's that held its bytes, every wipe by `secure::erase_secret`. The core MUST specialize `is_secret` and `fixed_byte_storage` for `secure::secret<N>`.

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
`codecs::over<Outer, Inner>` SHALL be a format whose encode encodes with `Inner` and then with `Outer`, and whose decode decodes with `Outer` and then with `Inner`; `Inner` MAY be a codec or a value codec's format, `Outer` MUST be a codec, text feeding `Outer` as bytes. Its `name` MUST be `Outer`'s, `" over "` and `Inner`'s; it MUST be constructible from values by class template argument deduction; it MUST be constant time when every link is and secret when any link's operation is; its intermediate MUST be held in place when its bound is known at compile time and MUST be wiped when the chain is secret.

#### Scenario: Hex over base64
- **WHEN** 16 bytes are encoded with `codecs::over{codecs::formats::hex, codecs::formats::base64}` and decoded back
- **THEN** the text is the hex of the base64 text, the bytes come back, and nothing is allocated

### Requirement: Format: hex
`<webcpp/codecs/hex.hpp>` SHALL declare `formats::hex`, writing lower case by default and upper case with `formats::hex(formats::letter_case::upper)`. Decode MUST accept either case, mixed included, and refuse an odd length with `invalid_length` and any other character with `invalid_character`.

#### Scenario: RFC 4648's base16
- **WHEN** the inputs of RFC 4648 section 10 are encoded with `hex(letter_case::upper)`
- **THEN** each text is the RFC's, and each decodes back, in either case

### Requirement: Format: base32 and base32hex
`<webcpp/codecs/base32.hpp>` SHALL declare `formats::base32` (RFC 4648 section 6) and `formats::base32hex` (section 7), each writing padding by default and none with `padding::omitted`, encoding in upper case. Decode MUST accept either case, require the padding the option says (`invalid_padding`), refuse a length no encoding has (`invalid_length`), any other character (`invalid_character`) and non-zero trailing bits (`invalid_padding`).

#### Scenario: RFC 4648's vectors
- **WHEN** the inputs of RFC 4648 section 10 are encoded with `base32` and `base32hex`, padded and unpadded
- **THEN** each text is the RFC's (its padding removed for the unpadded form), and each decodes back

### Requirement: Format: base58
`<webcpp/codecs/base58.hpp>` SHALL declare `formats::base58`, with Bitcoin's alphabet by default and `base58_alphabet::ripple` and `base58_alphabet::flickr` by option, writing each leading zero byte as the alphabet's first character. Decode MUST refuse any character outside the alphabet with `invalid_character`.

#### Scenario: Bitcoin Core's vectors
- **WHEN** every pair of Bitcoin Core's `base58_encode_decode.json` is encoded and decoded
- **THEN** each text and each byte string is the file's

### Requirement: Format: base64 and base64url
`<webcpp/codecs/base64.hpp>` SHALL declare `formats::base64` (RFC 4648 section 4, padding written by default) and `formats::base64url` (section 5, padding omitted by default), each taking the other padding by option. Decode MUST be canonical: it refuses whitespace, line breaks and the other alphabet's characters (`invalid_character`), padding against the option and non-zero trailing bits (`invalid_padding`), and a length no encoding has (`invalid_length`).

#### Scenario: RFC 4648's vectors and the URL alphabet
- **WHEN** RFC 4648 section 10's inputs are encoded with `base64` and with `base64url`, and the bytes `0xfb 0xff` are encoded with both
- **THEN** the texts are the RFC's, `+/8=` and `-_8`, and each decodes back

#### Scenario: A non-canonical text
- **WHEN** `Zh==` is decoded with `base64`
- **THEN** the result is `invalid_padding`, since its trailing bits are not zero

### Requirement: Format: bech32 and bech32m
`<webcpp/codecs/bech32.hpp>` SHALL declare `formats::bech32` (BIP-173) and `formats::bech32m` (BIP-350), configured by a call with a human-readable part held in the format value, and a `maximum_length` of 90 by default that a program may raise. The data MUST be bytes regrouped into 5-bit groups with zero padding as BIP-173's `convertbits`. Encode MUST write lower case and refuse a missing or invalid human-readable part with `invalid_prefix`. Decode MUST refuse mixed case (`mixed_case`), a human-readable part other than the format's or outside 1 to 83 characters of 33 to 126 (`invalid_prefix`), a bad checksum (`checksum_mismatch`), a text past `maximum_length` (`input_too_long`), a character outside the alphabet (`invalid_character`) and more than 4 padding bits or non-zero padding bits (`invalid_padding`). `codecs::decode<formats::bech32_parts>(formats::bech32, text)` with no human-readable part in the format MUST accept any and yield `human_readable_part` and `data`.

#### Scenario: BIP-173's and BIP-350's lists
- **WHEN** every valid string of BIP-173 is decoded with `bech32` and every valid string of BIP-350 with `bech32m`, and every invalid string of both with its format
- **THEN** every valid string passes the checksum and case checks; each whose data regroup into bytes with at most 4 zero padding bits decodes and encodes back to its lower-case form, the others (BIP-350's 82 `l` characters) are refused with `invalid_padding`; and every invalid one is refused with the error the test's table maps its reason to

#### Scenario: A Nostr public key
- **WHEN** 32 bytes are encoded with `formats::bech32("npub")`
- **THEN** the text starts with `npub1`, is 63 characters long and decodes back with the same format

### Requirement: Format: armor (RFC 7468)
`<webcpp/codecs/armor.hpp>` SHALL declare `formats::armor`, configured by a call with a label of up to 64 characters held in the format value, whose encode writes `-----BEGIN <label>-----`, the padded base64 of its input bytes in lines of 64 characters with the last shorter, and `-----END <label>-----`, each line ended by a line feed (RFC 7468's strict form). Decode MUST accept lines ended by a line feed or by a carriage return and a line feed, the last line ending optional, and refuse explanatory text outside the boundaries, RFC 1421's headers, whitespace in a line, a base64 line longer than 64 characters or shorter before the last (`invalid_length`), a missing or malformed boundary, an END label other than the BEGIN label, a label other than the format's (`invalid_prefix`), and base64's own errors. Encoding with no label MUST be refused with `invalid_prefix`. `codecs::decode<formats::armor_parts>(formats::armor, text)` with no label in the format MUST accept any label and yield `label` and `data`. The armor MUST compose: `over<armor, Inner>` armors the output of any bytes format.

#### Scenario: OpenSSL's PEM
- **WHEN** a P-256 public key's SPKI DER is encoded with `formats::armor("PUBLIC KEY")` natively
- **THEN** the text is byte for byte what OpenSSL's `PEM_write_bio` writes for the same DER and label, and it decodes back to the DER

#### Scenario: RFC 7468's examples and the wrong label
- **WHEN** each example of RFC 7468 is decoded with `armor` configured with its label, and the certificate example with `armor("PUBLIC KEY")`
- **THEN** each gives its DER, and the last is refused with `invalid_prefix`

### Requirement: Format: percent over Boost.URL
`<webcpp/codecs/percent.hpp>` SHALL declare `formats::percent`, which is `percent(boost::urls::unreserved_chars, boost::urls::encoding_opts{})`, and `percent(char_set, options)` for any Boost.URL `CharSet` and `encoding_opts`. Its encode MUST give what `boost::urls::encode` gives and its sizes what `boost::urls::encoded_size` and `boost::urls::decoded_size` give, and its decode what `boost::urls::decode` gives, byte for byte, Boost.URL's errors becoming `invalid_character` for a bad hex digit and `invalid_length` for a truncated escape. Only this header of the library MUST include a Boost.URL header.

#### Scenario: Boost.URL as the oracle
- **WHEN** random byte strings are encoded and decoded with `percent(unreserved_chars)`, `percent(pchars)` and `percent(pchars, encoding_opts(true))` (a space as a plus)
- **THEN** every text and every byte string equals Boost.URL's own functions' on the same input

### Requirement: Constant time: hex, base32, base64, bech32 and armor always, base58 when secret
The encode and decode of `hex`, `base32`, `base32hex`, `base64`, `base64url`, `bech32`, `bech32m` and `armor` SHALL, on every call, and of `base58` when the operation is secret (a secret input or a secret destination), index no table by a data byte and branch on no data byte; decode MUST accumulate its verdict over the whole input and report it once, and a secret `base58` MUST run a number of operations that depends on the input's length alone. Only the input's length, the output's length, the format's options, bech32's human-readable part, the armor's label and the result's success MAY be public. `codec<F>::constant_time` MUST be true for the always constant-time formats and false for the others, and `codec<formats::base58_t>::constant_time_when_secret` MUST be true. On arm64 a secret operation MUST set DIT for its duration and restore the thread's state after it through `secure::timing_guard`, engaged only when the operation is secret. The masks MUST be webcpp::secure's constant-time blocks, and a verdict branched on by design MUST pass through `secure::declassify` first; the library MUST hold no timing guard, wipe or constant-time primitive of its own.

#### Scenario: memcheck sees no secret-dependent access
- **WHEN** the constant-time lane marks the input undefined and runs encode and decode of each always constant-time format, and base58's secret encode and decode, under memcheck
- **THEN** no conditional jump and no address depends on it, while the planted table-indexed hex is reported

#### Scenario: dudect judges
- **WHEN** dudect measures hex, base32, base64, bech32 and armor decode, and base58's secret decode of a fixed length, with two classes of input natively
- **THEN** each case's |t| stays below the threshold, its A/A control too, and the planted leak exceeds it

#### Scenario: A secret operation sets DIT through secure
- **WHEN** a test defines secure's seam (`WEBCPP_SECURE_TIMING_ENTERED`) and encodes a secret type in hex, then encodes public bytes in hex
- **THEN** the seam records one guard entered for the secret call, in codecs' function, and none for the public call

### Requirement: Allocation: no heap where the size is known
The buffer forms, the fixed results (`text<N>`, `bytes<N>`, `tokens::fixed<N>`), the secret fixed results and `over` with a static bound SHALL allocate nothing, on every format, percent included.

#### Scenario: A counting operator new
- **WHEN** `allocation_test` replaces every form of `operator new` with a counter and runs each of these forms on each format
- **THEN** the counter is zero after every call, on every target

### Requirement: Tests: vectors, fuzzing and lanes
The library's tests SHALL include RFC 7468's examples with OpenSSL's PEM as the armor's oracle, RFC 4648 section 10's vectors, BIP-173's and BIP-350's lists, Bitcoin Core's `base58_encode_decode.json` (copied with its MIT notice), Boost.URL's functions as the oracle of `percent`, the contract's tests (every token, Boost.URL's tokens, the default results' types, typed decodes, `over`, the concepts and the compile-time refusals), the allocation test, the wipe tests, the own lane `constant-time` (memcheck, MemorySanitizer where crypto runs it, dudect with an A/A control, a planted leak that must fail, over every constant-time format and base58's secret operations) and the own lane `fuzz`, one target per decoder (the armor's included) and one for `over`, each asserting no crash, no heap in the buffer form and that what decodes encodes back to the same text (case folded where decode takes either case). Every test MUST run on native, wasip2, wasip3 and Emscripten with its `_no_exceptions` twin, and on MSVC and Apple clang as the other libraries.

#### Scenario: A fuzzed base64 decoder
- **WHEN** the fuzz target of `base64` runs for its bounded time from the vectors' corpus
- **THEN** no input crashes, the buffer form allocates nothing, and every accepted text encodes back to itself

### Requirement: Interoperation: a library registers its formats
A library SHALL be able to register a format of its own, a codec or a value codec, in a header of its own, with no change to codecs, and to mark its secret types with `is_secret` and its fixed byte types with `fixed_byte_storage`; such a format MUST work with every operation, token and `over` as codecs' own formats do.

#### Scenario: hash's base58check
- **WHEN** a header outside codecs declares a format `base58check` and specializes `codec` for it over `formats::base58` and a 4-byte checksum, and a program includes it
- **THEN** `codecs::encode(base58check, payload)` and `codecs::decode(base58check, text)` work, a bad checksum is refused with `checksum_mismatch`, and a program that does not include that header does not see the name

### Requirement: Documentation: the page
The library SHALL have its page under `libs/codecs/doc/`, built by `b2 doc`: what codecs is, one section per format (what it is, an example, its pitfalls: base58's quadratic cost and its constant time only when secret, bech32's maximum length, percent's `CharSet`, the armor's strict form), the tokens with Boost.URL's, the default and fixed results, secrecy, composition, writing a format (`codec`, `value_codec`, `is_secret`, `fixed_byte_storage`) and the changelog, every example built and run in the lanes.

#### Scenario: The examples run
- **WHEN** the lanes build `libs/codecs/example`
- **THEN** every example of the page builds and runs on every target its Jamfile declares
