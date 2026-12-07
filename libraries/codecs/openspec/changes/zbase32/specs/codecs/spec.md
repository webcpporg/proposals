## ADDED Requirements

### Requirement: Format: zbase32
`<webcpp/codecs/zbase32.hpp>` SHALL declare `formats::zbase32`, of type `formats::zbase32_t` and name `"zbase32"`, with no option: z-base-32 (version 0.9.4.6 of its document) over bytes, five bytes as eight symbols of the alphabet `ybndrfg8ejkmcpqxot1uwisza345h769`, the bytes' bits most significant first, the last group as short as its bytes make it (2, 4, 5 or 7 symbols) with its unused bits zero, and no padding. Encode MUST write lower case. Decode MUST take the alphabet's lower-case symbols alone and be canonical: an upper-case letter, `=` and any other character that is no symbol are `invalid_character`; a length whose remainder modulo 8 is 1, 3 or 6 is `invalid_length`; non-zero bits past the last byte are `invalid_padding`; a text with several faults reports the lowest value. `max_encoded_size(n)` MUST be the exact size, `(8 * n + 4) / 5`, so that 32 bytes encode into `text<52>`, and `max_decoded_size(m)` `5 * m / 8`, so that `text<52>` decodes into `bytes<32>`. A text MAY be decoded into its own storage. The format MUST stream natively and be constant time on every call, by the implementation base32 uses.

#### Scenario: pkarr's key
- **WHEN** the 32 bytes pkarr's tests give for the key `yg4gxe7z1r7mr6orids9fh95y7gxhdsxjqi6nngsxxtakqaxr5no` are encoded with `codecs::formats::zbase32`, and the text decoded
- **THEN** the encode is that text, of type `text<52>` from a `std::array<std::uint8_t, 32>`, and the decode is the 32 bytes

#### Scenario: The document's byte examples
- **WHEN** the bytes `F0 BF C7` and `D4 7A 04` are encoded
- **THEN** the texts are `6n9hq` and `4t7ye`, and each decodes back

#### Scenario: Canonical decode
- **WHEN** pkarr's key is decoded in upper case, with a `=` appended, cut to 51 characters, and with its last character `t` in place of `o` (the same bits, one trailing bit set)
- **THEN** the results are `invalid_character`, `invalid_character`, `invalid_length` and `invalid_padding`, and the buffer is untouched

#### Scenario: The stream equals the one-shot form
- **WHEN** pkarr's key and random texts are streamed through `codecs::encoder(formats::zbase32)` and `codecs::decoder(formats::zbase32)`, public and secret, in every chunking
- **THEN** every result equals the one-shot form's bytes or error

## MODIFIED Requirements

### Requirement: Constant time: hex, base32, base64, bech32 and armor always, base58 when secret
The encode and decode of `hex`, `base32`, `base32hex`, `zbase32`, `base64`, `base64url`, `bech32`, `bech32m` and `armor`, in their one-shot and stream forms, SHALL, on every call, and of `base58` when the operation is secret (a secret input or a secret destination), index no table by a data byte and branch on no data byte; decode MUST accumulate its verdict over the whole input and report it once, and a secret `base58` MUST run a number of operations that depends on the input's length alone. Only the input's length, the output's length, the format's options, bech32's human-readable part, the armor's structure (its line endings, the optional final line ending, the boundary lines and their positions, and the label) and the result's success MAY be public; the armor's decoder MAY branch on its structure, and only its base64 payload's symbols MUST be decoded in constant time. `codec<F>::constant_time` MUST be true for the always constant-time formats and false for the others, and `codec<formats::basic_base58<...>>::constant_time_when_secret` MUST be true for every instance; a secret base58 decode with a checksum MUST compare it with `secure::constant_time_equal` inside the engaged guard. On arm64 a secret operation MUST set DIT for its duration and restore the thread's state after it through `secure::timing_guard`, engaged only when the operation is secret. The masks MUST be webcpp::secure's constant-time blocks, and a verdict branched on by design MUST pass through `secure::declassify` first; the library MUST hold no timing guard, wipe or constant-time primitive of its own.

#### Scenario: memcheck sees no secret-dependent access
- **WHEN** the constant-time lane marks the input undefined and runs encode and decode of each always constant-time format, and base58's secret encode and decode, under memcheck
- **THEN** no conditional jump and no address depends on it, while the planted table-indexed hex is reported

#### Scenario: A chunked stream under memcheck
- **WHEN** the constant-time lane marks the input undefined and streams each always constant-time format's encoder and decoder, made with `codecs::secret_operation`, in chunks of fixed public sizes
- **THEN** no conditional jump and no address depends on the input in any `send`, `receive` or `flush`, except the declassified verdict after `flush`

#### Scenario: dudect judges
- **WHEN** dudect measures hex, base32, zbase32, base64, bech32 and armor decode, and base58's secret decode of a fixed length, with two classes of input natively
- **THEN** each case's |t| stays below the threshold, its A/A control too, and the planted leak exceeds it

#### Scenario: A secret operation sets DIT through secure
- **WHEN** a test defines secure's seam (`WEBCPP_SECURE_TIMING_ENTERED`) and encodes a secret type in hex, then encodes public bytes in hex
- **THEN** the seam records one guard entered for the secret call, in codecs' function, and none for the public call

### Requirement: Streams of the formats: encoder and decoder
`codecs::encoder(format)` and `codecs::decoder(format)` SHALL return a transformer of `std::uint8_t` to `char` (and back) that is a `one_shot_transformer` for every format with a codec, and also a `stream_transformer` when the format's header specializes `codecs::stream_codec<Format>`: hex, base32, base32hex, zbase32, base64, base64url, percent, armor, bech32 and bech32m. base58 MUST NOT stream natively and MUST stream through `buffered`. bech32's stream decoder MUST hold the raw characters in place and deliver nothing until `flush` has found the separator (the last `1`) and verified the checksum, with a hold of the format's `MaximumLength` characters by default (90 for `formats::bech32`) and `capacity<N>`, counting characters and at most the stream codec's `maximum_hold` (bech32's `MaximumLength`), for another, a larger `N` stopping the build in one `static_assert` before the decoder type is named; a longer text is read by a larger instance of `basic_bech32`. `encoder(over{outer, inner})` and `decoder(over{outer, inner})` MUST be a one-shot transformer always and a stream transformer, through an inner pipe, when both links stream natively. `codecs::encoder(format, codecs::secret_operation)` MUST make the transformer secret. The one-shot `encode` and `decode` MUST be unchanged.

#### Scenario: A file in base64 with no heap
- **WHEN** a program reads a file in 4096-byte chunks into one buffer, sends each chunk to `codecs::encoder(codecs::formats::base64)` and drains into a fixed output span before reading the next
- **THEN** the text equals the one-shot encoding of the whole file and no allocation is counted

#### Scenario: Armor as a stream
- **WHEN** a DER is streamed through `codecs::encoder(codecs::formats::armor("PUBLIC KEY"))` in chunks of 5 bytes, and the result through `codecs::decoder(codecs::formats::armor)`
- **THEN** the text equals the one-shot armor, byte for byte, and the decoder gives the DER and `label()` "PUBLIC KEY" after `flush`

### Requirement: Tests: vectors, fuzzing and lanes
The library's tests SHALL include RFC 7468's examples with OpenSSL's PEM as the armor's oracle, RFC 4648 section 10's vectors, pkarr's z-base-32 keys and the z-base-32 document's byte examples (copied with their commit and files, never vendored), BIP-173's and BIP-350's lists, Bitcoin Core's `base58_encode_decode.json` (read at run time from the superproject's submodule `third_party/libs/bitcoin`, never copied into the library, CODING-GUIDELINES chapter 10), Boost.URL's functions as the oracle of `percent`, the contract's tests (every token, Boost.URL's tokens, the default results' types, typed decodes, `over`, the concepts and the compile-time refusals, each refusal of a declared type pinned by a message test: the list, a reason in each direction, a listed pair with no value codec, a composition, a buffer form, `check_conversion`, the typed decode's input of the wrong kind), the armor's tests for `basic_armor` beside `armor_t`'s (OpenSSL's PEM, RFC 7468's examples, its stream, its exact capacity, an invalid label's message), the allocation test, the wipe tests, the own lane `constant-time` (memcheck, MemorySanitizer where crypto runs it, dudect with an A/A control, a planted leak that must fail, over every constant-time format, base58's secret operations and a secret value decoded through `over{armor, ...}` from a text of a dynamic size) and the own lane `fuzz`, one target per decoder (the armor's included), one for `over` and one for `over` of a value codec with a decode bound (`over_value`), each asserting no crash, no heap in the buffer form, that what it encodes decodes back to the same bytes, that what decodes encodes back to the same text for the formats whose decode is canonical (case folded where decode takes either case; the armor after normalising its line endings; percent against Boost.URL's `decode`; `over` by bytes alone; `over_value` by value, with no heap at all and against a two-step reference), and that the stream form, split where a prefix the fuzzer controls chooses, gives the one-shot form's bytes and error; the stream tests (every format's stream equal to its one-shot form for every chunking, the protocol's states, a failing call writing nothing, configuration faults first, `pipe`, `drain`, `each`, `buffered`, the guards nesting in a secret pipe), the toy non-byte transformer test, and the allocator tests (an arena resource, a wiping-checking allocator). Every test MUST run on native, wasip2, wasip3 and Emscripten with its `_no_exceptions` twin, and on MSVC and Apple clang as the other libraries.

#### Scenario: A fuzzed base64 decoder
- **WHEN** the fuzz target of `base64` runs for its bounded time from the vectors' corpus
- **THEN** no input crashes, the buffer form allocates nothing, every accepted text encodes back to itself and every chunking of it gives the one-shot form's bytes and error

#### Scenario: A secret value through the armor under memcheck
- **WHEN** the constant-time lane marks undefined the payload of an armor decoded through `over` into a secret value of the test's own from a `std::string_view`
- **THEN** no conditional jump and no address depends on it in the armor, the bound's check or the intermediate

### Requirement: Documentation: the page
The library SHALL have its page under `libs/codecs/doc/`, built by `b2 doc`: what codecs is, one section per format (what it is, an example, its pitfalls: base58's quadratic cost, its bound (100 bytes for `formats::base58`, a larger instance named by `basic_base58<N, Alphabet>`, its scratch in place), an alphabet of a program's own, its checksum parameter (webcpp::hash's `base58_with_checksum` is what Bitcoin calls Base58Check) and its constant time only when secret, bech32's maximum length (a template parameter, a larger instance for Lightning), its words mode (a word is a 5-bit value, not a machine word; a segwit version is a word, never a byte) and what it leaves to webcpp::bitcoin, z-base-32's lower case and its use for pkarr's keys, percent's `CharSet`, the armor's strict form and `basic_armor`, the armor whose label is in its type and whose result is exactly as long as its longest text), the tokens with Boost.URL's, the default and fixed results, secrecy, composition (where a value's intermediate lives under its decode bound, the order of the errors), streams (the two concepts, the flow, the borrowed input, `pipe`, `drain`, `buffered`, which formats stream natively), allocators (the `codecs::pmr` aliases and the tokens with an allocator), writing a format (`codec`, `value_codec` with `max_encoded_size` and `max_decode_input_size`, `is_secret`, `fixed_byte_storage`, `stream_codec`, and declaring a value type's formats: `value_formats`, the order of the refusal, a composition, a reason, `check_conversion`, that codecs' verbs are every library's), writing a transformer of other data, and the changelog, every example built and run in the lanes, `over_value.cpp`, `value_formats.cpp` and `zbase32_pkarr.cpp` among them.

#### Scenario: The examples run
- **WHEN** the lanes build `libs/codecs/example`
- **THEN** every example of the page builds and runs on every target its Jamfile declares
