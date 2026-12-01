# Tasks

Run in codecs' `over-in-place` stream after its Task 4, merged right after codecs, the
superproject moving both gitlinks together (design R6). The task writes its tests first. The plan
is `reference/plan.md`.

## 1. The forward

- [ ] 1.1 `crypto::decode` forwards PEM to codecs, `detail::decode_pem` removed, the `noexcept` check; the PEM tests of the toy and the curves (no heap through `codecs::decode`, `input_too_long` past the bound, codecs' wipe); every `formats` test of a direct DER or raw input past its pair's bound moved to `input_too_long`; a largest-valid-input test per pair; the guide, the errors page's tables and the changelog's source entry (R1 to R5, R2a)

## 2. The delivery

- [ ] 2.1 Delivered by codecs' `over-in-place` plan, its Tasks 5 and 6: crypto's pull request after codecs', the superproject's with both gitlinks
