## Open questions for the owner

One choice changes the public contract and nothing decided so far answers it. The plan is
written with its recommendation; the places that change with the answer are marked "(Q2)" in the
plan. (Q1, the error of an input past the decode bound, was answered by the owner on 2026-11-30:
owner decision 29.)

1. **Q2. The cap on the in-place intermediate of a decode bound.** The genesis puts an
   intermediate of a static bound in place with no cap (its R3): the caller chose a static input
   and can pass a view of a dynamic extent to reach the heap. A decode bound is the format
   author's, and the caller has no such escape; a value codec of a certificate or of a JSON
   document may state tens of kilobytes, and Emscripten's default stack is 64 KiB.
   - **A (recommended): in place when the bound is at most 4096 bytes, on the heap above it**,
     the bound still checked before the allocation. 4096 is the owner's own threshold of
     2026-11-26 for `assign_to`'s scratch (`detail::in_place_scratch_limit`), reused, not a new
     number. Every crypto bound (at most 138 today, 83 for PKCS#8 v2) is far below it.
   - **B: no cap**, as the genesis' R3: simpler to state, but a large bound costs every caller its
     stack, with no way out.

## Context

This change builds on webcpp::codecs as merged (codecs#1, `80d90d0`, its genesis
`libraries/codecs/openspec/changes/genesis/`, owner decisions 1 to 27 and the rulings of its
implementation) and on crypto's `formats` change as merged (`libraries/crypto/openspec/changes/formats/`),
which runs right before it.

What codecs does today, in `include/webcpp/codecs/detail/core/over.hpp`:

- `over<Outer, Inner, Allocator>` holds its intermediate in `in_place_intermediate<Bound, Secret>`
  (a `std::array` in the frame of each of its functions, its written bytes wiped by
  `secure::erase_secret` when the chain is secret) when `Bound` is known at compile time, and in
  `heap_intermediate<Secret, Allocator>` (a `std::vector` or a `basic_secret_byte_vector` of
  `over`'s allocator) otherwise.
- For a decode, `Bound` is `decoded_bound<Outer, view_bound_v<View>>()`, the outer link's
  `max_decoded_size` of the text's static size, or `std::dynamic_extent` for a `std::string_view`.
  The value decode (`over_value_decode`) asks the outer link's exact `decoded_size` (which checks
  the whole text, so the outer link's data errors come first), refuses a size past `Bound` with
  `input_too_long`, makes the intermediate, decodes the outer link into it and gives the written
  bytes to the inner value codec's `decode`.
- Its `noexcept` (genesis R3) follows the intermediate: `over_value_decode_is_noexcept` is false
  whenever `Bound` is `std::dynamic_extent`, so the typed `decode<Value>` of such a chain is not
  `noexcept`.
- A value codec states `output`, optionally `secret`, optionally `max_encoded_size` (which sizes
  the encode's intermediate and the default result); it states nothing about the longest input
  its decode takes. `SIZE_MAX` (`detail::size_maximum`, equal to `std::dynamic_extent`) is the
  saturated bound that means "no size to hold in place".
- `detail::in_place_scratch_limit = 4096` (tokens.hpp) is the threshold the owner set on
  2026-11-26 for `assign_to`'s scratch: in place up to 4096 elements, the target's allocator
  above.

What crypto does after `formats` (its design R24, R37 and owner decision 23): each crypto value
codec that decodes states `max_decode_input_size` (crypto's `formats.hpp` checks it is there and,
today, that it equals `max_encoded_size`); `crypto::decode` of `pem(F)` calls
`detail::decode_pem`, which decodes the armor through codecs' buffer form into a
`std::array<std::uint8_t, max_decode_input_size<F, Value>>`, maps `output_too_small` to
`crypto::error::invalid_encoding`, then calls `codecs::decode<Value>(format.inner, ...)` and wipes
the buffer of a secret pair; `codecs::decode` of the same format and text allocates, which crypto's
guide and tests state as "the documented difference".

## Goals / Non-Goals

**Goals:** one error, codecs' `input_too_long`, for every input past a value codec's decode
bound, on every path (owner decision 29); `codecs::decode<Value>(over{outer, inner}, text)` of a text of a dynamic size, when the
inner value codec states a decode bound, holds its intermediate in place, allocates nothing and is
`noexcept` when the links' calls are; the inner value codec never receives more than its decode
bound from `over`; a secret intermediate is wiped on every path; crypto's PEM decode becomes a
forward to codecs with no heap.

**Non-goals:** a decode bound on `codec<Format>` (a codec's `max_decoded_size(n)` already bounds a
decode from its input's size); a decode bound on `over`'s own value codec (R8); the encode side
of `over` (its intermediate is already in place under `max_encoded_size`, and its outer link's
encode fault after `prepare` stays as the genesis documents, R12); a stream form of a value
codec's `over` (decision 17 of the genesis: a value codec has no transformer); PKCS#8 v2, which
stays deferred (crypto's owner decision 23).

**Anti-goals:** a heap allocation where the decode bound is known and small; a stack array sized
by a bound the caller cannot see or escape; a secret byte of the intermediate left unwiped; two
errors for one input past the bound depending on the path it took.

## Owner decisions (binding)

28. **`over` decodes in place under the inner value codec's decode bound** (2026-11-30, crypto
    `formats`' question Q1, approved): a small codecs change queued right after `formats` and
    before `hpke`. The decode bound is the one owner decision 23 of crypto's `formats` gave every
    crypto value codec, `max_decode_input_size`, the longest encoded input its decoder accepts
    (48 for Ed25519's and X25519's `pkcs8`, 138 for P-256's, equal to `max_encoded_size` today),
    never `max_encoded_size`, which bounds the encoder's output. An intermediate longer than the
    bound is refused before it is written, as no inner decoder accepts it; codecs adopts crypto's
    name for the member, after which crypto's two steps become a forward.

29. **The decode bound is enforced by the core on every path** (2026-11-30, this design's
    question Q1, option B): the error code must always be the same
    whatever the path, so the same file read as PEM or as direct DER gives the same error.
    `codecs::decode` of a value codec that states `max_decode_input_size` refuses an input longer
    than it with `codecs::error::input_too_long` before the value codec sees it, directly
    (`decode<Value>(format, input)`, every input type a caller's buffer can be, public and
    secret) and through `over` alike.

The numbers 1 to 27 are the genesis'; this change continues them.

## Decisions

### D1. The decode bound in the value codec contract

```cpp
template <> struct value_codec<crypto::formats::pkcs8_t, crypto::curves::p256::keypair> {
    static constexpr codecs::output_kind output = codecs::output_kind::bytes;
    static constexpr bool secret = true;
    static constexpr std::size_t max_encoded_size = 138;       // optional: the longest encoding encode writes
    static constexpr std::size_t max_decode_input_size = 138;  // optional: the longest input decode accepts
    // encoded_size, encode, decode as the genesis' D4
};
```

`max_decode_input_size` is optional, a `static constexpr` value convertible to `std::size_t`,
counted in the elements `decode` reads: bytes for `output_kind::bytes`, characters for
`output_kind::text`. It is the value codec's acceptance contract (owner decision 29): the core
refuses every longer input with `input_too_long` before the value codec sees it, on every path,
so a bound smaller than the longest valid input refuses that valid input everywhere. A format
author therefore pins, with a test per value codec, that its largest valid input (exactly the
bound) decodes; codecs' tests do it for their records, crypto's `pem-forward` for every crypto
pair. The core reads it
through a detail concept, `detail::has_decode_input_bound<Codec>`, and
`detail::value_decode_bound<F, V>()` (the bound, or `std::dynamic_extent` when absent); there is
no public reader, as there is none for `max_encoded_size` (R1). When a value codec states both
bounds, the core stops the build if `max_decode_input_size < max_encoded_size` (R2).

### D2. Where the intermediate of a value decode lives

`over_value_decode` sizes its intermediate by `detail::over_value_middle_bound<Outer, Inner,
Value, View>()`, the smallest of the bounds known at compile time:

| The text | The inner value codec | The intermediate |
| --- | --- | --- |
| static size `N` (genesis) | no decode bound | in place, `codec<Outer>::max_decoded_size(N)` |
| static size `N` | decode bound `D` at most 4096 | in place, the smaller of the two |
| static size `N` | decode bound `D` above 4096 | in place, `codec<Outer>::max_decoded_size(N)` (the genesis' rule for a static text, no cap) |
| dynamic | decode bound `D` at most 4096 | in place, `D` (this change) |
| dynamic | decode bound `D` above 4096 | heap, from `over`'s allocator, exactly the written size, at most `D` (Q2) |
| dynamic | no decode bound | heap, from `over`'s allocator (genesis, unchanged) |

A bound of `SIZE_MAX` is above 4096 and never refuses anything: it is no bound, with no special
case.

### D3. The refusal past the bound

**Directly** (owner decision 29): `decode<Value>(format, input)` of a value codec with a bound
checks, in this order, the format's configuration, then the input's size against the bound
(`input_too_long`, the value codec not called), then calls the value codec. The check lives in
the core's one funnel of every value decode, `detail::value_decode` (secrecy.hpp), so the typed
decode of bytes or of text, of an input of a dynamic or a static size (a `std::span`, a
`std::vector`, a `std::array`, a byte array, a `secure::secret`, `text<N>`, `bytes<N>`), public or
secret (by the value, the value codec, or the requested type), and `over`'s call of its inner value
codec all pass it; an input whose static size is at most the bound skips it at compile time. The
core has no buffer form that decodes into a value: a value decode's buffer is the caller's input,
each of whose types above is tested; the buffer forms of a codec (`decode(format, text,
std::span<std::uint8_t>)`) have no value codec and are unchanged.

**Through `over`**, the order of a value decode becomes:

1. the chain's configuration (the outer link's first), as the genesis;
2. the outer link's `decoded_size`, which checks the whole text and returns the outer link's data
   error (outer before inner, the genesis' B23);
3. **new:** an exact size past the inner value codec's decode bound is `input_too_long` (owner
   decision 29, the same error as the direct path);
4. an exact size past the intermediate's bound known at compile time is `input_too_long`
   (genesis; with D2 this can now only be the static text's own bound, which an exact size never
   passes, so it stays as a guard);
5. the intermediate is made (in place, or from the allocator) and the outer link decodes into it;
6. the inner value codec decodes the written bytes (through `detail::value_decode`, whose check
   cannot fail there) and its errors reach the caller unchanged.

Nothing is written, allocated or wiped before step 5, so a refusal at step 3 costs no
allocation, even where the intermediate would have been on the heap.

### D4. `noexcept` and allocation

`over_value_decode_is_noexcept` keeps the genesis' rule (R3: `noexcept` exactly when the
intermediate is in place and the links' calls cannot throw), with the middle bound of D2. So
`codecs::decode<V>(over{formats::armor("PUBLIC KEY"), spki}, std::string_view)` is `noexcept` and
allocates nothing when the inner value codec states a bound of at most 4096 and its `decode` is
`noexcept`; the typed `decode<Value>` follows through `typed_decode_is_noexcept`, as it does
today for a static text.

### D5. Secrecy

The intermediate in place is `in_place_intermediate<Bound, Secret>`, unchanged: it records the
exact size it was made with and wipes those bytes by `secure::erase_secret` when it goes, on
success, on an outer link's failure in its `decode` (which a codec whose `decoded_size` checks the
whole text never has, but which the wipe covers) and on the inner value codec's failure. A
refusal at D3's steps 2 to 4 makes no intermediate, so there is nothing to wipe. The heap
path above the cap keeps `basic_secret_byte_vector`. A secret operation holds the timing guard
and runs both links' secret arithmetic (genesis R7) as before.

### D6. Constant time

The two new branches compare a length with a constant: the direct input's size, and the outer link's exact decoded size.
Lengths are public in codecs' model (the genesis' D12 and the spec's constant-time requirement:
"the input's length, the output's length ... MAY be public"), and the size is computed by the
outer link's `decoded_size` as before. The constant-time lane gains the path that exercises it
with a secret: a secret test value decoded through `over{formats::armor("TEST SECRET"), ...}` from
a `std::string_view`, its payload marked undefined, under memcheck and MemorySanitizer, which
checks that no branch and no address depends on the payload in the outer link, in the bound's
check and in the copy into the intermediate; and the direct secret decode of the same value from
bytes of 16 and of 17 (refused) bytes. No dudect case is added: the code timed is the
armor's decode, which the lane's armor case already measures; the inner value codec is the
test's own.

### D7. Fuzzing

A new target, `over_value` (`test/fuzz/over_value_fuzz.cpp`): the input's first byte chooses the
outer link (`formats::hex`, or `formats::armor("RECORD")`) over a value codec of the tests' own
with a decode bound of 16 and an encoded bound of 12, the rest is the text, given as a
`std::string_view`. Each input checks: no crash; no allocation at all (the global counter, since
the intermediate is in place; under AddressSanitizer a write past the 16 bytes is the
sanitizer's); the result equals a two-step reference (the outer link's own decode into a
`std::vector`, then `input_too_long` past 16 bytes, else a model of the value codec written in the
target), value or error, and the direct decode of the reference's bytes gives the same; the secret twin of the value gives the same; what decodes encodes back to
a text that decodes to the same value. Its corpus seeds: the empty text, the 12-byte and the
16-byte forms, 17 bytes, an outer error past the 16th byte, an armor with CRLF lines.

### D8. Documentation

`doc/composition.adoc`'s "Where the intermediate lives" gains the decode bound (D2's table in
prose) and its "Errors" the refusal (D3); `doc/writing_a_format.adoc`'s value codec section the
member (D1) and the rule against `max_encoded_size`; `doc/allocators.adoc` the sentence on what
`over`'s allocator is still used for. A new example, `example/over_value.cpp`, decodes a value of
its own through `over{formats::armor("RECORD"), ...}` from a `std::string`, shows the payload past
the bound refused, and states (in its output) that no heap was used; it is built and run on every
lane as every example. The changelog's line under "Unreleased".

## Rulings

- **R1. Ruling: the member is `max_decode_input_size`, crypto's name, with no public reader in
  codecs** - why: owner decision 28 says codecs adopts crypto's name, so crypto's five headers
  keep theirs; codecs offers no reader for `max_encoded_size` either, a value codec's members
  being the contract - cost if wrong: a reader is one variable template.
- **R2. Ruling: a value codec stating both bounds with `max_decode_input_size < max_encoded_size`
  stops the build** (`static_assert` in the core, in `detail::check_value_bounds<F, V>()`, called
  where `check_secret_value_overloads` is, so that every encode and decode of the pair, and every
  `over` of it, checks it; message "webcpp::codecs: a value codec's max_decode_input_size is below
  its max_encoded_size, so its decode would refuse its own longest encoding") - why: such a codec
  is wrong by construction; crypto checks the stronger equality of its own pairs (its R37) - cost
  if wrong: a value codec that writes encodings it cannot read would need the check removed.
- **R3. Ruling: the middle bound is D2's table** - why: owner decision 28, and the smaller bound
  is always the safer stack - cost if wrong: none for crypto's bounds.
- **R4. Ruling: an input past the bound is `input_too_long` on every path (owner decision 29):
  directly in `detail::value_decode`, before the value codec; through `over` after the outer
  link's errors and before the intermediate is made** - why: the owner wants one error whatever
  the path; `over` already answers an intermediate past a compile-time bound with
  `input_too_long`, the error's message is "the input is longer than the format or the buffer
  allows", and refusing before the allocation also bounds the heap path - cost if wrong: the check
  is one comparison in one funnel; crypto's `pem-forward` changes its tests and spec for the
  over-long inputs of its DER, raw and PEM formats.
- **R5. Ruling: a decode bound above 4096 bytes keeps the heap intermediate (Q2, recommendation
  A), reusing `detail::in_place_scratch_limit`, moved from tokens.hpp to size_maximum.hpp so that
  `over.hpp` and `tokens.hpp` share it** - why: the owner's own threshold for `assign_to`'s
  scratch, and a format author's bound must not cost every caller a large stack with no escape;
  Emscripten's default stack is 64 KiB - cost if wrong: a value codec above 4096 bytes allocates
  where it could have been in place; removing the cap is one condition.
- **R6. Ruling: a value codec with no decode bound keeps the genesis' behaviour (the heap for a
  text of a dynamic size), and is neither refused nor warned** - why: the bound is optional in
  codecs' contract; value codecs of other libraries and of programs (the tests' `be16` number, a
  value of any length) have none, and refusing them would break chains that work; crypto
  requires a bound of its own pairs in its own check (its R37) - cost if wrong: a later change
  could require it with one `static_assert`.
- **R7. Ruling: `noexcept` follows the intermediate, as the genesis' R3** - why: one rule for
  every `over` form - cost if wrong: none.
- **R8. Ruling: `over`'s own value codec states no `max_decode_input_size`** - why: the longest
  text a chain decodes has no bound from its links' contracts: a codec's decoder may accept text
  longer than the longest it writes (the armor's CRLF lines, a case-folded or padded text), and
  codecs has no "longest accepted text" for a codec; so in a chain of chains only the level
  whose inner link is a value codec with a bound is in place for a dynamic text, and the outer
  levels are as the genesis says - cost if wrong: a codec-level accepted bound is a change of
  its own.
- **R9. Ruling: the secret intermediate is the genesis' `in_place_intermediate`, wiping the bytes
  it was made for** - why: it is already wiped on every path; D3 makes no intermediate before
  the refusal, so no wipe is needed there - cost if wrong: none.
- **R10. Ruling: the constant-time lane gains a memcheck and MemorySanitizer path, and no dudect
  case** - why: D6 - cost if wrong: one dudect case of the armor over a value codec.
- **R11. Ruling: a new fuzz target `over_value` rather than a branch of `over`'s** - why: `over`'s
  target is a bytes chain over an arena; the value chain's check is that nothing allocates at
  all, which needs the global counter alone, and a target per subject keeps their corpora apart
  - cost if wrong: none.
- **R12. Ruling: the encode side is not changed, and the outer link's encode fault after `prepare`
  with a heap intermediate stays as documented** - why: owner decision 28 is about the decode;
  the encode's intermediate is already in place whenever the value codec states
  `max_encoded_size` (every crypto pair), so the documented case remains only for an input of a
  dynamic size with no encode bound, where the probe, being `noexcept`, cannot allocate - cost if
  wrong: a later change could let the probe allocate in a non-`noexcept` form.
- **R13. Ruling: crypto's follow-up is a crypto change of its own, `pem-forward`, run in this
  stream after codecs' tasks and merged with it, the superproject moving both gitlinks in one
  pull request** - why: once codecs' `over` decodes in place, crypto's `formats` tests that state
  "`codecs::decode` of a PEM allocates" and "a payload past the bound is `invalid_encoding`"
  through `codecs::decode` no longer hold, so the superproject's `main` would be red between the
  two; and crypto's `detail::decode_pem` becomes dead weight - cost if wrong: one more pull
  request.
- **R14. Ruling: a new example, `over_value.cpp`, rather than a change of `over_chain.cpp` or
  `pem.cpp`** - why: both show bytes chains and their outputs are pinned; a value codec of the
  example's own shows the member a format author writes - cost if wrong: none.
- **R15. Ruling: the plan's tasks change only codecs' `detail` and its tests, docs and example;
  no public name is added** - why: D1's member is a name of the value codec's author, not of
  codecs - cost if wrong: none.

## Builder's calls

- The names of the detail helpers (`has_decode_input_bound`, `value_decode_bound`,
  `check_value_bounds`, `over_value_middle_bound`) and of the test support
  (`test/support/bounded_records.hpp`: `bounded_t`, `short_record`, `sealed_record`,
  `wide_record`).
- Whether `over_value_middle_bound` is a function or a variable template.

## Risks / Trade-offs

- **The error of an input past a decode bound changes** (owner decision 29): from the value
  codec's own error to `input_too_long`, directly and through `over`. Only crypto's value codecs
  state a bound today, and crypto's `pem-forward` changes with it (its over-long DER, raw and PEM
  inputs).
- **A decode bound is an acceptance contract**: a bound below the longest valid input refuses
  that input on every path, without the value codec seeing it. Codecs' tests and crypto's
  `pem-forward` pin, per value codec, that the largest valid input decodes.
- **The stack**: up to 4096 bytes per level of a chain whose inner value codec states a bound,
  in the frame of the decode; crypto's largest is 138.

## Migration Plan

crypto's `formats` merges; then, in this change's stream (`codecs-over`, its folder and heavy.sh's
stream name in the plan's commands), codecs' Tasks 1 to 4 on branch `codecs/over-in-place` of
webcpporg/codecs, crypto's Task P1 (`libraries/crypto/openspec/changes/pem-forward/`) on branch
`crypto/pem-forward` of webcpporg/crypto, the superproject's gitlinks (Task 5), the delivery
(Task 6): pull requests in the order codecs, crypto, superproject, proposals, merged by the
stream under the owner's standing instruction, one CI at the end. Then `hpke`.

## Open Questions

Q2, at the top of this design. Q1 is answered (owner decision 29). Nothing else is open.
