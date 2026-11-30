## Context

After crypto's `formats` change (`libraries/crypto/openspec/changes/formats/`): `crypto::decode`
checks the pair and, for a `pem_t<Inner>` format given a text, calls `detail::decode_pem<Value>`,
which holds `secure::timing_guard` for a secret pair, decodes the armor (`format.outer`) through
codecs' buffer form into `std::array<std::uint8_t, max_decode_input_size<Inner, Value>>`, maps
codecs' `output_too_small` to `crypto::error::invalid_encoding`, decodes the DER through
`codecs::decode<Value>(format.inner, ...)` and wipes the buffer of a secret pair (R24). Every
other format forwards to `codecs::decode<Value>(format, input)`. `codecs::decode` of a PEM format
from a `std::string_view` allocates a heap intermediate, which `formats`' guide and tests state as
"the documented difference" (its Risks).

codecs' change `over-in-place` makes `over`'s value decode hold its intermediate in place under
the inner value codec's `max_decode_input_size` (at most 4096; crypto's largest is 138), refuse an
intermediate past it before it is made, wipe it in a secret chain, and be `noexcept` when the
links' calls are. Both changes run in one stream (codecs' design R13).

## Goals / Non-Goals

**Goals:** one decode path for every crypto format; no heap and `noexcept` for PEM through both
verbs; the same values and errors through `crypto::decode` and `codecs::decode`.

**Non-goals:** any change to the DER formats, their bounds, PKCS#8 v2 (still deferred, `formats`'
owner decision 23), the encode side.

## Decisions

- **R1. Ruling: `crypto::decode` forwards every format, PEM included, to
  `codecs::decode<Value>(format, input)` after the pair's check; `detail::decode_pem` is removed;
  `formats`' R24 is superseded** - why: codecs' `over` now does R24's two steps, in the same
  order (the armor's configuration, its structure and base64, the bound, the DER) and with the
  same wipe - cost if wrong: none; restoring the two steps is R24's 20 lines.
- **R2. Ruling: a PEM payload past the decode bound is `codecs::error::input_too_long` (codecs'
  Q1, recommendation A)** - why: it is codecs' refusal of `over`'s intermediate, and one error
  through both verbs keeps `formats`' rule that `crypto::decode` and `codecs::decode` give the
  same values and errors; with Q1's C, crypto's value codecs state
  `decode_input_too_long = crypto::error::invalid_encoding` instead and this ruling's error stays
  `invalid_encoding` - cost if wrong: the sentence of the spec and three assertions.
- **R3. Ruling: `crypto::decode` checks `noexcept(codecs::decode<Value>(format, input))` at compile
  time** (`static_assert`, message "webcpp::crypto: a decode of a crypto format allocates nothing
  and cannot throw: the inner format states max_decode_input_size") - why: the forward is
  `noexcept` only because every crypto value codec states a bound of at most 4096; the check
  keeps a later pair from silently allocating under a `noexcept` verb - cost if wrong: none.
- **R4. Ruling: crypto's own bound checks stay** (`formats`' R37: every crypto value codec that
  decodes states `max_decode_input_size`, equal to `max_encoded_size` until a change rules
  otherwise); its sentence that codecs ignores the member is superseded: codecs reads it - why:
  crypto's equality is stricter than codecs' order check (codecs' R2) - cost if wrong: none.
- **R5. Ruling: the secret path keeps its guards and wipe through codecs** - why: codecs engages
  `secure::timing_guard` for a secret operation and wipes `over`'s intermediate; crypto's value
  codecs hold their own guard (`formats`' R35); the timing coverage tests that named
  `detail::decode_pem` drop it - cost if wrong: none.
- **R6. Ruling: this change runs in codecs' `over-in-place` stream as its Task P1, merged right
  after codecs, the superproject moving both gitlinks in one pull request** - why: codecs' change
  alone makes `formats`' tests of `codecs::decode` of a PEM fail (it no longer allocates, and the
  error of a long payload changes) - cost if wrong: none.

## Risks / Trade-offs

- **The error of an over-long PEM payload changes** (R2), for a program that compared it with
  `invalid_encoding`. The guide's errors page says it.

## Migration Plan

codecs' `over-in-place` Tasks 1 to 4, then this change's Task P1 on branch `crypto/pem-forward` of
webcpporg/crypto, then the superproject's gitlinks and the delivery of codecs' plan (its Tasks 5
and 6).

## Open Questions

None of its own: R2 follows codecs' Q1.
