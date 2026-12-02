## Context

After crypto's `formats` change as built (`libraries/crypto/openspec/changes/formats/`, crypto#20,
webcpp#62, owner decisions 1 to 28), `<webcpp/crypto/formats.hpp>` holds:

- the verbs `crypto::encode(format, value, rest...)` and `crypto::decode<T>(format, input)`
  (owner decision 16, R18): `detail::pair_accepted<Decoding, Format, Value>()` first, and for a
  refused pair `detail::refuse_pair<Decoding, Format, Value>()`, which stops the build with one
  error, the first of: the curve's formats header not included (four sentences, "include
  <webcpp/crypto/curves/<curve>/formats.hpp> to encode or decode this type"); a `forms_of` without
  `formats::default_form_t`; the pair's reason when decoding (`detail::decode_refusal_reason_v`),
  then in both directions (`detail::refusal_reason_v`; `detail::refuse_for_reason` holds the four
  sentences of D3 and D7); "this type has no such format; the formats it has are the format_list
  named in this assertion", the requirement `detail::format_refused<Format, Value, List>`
  printing the type's `detail::format_list`; "this type lists the format, and no
  codecs::value_codec of the pair encodes (decodes) it". A pair crypto does not check
  (`detail::checked_by_crypto_v` false: a type or a format that is not crypto's) goes to codecs
  untouched. The members (`detail/format_members.hpp`, `detail/signature.hpp`, each curve's
  header) call crypto's verbs, their `noexcept` through `detail::encode_is_noexcept` and
  `detail::decode_is_noexcept`.
- PEM: `formats::pem_t<Inner>` is `codecs::over<codecs::formats::armor_t, Inner>`, built by
  `formats::pem(inner)` with `armor(detail::pem_label_v<Inner>)`; `crypto::encode` and
  `crypto::decode` replace a hand-built armor by the inner format's (`detail::fixes_pem_label_v`,
  `detail::pem_armor_of`); `crypto::decode` of a PEM of crypto's pair runs `detail::decode_pem`
  (with `decode_pem_with`, `decode_pem_into`, `decodes_in_place_v`, `states_decode_bound_v`,
  `pem_decode_is_noexcept`): the armor into a stack buffer of the inner format's
  `max_decode_input_size`, `output_too_small` mapped to `invalid_encoding`, then the inner value
  codec, the buffer wiped for `pkcs8` (R24); secp256k1's `keypair::decode(format, input,
  memory_resource)` runs `decode_pem_with` with an inner step that takes the resource.
  `codecs::decode` of the same PEM format allocates its intermediate and writes any label a
  hand-built armor holds. A PEM result's capacity is the armor's bound over every label (R20).
- The decode bounds: every value codec that decodes states `max_decode_input_size`, equal to
  `max_encoded_size` (R37, `detail::check_bounds`); a secp256k1 key pair's decodes are
  `noexcept(false)` (its signing context is one allocation from a memory resource).

codecs' change `one-verb` (`libraries/codecs/openspec/changes/one-verb/`) adds, before this
change in the same stream: `codecs::value_formats<Value>` (a type's `formats`, `has_format`,
`has_reason` and `refuse`), the refusal of every value operation through it (one error: the
reason, the list, "no value_codec of the pair"), `codecs::check_conversion`, the concepts
following the declaration, a composition accepted through its inner link (its D9, D10);
`codecs::formats::basic_armor<Label>`, the armor whose label is in its type and whose bound is its
label's (its D11); the decode bound enforced by the core on every path, `input_too_long`, and
`over`'s value decode in place under it, `noexcept` when the links are (its D1 to D5, owner
decisions 28 to 30).

## Goals / Non-Goals

**Goals:** one verb for every conversion of crypto's values, codecs'; crypto's diagnostics,
sentence for sentence, through codecs' verbs and through the members; a PEM label that no verb
can make wrong; one decode path for every format, PEM in place with no heap; the same values and
errors whatever the path, an input past a pair's bound `input_too_long`; every caller migrated in
this change.

**Non-goals:** any change to the DER formats, their bounds or strictness, PKCS#8 v2 (still
deferred, `formats`' owner decision 23), the encode side's bytes; JWK (still deferred); a
using-declaration or alias of the removed verbs; webcpp::trystero (its 0.27 port migrates when
it merges).

**Anti-goals:** a verb of crypto's beside codecs'; a refusal that is two errors or codecs'
generic message for a pair of crypto's; a hand-built PEM with another label that builds; a heap
allocation in a PEM decode.

## Approaches

The verb itself (keep crypto's, one verb with codecs' declaration, using-declarations) and the
label's mechanism (the label in the armor's type, a run-time check, an override, a forwarding
codec of crypto's) are codecs' approaches A to K (codecs' `one-verb` design), decided by owner
decision 29 and codecs' R23. crypto's own choices:

- **Where crypto declares.** (a) One constrained partial specialization in `formats.hpp`, over
  every type whose `detail::curve_of_v` is a curve (chosen, R2): the declaration exists even when
  a curve's formats header is missing, so the "include <...>" sentences keep working, and the
  curve headers stay free of codecs. (b) One full specialization per type in each curve's
  `formats.hpp`: a type whose formats header is missing has no declaration, and its refusal falls
  to codecs' generic message. Rejected.
- **The order of the work.** (a) Remove the verbs first: every test of the library stops building
  until the migration ends. (b) Fix the errors and the PEM path first, then declare, then migrate
  and remove (chosen, R14): crypto is green after each task.
- **The key pair decode with a memory resource.** (a) Keep a private two-step PEM decode for it
  alone; (b) codecs' typed decode of the armor into a fixed secret result, then the resource's
  step (chosen, R13): no PEM machinery of crypto's remains.

## Owner decision (2026-12-02, binding)

29. **One verb** ("Vamos com a B"; codecs' owner decision 31): `crypto::encode` and
    `crypto::decode` are removed with no alias; `codecs::encode` and `codecs::decode` are the
    verbs for every library, crypto included. crypto's members (`key.encode(format)`,
    `T::decode(format, input)` and the member forms as built) stay and call codecs' verbs.
    codecs gains an extension point through which crypto states, for its value types, the list of
    formats each type has and the per-pair refusal reasons, so that `codecs::encode` and
    `codecs::decode` on a refused pair produce what D3 of `formats` produces today: a
    `static_assert` with fixed text naming the type's format list in its template arguments, plus
    the pair-specific sentences (`der` on Ed25519 and BIP340 signatures, `der` on recoverable
    signatures, `raw(xonly)` into `secp256k1::public_key`, the private formats on WebCrypto-held
    keys). The PEM label is always the inner format's (decision 1, "the label can never be
    wrong") through codecs' verbs too. The in-place decode (codecs' decisions 28 to 30) stays as
    planned. Old names removed with no aliases, the owner's standing rule.

The numbers 1 to 28 are `formats`'; this change continues them. codecs' owner decisions are
named as codecs': "codecs' owner decision 29" is codecs' one error past the bound.

## Decisions

### D1. The verbs are codecs'

`crypto::encode` and `crypto::decode` are deleted from `formats.hpp`, with no alias and no
using-declaration; so are the helpers only they used: `detail::pair_accepted`,
`detail::refuse_pair`, `detail::checked_by_crypto_v`, `detail::fixes_pem_label_v`,
`detail::pem_armor_of`, `detail::pem_inner`, `detail::decode_pem`, `detail::decode_pem_with`,
`detail::decode_pem_into`, `detail::decodes_in_place_v`, `detail::states_decode_bound_v`,
`detail::pem_decode_is_noexcept`, `detail::pem_text`, `detail::pem_text_view` and the secret
buffer type of `decode_pem` (the names as built; the plan's preflight lists them). Every call
becomes codecs' with the same arguments:

```cpp
auto const der = codecs::encode(formats::der, *signature);                  // was crypto::encode
auto const key = codecs::decode<p256::keypair>(formats::pem(formats::pkcs8), pem_text);
auto const written = codecs::encode(formats::spki, public_key, std::span(out));
auto const same = public_key.encode(formats::pem(formats::spki));           // the member, unchanged
```

The members keep their names and signatures; their bodies call `codecs::encode(format, *this)`
and `codecs::decode<T>(format, input)`, and their `noexcept` is codecs' verb's for the same
arguments (`detail::encode_is_noexcept` and `detail::decode_is_noexcept` stay declared in the
codecs-free `detail/format_members.hpp` and are defined as codecs' answers). `formats::max_encoded_size`
and `formats::max_decode_input_size` stay (they read a pair's value codec; they are no verb).

### D2. crypto's types declared to codecs

```cpp
namespace webcpp::codecs {
// One declaration for every value type of crypto's (formats.hpp).
template <class T>
    requires(crypto::detail::curve_of_v<T> != crypto::detail::curve_id::none)
struct value_formats<T> {
    // The type's list; codecs::format_list<> for a type whose formats header is not included,
    // which a reason refuses before the list is read.
    using formats = /* crypto::detail::formats_of_t<T>, or format_list<> */;

    // The base form listed and the point form accepted (formats' format_refused, negated).
    template <class Format>
    static constexpr bool has_format = /* ... */;

    // D3's reasons, in D3's order.
    template <class Format, codecs::direction Direction>
    static constexpr bool has_reason = /* ... */;
    template <class Format, codecs::direction Direction>
    static constexpr void refuse() noexcept;   // crypto's static_asserts, their texts unchanged
};
}  // namespace webcpp::codecs
```

`detail::format_list` is replaced by `codecs::format_list` (`detail::all_formats`, every
`formats_of`, `detail::forms_of`'s `form_list` unchanged); `detail::formats_of`,
`detail::forms_of`, `detail::base_format_t`, `detail::format_refused`,
`detail::refusal_reason`, `detail::refusal_reason_v`, `detail::decode_refusal_reason_v`,
`detail::refuse_for_reason` and the curves' specializations of them stay, as the declaration's
data. `has_reason<Format, Direction>` is true, and `refuse` asserts, in this order:

1. the type's formats header is not included (the four "include <...>" sentences);
2. its `forms_of` lacks `formats::default_form_t` ("a forms_of specialization lists
   formats::default_form_t, the form of a format named without one");
3. decoding, `decode_refusal_reason_v<Format, T>` (`raw(xonly)` into a `secp256k1::public_key`);
4. `refusal_reason_v<Format, T>` (`der` on Ed25519's and BIP340's signatures, `der` on a
   recoverable signature, a private format on a key pair whose secret lives in WebCrypto);
5. new: `Format` is an armor over `spki_t<Form>` or `pkcs8_t` that is not `formats::pem_t` of
   that format (`codecs::over<codecs::formats::armor_t, F, A>`, or `basic_armor` of another
   label): "webcpp::crypto: a key's PEM is formats::pem(formats::spki) or
   formats::pem(formats::pkcs8), whose label is the inner format's" (owner decision 1, through
   codecs' verbs).

codecs then refuses an unlisted format with its list message (the requirement printing
`webcpp::codecs::format_list<...>`), and a listed pair with no value codec with "this type lists
the format, and no value_codec of the pair encodes (decodes) it", both in codecs' headers. A
composition of a crypto format under another codec (`codecs::over{codecs::formats::base64,
formats::spki}`) converts, as it does today through codecs' verbs (codecs' R20). A format that is
not crypto's on a crypto type (`codecs::formats::hex` on a key) is refused with the type's list,
where today codecs said "this format does not convert this type".

### D3. PEM's label in its type

```cpp
namespace webcpp::crypto::detail {
template <class Inner> struct pem_label;                    // undefined but for the two below
template <class Form> struct pem_label<formats::spki_t<Form>> { static constexpr std::string_view value = "PUBLIC KEY"; };
template <> struct pem_label<formats::pkcs8_t> { static constexpr std::string_view value = "PRIVATE KEY"; };
}
namespace webcpp::crypto::formats {
template <class Inner>
using pem_t = codecs::over<codecs::formats::basic_armor<detail::pem_label<Inner>>, Inner>;
// pem(inner): pem_t<Inner>{codecs::formats::basic_armor<detail::pem_label<Inner>>{}, inner};
// pem of raw or der stops the build, as today.
}
```

`detail::pem_label_v` goes (its two values are `pem_label<Inner>::value`). A `pem_t<F>` holds no
label, so every verb writes and reads F's label; a hand-built armor over a DER format of
crypto's is refused (D2's fifth reason). A PEM result's capacity is the armor of the inner
format's `max_encoded_size` with its own label (codecs' R24): 113 for Ed25519's and X25519's
`pem(spki)`, 119 for their `pem(pkcs8)`, 178 (134 compressed) for P-256's `pem(spki)`, 241 for
its `pem(pkcs8)`, 174 (130 compressed) for secp256k1's `pem(spki)`, 237 for its `pem(pkcs8)`,
equal to D4's exact sizes of `formats`; `formats`' R20 (the capacity over every label) is
superseded.

### D4. PEM through codecs, in place, and the error past the bound

Every PEM decode is `codecs::decode<T>(formats::pem(F), text)` (or the member), which, after
codecs' `one-verb`, holds the DER in `over`'s in-place intermediate of `max_decode_input_size<F, T>`
bytes (at most 138 today), checks in `over`'s order (the armor's configuration, its structure and
base64, the bound, the DER), wipes it after a `pkcs8`, allocates nothing and is `noexcept` but for
a secp256k1 key pair. An input longer than a pair's `max_decode_input_size` is
`codecs::error::input_too_long` (codecs' owner decision 29), directly (DER, raw) and through PEM,
before crypto's value codec reads a byte; every pair's largest valid input, exactly its bound,
decodes (the bound is its acceptance contract).

secp256k1's `basic_keypair::decode(format, input, memory_resource)` checks the pair with
`codecs::check_conversion<codecs::direction::decode, basic_keypair, Format>()` (the
diagnostics of D2), and decodes a PEM by codecs' typed decode of its armor into a fixed secret
result, `codecs::decode<codecs::secret_bytes<135>>(format.outer, text)` (no heap, wiped, the
armor's errors first), its `output_too_small` returned as `codecs::error::input_too_long` (the
error `over` gives past the same bound), then the resource's PKCS#8 step; `raw` and `pkcs8` from
bytes are unchanged.

### D5. Errors

A value codec's error is crypto's, unchanged; the armor's are codecs'; an input past a pair's
decode bound is codecs' `input_too_long`, DER, raw or PEM; a short output is codecs'
`output_too_small`. `formats`' D13 sentence "a PEM whose payload is longer than its inner
format's longest encoding is crypto's `invalid_encoding`" is superseded. The guide's errors page
lists, per pair, its bound beside `input_too_long`.

### D6. The page and the tables

Every chapter of the guide that converts a value (`formats.adoc`, `curves.adoc`, `ed25519.adoc`,
`x25519.adoc`, `p256.adoc`, `secp256k1.adoc`, `everyday.adoc`, `p2p.adoc`, `wallets.adoc`,
`memory.adoc`, `errors.adoc`) and the README write codecs' verbs; the formats chapter says that
codecs' verbs are crypto's, that crypto's check is its declaration to codecs (the messages, where
each is reported), the PEM's label in its type and its exact capacity, PEM in place, and loses
"the documented difference"; the errors page's tables gain `input_too_long`. In
`doc/tables/crypto.json` the `api` fields name `codecs::encode, codecs::decode` where they named
`crypto::encode, crypto::decode`; the generated files (`doc/generated/*`, `doc/llms.txt`) are
rerun by `generate.py`, never edited. The changelog's source entry gains the lines of the plan.

## Rulings

- **R1. Ruling: the verbs and their helpers are deleted, not kept as forwards or
  using-declarations** - why: owner decision 29 and the standing rule on old names; a forward
  would keep two verbs - cost if wrong: re-adding a two-line forward.
- **R2. Ruling: crypto declares every type by one constrained partial specialization of
  `codecs::value_formats` in `formats.hpp`, its data the existing `formats_of`, `forms_of` and
  reason specializations of the curves** - why: one place, as D3 of `formats` is, and the curve
  headers stay codecs-free (R14 of `formats`); a type whose formats header is missing is still
  declared, so its sentence names the header - cost if wrong: a per-curve declaration is moving
  the specialization.
- **R3. Ruling: crypto's sentences keep their texts and their location (`webcpp/crypto/formats.hpp`);
  the list's and "no value_codec" messages become codecs' texts, reported in codecs' headers** -
  why: the reasons are crypto's words; the list and the missing value codec are codecs' contract
  (codecs' D10), the same for every library - cost if wrong: two message tests' texts.
- **R4. Ruling: a crypto type with a format that is neither crypto's nor a composition of one is
  refused with the type's list** - why: codecs' D9 governs every format of a declared type, and
  the list says more than "this format does not convert this type" - cost if wrong: none; no
  such pair converts today.
- **R5. Ruling: an armor over `spki` or `pkcs8` other than `formats::pem(F)` is refused by a
  reason of crypto's** - why: owner decision 1 through codecs' verbs (codecs' R23): with `pem_t`'s
  label in its type, only a hand-built armor could carry another, and it now stops the build -
  cost if wrong: a program that wanted `CERTIFICATE` over an SPKI (never valid) writes the armor
  over the SPKI's bytes, which codecs' armor encodes.
- **R6. Ruling: `formats::pem_t<F>` is `over<basic_armor<detail::pem_label<F>>, F>` and a PEM
  result's capacity is exact; `formats`' R20 is superseded** - why: codecs' R23 and R24 - cost
  if wrong: the result types of every PEM encode change once, which this change migrates.
- **R7. Ruling: every PEM decode is codecs', in place; `detail::decode_pem` and its helpers are
  removed; `formats`' R24 is superseded** - why: codecs' `over` now does R24's two steps, in the
  same order and with the same wipe (`pem-forward`'s R1) - cost if wrong: restoring the two steps
  is R24's twenty lines, in a member only.
- **R8. Codecs' owner decision 29 (2026-11-30): every input past a pair's decode bound is
  `codecs::error::input_too_long`, directly and through PEM** - why (the owner's): the error code
  must always be the same whatever the path, so the same file read as PEM or as direct DER gives
  the same error - cost: `formats`' sentences "refuse anything else with `invalid_encoding`" and
  "`invalid_signature` for any other bytes" gain the exception, and the tests the plan lists change
  their expected error.
- **R9. Ruling: a pair's `max_decode_input_size` is its acceptance contract**, every pair tested
  with its largest valid input and one byte more - why: under R8 a bound below the longest valid
  input refuses it on every path, unseen by the value codec - cost if wrong: none.
- **R10. Ruling: no `static_assert` on `noexcept` replaces crypto's verb's** (`pem-forward`'s R3,
  withdrawn) - why: there is no crypto verb to hold it, and as built a secp256k1 key pair's
  decodes are `noexcept(false)`, which such an assertion would refuse; the tests assert instead,
  per pair, that `codecs::decode` and the members are `noexcept` exactly as `formats`' D2 (as
  built) says and that a PEM decode allocates nothing - cost if wrong: none.
- **R11. Ruling: crypto's bound checks stay** (`formats`' R37, `detail::check_bounds`); its
  sentence that codecs ignores the member is superseded: codecs reads it - why: crypto's equality
  is stricter than codecs' order check (codecs' R2) - cost if wrong: none.
- **R12. Ruling: the secret path keeps its guards and wipes through codecs** - why: codecs holds
  `secure::timing_guard` for a secret operation and wipes `over`'s intermediate; crypto's value
  codecs hold their own guard (`formats`' R35); the timing coverage tests that named
  `detail::decode_pem` drop it - cost if wrong: none.
- **R13. Ruling: secp256k1's key pair decode with a memory resource checks through
  `codecs::check_conversion` and decodes its armor by codecs' typed decode into
  `secret_bytes<135>`, mapping `output_too_small` to `input_too_long`** - why: it is crypto's
  own entry point, not codecs' verb, and the one place an inner step needs an argument codecs'
  `over` cannot pass; the mapping keeps one error past the bound on every path - cost if wrong:
  one comparison, pinned by a test against the verb's error.
- **R14. Ruling: the tasks run in codecs' `one-verb` stream after its Task 6, in four tasks: C1
  the PEM forward and the errors (crypto green on codecs' head), C2 the declaration, the PEM type,
  the members and the message tests, C3 every caller migrated and the verbs removed, C4 the page
  and the tables; merged right after codecs, the superproject moving both gitlinks in one pull
  request** - why: each task leaves crypto green; codecs' Tasks 1 and 2 alone make `formats`'
  tests of over-long inputs and of PEM's heap fail, which C1 fixes first - cost if wrong: none.
- **R15. Ruling: webcpp::trystero is out of scope** - why: on `main` it calls neither verb; its
  0.27 port, not merged, renames them when it resumes; the handback says so - cost if wrong: a
  small pull request of trystero's.

## Risks / Trade-offs

- **Every caller of the removed verbs changes** (R1): in the superproject, crypto alone; about 680
  lines in about 135 files of libs/crypto (the guide's generated files among them), mechanical;
  the arguments do not change.
- **The diagnostics' text and location change for the list** (R3), and a crypto type with a
  foreign format now says "no such format" (R4); the message tests pin each.
- **A PEM result's type changes** (R6), for a program that named its capacity.
- **The error of an over-long input changes** (R8), DER, raw or PEM, for a program that compared
  it with `invalid_encoding` or `invalid_signature`. The guide's errors page says it.
- **A wrong bound now refuses valid input** (R9); the per-pair tests catch it.

## Migration Plan

codecs' `one-verb` Tasks 1 to 6, then this change's Tasks C1 to C4 on branch `crypto/one-verb` of
webcpporg/crypto, then the superproject's gitlinks and the delivery of codecs' plan (its Tasks 7
and 8). Programs replace `crypto::encode` by `codecs::encode` and `crypto::decode` by
`codecs::decode` (including `<webcpp/codecs.hpp>`, which `formats.hpp` already includes); nothing
else of a call changes.

## Open Questions

None: R8 is codecs' owner decision 29; owner decision 29 here settles the verbs and the label's
rule; codecs' R23 settles the label's mechanism.
