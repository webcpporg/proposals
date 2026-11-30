# crypto pem-forward Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** `crypto::decode` of a PEM format forwards to `codecs::decode`, which after codecs'
`over-in-place` decodes in place with no heap; crypto's two-step `detail::decode_pem` goes.

**Architecture:** one task, Task P1, run in codecs' `over-in-place` stream after its Task 4 and
before its Tasks 5 (the superproject) and 6 (the delivery), which deliver this change too. The
stream's paths, commands, lanes, lint step, preflight and Global Constraints are codecs' plan's
(`libraries/codecs/openspec/changes/over-in-place/reference/plan.md`), binding here.

**Tech Stack:** as codecs' plan, plus crypto's backends (libsodium, BearSSL, OpenSSL 3.5.9,
libsecp256k1, the superproject's pins) and node's WebCrypto on Emscripten.

**Spec:** this change, `libraries/crypto/openspec/changes/pem-forward/` (`design.md` R1 to R6,
`specs/crypto/spec.md`, binding), codecs' `over-in-place` (its design D2, D3, D5, Q1), crypto's
`formats` design R24, R35, R37.

**Open for the owner:** codecs' Q1. This plan follows its recommendation A: a PEM payload past the
bound is `codecs::error::input_too_long`. With Q1's C, Step 3 also adds
`static constexpr crypto::error decode_input_too_long = crypto::error::invalid_encoding;` to every
crypto value codec that decodes (its curves' `formats.hpp`, the toy) and the tests below keep
`invalid_encoding`; with B, the DER tests that refuse an input longer than the bound change to
`input_too_long` as well (P-256's 150-byte PKCS#8 among them).

---

### Task P1: crypto's PEM decode forwards to codecs

Model tier: standard. Size: M.

**Files:** (as `formats` built them; the codecs plan's preflight re-reads them)
- Modify: `libs/crypto/include/webcpp/crypto/formats.hpp`
- Modify: `libs/crypto/test/formats_pem_test.cpp`, the curves' PEM cases (Ed25519's
  `pem_variants`, P-256's Review Focus 5 case of `formats`' Task 8), `test/support/format_checks.hpp`
  if it states the heap difference, the timing coverage tests that name `decode_pem`
- Modify: the guide's formats chapter and errors page, the changelog's source entry, and
  `doc/tables/crypto.json` if it lists `decode_pem`; the generated files rerun

**Interfaces:**

```cpp
namespace webcpp::crypto {
// Checks the pair as before (formats' Task 4), then:
template <class Value, class Format, class Input>
[[nodiscard]] codecs::result<Value> decode(Format const& format, Input const& input) noexcept {
    // ... the pair's check, unchanged ...
    static_assert(noexcept(codecs::decode<Value>(format, input)),
                  "webcpp::crypto: a decode of a crypto format allocates nothing and cannot throw: "
                  "the inner format states max_decode_input_size");
    return codecs::decode<Value>(format, input);
}
}
// Removed: crypto::detail::decode_pem.
```

- [ ] **Step 1: Write the failing tests.**
  - `formats_pem_test.cpp` over the toy: under the counter, `codecs::decode<toy_key>(pem(spki),
    std::string_view)` and `codecs::decode<toy_keypair>(pem(pkcs8), std::string_view)` allocate
    nothing (the assertion that it allocated, "the documented difference", is removed); the
    16-byte "version 2" `pkcs8` decodes through both verbs; 17 bytes are
    `codecs::error::input_too_long` through both (Q1); the 294-byte payload under `PUBLIC KEY`
    `input_too_long` through both, the counter zero; the armor of no bytes still the toy's
    `invalid_encoding` (the value codec's own refusal of 0 bytes); `pem(pkcs8)`'s decode records
    the erase of codecs' intermediate (12 or 16 bytes) through secure's
    `WEBCPP_SECURE_TEST_WIPE_RECORD`; `crypto::decode` and `codecs::decode` give the same values
    and errors on every text of the test (unchanged rule);
    `static_assert(noexcept(codecs::decode<toy_key>(formats::pem(formats::spki), std::string_view{})))`.
  - The curves' PEM cases: P-256's RSA public key PEM (Review Focus 5) `input_too_long` through
    both verbs with no heap; Ed25519's OpenSSL PEM of a private key through `codecs::decode` with
    no heap (the spec's scenario).
  - A message test `decode_not_noexcept` (crypto's message layout, its `crypto.json` entry and
    MSVC twin where crypto builds one): a toy pair of the test's own whose value codec states no
    `max_decode_input_size`, its `pem_t` decoded through `crypto::decode` from a
    `std::string_view`, stops at R3's `static_assert` (if `formats`' R37 check fires first for such
    a pair, the test pins the order: R37's message first, and R3's is then pinned with a pair
    whose bound is above 4096).
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/crypto/test//formats_pem`: with
  codecs' Tasks 1 to 4 in place the heap assertions already flip, while the errors still come
  from `detail::decode_pem` (`invalid_encoding`) and the message test compiles.
- [ ] **Step 3: Implement** the forward and the `static_assert`; delete `detail::decode_pem` and
  every name only it used; the guide (formats chapter: PEM decodes in place through codecs, the
  "documented difference" removed; errors page: `codecs::error::input_too_long` for a PEM payload
  past the bound), the changelog's source entry (`* Changed PEM decode: through codecs' over, in
  place; a payload past the bound is codecs' input_too_long.`), `crypto.json` and its generated
  files through `generate.py`.
- [ ] **Step 4: Run.** The five local lanes over `libs/crypto/test libs/crypto/example`; the doc;
  `generate.py --check`; MSVC 14.3 and 14.5 x64 debug over `libs/crypto/test//formats_pem` and
  the curves' formats tests; arm64 14.5 over crypto's timing set (a guarded function removed);
  `$W/heavy.sh codecs-over $W/codecs-over/ct-run/linux.sh crypto constant-time` (the secret PEM
  paths now through codecs' `over`) and `... crypto fuzz` (the PEM targets; a target that
  asserted `invalid_encoding` for a long payload asserts `input_too_long`). Expected: pass.
- [ ] **Step 5: Commit, lint.** `crypto: PEM decodes through codecs' over in place; the two-step decode_pem removed`. Lint step.

**Lanes:** the five local lanes, the doc, MSVC 14.3 and 14.5 x64 debug, arm64 14.5's timing set,
crypto's constant-time and fuzz lanes.
