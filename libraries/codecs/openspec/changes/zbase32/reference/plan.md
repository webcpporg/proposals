# codecs zbase32 Implementation Plan

**Goal:** `formats::zbase32` in `<webcpp/codecs/zbase32.hpp>`, on base32's one implementation,
constant time and streaming natively, tested against pkarr's vectors (design R10).

**Spec:** `design.md` (D1 to D3, R1 to R10) and `specs/codecs/spec.md` of this change, binding.

**Paths:** every command runs from the superproject's root, a worktree on `origin/main` with
`libs/codecs` on the branch `codecs/zbase32` of webcpporg/codecs. `B2` is
`env -u CPATH -u CPLUS_INCLUDE_PATH -u C_INCLUDE_PATH b2 --user-config=.local/user-config.jam`.

## Task 1: the alphabet a type (D1)

Files: `include/webcpp/codecs/detail/formats/base32.hpp`, new
`include/webcpp/codecs/detail/formats/base32_codec.hpp`, `include/webcpp/codecs/base32.hpp`,
`test/base32_test.cpp`, `test/base32_stream_test.cpp`, `test/constant_time/dudect_test.cpp`.

1. The alphabet of RFC 4648's two, over the arithmetic as it is:

```cpp
template <bool Hex>
struct base32_alphabet {
    static constexpr bool has_padding = true;
    [[nodiscard]] static constexpr std::uint8_t symbol_of(std::uint8_t five_bits) noexcept {
        return base32_arithmetic::symbol_of<Hex>(five_bits);
    }
    [[nodiscard]] static constexpr std::uint8_t five_bits_of(std::uint8_t symbol,
                                                             std::uint8_t& error_mask) noexcept {
        return base32_arithmetic::five_bits_of<Hex>(symbol, error_mask);
    }
};
```

2. `base32_group_symbols`, `base32_last_group`, `base32_encode_bytes`, `base32_reader`,
   `base32_codec` and `base32_stream_codec` take `class Alphabet` in place of `bool Hex`; the reader's
   `=` is a padding character only when `Alphabet::has_padding`. The codec and the stream codec move
   to `base32_codec.hpp`, with `base32_padded<Alphabet>(format)` in place of `padding_is_written`.
3. Run base32's tests, its stream test, `noexcept_test` and `allocation_test` on native clang:
   every one passes, unchanged but for the detail names.

## Task 2: the format (D2, D3, R1 to R10)

Files: new `include/webcpp/codecs/detail/formats/zbase32.hpp`, `include/webcpp/codecs/zbase32.hpp`,
`test/zbase32_test.cpp`, `test/zbase32_stream_test.cpp`, `test/zbase32_vectors.hpp`,
`test/support/zbase32_reference.hpp`, `test/Jamfile`, `meta/include-boundaries.json`.

1. Tests first: the vectors (pkarr's key and bytes, pkarr's other keys round trip, pkarr's invalid
   keys with codecs' errors, the document's `6n9hq` and `4t7ye`), the forms, every error, every byte
   at every place against the reference, the sizes and default results' types, decode in place; the
   stream test as base32's. They fail to compile: no header.
2. The alphabet by masks:

```cpp
struct zbase32_alphabet {
    static constexpr bool has_padding = false;
    static constexpr std::string_view symbols = "ybndrfg8ejkmcpqxot1uwisza345h769";
    [[nodiscard]] static constexpr std::uint8_t symbol_of(std::uint8_t five_bits) noexcept {
        unsigned symbol = 0;
        for (unsigned index = 0; index < 32; ++index) {
            symbol |= secure::constant_time::is_equal_mask(unsigned{five_bits}, index) &
                      static_cast<unsigned char>(symbols[index]);
        }
        return static_cast<std::uint8_t>(symbol);
    }
    // five_bits_of: the OR of each index masked by its symbol's equality, the fault the
    // complement of the OR of the masks.
};
```

3. The format and the specializations:

```cpp
struct zbase32_t {
    static constexpr std::string_view name = "zbase32";
};
inline constexpr zbase32_t zbase32{};
template <> struct codec<formats::zbase32_t>
    : detail::base32_codec<detail::zbase32_alphabet, formats::zbase32_t> {};
template <> struct stream_codec<formats::zbase32_t>
    : detail::base32_stream_codec<detail::zbase32_alphabet, formats::zbase32_t> {};
```

4. The tests pass on native clang; then the five local lanes over the new tests.

## Task 3: the own lanes (R6)

Files: `test/constant_time/paths.hpp`, `ctgrind_test.cpp`, `msan_test.cpp`, `dudect_test.cpp`,
`test/fuzz/zbase32_fuzz.cpp`, `test/fuzz/corpus/zbase32/*`, `test/fuzz/Jamfile`.

1. The paths of 64 secret bytes (103 characters) encoded and decoded, one-shot, buffer, secret
   results and the secret stream, and the three faults' texts; dudect's `zbase32_decode` (64
   characters, class 0 every `y`) and `zbase32_encode` (40 bytes, class 0 zeros).
2. The fuzz target, `check_decoder(formats::zbase32, input, round_trip::same_text)`, and its corpus.
3. `B2 toolset=clang variant=release libs/codecs/test/constant_time//dudect_formats`; the Linux
   constant-time and fuzz lanes.

## Task 4: the page

Files: `doc/formats.adoc`, `doc/streams.adoc`, `doc/secrecy.adoc`, `doc/overview.adoc`,
`doc/changelog.adoc`, `example/zbase32_pkarr.cpp`, `example/zbase32_pkarr.expected`,
`example/Jamfile`, `README.md`, `AGENTS.md`.

```sh
B2 doc
```

## Task 5: the delivery

Every lane on the final head, the pull requests, their CI, the merges; after webcpp#65, the
superproject's pull request.
