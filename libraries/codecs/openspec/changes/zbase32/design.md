## Context

codecs (genesis, `libraries/codecs/openspec/changes/genesis/`, and one-verb) has seven formats over
one contract. base32 and base32hex (genesis D13, B13) share one implementation,
`detail/formats/base32.hpp` (the arithmetic, a reader that accumulates its verdict by masks) and the
codec and stream codec templates of `<webcpp/codecs/base32.hpp>`, parameterised by `bool Hex`; both
are constant time on every call (D12) and stream natively (D20).

z-base-32 (Zooko O'Whielacronx, "human-oriented base-32 encoding", version 0.9.4.6, November 2009,
<https://philzimmermann.com/docs/human-oriented-base-32-encoding.txt>) is RFC 4648's base32 with
another alphabet, `ybndrfg8ejkmcpqxot1uwisza345h769`, no padding, and lower case. pkarr
(<https://github.com/pubky/pkarr>, read at `3dca3397409109f7da55d1c65ba7c3018dbfb5c7`, 2026-12-01)
writes its keys with the Rust crate `base32` 0.5.1, `Alphabet::Z`: its encoder is the RFC's
grouping over that alphabet, unpadded; its decoder maps lower case alone (its inverse table has no
upper-case entry and no `=`), ignores the bits past the last byte and truncates a text whose length
no byte count has.

## Goals / Non-Goals

**Goals:** `formats::zbase32` with codecs' whole contract (sizes, buffer forms, tokens, default and
typed results, secrecy, `over`, streams), byte-exact with pkarr's encoder, constant time as base32,
tested against pkarr's vectors and the document's.

**Non-Goals:** the document's bit-length mode; a configurable alphabet or case; pkarr's URL parsing
(`pk:`, a key as a TLD), which is pkarr's port's; Crockford's base32 or any other variant.

## Decisions

**D1: one implementation, the alphabet a type.** `base32_codec<Hex, Format>`,
`base32_stream_codec<Hex, Format>`, `base32_reader<Hex>` and the group functions take an alphabet
type in place of `bool Hex`: `detail::base32_alphabet<Hex>` (RFC 4648's two, over the arithmetic as
it is) and `detail::zbase32_alphabet`. An alphabet states `symbol_of`, `five_bits_of` and
`has_padding`. The codec and the stream codec move to `detail/formats/base32_codec.hpp`, which
`base32.hpp` and `zbase32.hpp` include; neither public header includes the other. Alternative
rejected: a copy of the base32 codec for z-base-32 (750 lines of the same state machine twice, two
places to fix a stream bug).

**D2: the alphabet by masks.** z-base-32's symbols are no ranges of ASCII, so `zbase32_alphabet`
reads its 32 symbols in a loop of `secure::constant_time::is_equal_mask`: a value's symbol is the OR
of each entry masked by whether its index is the value, a character's value the OR of each index
masked by whether its entry is the character, and its fault the complement of the OR of the masks.
32 comparisons a character, no table indexed by a data byte, no branch on one. Alternative
rejected: a 256-entry inverse table, which is what the constant-time rule forbids.

**D3: no padding.** An alphabet without padding makes the reader treat `=` as any character that is
no symbol, and the codec's padded flag is false for a format with no `padding_option`; nothing else
of the reader changes. `max_encoded_size` is the unpadded size when the format cannot pad, so that
the default result of 32 bytes is `text<52>`.

## Rulings (the stream's calls; the scope is the owner's)

- **R1: bytes only.** codecs converts bytes; the document's bit-length mode needs the length in bits
  out of band and has no place in `codec`. The document's byte examples (24 bits: `F0BFC7` is
  `6n9hq`, `D47A04` is `4t7ye`) are vectors; its 1-, 2-, 10-, 20- and 30-bit rows are not.
- **R2: lower case alone.** Encode writes lower case, the document's alphabet. Decode takes lower
  case alone; an upper-case letter is `invalid_character`. pkarr's decoder refuses upper case (its
  table) and its JavaScript binding's tests list an upper-case key as invalid; decode stays canonical,
  one text for one byte string, as codecs' formats are where their specification does not ask for
  either case (base32 and hex take either by RFC 4648, B12 and B13).
- **R3: `=` is no symbol.** z-base-32 has no padding character, so `=` is `invalid_character`, not
  `invalid_padding` as in base32 with the padding omitted: there is no padding to be wrong.
- **R4: a length no byte count has** (a remainder of 1, 3 or 6 characters modulo 8) is
  `invalid_length`, as unpadded base32's. pkarr's decoder truncates such a text; codecs refuses it.
- **R5: the bits past the last byte are zero,** else `invalid_padding`, as base32's (the document's
  encoder writes them zero, so a text with others is no encoding). pkarr's decoder ignores them:
  `yg4gx...r5no` decodes in both, `yg4gx...r5nt` (the same bytes, a trailing bit set) in pkarr
  alone. A key's 52nd character is thus `y` or `o`. pkarr's own test of an invalid key,
  `c1bkg8...mbus`, is such a text: pkarr decodes it and refuses the point, codecs refuses the text
  with `invalid_padding`. The error's name is base32's, which reports the same fault under it.
- **R6: always constant time** (`codec<formats::zbase32_t>::constant_time` is true), as base32:
  pkarr's keys are public, but the format is also a way to write a secret (a seed), and the cost is
  32 comparisons a character. The constant-time lane runs its paths under memcheck and
  MemorySanitizer; dudect gains `zbase32_decode` and `zbase32_encode` with their A/A controls.
- **R7: the name.** `formats::zbase32`, its type `formats::zbase32_t`, `name` `"zbase32"`, the header
  `<webcpp/codecs/zbase32.hpp>`; no option, so the format is a value with no call.
- **R8: exact sizes.** `max_encoded_size(n)` is the unpadded size, `ceil(8n / 5)`; `max_decoded_size`
  is base32's, `floor(5m / 8)`.
- **R9: the order of the errors** is B23's, as base32's: `invalid_character` (an upper-case letter
  and `=` among them), then `invalid_length`, then `invalid_padding`.
- **R10: the vectors' provenance.** pkarr's at `3dca339` (`pkarr/src/types/keys.rs`: the key
  `yg4gx...r5no` with its 32 bytes, and the keys its tests and docs write; `bindings/js/pkg/test/
  edge-cases.js`: its invalid keys), copied into `test/zbase32_vectors.hpp` with the files, lines
  and commit beside them; the document's two byte examples. pkarr is read, never vendored: the
  vectors are a few lines, as bech32's BOLT 11 example is.

## Risks / Trade-offs

- [The loop of 32 comparisons a character is slower than a table] -> the cost of the constant-time
  rule, about 64 mask operations a character; z-base-32's texts are keys and short.
- [The template parameter of base32's detail changes] -> `detail` is not API; base32's tests that
  name the detail types follow, and its behaviour is pinned by its unchanged tests.

## Migration Plan

None: a new format. The superproject moves `libs/codecs` after webcpp#65 merges.

## Open Questions

None for the owner: R1 to R10 are the stream's calls and may be overturned.
