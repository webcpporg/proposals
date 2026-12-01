## Why

`codecs::over<Outer, Inner>` holds the bytes between its links, its intermediate, in place only
when their bound is known at compile time: the input's type states its size, or, for an encode,
the inner value codec states `max_encoded_size`. A decode reads a text, and a text arrives as a
`std::string_view` or a `std::string`, whose size is not static, so every decode of a value
through `over` from such a text puts the intermediate on the heap, from `over`'s allocator. PEM
is exactly that: crypto's `pem(F)` is `over<formats::armor_t, F>`, a PEM file is a run-time
string, and `codecs::decode<p256::public_key>(pem(spki), text)` allocates, is not `noexcept`, and
breaks crypto's owner decision 3 ("no heap").

crypto's `formats` change worked around it (its design R24): `crypto::decode` of a PEM format runs
the two links itself, the armor into a stack buffer of the inner format's decode bound and then
the inner value codec, while `codecs::decode` of the same format and text still allocates. The
owner's decision 23 of that change gave every crypto value codec a decode bound of its own,
`max_decode_input_size`, the longest encoded input its decoder accepts (equal to
`max_encoded_size` today: 48 for Ed25519's and X25519's `pkcs8`, 138 for P-256's; larger than it
once PKCS#8 v2 is accepted), so that the stack buffer is sized by what the decoder takes, not by
what the encoder writes. On 2026-11-30 the owner approved the plan's question Q1: codecs' `over`
decodes in place under the inner value codec's decode bound, as a small codecs change queued
right after `formats` and before `hpke`. This is that change.

## What Changes

- **The decode bound joins codecs' value codec contract, enforced on every path.**
  `value_codec<Format, Value>` MAY state `static constexpr std::size_t max_decode_input_size`, the
  longest encoded input its `decode` accepts, in bytes for a value codec of bytes and in
  characters for one of text; codecs adopts crypto's name (crypto's R37). The core refuses every
  longer input with `codecs::error::input_too_long` before the value codec sees it, in the direct
  `decode<Value>(format, input)` (any input type, public or secret) and through `over` alike, so
  that the error is the same whatever the path (owner decision 29, 2026-11-30): the bound is the
  value codec's acceptance contract. When a value codec states both bounds,
  `max_decode_input_size` must not be below `max_encoded_size`, a check the core makes at compile
  time.
- **`over` decodes a value in place under that bound.** The intermediate of
  `decode<Value>(over{outer, inner}, text)` is held in place, in the frame of `over`'s decode,
  sized by the smallest bound known at compile time: the outer link's bound on a text of a static
  size (unchanged), and the inner value codec's `max_decode_input_size` when it is at most 4096
  bytes. An intermediate whose exact size, which the outer link's `decoded_size` gives after it
  checked the whole text, is past the decode bound is refused with `codecs::error::input_too_long`
  before it is made or written, after the outer link's own errors, whether it would have been in
  place or on the heap. With the intermediate in place the decode is `noexcept` when the links'
  calls are, and allocates nothing.
- **Unchanged:** a value codec with no decode bound (the intermediate stays on the heap for a
  text of a dynamic size); a decode bound above 4096 bytes (the heap, its allocation never above
  the bound); the encode side, and its outer link's encode fault found after `prepare` with a
  heap intermediate; `over`'s own value codec, which states no decode bound.
- **The lanes:** the constant-time lane gains the path of a secret value decoded through
  `over{armor, ...}` from a text of a dynamic size, under memcheck and MemorySanitizer; the fuzz
  lane gains a target, `over_value`, whose chains decode with no heap at all and agree with a
  two-step reference.
- **The page:** composition's "Where the intermediate lives", writing a format's value codec
  section, a new example `over_value.cpp`, the changelog's line.
- **crypto's follow-up, in the same stream:** crypto's change `pem-forward`
  (`libraries/crypto/openspec/changes/pem-forward/`) removes the R24 workaround, so that
  `crypto::decode` of a PEM format forwards to `codecs::decode` as every other format does; the
  superproject moves both gitlinks together, since codecs' change alone changes what crypto's
  `formats` tests assert of `codecs::decode` of a PEM format.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `codecs`: the value codec's optional decode bound, and `over`'s decode of a value in place
  under it.

## Impact

- **Kind:** webcpp's own (`"port-of": null`), as codecs' genesis.
- **Breaking:** no API is removed. A decode of a value whose value codec states a decode bound,
  given an input past that bound, returns `codecs::error::input_too_long` where it returned the
  value codec's own error, directly and through `over` (owner decision 29); through `over` such a
  decode no longer allocates and becomes `noexcept`.
- **Implementation:** webcpporg/codecs (`include/webcpp/codecs/detail/core/over.hpp`,
  `contract.hpp`, `secrecy.hpp`, `size_maximum.hpp`, `tokens.hpp`; tests, the constant-time and fuzz
  lanes, the page, an example, the changelog's line), webcpporg/crypto through its change
  `pem-forward`, the superproject (both gitlinks). The plan is `reference/plan.md`.
- **Status:** approved by the owner on 2026-11-30 (crypto `formats`' question Q1); accepted with
  `reference/plan.md`; the error past the bound decided by the owner on 2026-11-30 (owner
  decision 29) and the 4096 cap (owner decision 30).
