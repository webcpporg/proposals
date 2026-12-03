## ADDED Requirements

### Requirement: Composition: over decodes a value in place under its decode bound
A decode of a `Value` through `codecs::over<Outer, Inner, Allocator>`, where `value_codec<Inner, Value>` states `max_decode_input_size` `D`, SHALL hold its intermediate in place, with no heap, when `D` is at most 4096, whatever the text's type: its size is the smallest bound known at compile time among `D` and the outer link's `max_decoded_size` of a text of a static size. Above 4096 the intermediate MUST come from `over`'s allocator, exactly the written size and wiped before it goes back when the chain is secret, after the size check refuses an input past `D` without allocating; when the inner value codec states no decode bound, the intermediate MUST be held as the requirement "Composition: over" says (in place for a text of a static size, else from `over`'s allocator). In every case the decode MUST check, in this order: the chain's configuration, the outer link's whole text (its `decoded_size`, whose error is returned first), then the exact size of the intermediate against `D`, returning `codecs::error::input_too_long` (the error of the direct path) when it is past `D` before any intermediate is made, allocated or written, so that the inner value codec never receives more than `D` elements from `over`; then the outer link's decode into the intermediate and the inner value codec's decode, whose errors reach the caller unchanged. With the intermediate in place the decode MUST be `noexcept` when the links' calls are, the typed `decode<Value>` with it. A secret operation MUST wipe the intermediate's written bytes by `secure::erase_secret` on every path. `over`'s own value codec MUST NOT state `max_decode_input_size`.

#### Scenario: A value from a run-time text with no heap
- **WHEN** a value codec of the test's own states `max_encoded_size = 12` and `max_decode_input_size = 16`, and its 12-byte and 16-byte forms are decoded with `codecs::decode<Value>(codecs::over{codecs::formats::hex, format}, text)` and through `codecs::over{codecs::formats::armor("RECORD"), format}`, `text` a `std::string_view`, under a counting `operator new`
- **THEN** both forms decode to the value, the counter is zero, and `noexcept(codecs::decode<Value>(chain, text))` is true

#### Scenario: A payload past the bound
- **WHEN** the same chains decode a text whose payload is 17 bytes, and a hex text of 35 characters whose last character is not a hex digit
- **THEN** the first is `codecs::error::input_too_long` with nothing allocated and the value codec not called, and the second is the outer link's `invalid_character`, the outer link's error first

#### Scenario: A secret value's intermediate is wiped
- **WHEN** a secret value codec with a decode bound of 16 decodes, through `over` from a `std::string_view`, a valid text, a text the inner value codec refuses and a text past the bound, with secure's wipe seam recording
- **THEN** the intermediate's written bytes are erased after the first two, and the third makes no intermediate

#### Scenario: A bound above the cap
- **WHEN** a value codec states `max_decode_input_size = 4097` and a chain over it with an arena's allocator decodes a run-time text of 4097 bytes, then one of 4098
- **THEN** the first allocates once from the arena, exactly 4097 bytes, and the second is `input_too_long` with no allocation, refused before allocating

#### Scenario: A secret heap intermediate is wiped
- **WHEN** a secret value codec with `max_decode_input_size = 4097` decodes 4097 bytes through `over` with a wiping-checking allocator, then 4098 bytes
- **THEN** the first allocates once, 4097 bytes, every byte erased before the allocator gets them back, and the second is `input_too_long` with no allocation

#### Scenario: The fuzz target of the value chain
- **WHEN** the fuzz target `over_value` runs for its bounded time from its corpus
- **THEN** no input crashes or allocates, and every result, value or error, equals the two-step reference's

### Requirement: Contract: the decode bound is enforced on every path
When `value_codec<Format, Value>` states `max_decode_input_size` `D`, every decode of a `Value` with it SHALL refuse an input longer than `D` elements with `codecs::error::input_too_long` before the value codec sees it (directly, after the format's configuration fault and before any other check; through `over`, after the outer link's errors): the direct `codecs::decode<Value>(format, input)` whatever the caller's buffer holding the input (a `std::span` of a dynamic or a static extent, a `std::vector`, a `std::array`, a byte array, a `secure::secret`, `bytes<N>`, a `std::string_view`, `text<N>` for a value codec of text), public or secret (by the value's `is_secret_v`, the value codec's `secret` or the requested type), and through `over`, so that an input past the bound gives the same error whatever the path. The bound is the value codec's acceptance contract: a bound below the longest valid input MUST refuse that input on every path, and an input of exactly `D` elements MUST reach the value codec. A secret refusal MUST hold the timing guard as any secret operation does and branch on the input's length alone.

#### Scenario: A direct decode past the bound
- **WHEN** a value codec with `max_encoded_size = 12` and `max_decode_input_size = 16` is given 16 and then 17 bytes by `codecs::decode<Value>(format, bytes)`, `bytes` a `std::span<std::uint8_t const>`, a `std::vector`, a `std::array`, a byte array and a `std::span` of static extent
- **THEN** 16 bytes reach the value codec and decode, 17 bytes are `codecs::error::input_too_long` and the value codec is not called, for every input type

#### Scenario: A secret direct decode past the bound
- **WHEN** the same codec marked `secret = true` decodes 17 bytes, also from a `secure::secret<17>`, and a public value codec's 17 bytes are decoded as a requested secret type
- **THEN** each is `codecs::error::input_too_long`, the timing seam records the guard entered once per call, and the value codec is not called

#### Scenario: A value codec of text
- **WHEN** a value codec of text with `max_decode_input_size = 20` is given a `std::string_view` and a `codecs::text<21>` of 21 characters
- **THEN** both are `codecs::error::input_too_long`, and 20 characters decode

#### Scenario: The same error on every path
- **WHEN** a 17-byte payload is decoded into the same value directly, through `over{formats::hex, format}` and through `over{formats::armor("RECORD"), format}`
- **THEN** each returns `codecs::error::input_too_long`

#### Scenario: A bound too small refuses valid input
- **WHEN** a value codec of the test's own whose longest valid input is 16 bytes states `max_decode_input_size = 15`, and its valid 16-byte input is decoded directly and through `over`
- **THEN** both are `codecs::error::input_too_long`

### Requirement: Contract: a value type's formats, declared
`codecs::value_formats<Value>` SHALL be declared and not defined by the core, beside `codecs::format_list<Formats...>` (an empty class template) and `codecs::direction` (`encode`, `decode`); a library MUST be able to specialize it for a value type it owns, fully or by a partial specialization constrained by a concept, with `formats`, a `format_list` of the formats the type has; optionally `template <class Format> static constexpr bool has_format`, whether the type has `Format` (by default, `Format` is one of `formats`); and optionally, together, `template <class Format, direction Direction> static constexpr bool has_reason` and `template <class Format, direction Direction> static constexpr void refuse() noexcept`, the library's own `static_assert` with its fixed text for the pairs of a reason. For a declared `Value`, a pair SHALL convert in a direction exactly when it has no reason in that direction, the type has the format or the format is `over<Outer, Inner, Allocator>` whose (`Inner`, `Value`) converts in that direction, and a value codec of the pair converts in that direction; `codecs::encodable<Value, Format>` and `codecs::decodable<Value, Format>` MUST be true exactly then. Every operation that converts a value (`encode` with its default result, with a token and into a `std::span<std::uint8_t>` or a `std::span<char>`, `encoded_size`, the typed `decode<Value>`) and `codecs::check_conversion<Direction, Value, Format>()`, which does nothing for a pair that converts, MUST refuse any other pair of a declared type with exactly one error, the first of: the declaration's `refuse<Format, Direction>()`; a `static_assert` whose requirement is `webcpp::codecs::detail::format_listed<Format, Value, List>`, `List` the declaration's `formats`, and whose message is "webcpp::codecs: this type has no such format; the formats it has are the format_list named in this assertion"; a `static_assert` whose message is "webcpp::codecs: this type lists the format, and no value_codec of the pair encodes it" (or "decodes it"). A refused pair's operation MUST NOT return a success value (its unreachable return is an error, `invalid_length`, and `encoded_size`'s is 0). A declared type that is also a byte input or a byte result MUST follow its declaration wherever its pair has a value codec; a pair with a `codec<F>` and no value codec stays `codec<F>`'s. A composition the type does not list MUST be refused as its inner link is, after any reason the declaration gives for the composition itself. A type with no declaration MUST be refused as the requirement "Contract: concepts and the compile-time refusal" says. The typed decode given a byte input for a value codec of text, or a text for one of bytes, MUST stop the build with "webcpp::codecs: this value codec decodes from text: a std::string_view, or a contiguous sized range of char" or "webcpp::codecs: this value codec decodes from bytes: a std::span<std::uint8_t const>, or a byte input".

#### Scenario: A format the type does not list
- **WHEN** a test declares `value_formats<toy_point>` with `formats` `format_list<toy_raw_t, toy_spki_t>` and a program calls `codecs::encode(toy_der, point)`, `codecs::encode(toy_der, point, output)` into a `std::span<std::uint8_t>` and `codecs::decode<toy_point>(toy_der, bytes)`, a value codec of `toy_der` and `toy_point` existing
- **THEN** each stops the build with the one error "webcpp::codecs: this type has no such format; the formats it has are the format_list named in this assertion", whose failed requirement prints `webcpp::codecs::format_list<toy_raw_t, toy_spki_t>`, and `codecs::encodable<toy_point, toy_der_t>` is false

#### Scenario: A reason of the library's
- **WHEN** the same declaration gives a reason for `toy_raw` in the decode direction alone, whose `refuse` asserts "webcpp::codecs::test: a point decodes from its spki form", and a program decodes a `toy_point` from `toy_raw`
- **THEN** compilation stops with that sentence alone, reported in the test's header, and the encode of the same pair, which the declaration lists, builds

#### Scenario: A composition through its inner link
- **WHEN** a program encodes a declared `toy_point` with `codecs::over{codecs::formats::base64, toy_spki}` and with `codecs::over{codecs::formats::hex, toy_der}`
- **THEN** the first builds and gives the base64 of the SPKI bytes, and the second stops with the list's error of (`toy_der`, `toy_point`)

#### Scenario: A library's own entry point
- **WHEN** a test's function calls `codecs::check_conversion<codecs::direction::decode, toy_point, toy_der_t>()` and `codecs::check_conversion<codecs::direction::decode, toy_point, toy_raw_t>()`
- **THEN** the first stops the build with the list's error and the second does nothing

#### Scenario: A declared byte value follows its declaration
- **WHEN** a test declares a type that is also a byte input (an array of bytes) and one that is a byte result (a `fixed_byte_storage` type), each with a value codec of `formats::hex` that its declaration refuses, and a program encodes the first and decodes the second with `formats::hex`
- **THEN** `codecs::encodable` and `codecs::decodable` are false for those pairs, and each call stops the build with the declaration's refusal alone, never encoding or decoding the bytes through `codec<hex_t>`

#### Scenario: A type with no declaration
- **WHEN** a program calls `codecs::decode<std::chrono::seconds>(codecs::formats::hex, text)`
- **THEN** compilation stops with the genesis' message, whose requirement names `webcpp::codecs::formats::hex_t`, as before this change

### Requirement: Format: armor with its label in its type
`<webcpp/codecs/armor.hpp>` SHALL declare `formats::basic_armor<Label>`, `Label` a type with `static constexpr std::string_view value`, the armor whose label is `Label::value`, fixed by the type: its encode MUST write exactly what `formats::armor(Label::value)` writes, its decode MUST accept exactly what that armor accepts and refuse another label with `invalid_prefix`, `codecs::decode<formats::armor_parts>` MUST give `Label::value`, and it MUST stream, compose with `over`, be constant time and keep secrets as `formats::armor_t` does. A label that is empty, longer than 64 characters or outside RFC 7468's grammar MUST stop the build where the format is used (any member of its codec, its typed decode and its streams) with "webcpp::codecs: an armor's label is 1 to 64 characters of RFC 7468's grammar", the build's only error; naming `basic_armor<Label>` or probing whether it has a codec MUST check nothing. The format MUST have no configuration fault and no encode fault. Its `max_encoded_size(n)` MUST be the exact length of the armor of `n` bytes with `Label::value`, so that `over<basic_armor<Label>, Inner>`'s default result over a value codec of `max_encoded_size` `M` is exactly the armor of `M` bytes. `formats::armor_t`, `formats::armor` and `formats::armor(label)` MUST be unchanged.

#### Scenario: The same text as the configured armor
- **WHEN** a P-256 public key's SPKI DER is encoded with `formats::basic_armor<public_key_label>` (`value` `"PUBLIC KEY"`) and with `formats::armor("PUBLIC KEY")`, and OpenSSL's PEM of it is decoded with both
- **THEN** the texts are byte for byte equal and equal to OpenSSL's, and both decodes give the DER

#### Scenario: Another label
- **WHEN** RFC 7468's certificate example is decoded with `formats::basic_armor<public_key_label>`
- **THEN** it returns `invalid_prefix`

#### Scenario: The result's capacity is the label's
- **WHEN** a value codec of bytes with `max_encoded_size = 138` is encoded with `codecs::over{formats::basic_armor<private_key_label>{}, format}` (`value` `"PRIVATE KEY"`)
- **THEN** the result is a `text<241>`, where the same chain over `formats::armor("PRIVATE KEY")` gives a `text<347>`

#### Scenario: An invalid label
- **WHEN** a program uses `formats::basic_armor<L>`, encoding bytes with it, whose `L::value` is `"public  key!"` (two spaces between two labelchars, outside RFC 7468's grammar, where `"public key!"` is a valid label)
- **THEN** compilation stops with the message that an armor's label is 1 to 64 characters of RFC 7468's grammar, the build's only error, while a program that only names `formats::basic_armor<L>` or asks whether it has a codec builds

## MODIFIED Requirements

### Requirement: Contract: value_codec for typed values
`codecs::value_codec<Format, Value>` SHALL be declared and not defined by the core; a library MUST be able to specialize it for a format and a type it owns with `output` (`output_kind::bytes` or `output_kind::text`), optionally `secret`, a static `max_encoded_size` (the longest encoding its `encode` writes) and a static `max_decode_input_size` (the longest input its `decode` accepts, in the elements it reads: bytes for `output_kind::bytes`, characters for `output_kind::text`; its acceptance contract, which the core enforces on every path, the requirement "Contract: the decode bound is enforced on every path"), `encoded_size(format, value)`, `encode(format, value, output_span)` and `decode(format, input) -> result<Value>`, encoding only, decoding only, or both, and MAY add overloads of `encoded_size`, `encode` and `decode` taking `detail::secret_tag` first, which the core MUST call in a secret operation, `over` included. A value codec that states both bounds with `max_decode_input_size` below `max_encoded_size` MUST stop the build with a message that its decode would refuse its own longest encoding. Its errors MUST reach the caller unchanged.

#### Scenario: A typed value round-trips
- **WHEN** a test specializes `value_codec` for a format of its own and a type holding a 16-bit number written as two big-endian bytes, then calls `codecs::encode(format, value)` and `codecs::decode<Type>(format, bytes)`
- **THEN** the encoding is `bytes<2>` (the value codec states `max_encoded_size = 2`) and the decode gives the value back

#### Scenario: A decode bound below the encoded bound
- **WHEN** a program decodes with a value codec that states `max_encoded_size = 12` and `max_decode_input_size = 8`
- **THEN** compilation stops with the core's message that the value codec's `max_decode_input_size` is below its `max_encoded_size`

#### Scenario: A direct decode past the bound is the core's
- **WHEN** a value codec with `max_decode_input_size = 16` is given 17 bytes by `codecs::decode<Value>(format, bytes)`
- **THEN** the result is `codecs::error::input_too_long` and the value codec is not called

### Requirement: Composition: over
`codecs::over<Outer, Inner>` SHALL be a format whose encode encodes with `Inner` and then with `Outer`, and whose decode decodes with `Outer` and then with `Inner`; `Inner` MAY be a codec or a value codec's format, `Outer` MUST be a codec, text feeding `Outer` as bytes. Its `name` MUST be `Outer`'s, `" over "` and `Inner`'s; it MUST be constructible from values by class template argument deduction; it MUST be constant time when every link is and secret when any link's operation is; its intermediate MUST be held in place when its bound is known at compile time: the input's static size (with no cap; the stack it costs is documented), the inner value codec's `max_encoded_size` for an encode, or the inner value codec's `max_decode_input_size` when it is at most 4096 for a decode of a value (the requirement "Composition: over decodes a value in place under its decode bound"); it MUST otherwise come from `over`'s allocator (a third template parameter, `std::allocator<std::uint8_t>` by default, deduced from `over{outer, inner, allocator}`), and MUST be wiped when the chain is secret, each link's secret arithmetic running in a secret chain. With a heap intermediate its exact sizes, its encode and decode and the core's buffer forms over it run the inner link into the intermediate, allocate and MUST NOT be `noexcept`; with a static bound they MUST be `noexcept` and allocate nothing. A fault of a link's configuration MUST be the chain's, the outer link's first, before any data; a fault of a link's encode MUST be the chain's before any `prepare`, the inner link's always and the outer link's on an intermediate in place (with a heap intermediate the outer link's is found by its encode, after `prepare`, codecs' tokens being restored). An intermediate whose exact size is past its bound MUST be refused with `input_too_long` before it is made. `over` MUST stay one-shot.

#### Scenario: Hex over base64
- **WHEN** 16 bytes are encoded with `codecs::over{codecs::formats::hex, codecs::formats::base64}` and decoded back
- **THEN** the text is the hex of the base64 text, the bytes come back, and nothing is allocated

#### Scenario: A value codec with no decode bound
- **WHEN** a value of a value codec that states no `max_decode_input_size` is decoded through `over` from a `std::string_view`, with an arena's allocator in the chain
- **THEN** the intermediate is allocated from the arena, as before this change

### Requirement: Tests: vectors, fuzzing and lanes
The library's tests SHALL include RFC 7468's examples with OpenSSL's PEM as the armor's oracle, RFC 4648 section 10's vectors, BIP-173's and BIP-350's lists, Bitcoin Core's `base58_encode_decode.json` (read at run time from the superproject's submodule `third_party/libs/bitcoin`, never copied into the library, CODING-GUIDELINES chapter 10), Boost.URL's functions as the oracle of `percent`, the contract's tests (every token, Boost.URL's tokens, the default results' types, typed decodes, `over`, the concepts and the compile-time refusals, each refusal of a declared type pinned by a message test: the list, a reason in each direction, a listed pair with no value codec, a composition, a buffer form, `check_conversion`, the typed decode's input of the wrong kind), the armor's tests for `basic_armor` beside `armor_t`'s (OpenSSL's PEM, RFC 7468's examples, its stream, its exact capacity, an invalid label's message), the allocation test, the wipe tests, the own lane `constant-time` (memcheck, MemorySanitizer where crypto runs it, dudect with an A/A control, a planted leak that must fail, over every constant-time format, base58's secret operations and a secret value decoded through `over{armor, ...}` from a text of a dynamic size) and the own lane `fuzz`, one target per decoder (the armor's included), one for `over` and one for `over` of a value codec with a decode bound (`over_value`), each asserting no crash, no heap in the buffer form, that what it encodes decodes back to the same bytes, that what decodes encodes back to the same text for the formats whose decode is canonical (case folded where decode takes either case; the armor after normalising its line endings; percent against Boost.URL's `decode`; `over` by bytes alone; `over_value` by value, with no heap at all and against a two-step reference), and that the stream form, split where a prefix the fuzzer controls chooses, gives the one-shot form's bytes and error; the stream tests (every format's stream equal to its one-shot form for every chunking, the protocol's states, a failing call writing nothing, configuration faults first, `pipe`, `drain`, `each`, `buffered`, the guards nesting in a secret pipe), the toy non-byte transformer test, and the allocator tests (an arena resource, a wiping-checking allocator). Every test MUST run on native, wasip2, wasip3 and Emscripten with its `_no_exceptions` twin, and on MSVC and Apple clang as the other libraries.

#### Scenario: A fuzzed base64 decoder
- **WHEN** the fuzz target of `base64` runs for its bounded time from the vectors' corpus
- **THEN** no input crashes, the buffer form allocates nothing, every accepted text encodes back to itself and every chunking of it gives the one-shot form's bytes and error

#### Scenario: A secret value through the armor under memcheck
- **WHEN** the constant-time lane marks undefined the payload of an armor decoded through `over` into a secret value of the test's own from a `std::string_view`
- **THEN** no conditional jump and no address depends on it in the armor, the bound's check or the intermediate

### Requirement: Contract: concepts and the compile-time refusal
The concepts `codecs::format<F>`, `codecs::encodable<V, F>` and `codecs::decodable<V, F>` SHALL hold as follows: `format<F>` when `F` is copyable with a `static constexpr` `name` that converts to `std::string_view`; `encodable<V, F>` when `V` is a byte input, `codec<F>` is specialized and no value codec of the pair encodes it, or `value_codec<F, V>` is specialized with `encode` and, when `codecs::value_formats<V>` is declared, the pair converts by that declaration (the requirement "Contract: a value type's formats, declared"); `decodable<V, F>` when `V` is a byte result the core builds, `codec<F>` is specialized and no value codec of the pair decodes it, or `value_codec<F, V>` is specialized with `decode` and, for a declared `V`, the pair converts by the declaration. A call with any other pair of a type with no declaration MUST stop the build in a `static_assert` whose requirement, `detail::converts<Value, Format>`, names the format's type in full (a C++20 message is a literal and cannot hold `F::name`) and whose message says that the format does not convert this type and to include the format's header or to specialize `value_codec`; a pair of a declared type MUST be refused as the requirement "Contract: a value type's formats, declared" says. A refused pair's operation MUST have a well-formed declaration and exception specification, so that the refusal is the build's only error.

#### Scenario: A pair that does not exist
- **WHEN** a program calls `codecs::decode<std::chrono::seconds>(codecs::formats::hex, text)`
- **THEN** compilation stops with a message whose requirement names `webcpp::codecs::formats::hex_t` and which says that the format does not convert this type

#### Scenario: A declared pair refused with one error
- **WHEN** a program calls `codecs::encode(format, value)` for a declared value type and a format its declaration does not list, with the compiler's error limit unset
- **THEN** the build reports exactly one error, the list's

### Requirement: Interoperation: a library registers its formats
A library SHALL be able to register a format of its own, a codec or a value codec, in a header of its own, with no change to codecs, to mark its secret types with `is_secret` and its fixed byte types with `fixed_byte_storage`, to declare its value types' formats and reasons with `value_formats`, and to name an armor whose label follows from its content with `formats::basic_armor`; such a format MUST work with every operation, token and `over` as codecs' own formats do, and codecs' `encode` and `decode` MUST be its verbs, a library needing none of its own.

#### Scenario: A base58 checksum of hash's kind
- **WHEN** a header outside codecs declares a 4-byte checksum type and a format `base58_with_checksum`, `basic_base58<100, bitcoin_alphabet, that type>` (the form of webcpp::hash's `hash::formats::base58_with_checksum` over its double SHA-256, what Bitcoin calls Base58Check), and a program includes it
- **THEN** `codecs::encode(base58_with_checksum, payload)` and `codecs::decode(base58_with_checksum, text)` work, a bad checksum is refused with `checksum_mismatch`, and a program that does not include that header does not see the name

#### Scenario: A family of types declared at once
- **WHEN** a test header declares `value_formats` by one partial specialization constrained by a concept its two toy types satisfy, each with its own list, and a reason refusing an `over` of `formats::armor_t` over its DER format
- **THEN** each type's refusal prints its own list, and `codecs::encode(codecs::over{codecs::formats::armor("CERTIFICATE"), toy_spki}, point)` stops with the reason's sentence

### Requirement: Documentation: the page
The library SHALL have its page under `libs/codecs/doc/`, built by `b2 doc`: what codecs is, one section per format (what it is, an example, its pitfalls: base58's quadratic cost, its bound (100 bytes for `formats::base58`, a larger instance named by `basic_base58<N, Alphabet>`, its scratch in place), an alphabet of a program's own, its checksum parameter (webcpp::hash's `base58_with_checksum` is what Bitcoin calls Base58Check) and its constant time only when secret, bech32's maximum length (a template parameter, a larger instance for Lightning), its words mode (a word is a 5-bit value, not a machine word; a segwit version is a word, never a byte) and what it leaves to webcpp::bitcoin, percent's `CharSet`, the armor's strict form and `basic_armor`, the armor whose label is in its type and whose result is exactly as long as its longest text), the tokens with Boost.URL's, the default and fixed results, secrecy, composition (where a value's intermediate lives under its decode bound, the order of the errors), streams (the two concepts, the flow, the borrowed input, `pipe`, `drain`, `buffered`, which formats stream natively), allocators (the `codecs::pmr` aliases and the tokens with an allocator), writing a format (`codec`, `value_codec` with `max_encoded_size` and `max_decode_input_size`, `is_secret`, `fixed_byte_storage`, `stream_codec`, and declaring a value type's formats: `value_formats`, the order of the refusal, a composition, a reason, `check_conversion`, that codecs' verbs are every library's), writing a transformer of other data, and the changelog, every example built and run in the lanes, `over_value.cpp` and `value_formats.cpp` among them.

#### Scenario: The examples run
- **WHEN** the lanes build `libs/codecs/example`
- **THEN** every example of the page builds and runs on every target its Jamfile declares
