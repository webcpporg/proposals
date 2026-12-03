## Open questions for the owner

None. Both questions the first design asked were answered by the owner on 2026-11-30: Q1 (the
error of an input past the decode bound) by owner decision 29, Q2 (the cap on the in-place
intermediate) by owner decision 30. Owner decision 31 (2026-12-02, one verb) leaves one choice to
this design, how the PEM label stays the inner format's through codecs' verbs; R23 rules it. The
public names this change adds (`codecs::value_formats`, `codecs::format_list`,
`codecs::direction`, `codecs::check_conversion`, `codecs::formats::basic_armor`) were rulings
(R17, R22, R23); the owner approved them as designed on 2026-12-02 ("Quanto aos nomes, podem ficar
assim", below), so they are owner-approved.

## Context

This change builds on webcpp::codecs as merged (codecs#1, `80d90d0`, its genesis
`libraries/codecs/openspec/changes/genesis/`, owner decisions 1 to 27 and the rulings of its
implementation) and on crypto's `formats` change as merged (`libraries/crypto/openspec/changes/formats/`,
crypto#20, webcpp#62), which ran right before it. It began as `over-in-place` (owner decisions 28
to 30, 2026-11-30); owner decision 31 (2026-12-02) widened it to one verb for every library, and
it was renamed `one-verb` with crypto's follow-up (R16).

**The verbs today.** crypto's `formats` gave crypto its own verbs, `crypto::encode` and
`crypto::decode` (crypto's owner decision 16 and ruling R18): function templates that check the
pair against crypto's list first and then forward to `codecs::encode` and `codecs::decode<T>`,
because codecs' own refusal of a pair (genesis R2: a `static_assert` whose requirement is
`detail::converts<Value, Format>` and whose message is "this format does not convert this type")
cannot name the formats a type has. crypto's check (its D3, as built in `formats.hpp`:
`detail::pair_accepted`, `detail::refuse_pair`, `detail::refusal_reason_v`,
`detail::decode_refusal_reason_v`, `detail::formats_of`, `detail::forms_of`) stops the build, with
that error alone, in this order: the curve's formats header not included ("include
<webcpp/crypto/curves/<curve>/formats.hpp>"), a `forms_of` without the default form, the pair's own
reason (`der` on an Ed25519 or BIP340 signature, `der` on a recoverable signature, `raw(xonly)`
decoded into a `secp256k1::public_key`, a private format on a key pair whose secret lives in
WebCrypto), then "this type has no such format; the formats it has are the format_list named in
this assertion", the type's `format_list` printed in the failed requirement, then "this type lists
the format, and no codecs::value_codec of the pair encodes (decodes) it". A program that calls
codecs' verbs with crypto's formats gets the same bytes and values and codecs' generic
diagnostic. Two verbs answer one question; owner decision 31 keeps one.

**The PEM label today.** crypto's `formats::pem(F)` is `codecs::over<codecs::formats::armor_t, F>`,
the armor configured with `detail::pem_label_v<F>` (`PUBLIC KEY`, `PRIVATE KEY`). The armor's label
is a value (`armor_t` holds up to 64 characters, `formats::armor("PUBLIC KEY")`), so a hand-built
`formats::pem_t<F>{codecs::formats::armor("CERTIFICATE"), F{}}` is a valid object;
`crypto::encode` and `crypto::decode` replace its armor by the inner format's (as built, design D2
(3) of `formats`), and `codecs::encode` with the same object writes `CERTIFICATE`. A PEM result's
capacity is the armor's bound over every label (crypto's R20: 347 characters for P-256's
`pem(pkcs8)`, whose text is 241).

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
bound from `over`; a secret intermediate is wiped on every path; crypto's PEM decode needs
nothing of its own (owner decisions 28 to 30). `codecs::encode` and `codecs::decode` are the
verbs of every library (owner decision 31): a library declares, for each value type it owns,
the formats the type has and its pairs' own reasons, and every operation of codecs refuses a pair
of that type with the type's list in the failed requirement, or with the library's sentence, as
crypto's D3 does today, with that error alone; a type with no declaration keeps the genesis'
diagnostic; an armored format whose label follows from its content carries the label in its type,
so that no value of it holds another (crypto's owner decision 1 through codecs' verbs).

**Non-goals:** a decode bound on `codec<Format>` (a codec's `max_decoded_size(n)` already bounds a
decode from its input's size); a decode bound on `over`'s own value codec (R8); the encode side
of `over` (its intermediate is already in place under `max_encoded_size`, and its outer link's
encode fault after `prepare` stays as the genesis documents, R12); a stream form of a value
codec's `over` (decision 17 of the genesis: a value codec has no transformer); PKCS#8 v2, which
stays deferred (crypto's owner decision 23); a declaration for a byte input or a byte result
(`codec<F>`'s pairs, whose diagnostic stays the genesis'); a format chosen at run time; a
diagnostic text computed at compile time (C++26's `static_assert` with a constant-expression
message; codecs is C++20); removing `formats::armor_t` or its run-time label.

**Anti-goals:** a heap allocation where the decode bound is known and small; a stack array sized
by a bound the caller cannot see or escape; a secret byte of the intermediate left unwiped; two
errors for one input past the bound depending on the path it took; two verbs for one conversion;
a refusal that is a cascade of errors or an overload-resolution failure where the declaration
holds a sentence; a PEM label a caller can get wrong through any verb.

## Approaches

The decode bound and the in-place `over` were chosen on 2026-11-30 (owner decisions 28 to 30,
"Decisions" D1 to D8). The approaches below are those of owner decision 31.

**The verb.**

- **A. Keep crypto's verbs** (crypto's R18 as built): two verbs per conversion, the same bytes,
  two diagnostics. Rejected by the owner (decision 31, option A of the question).
- **B (chosen, owner decision 31).** One verb, codecs', and an extension point of codecs through
  which a library declares a value type's formats and its pairs' reasons, so that codecs' own
  refusal names the type's list and says the library's sentence.
- **C. Using-declarations** (`namespace crypto { using codecs::encode; }`): one implementation,
  two spellings, and the diagnostics lose the list (crypto's R18's cost line). Rejected: the owner
  wants one name and the list.
- **D. The library's diagnostics in the value codec**: a `value_codec` is a pair; a refused pair
  has no specialization to hold a sentence, and the list is per type, not per pair. Rejected.

**The extension point's shape.**

- **E (chosen). A class template per value type, `codecs::value_formats<Value>`, declared and
  not defined, as `value_codec` is**: its `formats` (a `codecs::format_list`), an optional
  predicate `has_format<Format>` for a type whose list names a family of formats (crypto's point
  forms), and an optional pair of members `has_reason<Format, Direction>` and
  `refuse<Format, Direction>()`, the library's own `static_assert` with its fixed text. A partial
  specialization constrained by a concept declares a family of types at once.
- **F. Sentences as `std::string_view` data that codecs puts in its own `static_assert`**:
  impossible in C++20, whose `static_assert` message is a string literal (the genesis' R2 met the
  same limit with `F::name`). Rejected.
- **G. A reason enumeration of codecs'**: codecs would hold crypto's sentences, or a fixed set of
  generic ones that cannot say "Ed25519 and BIP340 signatures have no DER form". Rejected.

**The PEM label through codecs' verbs.**

- **H (chosen, R23). The label in the armor's type**: codecs gains
  `formats::basic_armor<Label>`, the armor with a label fixed at compile time, `Label::value`;
  crypto's `pem_t<F>` becomes `codecs::over<codecs::formats::basic_armor<detail::pem_label<F>>, F>`,
  which holds no label to be wrong, and crypto's declaration refuses every other armor over its
  DER formats with a sentence. Its bound is its label's, so a PEM result is exactly as large as the
  longest PEM.
- **I. A run-time check**: `over<armor_t, F>` with a label declared by `F` refuses another label
  as its configuration fault, at run time. A wrong label stays constructible and is found by a
  test, not by the compiler; the result keeps its every-label capacity. Rejected.
- **J. `over` overrides the held label with the inner format's**: a value that says one label and
  writes another. Rejected.
- **K. A PEM format type of crypto's own with a forwarding `codec`**: the armor's whole contract
  (sizes, encode, decode, the secret overloads, the stream transformer) forwarded by crypto, a
  second copy of codecs' armor to keep in step. Rejected.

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

30. **The in-place intermediate of a decode bound is capped at 4096 bytes** (2026-11-30, this
    design's question Q2, option A): in place when the bound is at most 4096 bytes, on the heap
    from `over`'s allocator above it, the input still refused before any allocation when it is
    past the bound, and the heap intermediate wiped when the chain is secret. 4096 is the owner's
    threshold of 2026-11-26 for `assign_to`'s scratch (`detail::in_place_scratch_limit`), reused;
    a format author's bound must not cost every caller a large stack with no escape (Emscripten's
    default stack is 64 KiB).

31. **One verb for every library** (2026-12-02, "Vamos com a B"): `codecs::encode` and
    `codecs::decode` are the verbs of every library, crypto's included; `crypto::encode` and
    `crypto::decode` are removed with no alias (crypto's change `one-verb`), crypto's members
    (`key.encode(format)`, `T::decode(format, input)`) staying and calling codecs' verbs. codecs
    gains an extension point through which a library states, for its value types, the formats
    each type has and per-pair refusal reasons, so that `codecs::encode` and `codecs::decode` on
    a refused pair produce what crypto's D3 produces today: a `static_assert` with fixed text
    naming the type's format list in its template arguments, plus the pair's own sentences (`der`
    on Ed25519 and BIP340 signatures, `der` on recoverable signatures, `raw(xonly)` into
    `secp256k1::public_key`, the private formats on WebCrypto-held keys). Types with no such
    declaration keep codecs' generic diagnostic. A PEM's label is always its inner format's
    (crypto's owner decision 1, "the label can never be wrong"), through codecs' verbs too; this
    design picks how (R23). Decisions 28 to 30 stand as planned. Old names are removed with no
    alias, as the owner's standing rule says.

The numbers 1 to 27 are the genesis'; this change continues them.

## Owner decision during implementation (2026-12-02, binding)

- **The public names stay as designed** ("Quanto aos nomes, podem ficar assim", relayed by the
  coordinator during Task 3): `codecs::value_formats`, `codecs::format_list`,
  `codecs::direction`, `codecs::check_conversion` and `codecs::formats::basic_armor` keep their
  names; R17, R22 and R23 are owner-approved, no longer rulings the owner may rename.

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
bound) decodes; codecs' tests do it for their records, crypto's `one-verb` for every crypto
pair. The core reads it
through a detail concept, `detail::has_decode_input_bound<Codec>`, and
`detail::value_decode_bound<F, V>()` (the bound, or `std::dynamic_extent` when absent); there is
no public reader, as there is none for `max_encoded_size` (R1). When a value codec states both
bounds, the core stops the build if `max_decode_input_size < max_encoded_size` (R2).

*As built (2026-12-03):* `detail::has_decode_input_bound` is a concept and
`detail::value_decode_bound<F, V>()` a `consteval` function in `contract.hpp`;
`detail::value_bounds_ordered<F, V>` and `detail::check_value_bounds<F, V>()` live in
`secrecy.hpp` beside `check_secret_value_overloads`, pinned by the message test
`decode_bound_below_encoded`. `detail::in_place_scratch_limit` moved to `size_maximum.hpp`. The
tests' records are in `test/support/bounded_records.hpp` (`bounded_t`, `short_record`,
`sealed_record`, `wide_record`, `sealed_wide_record`, `short_text`, `tight_record`, `edge_record`,
`secret_blob`, `decode_calls<V>`). The typed decode's test includes `support/timing_seam.hpp`
first (secure's timing seam is a header, not a Jamfile define), and its configuration-fault case
uses a format of the test's own with both a `codec<F>` that states `configuration_fault` and a
value codec (pre-flight F20).

### D2. Where the intermediate of a value decode lives

`over_value_decode` sizes its intermediate by `detail::over_value_middle_bound<Outer, Inner,
Value, View>()`, the smallest of the bounds known at compile time:

| The text | The inner value codec | The intermediate |
| --- | --- | --- |
| static size `N` (genesis) | no decode bound | in place, `codec<Outer>::max_decoded_size(N)` |
| static size `N` | decode bound `D` at most 4096 | in place, the smaller of the two |
| static size `N` | decode bound `D` above 4096 | in place, `codec<Outer>::max_decoded_size(N)` (the genesis' rule for a static text, no cap) |
| dynamic | decode bound `D` at most 4096 | in place, `D` (this change) |
| dynamic | decode bound `D` above 4096 | heap, from `over`'s allocator, exactly the written size, at most `D`, wiped when secret (owner decision 30) |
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

*As built (2026-12-03):* the path is `over_value_paths` in `test/constant_time/paths.hpp`; every
armor path also runs through `basic_armor<L>` with `L::value` the paths' own label, `PUBLIC KEY`,
beside `formats::armor("PUBLIC KEY")` (pre-flight F16). No macOS program runs the paths (the
`ctgrind` and `msan` programs build on Linux alone), so the Linux lane (memcheck and
MemorySanitizer) is their first real run; codecs' native dudect program is
`libs/codecs/test/constant_time//dudect_formats` (pre-flight F14).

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

*As built (2026-12-03, pre-flight F15):* the target keeps the fuzz harness' input layout, a
4-byte split seed (`split_seed_size`) before the text: the parity of the seed's first byte chooses
the outer link and the bytes after the seed are the text, so that the corpus convention and the
replay's edits hold; `over_value_fuzz` joins the `webcpp.lane fuzz` list of `test/fuzz/Jamfile`,
which the own lane runs.

### D8. Documentation

`doc/composition.adoc`'s "Where the intermediate lives" gains the decode bound (D2's table in
prose) and its "Errors" the refusal (D3); `doc/writing_a_format.adoc`'s value codec section the
member (D1) and the rule against `max_encoded_size`; `doc/allocators.adoc` the sentence on what
`over`'s allocator is still used for. A new example, `example/over_value.cpp`, decodes a value of
its own through `over{formats::armor("RECORD"), ...}` from a `std::string`, shows the payload past
the bound refused, and states (in its output) that no heap was used; it is built and run on every
lane as every example. The changelog's line under "Unreleased".

For owner decision 31: `doc/writing_a_format.adoc` gains a section "Declaring a value type's
formats" (D9 and D10: the declaration, the order of the refusal, a composition, the reasons as a
library's own `static_assert`, `check_conversion` for a library's own entry point, a whole family
declared by a constrained partial specialization), and says that codecs' verbs are every
library's verbs, a library adding none of its own; `doc/formats.adoc`'s armor section gains
`basic_armor` (D11): when the label follows from what the bytes are, and that its result is
exactly as long as its longest text; `example/pem.cpp` keeps `armor("PUBLIC KEY")` and gains a
`basic_armor` region; a new example, `example/value_formats.cpp`, declares a value type of its own
with two formats and a reason, encodes and decodes it, and prints what `codecs::encodable` says of
a listed and of a refused pair (a refusal itself does not build, so the example states it by the
concept; the message tests pin the text). The changelog's lines under "Unreleased".

*Changed 2026-12-03, as built:* (1) The changelog: codecs is unreleased (its changelog has only
"Unreleased", no tag), so the plan's two "Changed" lines (over's in-place decode, the typed
decode's message) describe no change a user of a release can see and were dropped; the ten-line
cap of a version (the lint's `changelog form`) holds, `value_formats` and `max_decode_input_size`
folded into the `codecs.hpp` line and `basic_armor` into the `armor.hpp` line, every per-format
line as before. (2) `example/value_formats.cpp`: a point of the example's own with `raw` and
`spki`, a value codec of `der` that the declaration does not list (`point in der: refused`), and
one reason, the armor over `spki` ("a point's armor is its own"); its regions `declaration` and
`main`; the library's types in `namespace example` with external linkage by intent (a
`NOLINTBEGIN`/`NOLINTEND` of `misc-use-internal-linkage` over the public types alone, the helpers
in an anonymous namespace). `example/over_value.cpp`'s region is `example`, shown in composition
and cross-referenced from writing_a_format; `pem.cpp`'s new region is `fixed_label`.
(3) writing_a_format says that a library adds no verb of its own, and that a member it keeps
(`key.encode(format)`, `Key::decode(format, input)`) calls codecs' verbs or `check_conversion`.

### D9. A value type's formats, declared (owner decision 31)

```cpp
namespace webcpp::codecs {

// A list of formats, by type: what a declaration states and what a refusal prints.
template <class... Formats>
struct format_list {};

// The direction of a conversion, for a reason that holds in one direction only.
enum class direction : unsigned char { encode, decode };

// Declared and not defined, as value_codec is: a library specializes it for a value type it owns,
// fully or by a partial specialization constrained by a concept (a family of types at once).
template <class Value>
struct value_formats;

}  // namespace webcpp::codecs

// A library's declaration, beside its value codecs:
template <>
struct webcpp::codecs::value_formats<toy::point> {
    // Required: the formats the type has, printed by a refusal's failed requirement.
    using formats = codecs::format_list<toy::raw_t, toy::spki_t>;

    // Optional: whether the type has Format, for a list that names a family (crypto's point forms:
    // spki lists spki(compressed) on P-256 and not on Ed25519); by default, Format is in formats.
    template <class Format>
    static constexpr bool has_format = /* ... */;

    // Optional, together: whether the pair has a reason of its own in Direction, and the library's
    // fixed sentence, a static_assert in the library's header whose condition is false for that
    // pair alone.
    template <class Format, codecs::direction Direction>
    static constexpr bool has_reason = /* ... */;
    template <class Format, codecs::direction Direction>
    static constexpr void refuse() noexcept {
        static_assert(!has_reason<Format, Direction>, "toy: a point has no such form; ...");
    }
};
```

For a declared `Value`, the pair (`Format`, `Value`) converts in a direction exactly when:

1. it has no reason of its own in that direction (`has_reason` false or absent);
2. the type has the format: `has_format<Format>` (by default, `Format` is one of `formats`), or
   `Format` is `over<Outer, Inner, Allocator>` and (`Inner`, `Value`) converts in that direction
   (a composition is codecs': a declared type composes under any outer codec, as the genesis'
   `over` promises, unless a reason of the library refuses that composition);
3. a value codec of the pair converts in that direction (`detail::value_encodable`,
   `detail::value_decodable`), as today.

A type with no declaration converts exactly as the genesis says. The declaration governs a value
codec's pairs only: a byte input encoded by a `codec<F>` and a byte result decoded by one are
never declared and are unchanged. `codecs::encodable<V, F>` and `codecs::decodable<V, F>` are true
for a declared `V` exactly when the pair converts in their direction (R21), so a concept and a
verb never disagree.

*Changed 2026-12-03, as built (the final review's A1):* a declared type that is also a byte
input or a byte result follows its declaration wherever its pair has a value codec. The byte
disjunct of `encodable` is `byte_input<V> && has_codec<F> && !value_encodable<V, F>` and that of
`decodable` `byte_result<V> && has_codec<F> && !value_decodable<V, F>`, and the typed
`decode<Value>`'s byte-result branch also requires `!value_decodable<Value, F>`: a pair with a
value codec is the value codec's, a byte value's included, and its declaration governs it (without
the second change a declared `fixed_byte_storage` type whose refused pair has a value codec
decoded hex as bytes, with no error). A byte input or a byte result whose pair has a `codec<F>`
and no value codec is still `codec<F>`'s, unchanged. Pinned by
`test/support/declared_byte_values.hpp`, `value_formats_test` (every form well-formed and
`noexcept`, the undeclared twin unchanged) and the message tests `declared_byte_input` (a declared
byte input encoded into a `std::span<char>` in a format it does not list and that has no codec:
the list's error alone, never an ambiguous call with the bytes' buffer form),
`declared_byte_input_reason` (the reason's sentence through `encode`) and `declared_byte_result`
(the list's error through `decode<V>`).

*As built:* the detail names are `declared_v`, `format_listed`, `pair_converts` (a `consteval`
function), `converts_in`, `declaration_refuses` and `refuse_conversion` in `contract.hpp`; a
composition's inner link is read through `detail::composition_inner<Format>`, declared in
`contract.hpp` and specialized for `over` in `over.hpp`. `has_format` and `has_reason` are detected
by a partial specialization over `std::void_t` (`states_has_reason`), because MSVC 14.3 finds no
member variable template through a `requires` expression. The tests' declaration is
`test/support/declared_values.hpp`.

### D10. One refusal, in this order

Every operation of codecs that converts a value, `encode` (the default result, a token, the
buffer forms into a `std::span<std::uint8_t>` or `std::span<char>`), `encoded_size`, the typed
`decode<Value>`, and `check_conversion`, refuses a pair that does not convert with exactly one
error, the first that applies:

1. a declared type, the pair's own reason in that direction: the declaration's
   `refuse<Format, Direction>()`, the library's sentence, in the library's header;
2. a declared type that does not have the format: codecs' `static_assert` whose requirement,
   `webcpp::codecs::detail::format_listed<Format, Value, List>` with `List` the declaration's
   `formats`, prints the type's list in its template arguments, and whose message is fixed text,
   "webcpp::codecs: this type has no such format; the formats it has are the format_list named in
   this assertion";
3. a declared type that has the format and no value codec of the pair in that direction:
   "webcpp::codecs: this type lists the format, and no value_codec of the pair encodes it" (or
   "decodes it");
4. a type with no declaration: the genesis' `detail::converts<Value, Format>` and its message,
   unchanged.

For a composition the type does not list, the refusal is that of its inner link: the reason or
the list of (`Inner`, `Value`), so that `codecs::encode(over{formats::hex, der}, ed25519_signature)`
says that Ed25519 signatures have no DER form; a reason of the library for the composition itself
comes first. A refused pair's operation is declared with a well-formed return type and an
exception specification of `true`, so that the refusal is the build's only error; the buffer
forms, whose constraints today drop a refused pair from overload resolution ("no matching
function"), accept a declared value type and refuse it in their body.

`codecs::check_conversion<Direction, Value, Format>()`, `constexpr void`, `noexcept`, is the same
check for a library's own entry point that is not one of codecs' verbs (crypto's
`secp256k1::basic_keypair::decode(format, input, memory_resource)`): it does nothing for a pair
that converts in `Direction`, and refuses any other as above.

The typed decode given an input its value codec does not read (bytes to a value codec of text,
a text to one of bytes) gains its own sentence, "webcpp::codecs: this value codec decodes from
bytes: a std::span<std::uint8_t const>, or a byte input" or "... from text: a std::string_view,
or a contiguous sized range of char" (R25), where the genesis said that the format does not
convert this type; crypto's "a PEM decodes from a text" is then codecs'.

*As built (2026-12-03):* a refused pair's operation never returns a success value: the refusing
overloads of `encode` (the default result, a token, the buffer forms) and of the typed decode
return `error::invalid_length`, unreachable once the refusal stops the build, and `encoded_size`
returns 0. The buffer forms admit a declared value type by a second overload whose body refuses
(the builder's call); the auto-result encode forms got the same second overload. The message tests
are those of the plan plus `declared_unlisted_decode` (`codecs::decode<toy_point>(toy_der, bytes)`,
the spec's decode case, pre-flight F18) and the three of A1 (D9); `declared_without_value_codec`
declares a value type of its own rather than a second declaration of `toy_signature` (F19); the
run test `declared_reason_encode_builds` is built with `WEBCPP_CODECS_TEST_DECODE_REASON`.
`value_formats_test` asserts, for each refusal kind and each form (`encode`, the span form, the
token form, `encoded_size`, `decode<Value>`), that the call is well-formed and `noexcept` in an
unevaluated context. `refused_input` keeps the genesis' first expected error (a `codec<F>`'s byte
result given what is no input) and its second becomes R25's "decodes from bytes" sentence
(pre-flight F17).

### D11. The armor's label in its type

```cpp
namespace webcpp::codecs::formats {

// RFC 7468's armor with the label Label::value (a static constexpr std::string_view of 1 to 64
// characters of RFC 7468's grammar, checked at compile time), fixed by the type: no value of it
// holds another label.
template <class Label>
struct basic_armor {
    static constexpr std::string_view name = "armor";
};

}  // namespace webcpp::codecs::formats

// crypto's PEM (crypto's change one-verb):
template <class Inner>
using pem_t = codecs::over<codecs::formats::basic_armor<detail::pem_label<Inner>>, Inner>;
```

`codec<basic_armor<Label>>` is `armor_t`'s with the label fixed: encode writes
`-----BEGIN <Label::value>-----` and its END line; decode accepts what `armor_t` configured with
the same label accepts and refuses another label with `invalid_prefix`; the typed decode into
`armor_parts` gives `Label::value`; secrecy, constant time, the stream transformer and `over` as
`armor_t`'s. It has no configuration (`configuration_fault` absent: an invalid label stops the
build, "webcpp::codecs: an armor's label is 1 to 64 characters of RFC 7468's grammar") and no
encode fault (it always has its label). Its bounds are those of its label: `max_encoded_size(n)`
is the exact length of the armor of `n` bytes with `Label::value`, so `over`'s default result
over a value codec of `max_encoded_size` `M` is exactly as long as the armor of `M` bytes (P-256's
`pem(pkcs8)`: `text<241>`, where `armor_t`'s every-label bound gives `text<347>`); its
`max_decoded_size(n)` is `armor_t`'s. `formats::armor_t`, `formats::armor` and
`formats::armor(label)` are unchanged.

*Changed 2026-12-03, as built:* (1) The label check fires on use: `detail::check_armor_label<Label>()`,
a function holding the `static_assert`, is called by every member of
`codec<basic_armor<Label>>` (its sizes, encode, decode, the secret overloads, the typed decode
into `armor_parts`, the streams), never by `basic_armor`'s class body nor by the codec's class
body. Naming `basic_armor<L>`, or probing whether it has a codec (`has_codec`, which instantiates
the codec's class body, and under whose `requires` probe clang drops a class-body assertion),
checks nothing, so that the label's message is the build's only error where the format is used, and a type that
names a `basic_armor` of no valid label (crypto's discarded `pem` branch) adds no error (pre-flight
F10; pinned by `armor_test`'s `has_codec` assertions over a 65-character and an incomplete
label). (2) The invalid label of the message test `armor_label_invalid` is `"public  key!"` (two
spaces): RFC 7468's grammar, which `armor_t` implements and this change leaves unchanged, accepts
lowercase letters and `!`, so the plan's `"public key!"` is a valid label; two consecutive spaces
are not. (3) The codec runs through `armor_t`'s configured with `Label::value`
(`detail::armor_with_label<Label>`, a constant), the builder's call of a label policy in
`detail`.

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
  is one comparison in one funnel; crypto's `one-verb` changes its tests and spec for the
  over-long inputs of its DER, raw and PEM formats.
- **R5. Owner decision 30: a decode bound above 4096 bytes keeps the heap intermediate, reusing
  `detail::in_place_scratch_limit`, moved from tokens.hpp to size_maximum.hpp so that `over.hpp`
  and `tokens.hpp` share it** - why: the owner's own threshold for `assign_to`'s scratch, and a
  format author's bound must not cost every caller a large stack with no escape; Emscripten's
  default stack is 64 KiB - cost if wrong: a value codec above 4096 bytes allocates where it could
  have been in place; removing the cap is one condition.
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
- **R13. Ruling: crypto's follow-up is a crypto change of its own, crypto's `one-verb`
  (`libraries/crypto/openspec/changes/one-verb/`), run in this stream after codecs' tasks and
  merged right after it, the superproject moving both gitlinks in one pull request** - why: once
  codecs' `over` decodes in place and `codecs::decode` of a declared type refuses through the
  declaration, crypto's `formats` tests that state "`codecs::decode` of a PEM allocates", "a
  payload past the bound is `invalid_encoding`" and the PEM results' every-label capacities no
  longer hold, so the superproject's `main` would be red between the two; and crypto's verbs and
  `detail::decode_pem` become dead weight - cost if wrong: one more pull request.
- **R14. Ruling: a new example, `over_value.cpp`, rather than a change of `over_chain.cpp` or
  `pem.cpp`** - why: both show bytes chains and their outputs are pinned; a value codec of the
  example's own shows the member a format author writes - cost if wrong: none.
- **R15. Ruling: the decode bound's tasks (1 to 3) change only codecs' `detail` and its tests;
  the public names of this change are those of D9 to D11 alone** - why: D1's member is a name of
  the value codec's author, not of codecs; the declaration and the fixed-label armor are public
  by nature (a library specializes the one and names the other) - cost if wrong: none.
- **R16. Ruling: the structure. One codecs change, `one-verb` (the decode bound and `over` in
  place, decisions 28 to 30; the declaration, D9 and D10; the armor's label in its type, D11), and
  one crypto change, crypto's `one-verb` (its verbs removed, its D3 moved onto the declaration, its
  PEM on `basic_armor` and through codecs in place, the over-long inputs' error, every caller
  migrated); the two planned changes `over-in-place` and `pem-forward` are renamed and widened, not
  kept beside new ones** - why: owner decision 31 makes crypto's PEM forward part of removing its
  verbs, and crypto's tests, guide and message tests change once, in one task group, against one
  codecs head; codecs' three parts land in one pull request, one review and one lane run, and none
  is useful to crypto without the others (crypto cannot drop its verbs without the declaration,
  nor its label fix without D11, nor its `decode_pem` without the in-place `over`) - cost if
  wrong: splitting codecs' change into three is moving text; no interface depends on it.
- **R17. Ruling: the declaration is a class template per value type, `codecs::value_formats<Value>`,
  declared and not defined, with `formats`, an optional `has_format<Format>`, and optional
  `has_reason<Format, Direction>` and `refuse<Format, Direction>()`; the list type is
  `codecs::format_list<Formats...>` and the direction `codecs::direction`** - why: the list is a
  property of a type over all formats, where `value_codec` is one pair, and a type lists a format
  even where a value codec is missing (D10's third refusal); a partial specialization constrained
  by a concept declares a family (every crypto type in one place); `format_list` moves from
  crypto's `detail` to codecs, where it is printed - cost if wrong: a rename before Task 4.
  *Owner-approved 2026-12-02* ("Quanto aos nomes, podem ficar assim"): the names stay.
- **R18. Ruling: a reason is the library's own `static_assert`, called by codecs, not data codecs
  prints** - why: a C++20 `static_assert` message is a string literal (approach F), so the
  sentence must be written where it is asserted; the library keeps its words and its prefix
  (`webcpp::crypto: ...`) in its own header - cost if wrong: C++26's constant-expression messages
  would let codecs print a library's string; the hook stays valid.
- **R19. Ruling: the refusal's order is D10's, each refusal alone** - why: crypto's D3 as built
  ("with that error alone", its message tests), and a reason says more than the list - cost if
  wrong: an order change is moving one branch.
- **R20. Ruling: a composition of a declared type is accepted through its inner link, and refused
  by the inner link's refusal when it is not** - why: `codecs::encode(over{formats::base64,
  crypto::formats::spki}, key)` works today and is codecs' promise (genesis "Composition: over");
  listing every composition is impossible, and refusing what a type does not list would break it;
  a library that refuses a composition says so with a reason (crypto refuses every armor over its
  DER formats but its own `pem`) - cost if wrong: a library that wants closed compositions lists
  them and refuses the rest by one reason.
- **R21. Ruling: `codecs::encodable` and `codecs::decodable` follow the declaration** - why: a
  concept that is true where the verb refuses would let generic code select an overload that does
  not build; crypto's spec already says the concepts are true exactly for its table's pairs -
  cost if wrong: none for pairs with value codecs that a declaration lists.
- **R22. Ruling: `codecs::check_conversion<Direction, Value, Format>()` is public** - why: a
  library's own entry point beside codecs' verbs (crypto's key pair decode with a memory resource)
  must refuse a pair with the same diagnostic, and a library may not call codecs' `detail` - cost
  if wrong: one public name. *Owner-approved 2026-12-02*: the name stays.
- **R23. Ruling: the PEM label is in the armor's type: codecs' `formats::basic_armor<Label>`, and
  crypto's `pem_t<F>` is `over<basic_armor<detail::pem_label<F>>, F>`; crypto's declaration
  refuses any other armor over its DER formats, `armor_t` with a label of the caller's included**
  - why: the simplest robust way to keep crypto's owner decision 1 through every verb: a
  `pem_t<F>` has no label to be wrong, so no verb can write or accept another, no run-time check
  exists to forget, and a hand-built `over{formats::armor("CERTIFICATE"), formats::spki}` stops the
  build with crypto's sentence; crypto's `pem_armor_of` and `fixes_pem_label_v` go; it is generic
  (any library's armored format whose label follows from its content: a later certificate's
  `CERTIFICATE`) - cost if wrong: a second armor type in codecs' page; approach I (a configuration
  fault) is the fallback, one comparison. *Owner-approved 2026-12-02*: `basic_armor`'s name
  stays.
- **R24. Ruling: `basic_armor`'s bound is its own label's, so a PEM result is exactly as long as
  the longest PEM of its pair; crypto's R20 (the capacity over every label) is superseded** - why:
  with the label in the type the exact bound is codecs' own, not a second size rule of crypto's;
  the stack shrinks by 106 to 108 characters per PEM result - cost if wrong: the result types of
  crypto's PEM encodes change (`text<347>` to `text<241>` for P-256's `pem(pkcs8)`), which crypto's
  change migrates; a program that named the old capacity names `max_encoded_size` again.
- **R25. Ruling: the typed decode's refusal of an input its value codec does not read has its own
  sentence, bytes or text** - why: the genesis' "this format does not convert this type" is true of
  the input and misleading for the pair, and crypto's "a PEM decodes from a text" (its message
  test `pem_decode_from_bytes`) must have a home in codecs once crypto's verb is gone - cost if
  wrong: a message test's text.
- **R26. Ruling: codecs removes nothing; crypto removes `crypto::encode`, `crypto::decode` and
  their helpers with no alias** - why: owner decision 31 and the owner's standing rule on old
  names - cost if wrong: none.

## Builder's calls

- The names of the detail helpers (`has_decode_input_bound`, `value_decode_bound`,
  `check_value_bounds`, `over_value_middle_bound`, `declared_v`, `format_listed`,
  `pair_converts`, `refuse_conversion`) and of the test support
  (`test/support/bounded_records.hpp`: `bounded_t`, `short_record`, `sealed_record`,
  `wide_record`; `test/support/declared_values.hpp`: `toy_point`, its formats and reasons).
- Whether `over_value_middle_bound` is a function or a variable template.
- How the buffer forms admit a declared value type to refuse it (a relaxed constraint, or a
  second overload whose body refuses), as long as D10's message is the only error.
- Whether `basic_armor` shares `armor_t`'s codec through a label policy in `detail` or a common
  base, as long as `armor_t`'s behaviour, sizes and pinned outputs do not change.

*As built (2026-12-03):* the detail names are those above but `pair_converts`' companions
`converts_in` and `declaration_refuses`, and `composition_inner` (D9); the test support is
`bounded_records.hpp` (D1), `declared_values.hpp` and `declared_byte_values.hpp` (D9);
`over_value_middle_bound` is a `consteval` function; the buffer forms (and the auto-result encode
forms) admit a declared type by a second overload whose body refuses (D10); `basic_armor`'s codec
runs through `armor_t`'s configured with its label, a constant in `detail` (D11).

## Risks / Trade-offs

- **The error of an input past a decode bound changes** (owner decision 29): from the value
  codec's own error to `input_too_long`, directly and through `over`. Only crypto's value codecs
  state a bound today, and crypto's `one-verb` changes with it (its over-long DER, raw and PEM
  inputs).
- **A decode bound is an acceptance contract**: a bound below the longest valid input refuses
  that input on every path, without the value codec seeing it. Codecs' tests and crypto's
  `one-verb` pin, per value codec, that the largest valid input decodes.
- **The stack**: up to 4096 bytes per level of a chain whose inner value codec states a bound,
  in the frame of the decode; crypto's largest is 138.
- **Every program that calls `crypto::encode` or `crypto::decode` breaks** (owner decision 31):
  in the superproject only crypto's own tests, examples and guide call them today; webcpp::trystero
  on `main` calls neither, and its 0.27 port migrates to codecs' verbs when it merges.
- **A diagnostic's location moves**: the list and "no value codec" refusals are reported in
  codecs' headers (`webcpp/codecs/detail/core/...`), a library's sentence in the library's; the
  message tests pin both.
- **A declaration that forgets a format refuses a pair that has a value codec** (D9's second
  condition): the library's table test, `encodable` exactly for its pairs, catches it.
- **A composition the library did not think of converts** (R20): codecs' promise; a library
  refuses one with a reason.

## Migration Plan

crypto's `formats` is merged (crypto#20, webcpp#62). In this change's stream (`one-verb`, its
folder and heavy.sh's stream name in the plan's commands): codecs' Tasks 1 to 6 on branch
`codecs/one-verb` of webcpporg/codecs; crypto's Tasks C1 to C4
(`libraries/crypto/openspec/changes/one-verb/`) on branch `crypto/one-verb` of webcpporg/crypto;
the superproject's gitlinks (Task 7); the delivery (Task 8): pull requests in the order codecs,
crypto, superproject, proposals, merged by the stream under the owner's standing instruction,
one CI at the end. Then `hpke`, which writes `codecs::encode` and `codecs::decode` from its first
line.

## Open Questions

None. Q1 and Q2 are answered (owner decisions 29 and 30); owner decision 31 leaves the PEM label's
mechanism to this design, which R23 rules.
