## Why

crypto's `formats` change gave crypto verbs of its own, `crypto::encode` and `crypto::decode`
(its R18): they check the pair against crypto's list, with the type's `format_list` in the
diagnostic and a sentence for the pairs that have a reason (its D3), and then forward to codecs'
verbs; they fix a PEM's label to the inner format's whatever a hand-built `formats::pem_t` holds;
and `crypto::decode` of a PEM runs two steps of its own (its R24), because codecs' `over` put the
DER on the heap for a text of a dynamic size. On 2026-12-02 the owner chose one verb ("Vamos com a
B", owner decision 29 here, codecs' owner decision 31): `codecs::encode` and `codecs::decode` are
the verbs of every library, crypto's are removed with no alias, and crypto's members stay and call
codecs' verbs.

codecs' change `one-verb` (`libraries/codecs/openspec/changes/one-verb/`) gives what that needs:
a declaration of a value type's formats and reasons (`codecs::value_formats`), through which
codecs' verbs refuse a pair as crypto's D3 does; the armor with its label in its type
(`codecs::formats::basic_armor<Label>`), so that a PEM's label cannot be wrong through any verb;
and `over` decoding a value in place under the inner value codec's decode bound, every input past
the bound being `codecs::error::input_too_long` on every path (codecs' owner decisions 28 to 30).
This change moves crypto onto them. It was first planned as `pem-forward` (crypto's PEM decode
forwarding to codecs) and is renamed and widened.

## What Changes

- **`crypto::encode` and `crypto::decode` are removed, with no alias.** Every caller in libs/crypto
  (tests, examples, fuzz targets, constant-time harnesses, message tests and their MSVC twins, the
  guide, the capability tables and their generated files) writes `codecs::encode(format, value)`,
  `codecs::encode(format, value, token)`, `codecs::encode(format, value, output)` and
  `codecs::decode<T>(format, input)`. The members `value.encode(format)` and `T::decode(format,
  input)` stay and call codecs' verbs; secp256k1's `keypair::decode(format, input,
  memory_resource)` stays.
- **crypto's check is a declaration to codecs.** One partial specialization of
  `codecs::value_formats<T>`, constrained to crypto's value types, in `formats.hpp`: the type's
  list (`detail::formats_of`, now a `codecs::format_list`), its point forms (`detail::forms_of`),
  and crypto's sentences as its reasons, unchanged in text: the formats header to include, a
  `forms_of` without the default form, `der` on Ed25519's and BIP340's signatures, `der` on a
  recoverable signature, `raw(xonly)` decoded into a `secp256k1::public_key`, a private format on
  a key pair whose secret lives in WebCrypto; and one new reason, any armor over `spki` or `pkcs8`
  but crypto's own `pem`. The list's message and "no value_codec of the pair" become codecs'.
- **PEM's label is in its type.** `formats::pem_t<F>` is
  `codecs::over<codecs::formats::basic_armor<detail::pem_label<F>>, F>`: no value of it holds
  another label, so `codecs::encode` and `codecs::decode` write and read `PUBLIC KEY` and
  `PRIVATE KEY` only. A PEM result's capacity becomes the exact size of its longest PEM (P-256's
  `pem(pkcs8)` a `secret_text<241>`, where it was `secret_text<347>`), crypto's R20 superseded.
- **PEM decodes through codecs, in place.** `detail::decode_pem` and its helpers are removed:
  `codecs::decode` of a PEM format holds the DER in `over`'s in-place intermediate under the inner
  format's `max_decode_input_size`, wiped after a `pkcs8`, with no heap.
- **The error of any input past a pair's decode bound** is codecs' `input_too_long` (codecs'
  owner decision 29: one error whatever the path), directly (DER, raw) and through PEM, where
  `formats` said `invalid_encoding` (keys) or `invalid_signature` (DER signatures). The bound is
  each pair's acceptance contract, pinned by a test per pair that its largest valid input decodes.
- **The page:** the guide (every chapter that shows a conversion, the formats chapter's PEM and
  diagnostics, the errors page's tables), `doc/tables/crypto.json` and its generated files, the
  README, the changelog's source entry.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `crypto`: the formats through codecs' verbs alone, crypto's types declared to codecs, PEM on
  the fixed-label armor and decoded in place, codecs' error past a pair's bound.

## Impact

- **Kind:** a wrapper (`"port-of": null`), as crypto's genesis.
- **Breaking:** `crypto::encode` and `crypto::decode` no longer exist (every program that called
  them writes `codecs::encode` and `codecs::decode`, the arguments unchanged); a PEM result's type
  is `text<N>` or `secret_text<N>` of the exact size; a hand-built armor over `spki` or `pkcs8`
  other than `formats::pem(F)` stops the build; an input longer than a pair's decode bound is
  `codecs::error::input_too_long`; the diagnostics' list message is codecs'. Nothing else of
  crypto's interface changes. In the superproject only crypto calls the removed verbs today;
  webcpp::trystero's 0.27 port migrates when it merges.
- **Implementation:** webcpporg/crypto (`include/webcpp/crypto/formats.hpp`,
  `detail/format_members.hpp`, `detail/signature.hpp`, the curves' headers and `formats.hpp`, its
  tests, examples, fuzz targets, constant-time paths, message tests and MSVC twins, the guide,
  `doc/tables/crypto.json` and its generated files, the README, the changelog's source entry),
  with codecs' `one-verb` in the same stream and one superproject pull request for both gitlinks.
  The tasks are `reference/plan.md`'s Tasks C1 to C4, run in codecs' `one-verb` stream after its
  Task 6.
- **Status:** the PEM forward follows the owner's approval of 2026-11-30 (crypto `formats`' Q1:
  "after which crypto's two steps become a forward"); one verb decided by the owner on 2026-12-02
  (owner decision 29); accepted with `reference/plan.md`. Built on 2026-12-03 (`implementing`) in
  codecs' `one-verb` stream, whose `reference/STATUS.md` holds the heads, the verification and the
  rulings.
