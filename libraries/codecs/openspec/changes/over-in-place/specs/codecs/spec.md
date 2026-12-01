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
The library's tests SHALL include RFC 7468's examples with OpenSSL's PEM as the armor's oracle, RFC 4648 section 10's vectors, BIP-173's and BIP-350's lists, Bitcoin Core's `base58_encode_decode.json` (read at run time from the superproject's submodule `third_party/libs/bitcoin`, never copied into the library, CODING-GUIDELINES chapter 10), Boost.URL's functions as the oracle of `percent`, the contract's tests (every token, Boost.URL's tokens, the default results' types, typed decodes, `over`, the concepts and the compile-time refusals), the allocation test, the wipe tests, the own lane `constant-time` (memcheck, MemorySanitizer where crypto runs it, dudect with an A/A control, a planted leak that must fail, over every constant-time format, base58's secret operations and a secret value decoded through `over{armor, ...}` from a text of a dynamic size) and the own lane `fuzz`, one target per decoder (the armor's included), one for `over` and one for `over` of a value codec with a decode bound (`over_value`), each asserting no crash, no heap in the buffer form, that what it encodes decodes back to the same bytes, that what decodes encodes back to the same text for the formats whose decode is canonical (case folded where decode takes either case; the armor after normalising its line endings; percent against Boost.URL's `decode`; `over` by bytes alone; `over_value` by value, with no heap at all and against a two-step reference), and that the stream form, split where a prefix the fuzzer controls chooses, gives the one-shot form's bytes and error; the stream tests (every format's stream equal to its one-shot form for every chunking, the protocol's states, a failing call writing nothing, configuration faults first, `pipe`, `drain`, `each`, `buffered`, the guards nesting in a secret pipe), the toy non-byte transformer test, and the allocator tests (an arena resource, a wiping-checking allocator). Every test MUST run on native, wasip2, wasip3 and Emscripten with its `_no_exceptions` twin, and on MSVC and Apple clang as the other libraries.

#### Scenario: A fuzzed base64 decoder
- **WHEN** the fuzz target of `base64` runs for its bounded time from the vectors' corpus
- **THEN** no input crashes, the buffer form allocates nothing, every accepted text encodes back to itself and every chunking of it gives the one-shot form's bytes and error

#### Scenario: A secret value through the armor under memcheck
- **WHEN** the constant-time lane marks undefined the payload of an armor decoded through `over` into a secret value of the test's own from a `std::string_view`
- **THEN** no conditional jump and no address depends on it in the armor, the bound's check or the intermediate
