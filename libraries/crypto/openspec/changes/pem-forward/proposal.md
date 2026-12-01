## Why

crypto's `formats` change decodes a PEM format in two steps of its own (its design R24): the armor
through codecs' buffer form into a stack buffer of the inner format's decode bound,
`max_decode_input_size`, then the inner value codec, because codecs' `over` put the DER on the heap
for a PEM text of a dynamic size. codecs' change `over-in-place`
(`libraries/codecs/openspec/changes/over-in-place/`, owner decision 28 there, approved
2026-11-30 as crypto `formats`' question Q1) makes `over` decode a value in place under exactly
that bound, so crypto's two steps are now what codecs does: R24's cost line said the path then
becomes a forward. This change makes it one.

## What Changes

- **`crypto::decode` of a PEM format forwards to `codecs::decode<Value>(format, text)`**, as it
  does for every other format; `detail::decode_pem` and its stack buffer are removed. The check of
  the pair (crypto's list, the curves' headers, the refusal reasons) is unchanged.
- **The verb states its promise**: `crypto::decode` checks at compile time that the codecs call it
  forwards to is `noexcept`, so that a crypto pair whose decode would allocate stops the build.
- **The error of any input past a pair's decode bound** is codecs' `input_too_long` (codecs'
  owner decision 29, 2026-11-30: one error whatever the path, the same file read as PEM or as
  direct DER giving the same error), through both `crypto::decode` and `codecs::decode`, directly
  (DER, raw) and through PEM, where `formats` said `invalid_encoding` (keys) or
  `invalid_signature` (DER signatures). The bound becomes each pair's acceptance contract, pinned
  by a test per pair that its largest valid input decodes.
- **Tests:** `formats_pem_test` and the curves' PEM cases: `codecs::decode` of a PEM text
  allocates nothing (it allocated: the documented difference is gone), the toy's 17 bytes and
  an RSA public key's PEM under `PUBLIC KEY` are `input_too_long`, the DER buffer's wipe is now
  codecs' intermediate's; every `formats` test that asserts `invalid_encoding` or
  `invalid_signature` for a direct input longer than its pair's bound asserts `input_too_long`
  (the list is in `reference/plan.md`); a largest-valid-input test per pair.
- **The page:** the formats chapter and the errors page (its error tables) lose the documented
  difference and gain `input_too_long` for every input past a pair's bound; the changelog's
  source entry.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `crypto`: PEM's decode through codecs' `over`, in place, with codecs' error past the bound.

## Impact

- **Kind:** a wrapper (`"port-of": null`), as crypto's genesis.
- **Breaking:** an input longer than a pair's decode bound, DER, raw or PEM, is
  `codecs::error::input_too_long` instead of `crypto::error::invalid_encoding` (or
  `invalid_signature` for a DER signature); no API is removed but the private
  `detail::decode_pem`.
- **Implementation:** webcpporg/crypto (`include/webcpp/crypto/formats.hpp`, its tests, the
  guide, the changelog's source entry), with codecs' `over-in-place` in the same stream and one
  superproject pull request for both gitlinks. The task is `reference/plan.md`'s Task P1, run in
  codecs' `over-in-place` stream after its Task 4.
- **Status:** follows the owner's approval of 2026-11-30 (crypto `formats`' Q1: "after which
  crypto's two steps become a forward"); accepted with `reference/plan.md`.
