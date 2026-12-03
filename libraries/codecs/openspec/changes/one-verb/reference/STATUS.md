# webcpp::codecs one-verb (and crypto's one-verb): where the implementation stands

2026-12-03: built, verified on the final heads, merged. codecs' Tasks 1 to 6, crypto's
Tasks C1 to C4 (`libraries/crypto/openspec/changes/one-verb/reference/plan.md`) and codecs'
Task 7 (the superproject) are done on the branches below, each reviewed clean; Task 8's final
whole-branch review (two reviewers), its fix wave and the residual fix are done, and `origin/main`
(the main-ci-fix stream's codecs#2 and crypto#21) is merged into both libraries' branches. Every
final lane on the heads below is green; webcpp#63 merged first, then this stream's pull requests
(codecs, crypto, the superproject); this repository's follows. `tasks.md` ticks every item built;
5.3 keeps open only the owner's one CI at the end on the superproject's `main`.
crypto's change keeps a short status pointing here.

## The heads

| Repository | Branch | Head | Base |
| --- | --- | --- | --- |
| webcpporg/codecs (`libs/codecs`) | `codecs/one-verb` | `4272f29` (the residual fix `886df9a` with `origin/main` merged: main-ci-fix, codecs#2, `570d539`) | `80d90d0`, its `main` |
| webcpporg/crypto (`libs/crypto`) | `crypto/one-verb` | `6f26621` (the residual fix `66bde7e` with `origin/main` merged: main-ci-fix, crypto#21, `7123aee`) | `6052c7c`, its `main` (crypto#20) |
| webcpporg/webcpp | `one-verb` | `b54a52d` (the final lanes ran on `2e8e301`, the gitlinks at `4272f29` and `6f26621`; then the gitlinks at the merges, trees equal, and `origin/main` `7d372c4`, webcpp#63, merged in) | `b248bdc`, its `main` (crypto's formats merged, webcpp#62) |
| webcpporg/proposals | `codecs/one-verb` | this commit | `6e4e94d` (the plan's commits on `b9f0233`, `origin/main`) |
| webcpporg/hash (`libs/hash`) | (read only) | `33b8f9e`; `dc0068a` after webcpp#63 | |
| webcpporg/secure (`libs/secure`) | (read only) | `951401a`; `44b1557` after webcpp#63 | |
| webcpporg/config (`libs/config`) | (read only) | `9fb4210`, the superproject's gitlink | |

**The coordinator's note (binding):** webcpp's `main` CI run 46916884991 (attempt 2 at `b248bdc`,
started by the coordinator to publish the site; never cancelled by this stream) failed on three
defects already on `main` (codecs' `counting.hpp` replacing `posix_memalign` against wasi's
`mm_malloc.h` under clang-tidy; codecs' dudect `base58_checksum_decode` at t = 36; the MSVC 14.5
job's timeout). A separate stream, main-ci-fix, fixes them and merges first: codecs#2 and
crypto#21 are merged and merged into this stream's branches (test support only, no conflict);
the superproject's webcpp#63 (the workflow, `tools/report` and the gitlinks of codecs, crypto,
hash and secure) merges before this stream's superproject pull request. When it merges,
`origin/main` is merged into `one-verb` (never rebased) and the lanes its changes touch run again,
scoped; the final lanes started on `2e8e301` meanwhile (the controller's ruling below).

The merges, by merge commit, in order (filled at the merges; every CI run the pushes and merges
start is cancelled but the final one):

| Repository | Pull request | Merge commit |
| --- | --- | --- |
| webcpporg/webcpp (main-ci-fix, first; the owner's stream) | #63 | `7d372c4` |
| webcpporg/codecs | #3 | `8535c31` (head `4272f29`) |
| webcpporg/crypto | #23 | `b19a26e` (head `6f26621`) |
| webcpporg/webcpp (both gitlinks) | #64 | `fb1e021` (head `b54a52d`) |
| webcpporg/proposals | this branch's pull request | |

Cancelled (this stream's pushes and merges): codecs 47097694604, 47097770887; crypto 47097882641,
47097938093; webcpp 47117138473, 47117138323, 47117240048, 47117240029. Never touched: the
coordinator's 46916884991 and main's runs of `7d372c4` (47116123227, 47116123365).

## The verification

### Task by task

Each task's lanes ran on its own head (the five local lanes over its targets, the doc, MSVC 14.3
and 14.5 x64 debug over its targets, and the own lanes its plan names); a fix round ran its
affected tests on native clang and the lint, and a special lane only where the fix touched its
subject. Every task and fix round ended lint-clean (macOS half and the Linux lint, "CLEAN: the CI
lint would pass"). The logs are in the stream's SDD record.

| Task (head) | Lanes | Result |
| --- | --- | --- |
| 1 (codecs `882c242`) | clang 191, gcc 15 191, Emscripten 186, wasip2 186, wasip3 186 passed (full); doc; MSVC 14.3 and 14.5 x64 6 each | 0 failed, `failed updating` 0 |
| 2 (codecs `df262ad`) | clang 189, gcc 15 192, Emscripten, wasip2, wasip3 186 each; doc; MSVC 14.3 10, 14.5 10 | 0 failed |
| 3 (codecs `bbdd036`) | five lanes 37 each (fuzz replays, constant-time programs, `over`, `noexcept`, `typed_decode`, `value_codec`, `allocation`); Linux constant-time (memcheck, MemorySanitizer, both planted leaks found, `dudect_formats`); Linux fuzz (14 targets, 60 s each, `over_value` 6.9 million runs); MSVC 5 each | status 0, no finding |
| 4 (codecs `1edeb26`, after its fix round) | clang 209, gcc 15 209, Emscripten, wasip2, wasip3 203 each (`-a`); doc; MSVC 14.3 19 and 14.5 22, the twelve compile-fail twins included | 0 failed |
| 5 (codecs `daa05d6`) | five lanes over `libs/codecs/test`; doc; MSVC 9 each (the `armor_label_invalid` twin); Linux constant-time | 0 failed, status 0 |
| 6 (codecs `e3e0421`, after its fix round) | five lanes over the examples (17 each, run and compared); doc; MSVC 14.3 and 14.5 with the `.output` targets | 0 failed |
| C1 (crypto `a893a9a`) | gcc 15 473, wasip2 597, wasip3 580, Emscripten 396, clang incremental; the fuzz replays on four lanes; doc and `generate.py --check`; MSVC 63 each and the fuzz replays 50 each; arm64 14.5 timing set 6; Linux constant-time and fuzz | 0 failed, status 0 |
| C2 (crypto `64d713a`, after its fix round) | clang 465, gcc 15 473, wasip2 602, wasip3 584, Emscripten 396; doc; MSVC 194 each (`test/msvc` in four batches); arm64 6 | 0 failed |
| C3 (crypto `4a938b2`) | gcc 15 473, wasip3 587, Emscripten 396, clang and wasip2 incremental; MSVC 559 targets in ten batches and the examples; arm64 6; Linux constant-time and fuzz; doc and `generate.py --check` | 0 new failures, status 0 |
| C4 (crypto `155db5d`, after its fix round) | doc, `generate.py --check`, `generate_test.py`; the examples on the five lanes | 0 |
| 7 (superproject `803d141`) | the tools' tests (crypto_jamfiles, crypto_jamfiles_format, doc, codecs_jamfiles, codecs_dudect_judge, crypto_collect, crypto_dudect_judge, matrix) | 0 |
| Final fix wave (codecs `5c84360`, crypto `e617347`, superproject `f5d3cc8`) | scoped native clang 25 and 25 targets (`-a`); the five lanes incremental over both libraries' tests and examples; doc and `generate.py --check`; MSVC 14.3 and 14.5 12 each; Linux crypto fuzz | 0 failed, status 0 |
| Residual fix (codecs `886df9a`, crypto `66bde7e`) | `value_formats` and its `_no_exceptions` twin; doc; `generate.py --check`; the lint | 0 |

### The final lanes

On superproject `2e8e301` (codecs `4272f29`, crypto `6f26621`), every lane from scratch (`-a`, one
build directory each) over `libs/codecs/test libs/codecs/example libs/codecs/test/fuzz
libs/crypto/test libs/crypto/example libs/crypto/test/fuzz`, every test with its
`_no_exceptions` twin. 

| Lane or check | Result |
| --- | --- |
| clang (native, debug) | 870 passed, 0 failed, 0 skipped, 0 warnings |
| gcc 15 | 686 passed, 0 failed, 0 warnings |
| Emscripten | 603 passed, 0 failed, 0 warnings |
| wasip2 | 813 passed, 0 failed, 0 warnings |
| wasip3 | 795 passed, 0 failed, 0 warnings |
| dudect on the Mac (release: codecs' `dudect_formats`, crypto's `dudect_bearssl`, `dudect_sodium`, `dudect_secp256k1`, `dudect_planted`, `dudect_harness`) | 6 passed |
| doc builds (`B2 doc`) | exit 0, 0 warnings |
| crypto's `generate.py --check` and `generate_test.py`; the tools' tests | exit 0 each (generate --check, generate_test, crypto_jamfiles, crypto_jamfiles_format, codecs_jamfiles, codecs_dudect_judge, crypto_dudect_judge, crypto_collect, third_party, doc, matrix) |
| macOS full lint | clean |
| codecs' Linux constant-time lane | status 0, judge 0, planted leaks found |
| codecs' Linux fuzz lane | status 0, 14 targets, no finding |
| crypto's Linux constant-time lane | status 0, judge 0, planted leaks found |
| crypto's Linux fuzz lane | status 0, no finding |
| Linux full lint | CLEAN |
| MSVC 14.3 x64 debug (codecs and crypto tests and examples) | 429 passed, new failures 0, "failed updating" 0; the 194 test/msvc twins in 8 batches: 0 failed (all up to date from the task and fix-wave runs on the same sources) |
| MSVC 14.5 x64 debug (the same) | 429 passed, new failures 0, "failed updating" 0; the twins as on 14.3 |
| MSVC 14.5 arm64 debug, crypto's timing set (six targets) | 3 rerun and passed, 3 up to date, 0 failures, "failed updating" 0 |
| The report (`tools/report/report.py` over the lanes' XML) | every test and example built in 5 lanes passed |
| After webcpp#63 merges: `origin/main` merged into `one-verb`, the lanes it touches (scoped) | merged at `b54a52d` (hash and secure test support only); native clang over codecs and crypto test: 239 rebuilt and passed, 0 failed; `report_test`, `matrix_test` exit 0 |

OpenSpec 1.10.0 (`openspec validate --all --strict --no-interactive`, from the local cache) on
this commit: `libraries/codecs` 2 passed, `libraries/crypto` 10 passed; `tools/proposals.py check`
0 problems.

## What stays open

- The owner's one CI at the end on the superproject's `main` (`fb1e021`).
- The HANDBACK's notes for the streams that follow: `hpke` writes `codecs::encode` and
  `codecs::decode`; webcpp::trystero's 0.27 port renames the verbs and reads the exact PEM
  capacities when it resumes (design R15 of crypto's change: out of scope here).
- A codecs follow-up could elide the moves of `codecs::decode<secret_bytes<N>>`'s result, each
  moved-from temporary wiping its 135 bytes once in a debug build (redundant and correct; C1's
  minor 2 ruled no defect).
- Bytes, not a crypto type, given `pem(der)` through a verb still get codecs' own refusal after
  `pem`'s message (B3's claim is one error on crypto's types).
- crypto's message tests pin one path per sentence; codecs' Review Focus 8 pins every other path
  on its toy (C2's deferred minor, checked by hand by the reviewer).
- From `formats`: `secp256k1::basic_keypair::decode(format, input, std::pmr::memory_resource*)`
  stays (the owner may remove it); its Q1 is closed by this change (`over` decodes in place).

## Names as built

Recorded by the pre-flight (codecs `80d90d0`, crypto `6052c7c`), and as the build left them: a
name of the plans that differs from the code.

| The plans say | As built |
| --- | --- |
| codecs' `libs/codecs/test/constant_time//dudect` | `//dudect_formats` (F14) |
| crypto's `libs/crypto/test/constant_time//dudect` in the arm64 timing set | no such target; the set is six: `timing`, `timing_sodium`, `timing_coverage_{sodium,bearssl,secp256k1,openssl}` (F13); crypto's dudect programs `dudect_bearssl`, `dudect_sodium`, `dudect_secp256k1`, `dudect_planted`, `dudect_harness` run natively in release |
| `python3 libs/crypto/doc/generate.py` | `libs/crypto/doc/tables/generate.py` (F2) |
| the members in `curves/ed25519.hpp`, `x25519.hpp`, `p256.hpp`, `secp256k1.hpp` | defined in each `curves/<curve>/formats.hpp` and, for the signatures, in `formats.hpp`; the curve headers declare them (F7) |
| Task 4 changes `contract.hpp`, `operations.hpp`, `sizes.hpp` | also `over.hpp`: `detail::composition_inner`, declared in `contract.hpp`, specialized for `over` there |
| the version-2 PKCS#8 `30 53 ...`, 83 bytes | `30 51 ...` (83 bytes; `30 53` is 85) (F3) |
| "the timing coverage tests that name `decode_pem`" | none does; only `formats_pem_test.cpp` and `formats_verbs_test.cpp` named it (F13) |
| "decode_pem's buffer type" | `detail::pem_buffer<Size, Secret>`, removed in C1 with `detail::pem_inner` and `detail::value_codec_secret_v` |
| `test/support/rfc8410_formats.hpp` (not in C1's list) | changed in C1 (F3) |
| `pair_accepted` used by crypto's library only | also by six tests and `format_checks.hpp`'s hand-built-label helpers, all changed in C2 (F6) |
| the fuzz target reads its outer link from the input's first byte | from the parity of the split seed's first byte, the text after `split_seed_size` (F15) |
| the armor's constant-time paths' label "TEST SECRET" | `PUBLIC KEY`, the paths' own (F16) |
| `armor_label_invalid`'s `"public key!"` | `"public  key!"` (two spaces): `"public key!"` is valid under RFC 7468 |

The new names of the change, as the design names them: codecs' `value_formats`, `format_list`,
`direction`, `check_conversion`, `formats::basic_armor` (owner-approved); detail
`has_decode_input_bound`, `value_decode_bound`, `value_bounds_ordered`, `check_value_bounds`,
`over_value_middle_bound`, `declared_v`, `format_listed`, `pair_converts` (with `converts_in`,
`declaration_refuses`, `states_has_reason`), `refuse_conversion`, `check_armor_label`,
`armor_with_label`; the tests' `bounded_records.hpp`, `declared_values.hpp`,
`declared_byte_values.hpp`, `armor_labels.hpp`; crypto's `detail::pem_label`, `other_armor_v`,
`refused_for_reason_v`, `refuse_with_sentence`, `refused_pem_t`, `secp256k1_pem_text_v`,
`secp256k1_resource_format_v`; the tests' `check_largest_input`, `toy_jwk_key`.

## Rulings during implementation

Every owner decision and every ruling of the stream's ledger, in order, one line each, with what
it costs if it is wrong. codecs' `design.md` and crypto's `design.md` (their "As built" notes and
the owner's decision on the names) and the specs carry each that changes a decision or a
requirement.

### The owner's decision

- **The names (2026-12-02, "Quanto aos nomes, podem ficar assim", relayed by the coordinator
  during Task 3):** `value_formats`, `format_list`, `direction`, `check_conversion` and
  `basic_armor` stay as designed; R17, R22 and R23 are owner-approved, and every "the owner may
  rename" sentence (codecs' design and plan, crypto's plan) says so. Cost if wrong: none.
- **The coordinator's standing rules (binding):** autopilot (the stream merges its own pull
  requests, codecs, crypto, the superproject and proposals, by merge commit, deletes the
  branches and cancels the CI runs its pushes and merges start); scoped fix rounds; the MSVC
  essential set (its logs read for "failed updating"); `known-failures.txt` never edited; never
  patch third-party code; nothing parked.

### The pre-flight's findings (before Task 1)

The controller adopted every proposed ruling as written (they follow the specs over the plans'
text, or a fact of the real files). Cost if wrong: localized rework in the named tasks.

- **F1:** `pem_decode_from_bytes` moves to codecs' R25 text in C1, not C2 (C1's forward reaches codecs' sentence first).
- **F2:** each task that adds or changes a message test adds its `fixes` entry in `crypto.json` and runs `doc/tables/generate.py` in the same commit; the generator's path.
- **F3:** the version-2 PKCS#8 is `30 51` (83 bytes); C1 changes `rfc8410_formats.hpp`; `check_der_framing` derives each case's error from its length against the pair's bound; RFC 8410's version 2 flips to `input_too_long`.
- **F4:** crypto's fuzz invariants follow codecs' PEM intermediate: one wipe of the payload's size within the bound, none past it; the compressed and uncompressed named forms agree but past the compressed bound.
- **F5:** the resource member refuses `raw` or `pkcs8` past the bound with `input_too_long` before the detail step; its PEM result sized by the bound, no literal 135.
- **F6:** C2 also changes the six tests and the support header that used `pair_accepted`, `detail::format_list` and hand-built labels.
- **F7:** the members are in the four `curves/<curve>/formats.hpp` and `formats.hpp`'s signatures; the curve headers stay codecs-free.
- **F8:** the JWK room's stand-in is declared on a toy type of its own (`toy_jwk_key`); `codecs::encodable<toy_key, stand_in_text_t>` is false (crypto R4).
- **F9:** the table test refuses `armor_t` and another `basic_armor` over `spki` and `pkcs8`, and accepts `armor_t` over `raw` and `der` as compositions.
- **F10:** `basic_armor`'s label check is never in its class body, and `pem` of a non-DER format names no `pem_label`, so that `pem`'s message stays the only error.
- **F11:** `crypto_decode_removed` states clang's knock-on error, marked `(knock-on)`.
- **F12:** codecs' Review Focus 5 and 7 are crypto's C1, checked by C1's reviewer.
- **F13:** crypto's timing set is six targets; no timing coverage file changes in C1.
- **F14:** codecs' dudect program is `dudect_formats`; Task 3's first real run of the paths is the Linux lane.
- **F15:** `over_value_fuzz` joins `webcpp.lane fuzz`; its outer link from the split seed's first byte, its text after the seed.
- **F16:** Task 5 runs every armor path through `basic_armor` with the paths' `PUBLIC KEY`; its Files gain `paths.hpp` and the messages' Jamfile.
- **F17:** `refused_input` keeps its first (genesis) error and its second becomes R25's "decodes from bytes".
- **F18:** Task 4 adds the run test's Jamfile line with its define, the message test `declared_unlisted_decode`, and the well-formed-and-`noexcept` matrix of every refusal kind through every form.
- **F19:** `declared_without_value_codec` declares a value type of its own.
- **F20:** the typed decode's test includes `support/timing_seam.hpp` first; its configuration case uses a format with both a `codec<F>` stating a configuration fault and a value codec.
- **F21:** C1 updates the test Jamfile comments whose behaviour it changes.

### The controller's rulings, in the ledger's order

- **The SDD workspace (setup):** one ledger for both plans, outside the repositories. Cost if wrong: none.
- **The proposals delivery branch (setup):** `codecs/one-verb`, off the local planning branch `codecs/over-in-place-plan`, which is never pushed. Cost if wrong: none.
- **The pre-flight adopted:** F1 to F21 as written. Cost if wrong: localized rework.
- **Task 1's minors in Task 2's first commit:** one dispatch instead of a fix round, checked by Task 2's review. Cost: none.
- **Task 2's minors in Task 3's first commit.** Cost: none.
- **Task 3's minor 2 in Task 4's first commit; its minor 1 a report inaccuracy, recorded.** Cost: none.
- **Task 4 fix round 1:** the refusal matrix through every form (F18), the declared byte input's buffer encode, the refusing overloads returning an error (`invalid_length`, unreachable; `encoded_size` 0) rather than a success value, one helper for the direction. Cost: one round.
- **The invalid label is `"public  key!"` (Task 5, written back: codecs' design D11 and spec):** `"public key!"` is valid under RFC 7468's grammar, which `armor_t` implements; the grammar unchanged; the spec's scenario says a program that *uses* the format stops, the check firing on use (`detail::check_armor_label`). Cost if wrong: none.
- **Task 5's minors 1 and 2 in Task 6's first commit; minor 3 process only.** Cost: none.
- **The changelog's two "Changed" lines (Task 6, written back: codecs' design D8):** codecs is unreleased, so they describe no change a user of a release sees: dropped, the new names folded into the `codecs.hpp` and `armor.hpp` lines, the per-format lines as before, under the ten-line cap. Cost if wrong: two lines restored later.
- **Task 6 fix round 1:** a true changelog, the members a library keeps, the examples' namespace and regions, four wording minors. Cost: one round.
- **Task 6's NOLINT span deferred to the final fix wave.** Cost: none.
- **C1's minor 2 is no defect:** every secure secret wipes its own storage, so each moved-from temporary wipes once; the test keeps "at least one wipe of 135 and nothing unwiped". Cost if wrong: none (a codecs follow-up could elide the moves).
- **C1's minors 1, 3 and 4 in C2's first commit; the formats chapter's paragraph to C4.** Cost: none.
- **The resource member's composition (C2, written back: crypto's design D4 and spec):** it refuses every format but `raw`, `pkcs8` and `pem(pkcs8)` (any allocator) with "webcpp::crypto: a key pair decodes with a memory resource from formats::raw, formats::pkcs8 or formats::pem(formats::pkcs8)", pinned by `keypair_decode_resource_composition` and its MSVC twin; the spec's "exactly one error" over the design's check-only wording. Cost if wrong: one sentence removed later.
- **`other_armor_v` compares the label's value through the base format (C2, written back: crypto's design D2):** a `pem_label` of the same base format over another point form composes. Cost: one round.
- **C2's deferred minor:** crypto's message tests pin one path per sentence; codecs' Review Focus 8 pins the others on its toy. Cost: none.
- **C3's minor 1 in C4's first commit; its minor 2 covered by Task 8's `-a` lanes.** Cost: none.
- **C4 fix round 1:** the errors page's bounds per pair and size rows within the bound, the resource member's refusal order as built, `pem`'s own assertion separated, the changelog's attribution. Cost: one round.
- **C4's overlong lines and one wording deferred to the final fix wave; Task 7's guidelines line width likewise.** Cost: none.
- **The final fix wave takes every finding (A1 to A7, B1 to B6) and the deferred list;** B3 by making the discarded branch of `pem` silent (one error preferred). Cost: one wave.
- **A1 (written back: codecs' design D9 and spec):** a declared byte input or byte result whose pair has a value codec follows its declaration, the concepts' byte disjuncts and the typed decode's byte-result branch excluding a value codec's pair. Cost if wrong: none.
- **A7's one spelling without `typename`:** the lint refuses the redundant `typename`. Cost: none.
- **B1 (written back: crypto's design "Deferred: PKCS#8 v2" and spec):** PKCS#8 version 2 of Ed25519 and X25519 (83 bytes, past 48) is `input_too_long` through every verb; a direct value codec call `invalid_encoding`; the guide, the errors page and the Doc Comments say so. Cost: none.
- **B2 (written back: crypto's design D4 and spec):** the resource member given a PEM as bytes stops with crypto's text sentence, one error (`keypair_decode_resource_pem_from_bytes`). Cost: none.
- **B3 (written back: crypto's design D3 and spec):** `pem` of a non-DER format returns `detail::refused_pem_t`, refused by a reason that adds no error, so `pem`'s message is the only error through codecs' verbs and the members on crypto's types. Cost if wrong: none; bytes still get codecs' refusal too.
- **The residual fix, one small commit per library:** the formats chapter's "on a type of crypto's", `declared_byte_result`'s encode forms pinned, one row rewrapped. Cost: none.
- **`origin/main` (main-ci-fix) merged into both libraries' branches (Task 8):** codecs#2 and crypto#21, test support only, no conflict; the superproject's gitlinks follow (`3fcee3d`, `2e8e301`). Cost: none.
- **The final lanes start while webcpp#63 is open:** when it merges, `origin/main` is merged into `one-verb` and the lanes its changes touch rerun, scoped. Cost if wrong: a rerun.

## What the implementation started from

Written 2026-12-02, and kept:

| Repository | Branch | Base |
| --- | --- | --- |
| webcpporg/webcpp | `one-verb` | `b248bdc`, its `main` (crypto's formats merged, webcpp#62) |
| webcpporg/codecs (`libs/codecs`) | `codecs/one-verb` | `80d90d0`, its `main` |
| webcpporg/crypto (`libs/crypto`) | `crypto/one-verb` | `6052c7c`, its `main` (crypto#20) |
| webcpporg/hash (`libs/hash`) | (read only) | `33b8f9e`, its `main` |
| webcpporg/secure (`libs/secure`) | (read only) | `951401a`, its `main` |
| webcpporg/config (`libs/config`) | (read only) | `9fb4210`, the superproject's gitlink |
| webcpporg/proposals | `codecs/one-verb` | `6e4e94d` (the plan's commits on `b9f0233`, `origin/main`) |

OpenSpec 1.10.0 (`openspec validate --all --strict --no-interactive`): `libraries/codecs` 2
passed, `libraries/crypto` 10 passed, on `6e4e94d`.
