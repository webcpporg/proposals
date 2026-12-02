# webcpp::crypto formats (and hash's base58-with-checksum): where the implementation stands

2026-12-02: built, verified locally, merging. hash's Tasks H1 and H2
(`libraries/hash/openspec/changes/base58-with-checksum/reference/plan.md`) and crypto's Tasks 1 to
13 (`plan.md`) are done on the branches below, each reviewed clean; Task 14's final whole-branch
review (three reviewers) and its fix wave are done, and the residual fix its re-review asked for
(a shorter MSVC twin directory, two test minors, a guidelines nit) is the last change before the
final lanes. The lanes on the final heads, the pull requests (hash, crypto, the superproject, this
repository) and the one CI at the end follow. `tasks.md` ticks every item built; 3.3 (the final
lanes, the merges and the CI) and 3.4 (trystero told, in the HANDBACK) stay open until then.
hash's change keeps a short status pointing here.

## The heads

| Repository | Branch | Head | Base |
| --- | --- | --- | --- |
| webcpporg/crypto (`libs/crypto`) | `crypto/formats` | `f5a27df` (the final review's fix wave; the residual fix follows) | `7b2c776`, its `main` |
| webcpporg/hash (`libs/hash`) | `hash/base58-with-checksum` | `f9188f2` | `d4d0119`, its `main` |
| webcpporg/webcpp | `crypto/formats` | `fbc8940` (the gitlinks at `f5a27df` and `f9188f2`) | `ef5f0b7` (`origin/main` after codecs' merge) |
| webcpporg/proposals | `crypto/formats-plan` | this commit | `e2234a1`'s parent, `origin/main` `eb2b4c7` merged in at `c210f60` |
| webcpporg/codecs | (read only) | `80d90d0`, its merged `main` | |
| webcpporg/secure | (read only) | `951401a`, its merged `main` | |
| webcpporg/config | (read only) | `9fb4210`, the superproject's gitlink | |

## The verification on the final heads

Filled at the final lanes (the controller): every lane of `plan.md` Task 14 from scratch on the
final heads (clang, gcc 15, wasip2, wasip3, Emscripten over crypto's and hash's tests, examples and
fuzz replays; the constant-time and fuzz own lanes; dudect on the Mac; MSVC 14.3 and 14.5 x64 debug
and 14.5 arm64's timing set; the doc builds, `generate.py --check` and the tools' tests; the report;
the macOS and Linux lints).

| Lane or check | Result |
| --- | --- |
| filled at the final lanes | |

## What stays open

- **Q1 (the plan's, changes codecs):** codecs' `over` holds a decode's intermediate on the heap
  for a text of dynamic size; the recommendation stands (a codecs change letting `over` decode in
  place under the inner value codec's `max_decode_input_size`, after which crypto's in-place PEM
  decode becomes a forward). Open for the owner.
- **`secp256k1::basic_keypair::decode(format, input, std::pmr::memory_resource*)`**, kept as the
  migration of `decode_pkcs8(..., resource)`'s arena capability (ruling below); the owner may
  remove it.
- Follow-ups recorded for the HANDBACK: codecs' secret base58 conversion on wasip2 (a
  division-free constant-time conversion, after measuring the mechanism); `rules.py`'s
  nodiscard-results over dependencies' result aliases (a patch kept, landing with cobalt's and
  trystero's fixes); an asynchronous Ed25519 engine checking libsodium's canonical rules before it,
  as P-256's does; the fallback P-256 engine's `decompress` (false until an asynchronous backend
  supplies one); the formats headers' locals unchecked for C4459 (F16 replaced); msvc-lane's
  `summarize.sh` counting "failed updating" as a skip; the shared build configuration's Cobalt and
  em++ warnings; a superproject commit of H1 (`b153f9a`) under a `third_party:` subject.
- webcpp::trystero's phase 3 adapts to the new names (tasks.md 3.4).

## Rulings during implementation

Every owner decision and every ruling of the stream's ledger, in order, one line each, with what
it costs if it is wrong. `design.md` (marked "changed 2026-12-02, as built", and the owner
decisions 24 and 25) and `specs/crypto/spec.md` carry each that changes a decision or a
requirement; hash's `design.md` carries its own.

### The owner's decisions

- **Owner decision 24 (2026-12-01, "Prefiro a interna do BearSSL"):** P-256's compressed point on BearSSL is decompressed on BearSSL's internal i31 integers, first in a C file of `libs/crypto/src` compiled into BearSSL; crypto's own fixed-limb square root removed. Cost if wrong: superseded in shape by decision 25.
- **Owner decision 25 (2026-12-01, "Pode mandar sim", amends 24):** the decompression is C++ in `backends/bearssl.hpp` (`p_curve_engine<p256, bearssl>::decompress`) over `br_i31_*` prototypes copied from `inner.h` into `detail/bearssl_i31.hpp`, pinned by the C test `bearssl_i31_prototypes`; the C file and its `third_party/Jamfile` and MemorySanitizer wiring removed, the without-b2 and canary texts naming `src/canary_bearssl.c` alone. Cost if wrong: a BearSSL pin that changes an internal prototype fails that test until the copy follows.
- **The coordinator's standing rules (binding):** autopilot to the end (the stream merges its own pull requests by merge commit, one CI at the end); scoped fix rounds; the MSVC essential set; `known-failures.txt` never edited; trystero not touched.

### The pre-flight's findings (before Task H1)

The controller adopted every proposed ruling as written (they follow the specs over the plans'
text, or a fact of the real files); later rulings amended some, as each line says.

- **F1, adopted:** `key_io_valid.json` names `testnet4`, not `test`; `main` maps to 0x00/0x05/0x80, `testnet4`, `signet`, `regtest` to 0x6f/0xc4/0xef, any other name fails. Cost if wrong: none.
- **F2, adopted:** a secret decode of a dynamic text is codecs' heap secret result; H1 also tests the in-place `secret_bytes<100>` form, which H2's page shows. Cost if wrong: one assertion.
- **F3, adopted:** `checksums.hpp` in hash's headers-alone list, `hash.hpp` and the no-C-library boundary; `base58_with_checksum.hpp` its own headers-alone line with codecs, outside `hash.hpp`; `compute`'s names clear of `user_globals_test`'s. Cost if wrong: one Jamfile line and one JSON entry.
- **F4, adopted:** 101 bytes pinned on both of codecs' paths (144 `2`s and 105 `1`s) and on encode, each with no checksum call. Cost if wrong: one extra case.
- **F5:** merged into F3.
- **F6, adopted:** `meta/libraries.json` unchanged (no library has a dependency field); dependencies recorded in `build.jam`, `AGENTS.md` and the guidelines. Cost if wrong: one JSON line later.
- **F7, adopted:** `double_sha256` gets no capability-table row; each library's changelog source is its `doc/changelog.adoc`'s unreleased region. Cost if wrong: one table row later.
- **F8, adopted:** Task 1's explicit-constructor probe is a dependent `from_braces` concept and the old names a message test; Task 11's RED is `pem_header_removed` and `pem_namespace_removed`. Cost if wrong: none.
- **F9, adopted:** the message test `format_without_header` pins the spec's missing-header scenario. Cost if wrong: none.
- **F10, adopted:** the no-policy catch-all names the scheme's own policies, one text per row. Cost if wrong: string edits.
- **F11, adopted:** `verify_p256_canonical` added; `ed25519_unknown_policy` and its fixture rewritten to the second-place policy; `meta/ed25519_cases.json`'s `strict` key becomes `canonical`. Cost if wrong: one more message test.
- **F12, adopted (written back, D11):** `detail::value_codec_secret_v` reads a value codec's optional `secret`. Cost if wrong: a compile error at the first public PEM decode.
- **F13, adopted (written back, D4):** `check_bounds` is asserted on each non-PEM pair that decodes; a PEM pair's bound is its inner format's. Cost if wrong: none.
- **F14, adopted (written back, D3):** `detail::decode_refusal_reason_v`, consulted by `crypto::decode` alone, so `raw(xonly)` of a secp256k1 public key encodes and refuses to decode. Cost if wrong: one detail variable.
- **F15, adopted:** crypto gains `test/support/wipe_record.hpp` on hash's model. Cost if wrong: none.
- **F16, replaced in Task 4 (ruling below):** adding codecs' headers to `user_globals_test` did not work (MSVC instantiates codecs' templates at the end of the unit).
- **F17, adopted:** the include-boundaries check is run NUL-split and seen failing on a planted include first. Cost if wrong: none.
- **F18, adopted:** the Jamfile fixture tests' scratch superprojects gain `codecs`. Cost if wrong: none.
- **F19, adopted (written back, R33):** `webcpp.lane fuzz` in `test/fuzz/Jamfile`, appended by each curve task; `matrix.py`'s own-lane packages for crypto's fuzz lane. Cost if wrong: a red own-lane job in the final CI.
- **F20, adopted (written back, R33):** the fuzz harness follows codecs' (`LLVMFuzzerTestOneInput`, the replay main, plain corpora; base58 decoded into a fixed buffer). Cost if wrong: a wrapper function.
- **F21, adopted:** the arm64 14.5 set is `//timing`, `//timing_sodium` and the four `timing_coverage_*` (hash: `//timing`, `//checksums`); dudect stays on the Linux lane. Cost if wrong: one target added.
- **F22, adopted:** Ed25519's version-2 PKCS#8 bytes stay `30 51` (83 bytes), and RFC 8410's with an attribute, both `invalid_encoding`. Cost if wrong: none.
- **F23, adopted, corrected in Task 8 (written back, D4, the spec's Wycheproof scenario):** Wycheproof's eight compressed P-256 points: tcId 2 is tcId 1's point compressed (decodes to it and agrees), seven are no point; OpenSSL's `EC_POINT_oct2point` the oracle. Cost if wrong: none.
- **F24, adopted (written back, D4):** X25519's `acceptable` Wycheproof cases decode and agree, or give the zero-secret error. Cost if wrong: none.
- **F25, adopted (written back, D4):** P-256's `from_bytes` takes the compressed point; `raw`'s errors are `from_bytes`' (`invalid_public_key`), `spki`'s `invalid_encoding`. Cost if wrong: one error code.
- **F26, adopted:** the asynchronous stand-in checks Ed25519's, X25519's and P-256's key pairs; secp256k1 has no asynchronous backend. Cost if wrong: none.
- **F27, adopted:** Tasks 6, 7 and 11 may change `backends/sodium.hpp` and the headers-alone list. Cost if wrong: none.
- **F28, adopted:** `test/formats_table_test.cpp` folds `detail::all_formats` over every type and checks `crypto.json`'s list, from which `generate.py` renders the guide's table. Cost if wrong: none.
- **F29, adopted:** Task 9's callers are what the grep finds (`musig_network.cpp`, `musig_wallet.cpp`, `bench/operations.hpp` added). Cost if wrong: none.
- **F30, adopted:** the RSA PEM of Review Focus 5 is a constant in the test source. Cost if wrong: none.
- **F31, adopted (written back, D2):** `crypto::decode` is `noexcept` as codecs' verb is on the forwarded path. Cost if wrong: none.

### The controller's rulings, in the ledger's order

- **One SDD workspace and one ledger (setup):** H1 and H2 run from the hash plan's text under the crypto plan. Cost if wrong: none (bookkeeping).
- **The proposals branch's earlier local history (setup):** the unpublished proposals crypto/hpke, crypto/backend-concepts and config's withdrawn timing-guard ride along to `main` at delivery (merge, never rebase). Cost if wrong: one follow-up commit removing them.
- **The pre-flight adopted:** F1 to F31 as written. Cost if wrong: localized rework in the named tasks.
- **H1 fix round 1:** the secret path's scratch wipe pinned, the public default decode's result type asserted, the new boundary seen failing on a planted include. Cost: one round.
- **lint.sh's wasm-only units (Task 1):** the stream's lint helper keeps the database's own target for a unit only wasm compiles, as `tools/lint/lint.sh` does. Cost: none.
- **Task 1 fix round 1:** the examples' `tag::program[]` reflow (async_seal's older copy too), the guidelines lines naming the old scheme names, and five minors. Cost: one round.
- **`prehashed_signer::verify` takes `verification_policies::canonical` first (Task 2, written back D9 and the spec):** every verification takes a policy. Cost if wrong: one parameter removed later.
- **The changelog's "strict verification" goes to Task 12 (Task 2):** the guide owns the changelog source. Cost if wrong: none.
- **Task 2 fix round 1:** the asynchronous P-256 verify enforces `low_s_only` before its engine; the curves page's ADL claim; five minors. Cost: one round.
- **Task 3 fix round 1:** one secp256k1 low-S predicate instead of three copies, `unsafe_value()` for the NOLINT, the members' briefs in `llms.txt`, and minors. Cost: one round.
- **F16 replaced (Task 4, written back D8):** `user_globals_test` covers crypto's headers that include no codecs header, by name, leaving out `formats.hpp` and `curves/*/formats.hpp`, codecs' locals not renamed. Cost if wrong: the formats headers' locals unchecked for C4459 until the owner asks.
- **Task 4 fix round 1 (written back R24, the spec's PEM requirement):** the PEM decode takes every text codecs takes, in place, a crypto PEM pair never forwarding to codecs; the inner pair's bound asserted; the arm64 timing set run; the toy's refusal reasons and the too-long secret payload's wipe. Cost: one round.
- **The wasip2 base58 dudect case is printed, not judged (Task 5, written back crypto's Risks and hash's D4):** as X25519's precedent; codecs' secret base58 conversion is the location, a codecs follow-up. Cost if wrong: a timing leak on wasm for secret base58 until that follow-up.
- **The wasip2 follow-up carries its numbers (Task 5, amends the above):** checksum alone |t| < 2, conversion 8 to 10, full 15 to 19, A/A about 2, native under DIT 1 to 3; the mechanism measured before a fix. Cost: none.
- **The members' `noexcept` follows the verbs' (Task 6, written back D2 and the spec):** conditional, through `detail::encode_is_noexcept` and `decode_is_noexcept` in a codecs-free header, over the plan's plain `noexcept`. Cost if wrong: none.
- **`rules.py` learns dependencies' result aliases (Task 6):** amended below, not committed. Cost: one rule change.
- **Signature members once on `detail::basic_signature` (Task 6, written back D2):** declared in `detail/signature.hpp`, defined in `formats.hpp`. Cost: none.
- **Value faults before `output_too_small` (Task 6, written back D2 and the spec):** a value codec reports a moved-from key pair's `invalid_state` first, as codecs' `encode_fault` rule orders. Cost: none.
- **Task 6 fix round 1:** `[[nodiscard]]` on the value codecs, the members' `noexcept`, `llms.txt` naming each member's owner, `has_members` asserted per pair; the include list's drift deferred to the final review. Cost: one round.
- **The nodiscard rule over dependencies not committed (Task 6, amends the above):** it would report 7 findings in cobalt and trystero, which the stream may not touch; the patch is kept as a HANDBACK follow-up. Cost: the rule unenforced for dependencies' aliases until then.
- **`crypto::encode` into a short span reports `output_too_small` first (Task 6, written back D2 and the spec):** codecs' buffer form checks size before calling a value codec; nothing is written either way. Cost: none.
- **Task 7's MSVC owed, not parked (Task 7):** the VM stopped answering; paid after the owner restarted it (14.3 302, 14.5 303, arm64 6 passed, no new failures). Cost: an MSVC defect surfacing one task later (none did).
- **Task 7 fix round 1:** the `tag::program[]` reflow fixed and `generate.py --check` made to fail on an AsciiDoc directive in an example's description; three minors. Cost: one round.
- **"Builds without X" met by the alone tests (Task 7, written back D2):** `crypto_openssl_alone_test` and `secp256k1_keccak_alone_test` include their curve's `formats.hpp`. Cost: none.
- **Task 8 fix round 1:** `compressed_public_key_size` dropped (`max_encoded_size<raw_t<compressed_t>, public_key>` instead; written back D5); the without-b2 texts' fix superseded by owner decision 25; three minors. Cost: one round.
- **Owner decision 25 recorded (Task 8):** as above, with `generate.py`'s `check_backend_sources` kept, pinning that every `src/*_<backend>.c` is named. Cost: none beyond the decision's.
- **Task 9 fix round 1 (written back D9):** constrained catch-alls beside the x-only key's concrete `canonical_t` forms run `check_policy`, so a wrong policy is the named message; every new message test has its MSVC twin or a stated reason. Cost: one round.
- **A secp256k1 key pair's decodes are `noexcept(false)` (Task 10, written back D4, D11 and the spec):** its signing context allocates from the default resource. Cost: none.
- **`keypair::decode(format, input, std::pmr::memory_resource*)` (Task 10, written back D4, D8 and the spec):** the arena capability of the removed `decode_pkcs8(..., resource)` kept as its migration, one implementation with the value codec. Cost if wrong: one member overload the owner may remove.
- **Task 10 fix round 1:** the resource member; a `pem(pkcs8)` decode under a throwing default resource wipes its buffer on unwinding; `der`'s `invalid_signature` before `output_too_small`; four minors. Cost: one round.
- **Task 11 fix round 1:** the root page's PEM-on-libsodium line and four minors; the errors page's PEM line to Task 12. Cost: one round.
- **Task 12 carries the guide's deferred minors:** the changelog's "strict verification", the shared `is_low_s` brief, `crypto.json`'s qualification, the resource overload's `llms.txt` line, the errors page. Cost: none.
- **Task 12 fix round 1:** the errors page and `error.hpp` (raw and der never give `invalid_encoding`), the formats page (no OpenSSL P-256; spki's bad point is `invalid_encoding`), the migration list and changelog naming every removed name, and minors. Cost: one round.
- **Task 13's re-review folded into the final review:** a 46-line guidelines-only text fix. Cost: none.
- **Task 14 runs the final review and its one fix wave first, then every lane once on the final head.** Cost: none.
- **The fix wave takes every finding of the three reviews (A1 to A7, B1-1 to B1-9, B2-1 to B2-11):** the rest of the deferred list goes to the HANDBACK. Cost: one wave.
- **A1: a crypto PEM pair runs with the inner format's fixed label (written back D2, R24 and the spec):** whatever outer armor a hand-built `pem_t` holds, on encode and decode, with a test. Cost: none.
- **B1-1 and B1-7 checked by the generator (written back D8):** `generate.py --check` requires every message test's MSVC twin or a stated reason, and pins `user_globals_test`'s include list to `crypto.hpp`'s minus the formats headers. Cost: none.
- **The residual fix is the smallest unblocking change:** a twin's directory name may be shorter, declared by its message test's Jamfile, and `check_msvc_twins` bounds every twin's object path; two minors and a nit; MSVC 14.3 and 14.5 rerun over `test/msvc` in the final lanes. Cost: none.
- **msvc-lane's "failed updating" counted as a skip is the shared tool's defect:** recorded for the coordinator; this stream reads its MSVC logs for it itself. Cost: none.

## What the implementation started from

Written 2026-11-30, and kept: codecs merged (`80d90d0`), with secure (`951401a`) and config
(`9fb4210`) read only; crypto from its `main` `7b2c776`, hash from `d4d0119`, the superproject from
`ef5f0b7`; the stream's tools copied from codecs' (the tree refresh, the lint helper, the review
package, the constant-time and fuzz runners, the lane runner).
