# codecs one-verb Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** `codecs::encode` and `codecs::decode` are the verbs of every library (owner decision
31): a library declares its value types' formats and its pairs' reasons to codecs
(`codecs::value_formats`), and codecs refuses a pair of such a type with the type's list or the
library's sentence, one error, as crypto's D3 does today; an armored format whose label follows
from its content carries it in its type (`codecs::formats::basic_armor<Label>`); a value codec's
decode bound `max_decode_input_size` is enforced by the core on every path, an input past it being
`codecs::error::input_too_long` (owner decision 29); `codecs::decode<Value>(over{outer, inner},
text)` holds its intermediate in place, with no heap and `noexcept`, under that bound (at most
4096, owner decision 30), whatever the text's type. Then crypto's change `one-verb` removes
`crypto::encode` and `crypto::decode` and migrates every caller.

**Architecture:** six codecs tasks, four crypto tasks, the superproject and the delivery. Task 1
adds the decode bound to the contract (the core reads it, refuses an input past it in its one
funnel of every value decode, checks the order of the two bounds, and shares the 4096 threshold).
Task 2 changes `over`'s value decode (the middle bound, the refusal, `noexcept`), proven on a value
codec of the tests' own that mirrors crypto's PKCS#8 v1 and v2 shape. Task 3 adds the
constant-time path and a fuzz target. Task 4 adds the declaration and routes every value
operation's refusal through it (D9, D10). Task 5 adds `basic_armor` (D11). Task 6 is the page.
crypto's Tasks C1 to C4 (in crypto's `one-verb` plan) remove crypto's verbs and migrate. Task 7
moves both gitlinks; Task 8 is the delivery.

**Tech Stack:** C++20 header-only, b2 5.5.3, Boost 1.92 (System's `result`, Core's
LightweightTest), webcpp::secure (merged), webcpp::crypto (after `formats`, merged), clang
(Apple), gcc 15, wasi-sdk 34 (wasip2, wasip3), Emscripten 6.0.11, MSVC 14.3 and 14.5 (the owner's
Windows 11 ARM64 VM), Valgrind, clang 18's MemorySanitizer and libFuzzer (Linux container),
dudect.

**Spec:** this change, `libraries/codecs/openspec/changes/one-verb/` of webcpporg/proposals at the
commit that adds this plan: `proposal.md`, `design.md` (owner decisions 28 to 31, approaches, D1
to D11, R1 to R26, binding), `specs/codecs/spec.md` (binding), `tasks.md`; crypto's change
`libraries/crypto/openspec/changes/one-verb/` (its plan holds Tasks C1 to C4). Read both designs
before any task, and codecs' genesis design D4, D9 to D12 and D22 and its R2
(`libraries/codecs/openspec/changes/genesis/design.md`), crypto's `formats` design D2, D3, R18,
R20, R23, R24, R35, R37 and owner decisions 1, 16 and 23, as built (their "As built" notes).

## Open for the owner

Nothing. Q1 and Q2 of the first plan are answered (owner decisions 29 and 30, 2026-11-30); one
verb is owner decision 31 (2026-12-02, "Vamos com a B"); the PEM label's mechanism, left to the
design by that decision, is ruled by R23. The public names of D9 to D11 were rulings (R17, R22,
R23); on 2026-12-02, during Task 3, the owner approved them as designed ("Quanto aos nomes, podem
ficar assim"): `value_formats`, `format_list`, `direction`, `check_conversion` and `basic_armor`
are owner-approved.

## As built (2026-12-03)

The plan below is kept as it was run; where the build differs, the pre-flight's findings F1 to
F21 (adopted as written), the controller's rulings and the design's "As built" notes govern. The
names and texts that differ:

- codecs' native dudect program is `libs/codecs/test/constant_time//dudect_formats`, not
  `//dudect` (F14); no macOS program runs the constant-time paths, so the Linux lane is their
  first real run.
- crypto's arm64 14.5 timing set is six targets, `timing`, `timing_sodium` and the four
  `timing_coverage_{sodium,bearssl,secp256k1,openssl}`; `libs/crypto/test/constant_time//dudect`
  does not exist (its dudect programs are `dudect_bearssl`, `dudect_sodium`, `dudect_secp256k1`,
  `dudect_planted`, `dudect_harness`, run natively in release) (F13).
- crypto's generator is `libs/crypto/doc/tables/generate.py` (F2); crypto's members are defined in
  `curves/<curve>/formats.hpp` and, for the signatures, `formats.hpp` (F7).
- Task 4 also touched `over.hpp`: the detail trait `composition_inner`, declared in
  `contract.hpp`, is specialized for `over` there; it added the message test
  `declared_unlisted_decode` (F18), and the final review's A1 the message tests
  `declared_byte_input_reason` and `declared_byte_result` beside Task 4's `declared_byte_input`;
  the refusing overloads return `error::invalid_length` (unreachable) and `encoded_size` 0.
- Task 5's invalid label is `"public  key!"` (two spaces): `"public key!"` is valid under RFC
  7468's grammar. The label check fires on use (`detail::check_armor_label` in every member of
  the codec); naming or probing `basic_armor<L>` checks nothing (F10).
- Task 6's changelog: the two "Changed" lines are dropped (codecs is unreleased), the three
  "Added" lines folded into the `codecs.hpp` and `armor.hpp` lines under the ten-line cap.
- Task 8 merged `origin/main` (main-ci-fix: codecs#2, crypto#21) into both branches before the
  final lanes; the superproject's webcpp#63 (main-ci-fix) merges first.

**Paths:** `$W` is the owner's workspace directory, the folder that holds `heavy.sh`,
`msvc-lane/`, `linux-lint/` and this stream's folder `one-verb/` (a plan in the proposals
repository names no machine path). `$S` is `$W/one-verb/webcpp`, the superproject worktree on
branch `one-verb`; its `libs/codecs` is on branch `codecs/one-verb` of webcpporg/codecs and its
`libs/crypto` on branch `crypto/one-verb` of webcpporg/crypto; `libs/secure`, `libs/config` and
`libs/hash` stay at the superproject's gitlinks and are never touched. Every command runs from
`$S`. Never create another worktree or tree.

**Commands:** `B2` means
`env -u CPATH -u CPLUS_INCLUDE_PATH -u C_INCLUDE_PATH b2 --user-config=.local/user-config.jam`.
The lanes:
- native: `B2 toolset=clang <targets>`; `B2 toolset=gcc-15 <targets>`
- wasip2: `B2 toolset=clang-wasip2 testing.launcher=tools/boost/asio-wasip2/run.sh <targets>`
- wasip3: `B2 toolset=clang-wasip3 testing.launcher=tools/boost/asio-wasip3/run.sh <targets>`
- Emscripten: `B2 toolset=emscripten <targets>`
- "the five local lanes" means all of the above over the task's targets (incremental while
  iterating; `-a` only in the delivery).
- the doc: `B2 doc` (the guide of every library, its examples' tagged regions checked).
- MSVC, the essential set (owner's rule): `$W/heavy.sh one-verb $W/msvc-lane/run-lane.sh <14.3|14.5> --tree $W/one-verb/lane-tree [--arch arm64] -- <targets>`,
  read with `$W/msvc-lane/summarize.sh <14.3|14.5> <console>` (`new failures:` empty): x64 debug
  on 14.3 and 14.5 over the task's targets; arm64 on 14.5 only for crypto's DIT and timing tests
  (crypto's tasks, the delivery); no release. Commit, then `$W/one-verb/refresh-tree.sh`, before
  a run: the lane tree is built from committed heads.
- The constant-time and fuzz lanes on Linux: `$W/heavy.sh one-verb $W/one-verb/ct-run/linux.sh <codecs|crypto> <constant-time|fuzz>`;
  natively on this Mac, the dudect programs of the library a task names
  (`B2 toolset=clang variant=release libs/codecs/test/constant_time//dudect_formats`, as built;
  the target is not `//dudect`).
- A whole library from scratch, the full lints and the MSVC lane are heavy: only through
  `$W/heavy.sh one-verb <command>`.

**Which lanes a task runs (owner's rule):** a task's first implementation runs the five local
lanes over its targets, the doc when it changed a header's Doc Comment or a page, MSVC 14.3 and
14.5 x64 debug over its targets, and the constant-time, fuzz or arm64 lanes its "Lanes" line
names. A fix round (review findings, a failing lane) runs only the affected tests on one lane
(native clang debug) and the lint, plus a special lane (MSVC, constant-time, fuzz) only when the
fix changed that lane's subject. Every lane runs again on the final head (Task 8).

**The lint step of every task:** commit, then
`$W/one-verb/lint.sh $W/one-verb/lint-task<N>.log <every file the task touched, superproject-relative>`
(the macOS half, clang-format's check and clang-tidy from `.local/wasi-sdk/bin/` over the files'
translation units of the compilation database, then the Linux lint, `$W/linux-lint/run.sh --files`
on the lane tree, through heavy.sh); fix every finding of one run in the task's own commit
(`codecs: ... lint fix`), run once more; a task reaches review lint-clean. Format C++ first with
`.local/wasi-sdk/bin/clang-format -i <files>`. Deleted files are not passed.

## Preflight (the controller, before Task 1)

- [ ] crypto's `formats` is merged: `git -C $W/webcpp fetch origin` shows the superproject's
  `origin/main` with `libs/crypto` at crypto's merged `main` (crypto#20) holding
  `include/webcpp/crypto/formats.hpp` with `crypto::encode`, `crypto::decode`,
  `detail::decode_pem`, `detail::refuse_pair` and `detail::pem_armor_of`, and `libs/codecs` at
  `80d90d0` or later.
- [ ] `$S`: `git -C $W/webcpp worktree add $W/one-verb/webcpp -b one-verb origin/main`;
  `git -C $S submodule update --init libs/config libs/secure libs/codecs libs/hash libs/crypto`
  and the third-party submodules crypto's and codecs' tests name (`third_party/libs/openssl`,
  `bitcoin`, `wycheproof`, `bips`, `secp256k1`, `bearssl`, `libsodium`, `ed25519-speccheck`,
  `xkcp`, Boost); `ln -sfn $W/webcpp/.local $S/.local`;
  `git -C $S/libs/codecs switch -c codecs/one-verb`;
  `git -C $S/libs/crypto switch -c crypto/one-verb`.
- [ ] Record in a new `reference/STATUS.md` of this change the base SHAs: superproject, codecs,
  crypto, hash, secure, config.
- [ ] The stream's tools (not committed), copied from `$W/formats/` with `formats` -> `one-verb`:
  `refresh-tree.sh` (its loop over `codecs` and `crypto`), `lint.sh`, and `ct-run/linux.sh` and
  `inside.sh` (container `ct-one-verb`, volume `ct-one-verb-work`; the first argument names the
  library, the second the lane). Check `lint.sh` on Task 1's files before dispatching Task 2.
- [ ] Read crypto's merged `formats.hpp`, `detail/format_members.hpp`, `detail/signature.hpp`,
  the curves' `formats.hpp`, `test/formats_pem_test.cpp`, `test/support/formats_toy.hpp` and the
  message tests under `test/messages/` and `test/msvc/` that name `crypto::encode` or
  `crypto::decode`: crypto's plan names them as built; a name that differs is recorded in
  `reference/STATUS.md` and the built one used.

## Global Constraints

- English in files; never the em dash character, use "-"; commit messages with no trailer at all;
  never hand-edit CHANGELOG.md or generated files (crypto's `doc/generated/*`, `doc/llms.txt`, its
  capability tables: change `doc/tables/crypto.json` or the generator and run it);
  "Copyright (c) 2026 WebCpp.org" BSL-1.0 headers; heavy work only through heavy.sh; flaky tests
  and lint warnings are defects to fix; measurements only from release builds (this change makes
  none); never contact upstream projects; merge origin/main into branches, never rebase; no
  GitHub CI run until the final one.
- Commit subjects in each repository's style: `codecs: ...`, `crypto: ...`; superproject
  `libs/codecs: the gitlink at <what> (<sha>)`, `libs/crypto: ...`. Never `git add -A` or
  `git add libs` in the superproject.
- Scope: `over`'s decode of a value and the contract's member (Tasks 1 to 3); the declaration of
  a value type's formats and the refusal through it (Task 4); `formats::basic_armor` (Task 5); the
  page (Task 6). The encode side of `over`, its outer link's encode fault after `prepare` with a
  heap intermediate (design R12), `codec<F>`'s contract and its pairs' diagnostics, `over`'s bytes
  decode (`over_decode`, `over_decoded_size`), the streams but `basic_armor`'s, and
  `formats::armor_t` are not changed. The public names added are D9 to D11's alone (R15).
- Names, verbatim from the design: the member `max_decode_input_size`; detail
  `has_decode_input_bound`, `value_decode_bound`, `value_bounds_ordered`, `check_value_bounds`,
  `over_value_middle_bound`, `in_place_scratch_limit` (moved, not renamed); the error
  `codecs::error::input_too_long` (owner decision 29); the fuzz target `over_value`; the example
  `over_value.cpp`; the message test `decode_bound_below_encoded`. Public (owner decision 31):
  `codecs::value_formats` with its members `formats`, `has_format`, `has_reason`, `refuse`;
  `codecs::format_list`; `codecs::direction` (`encode`, `decode`); `codecs::check_conversion`;
  `codecs::formats::basic_armor` (its `Label::value`); detail `format_listed`; the messages of
  design D10, D11 and R25 verbatim; the examples `value_formats.cpp`; the message tests of Task 4
  and Task 5.
- Exceptions (owner decision 24 and the owner's standing rule): codecs throws nothing of its own;
  an allocator's exception propagates out of the allocating forms, which are not `noexcept`;
  every test runs with exceptions on and off (`codecs-run`, `codecs-compile`, `crypto-run`).
- Secrets: every intermediate of a secret chain is wiped by `secure::erase_secret`; every secret
  operation holds `secure::timing_guard` (the core's, as today); codecs keeps no guard, wipe or
  constant-time primitive of its own.
- `nodiscard-results` (codecs' and crypto's `meta/lint.json`): every function of `include/` that
  returns `boost::system::result` is `[[nodiscard]]`.
- Every header survives a bare `<windows.h>` before it: `(std::min)(...)`, `(std::max)(...)`.
- The owner's VM: never shut it down, suspend or reconfigure it; `$W/msvc-lane/known-failures.txt`
  is never edited.

## Review Focus

1. **The bound's edges, dynamic and static.** A run-time text whose payload is 0, 12, 16 and 17
   bytes through `over{hex, bounded}` and `over{armor("RECORD"), bounded}`, and the same as
   `text<N>` of a static size smaller and larger than 16. Expected: 12 and 16 decode with no
   heap, 0 is the value codec's `invalid_length`, 17 is `input_too_long` with no heap and the
   value codec not called. Task 2 pins it.
2. **The outer link's error past the bound.** A 35-character hex text whose last character is
   `g`; an armor whose 17-byte payload has a bad base64 symbol. Expected: the outer link's
   `invalid_character` (or `invalid_length` for the odd hex), never `input_too_long`. Task 2.
3. **A secret intermediate on every path.** A secret record decoded through `over` from a
   `std::string_view`: valid, refused by the value codec, refused by the outer link, past the
   bound. Expected: the wipe seam sees the written bytes erased on the first two; the last two
   make no intermediate (the outer link's `decoded_size` checks the whole text before it is
   made), so nothing secret is left. Task 2.
4. **The cap.** A bound of 4097 and 4096 bytes with an arena allocator. Expected: 4096 in place
   (arena untouched), 4097 one allocation of the exact size, 4098 bytes `input_too_long` with no
   allocation. Task 2.
5. **crypto's PEM through codecs.** An RSA public key's PEM under `PUBLIC KEY` (294 bytes of
   DER) given to `codecs::decode<p256::public_key>(pem(spki), text)` and to the member
   `p256::public_key::decode(pem(spki), text)`, and the same DER directly to
   `codecs::decode<p256::public_key>(spki, der)`. Expected:
   all `codecs::error::input_too_long` (owner decision 29), none allocates, no write past 138
   bytes. crypto's Task C3.
6. **One error per input, whatever the path.** 17 bytes of `short_record` directly (a dynamic
   span, a static `std::array<std::uint8_t, 17>`, a `std::vector`), as `sealed_record` (secret),
   through `over{hex, ...}` and `over{armor, ...}`. Expected: `input_too_long` everywhere, the
   value codec's call counter zero. Task 1 (direct) and Task 2 (`over`).
7. **The largest valid input.** 16 bytes (the "version 2" form) on every path decode; a codec of
   the tests' own whose bound is one below its largest valid input refuses it on every path.
   Tasks 1 and 2; crypto's pairs in crypto's Task C3.

8. **One error per refusal, the right one.** For a declared toy type: a listed pair with no value
   codec; an unlisted pair that has a value codec; a reason in the decode direction alone on a
   pair that encodes; a composition over an unlisted inner format; a composition refused by its
   own reason; each through `encode`, `encode(..., std::span<std::uint8_t>)`, `encode(..., token)`,
   `encoded_size` and `decode<Value>`. Expected: one error each, D10's first that applies, never
   "no matching function" from a buffer form, never a second error from an exception
   specification. Task 4.
9. **The concepts agree with the verbs.** `encodable` and `decodable` over every pair of the toy's
   declaration and of an undeclared `be16`. Expected: true exactly where the verb builds. Task 4.
10. **An undeclared type is untouched.** codecs' existing message tests (`refused_pair`,
   `refused_decode`, `refused_encode`, `refused_encode_only`, `refused_token`) keep their texts;
   `refused_input`'s text is R25's sentence. Task 4.
11. **`basic_armor` is `armor_t` with its label fixed.** OpenSSL's PEM and RFC 7468's examples
   through both; every chunking of the stream; the capacity of `over{basic_armor<...>, value}`
   (exact) against `over{armor(...), value}` (every label). Expected: the same bytes and errors,
   `text<241>` against `text<347>` for 138 bytes under `PRIVATE KEY`. Task 5.

## The files

| File | Holds | Task |
| --- | --- | --- |
| `include/webcpp/codecs/detail/core/size_maximum.hpp` | `in_place_scratch_limit`, moved from tokens.hpp | 1 |
| `include/webcpp/codecs/detail/core/contract.hpp` | `value_codec`'s Doc Comment (the member), `has_encoded_bound` (moved from operations.hpp), `has_decode_input_bound`, `value_decode_bound` | 1 |
| `include/webcpp/codecs/detail/core/secrecy.hpp` | `value_bounds_ordered`, `check_value_bounds`, called by `value_encoded_size`, `value_encode`, `value_decode` | 1 |
| `include/webcpp/codecs/detail/core/over.hpp` | `over_value_middle_bound`, `over_value_decode`'s refusal, `over_value_decode_is_noexcept`, the Doc Comments | 2 |
| `test/support/bounded_records.hpp` | the format `bounded` and its records | 1, 2, 3 |
| `test/over_test.cpp`, `test/allocation_test.cpp`, `test/noexcept_test.cpp`, `test/value_codec_test.cpp` | the cases | 1, 2 |
| `test/messages/decode_bound_below_encoded/` | the message test | 1 |
| `test/constant_time/paths.hpp` | the path `over_value_paths` | 3 |
| `test/fuzz/over_value_fuzz.cpp`, `test/fuzz/corpus/over_value/` | the fuzz target | 3 |
| `doc/composition.adoc`, `doc/writing_a_format.adoc`, `doc/allocators.adoc`, `doc/changelog.adoc`, `example/over_value.cpp` | the page of Tasks 1 to 3 | 6 |
| `include/webcpp/codecs/detail/core/contract.hpp` (again) | `format_list`, `direction`, `value_formats`'s declaration and Doc Comment, `detail::declared_v`, `format_listed`, `pair_converts`, the refusal of D10, `check_conversion`, the concepts' clauses | 4 |
| `include/webcpp/codecs/detail/core/operations.hpp`, `sizes.hpp` | every value operation's refusal through D10, the buffer forms admitting a declared type, R25's sentences | 4 |
| `test/support/declared_values.hpp`, `test/value_formats_test.cpp`, `test/messages/declared_*/`, `test/messages/typed_decode_text_from_bytes/`, `test/declared_reason_encode_builds_test.cpp` | the toy declaration, its tests, the message tests | 4 |
| `include/webcpp/codecs/armor.hpp` | `basic_armor<Label>` and its codec | 5 |
| `test/armor_test.cpp`, `test/armor_stream_test.cpp`, `test/armor_openssl_test.cpp`, `test/messages/armor_label_invalid/` | `basic_armor`'s tests | 5 |
| `doc/writing_a_format.adoc`, `doc/formats.adoc`, `example/value_formats.cpp`, `example/pem.cpp` | the page of Tasks 4 and 5 | 6 |

---

### Task 1: The decode bound in the value codec contract, enforced on every path

Model tier: most capable (the core's one funnel of every value decode). Size: M.

**Files:**
- Modify: `libs/codecs/include/webcpp/codecs/detail/core/size_maximum.hpp`, `tokens.hpp`,
  `contract.hpp`, `operations.hpp`, `secrecy.hpp`
- Create: `libs/codecs/test/support/bounded_records.hpp`,
  `libs/codecs/test/messages/decode_bound_below_encoded/{Jamfile,decode_bound_below_encoded.cpp}`
- Modify: `libs/codecs/test/value_codec_test.cpp`, `libs/codecs/test/typed_decode_test.cpp`,
  `libs/codecs/test/messages/Jamfile`, `libs/codecs/test/Jamfile` (the seam's define on
  `typed_decode` if it lacks it)

**Interfaces:**

```cpp
// size_maximum.hpp, moved from tokens.hpp with its Doc Comment widened: the most elements a
// scratch of assign_to, or an intermediate of over sized by a value codec's decode bound, holds
// in place (the owner's ruling of 2026-11-26, design R5 of one-verb).
namespace webcpp::codecs::detail {
inline constexpr std::size_t in_place_scratch_limit = 4096;
}

// contract.hpp, beside value_codec's declaration (its Doc Comment's listing gains the member:
// "static constexpr std::size_t max_decode_input_size = 138;  // optional; the longest input decode accepts")
namespace webcpp::codecs::detail {
template <class Codec>
concept has_encoded_bound = requires {          // moved from operations.hpp, unchanged
    { Codec::max_encoded_size } -> std::convertible_to<std::size_t>;
};
template <class Codec>
concept has_decode_input_bound = requires {
    { Codec::max_decode_input_size } -> std::convertible_to<std::size_t>;
};
// The decode bound value_codec<F, V> states, or std::dynamic_extent (equal to SIZE_MAX) when none.
template <class F, class V>
[[nodiscard]] consteval std::size_t value_decode_bound() noexcept;
}

// secrecy.hpp, beside check_secret_value_overloads
namespace webcpp::codecs::detail {
// True unless value_codec<F, V> states both bounds and max_decode_input_size < max_encoded_size.
template <class F, class V>
inline constexpr bool value_bounds_ordered = /* as said */;
template <class F, class V>
constexpr void check_value_bounds() noexcept {
    static_assert(webcpp::codecs::detail::value_bounds_ordered<F, V>,
                  "webcpp::codecs: a value codec's max_decode_input_size is below its "
                  "max_encoded_size, so its decode would refuse its own longest encoding");
}
// value_encoded_size, value_encode and value_decode call check_value_bounds<F, V>() next to
// check_secret_value_overloads<F, V>().

// value_decode, the one funnel of every value decode (the typed decode of bytes and of text, and
// over's call of its inner value codec), gains the core's refusal (owner decision 29), before the
// value codec is called; a View whose static bound is at most the decode bound skips it:
//   if constexpr (has_decode_input_bound<value_codec<F, V>> && view_bound_v<View> > value_decode_bound<F, V>()) {
//       if (input_view.size() > value_decode_bound<F, V>()) { return make_error_code(error::input_too_long); }
//   }
// Its Doc Comment, and those of the typed decode<Value> in operations.hpp, say it.
}
```

`test/support/bounded_records.hpp`, namespace `webcpp::codecs::test`: the format `bounded_t`
(`name` "bounded") and `inline constexpr bounded_t bounded{}`; three values, each with its
`value_codec<bounded_t, ...>` of `output_kind::bytes`, every function `noexcept`:
- `short_record` (8 bytes, `operator==`): `max_encoded_size = 12`, `max_decode_input_size = 16`;
  encode writes `30 0a 02 00` and the 8 bytes; decode accepts that 12-byte form and a 16-byte
  form, `30 0e 02 01`, the 8 bytes, `a1 02` and the first 2 of the 8 bytes again; any other
  length `codecs::error::invalid_length`, any other byte `codecs::error::invalid_prefix` (the
  shape of crypto's PKCS#8 v1 and the deferred v2).
- `sealed_record`: the same codec with `secret = true` (its bytes in a `secure::secret<8>`).
- `wide_record` (a count): decode only, `max_decode_input_size = 4097`, any length up to 4097
  accepted (the count of bytes), longer `invalid_length`; `sealed_wide_record`, the same with
  `secret = true`.
- `short_text` (a string of up to 20 letters): a value codec of `output_kind::text`,
  `max_encoded_size = 20`, `max_decode_input_size = 20`.
- `tight_record`: `short_record`'s codec with `max_encoded_size = 12` and
  `max_decode_input_size = 15`, one below its largest valid input (the bound as acceptance
  contract: its 16-byte form is refused on every path).
- Each codec counts its `decode` calls in a test-only counter (`decode_calls<Value>`), so that a
  test sees whether the value codec was called.

- [ ] **Step 1: Write the failing tests.**
  - `value_codec_test.cpp`: `detail::value_decode_bound<bounded_t, short_record>() == 16`,
    `== std::dynamic_extent` for the `be16` number; `value_bounds_ordered` true for the records
    and the number; the 12-byte form encodes back with `codecs::encode(bounded, record)` as
    `bytes<12>`.
  - `typed_decode_test.cpp`, one function per refusal path of the direct decode (spec "Contract:
    the decode bound is enforced on every path"), each giving 16 bytes (decoded, one call of the
    value codec) and 17 bytes (`input_too_long`, no call): `short_record` from each caller's
    buffer, a `std::span<std::uint8_t const>`, a `std::vector<std::uint8_t>`, a
    `std::array<std::uint8_t, 17>` and a `std::span<std::uint8_t const, 17>` (static sizes), an
    `std::uint8_t[17]`, a `codecs::bytes<17>` and a `secure::secret<17>` (a secret input);
    `sealed_record` (secret by its value codec) from the same buffers, the timing seam
    (`WEBCPP_SECURE_TIMING_ENTERED`, as `timing_test.cpp` defines it) recording one guard per
    call, refusal included; `short_record` decoded as a requested secret type where the test
    defines `is_secret` for a wrapper of it; `short_text` from a `std::string_view` and a
    `codecs::text<21>` of 21 characters (`input_too_long`) and of 20 (decoded); `wide_record` with
    4097 and 4098 bytes; a format whose `configuration_fault` is set, given 17 bytes: the
    configuration's error first; `tight_record`'s valid 16-byte form refused with
    `input_too_long` (Review Focus 7); `static_assert`s that the typed decode keeps the
    `noexcept` it had. The buffer forms: codecs has no buffer form that decodes into a value
    (design D3), so a value decode's buffer is the caller's input, each type of which is above;
    `codecs::decode(formats::hex, text, std::span<std::uint8_t>)` is checked unchanged by its
    existing tests.
  - `test/messages/decode_bound_below_encoded/`: a value codec of the file's own with
    `max_encoded_size = 12` and `max_decode_input_size = 8`, decoded with `codecs::decode<V>`;
    `// expected-error@webcpp/codecs/detail/core/secrecy.hpp:* {{static assertion failed due to requirement 'webcpp::codecs::detail::value_bounds_ordered<...>': webcpp::codecs: a value codec's max_decode_input_size is below its max_encoded_size, so its decode would refuse its own longest encoding}}`
    (the requirement's text as clang prints it, read from the first failing run); its Jamfile as
    `refused_size`'s (`compile-diagnostic ... : native wasip2 wasip3 : alone` and the
    `compile-fail` twin on native and Emscripten); `build-project` in `test/messages/Jamfile`.
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/codecs/test//value_codec libs/codecs/test//typed_decode libs/codecs/test/messages/decode_bound_below_encoded`:
  `bounded_records.hpp` names a `value_decode_bound` that does not exist; the message test
  compiles.
- [ ] **Step 3: Implement** the interfaces above; `tokens.hpp` reads `in_place_scratch_limit`
  from `size_maximum.hpp` (it includes it already, or gains the include); `operations.hpp` reads
  `has_encoded_bound` from `contract.hpp`.
- [ ] **Step 4: Run.** The five local lanes over `libs/codecs/test`; the doc; MSVC 14.3 and 14.5
  x64 debug over `libs/codecs/test//value_codec libs/codecs/test//typed_decode libs/codecs/test//tokens libs/codecs/test//over libs/codecs/test//timing libs/codecs/test/messages/decode_bound_below_encoded`.
  Expected: pass.
- [ ] **Step 5: Commit, lint.** `codecs: a value codec may state max_decode_input_size, the longest input its decode accepts, never below max_encoded_size; the core refuses a longer input on every path`. Lint step.

**Lanes:** the five local lanes, the doc, MSVC 14.3 and 14.5 x64 debug.

---

### Task 2: `over` decodes a value in place under the decode bound

Model tier: most capable (the core's `noexcept` and secret paths). Size: L.

**Files:**
- Modify: `libs/codecs/include/webcpp/codecs/detail/core/over.hpp`
- Modify: `libs/codecs/test/over_test.cpp`, `libs/codecs/test/allocation_test.cpp`,
  `libs/codecs/test/noexcept_test.cpp`, `libs/codecs/test/support/bounded_records.hpp`

**Interfaces:**

```cpp
namespace webcpp::codecs::detail {
// The bound the intermediate of a decode of View into a Value through Outer over Inner is held
// in place under (design D2): the smaller of the outer link's bound on a text of a static size
// and the inner value codec's decode bound when it is at most in_place_scratch_limit (owner decision 30);
// std::dynamic_extent when neither is known. std::dynamic_extent is SIZE_MAX, so the smaller of
// two is (std::min) of them.
template <class Outer, class Inner, class Value, class View>
[[nodiscard]] consteval std::size_t over_value_middle_bound() noexcept;

// over_value_decode_is_noexcept: middle_bound is over_value_middle_bound<...>(); the rest as today.

// over_value_decode, in this order (design D3):
//   middle_size = codec_decoded_size<Secret>(outer, text)          -> the outer link's error first
//   if (middle_size > value_decode_bound<Inner, Value>())          -> error::input_too_long (owner decision 29)
//   if (past_bound<middle_bound>(middle_size))                     -> error::input_too_long (genesis)
//   over_intermediate<middle_bound, Secret, Allocator> middle{...} -> in place, or the allocator
//   codec_decode<Secret>(outer, text, middle.bytes()), then value_decode<Secret, Value>(inner, next_bytes/next_text)
}
```

The Doc Comments of `over` (the paragraph "The intermediate ... is held in place when its bound
is known at compile time"), of `value_codec<over<...>, Value>` and of `over_value_decode` say the
decode bound, the cap, the refusal and that `over`'s own value codec states no decode bound
(R8). `bounded_records.hpp` gains `edge_record`, a copy of `wide_record` with
`max_decode_input_size = 4096`.

- [ ] **Step 1: Write the failing tests.** In `over_test.cpp` (its Jamfile line already defines
  `WEBCPP_SECURE_TEST_WIPE_RECORD`), one function per Review Focus item and spec scenario:
  - `a_value_from_a_run_time_text_has_no_heap`: `over{formats::hex, test::bounded}` and
    `over{formats::armor("RECORD"), test::bounded}` decode the 12-byte and 16-byte forms of a
    `short_record` from a `std::string_view` (and from a `std::string`) to the record, under
    `test/support/counting.hpp`'s counter: zero; `static_assert(noexcept(codecs::decode<short_record>(chain, std::string_view{})))`;
    the armor's text with CRLF lines and without its final line feed too.
  - `a_payload_past_the_bound_is_refused_before_the_intermediate`: 17 bytes (34 hex digits; an
    armor of 17 bytes) `input_too_long`, counter zero, and the value codec not called (the test's
    `bounded_records.hpp` counts its `decode` calls in a test-only counter); 0 bytes is the value
    codec's `invalid_length`.
  - `the_outer_link_errs_first`: 35 hex characters ending in `g` is `invalid_character`, 35
    valid hex digits `invalid_length`; an armor of 17 bytes whose last base64 symbol is `*` is
    the armor's `invalid_character` (Review Focus 2).
  - `a_static_text_takes_the_smaller_bound`: `codecs::text<24>` and `codecs::text<64>` of hex
    (bounds 12 and 32) decode the 12-byte form; the second gives 34 digits `input_too_long`;
    both allocate nothing.
  - `a_secret_intermediate_is_wiped_on_every_path` (Review Focus 3): `sealed_record` through
    `over{formats::hex, test::bounded}` from a `std::string_view`: valid (the wipe record holds
    one erase of 16 bytes for the 16-byte form, 12 for the 12-byte form), a wrong prefix (the
    value codec's `invalid_prefix`, the erase recorded), a hex text whose last digit is bad (the
    outer link's `invalid_character`, found by its `decoded_size`: no intermediate, no erase), 17
    bytes (`input_too_long`, no intermediate, no erase); the same chain over `short_record`, a
    public value, records no erase.
  - `a_bound_above_the_cap_takes_the_allocator` (Review Focus 4, owner decision 30):
    `over{formats::hex, test::bounded, std::pmr::polymorphic_allocator<std::uint8_t>{&arena}}`
    (`test/support/arena.hpp`) decodes a `wide_record` (bound 4097, just above the cap) of 4097
    bytes from a `std::string` (exactly one arena allocation, of 4097 bytes), of 4098 bytes
    (`input_too_long`, the arena untouched: refused before allocating), and an `edge_record` of
    4096 bytes (no arena allocation, in place); `noexcept` false for `wide_record`'s chain, true
    for `edge_record`'s; `sealed_wide_record` (`wide_record`'s codec with `secret = true`) through
    the same chain over `test/support/allocators.hpp`'s `wipe_checking_allocator`: one allocation
    of 4097 bytes, every byte erased before it is given back (on success and on the value codec's
    refusal), and 4098 bytes `input_too_long` with no allocation.
  - `one_error_whatever_the_path` (Review Focus 6, 7): 17 bytes of `short_record` and of
    `sealed_record` through `over{formats::hex, test::bounded}` and `over{formats::armor("RECORD"),
    test::bounded}` from a `std::string_view` and from `codecs::text<N>` give `input_too_long`,
    equal to the direct decode's of the same bytes (Task 1); `tight_record`'s 16-byte form
    through both chains `input_too_long`.
  - `a_value_codec_with_no_decode_bound_is_unchanged`: the `be16` number through
    `over{formats::hex, test::be16, arena allocator}` from a `std::string_view`: one arena
    allocation, as before this change (spec scenario).
  - `a_chain_of_chains`: `over{formats::hex, over{formats::armor("RECORD"), test::bounded}}`
    decodes a `short_record` from a `std::string_view` with an arena in the outer chain: one
    arena allocation (the outer level's intermediate, R8), none from the inner level.
  - `allocation_test.cpp`: the value chain over hex and over the armor, both forms, under the
    global counter: zero (the spec's Allocation requirement).
  - `noexcept_test.cpp`: the `static_assert`s of the chains above, and that
    `value_codec<over<...>, short_record>` has no `max_decode_input_size` (R8).
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/codecs/test//over`: the counter
  is not zero, the `noexcept` assertions fail, 17 bytes reach the value codec.
- [ ] **Step 3: Implement** the interfaces and Doc Comments above.
- [ ] **Step 4: Run.** The five local lanes over `libs/codecs/test`; the doc; MSVC 14.3 and 14.5
  x64 debug over `libs/codecs/test//over libs/codecs/test//allocation libs/codecs/test//noexcept libs/codecs/test//secret_operation libs/codecs/test//typed_decode`.
  Expected: pass, every test with its `_no_exceptions` twin.
- [ ] **Step 5: Commit, lint.** `codecs: over decodes a value in place under the inner value codec's decode bound, refusing a longer intermediate before it is made`. Lint step.

**Lanes:** the five local lanes, the doc, MSVC 14.3 and 14.5 x64 debug.

---

### Task 3: The constant-time path and the fuzz target

Model tier: standard. Size: M.

**Files:**
- Modify: `libs/codecs/test/constant_time/paths.hpp`, `libs/codecs/test/support/bounded_records.hpp`
- Create: `libs/codecs/test/fuzz/over_value_fuzz.cpp`, `libs/codecs/test/fuzz/corpus/over_value/*`
- Modify: `libs/codecs/test/fuzz/Jamfile`

**Interfaces:**

```cpp
// bounded_records.hpp gains, for the constant-time lane:
//   secret_blob: secret = true, max_encoded_size = 16, max_decode_input_size = 16; decode accepts
//   any length up to 16 (a public check of the length alone) and copies the bytes into its
//   secure::secret<16> and a public size; no branch and no index on a byte.
// paths.hpp:
template <class Checker>
int over_value_paths();   // added to format_paths<Checker>()
```

- [ ] **Step 1: The constant-time path.** `over_value_paths`: a 16-byte secret payload armored
  with `formats::armor("TEST SECRET")` into a `std::string`, the payload's characters marked by
  `Checker`; `codecs::decode<secret_blob>(over{formats::armor("TEST SECRET"), test::bounded}, std::string_view{text})`;
  the result's bytes `traced_and_equal` to the payload; the same with CRLF lines; a 17-byte
  payload `input_too_long` (its verdict on the length, public); the direct secret decode
  `codecs::decode<secret_blob>(test::bounded, bytes)` of 16 marked bytes (traced) and of 17
  (`input_too_long`, the length public). Run natively under the replay
  (`B2 toolset=clang libs/codecs/test/constant_time`) first: it passes without the checker.
- [ ] **Step 2: The fuzz target.** `over_value_fuzz.cpp` (D7): the input's first byte, even or
  odd, chooses `over{formats::hex, test::bounded}` or `over{formats::armor("RECORD"),
  test::bounded}`; the rest is the text as a `std::string_view`. Per input: the reference, outside
  the counted region, is `codecs::decode(outer, text)` into a `std::vector`, then
  `input_too_long` past 16 bytes, else a model of `short_record`'s codec written in the target
  (the two forms, `invalid_length`, `invalid_prefix`); the direct
  `codecs::decode<short_record>(test::bounded, bytes)` of the reference's bytes equals it too;
  inside the region (`fuzz_allocations()` before and after equal) the chain's
  `codecs::decode<short_record>` and `codecs::decode<sealed_record>`; both equal the reference,
  value or error (the error's value and category); a decoded record encodes through the chain to
  a text that decodes to the same record. The corpus: empty, the 12-byte and 16-byte forms in
  each outer link, 17 bytes, 35 hex digits ending in `g`, an armor with CRLF lines, an armor
  with a 17-byte payload whose last symbol is bad; the Jamfile line `codecs-fuzz over_value ;`
  with its comment, as `over`'s.
- [ ] **Step 3: Run.** The five local lanes over `libs/codecs/test/fuzz` (the replay) and
  `libs/codecs/test/constant_time`; `$W/heavy.sh one-verb $W/one-verb/ct-run/linux.sh codecs constant-time`
  (memcheck and MemorySanitizer report nothing on the new path, the planted leak still fails);
  `$W/heavy.sh one-verb $W/one-verb/ct-run/linux.sh codecs fuzz` (every target, 60 seconds,
  no finding); MSVC 14.3 and 14.5 x64 debug over `libs/codecs/test/fuzz//over_value_replay`.
  Expected: pass.
- [ ] **Step 4: Commit, lint.** `codecs: the constant-time path and the fuzz target of a value decoded through over under its decode bound`. Lint step.

**Lanes:** the five local lanes over the replay and the constant-time programs, codecs'
constant-time lane (no dudect case is added, design R10; the lane's dudect runs as it does), the
fuzz lane, MSVC 14.3 and 14.5 x64 debug over the replay.

---

### Task 4: A value type's formats, declared to codecs, and one refusal

Model tier: most capable (every operation's refusal, the concepts, overload resolution). Size: L.

**Files:**
- Modify: `libs/codecs/include/webcpp/codecs/detail/core/contract.hpp`, `operations.hpp`,
  `sizes.hpp`
- Create: `libs/codecs/test/support/declared_values.hpp`, `libs/codecs/test/value_formats_test.cpp`,
  the message tests `libs/codecs/test/messages/{declared_unlisted,declared_unlisted_buffer,declared_unlisted_token,declared_unlisted_size,declared_reason_decode,declared_reason_composition,declared_without_value_codec,declared_composition_inner,declared_check_conversion,typed_decode_text_from_bytes}/`
  (each `Jamfile` and `.cpp`, as `refused_pair`'s) and the run test
  `libs/codecs/test/declared_reason_encode_builds_test.cpp`
- Modify: `libs/codecs/test/Jamfile` (`value_formats`), `libs/codecs/test/messages/Jamfile`,
  `libs/codecs/test/messages/refused_input/refused_input.cpp` (R25's text)

**Interfaces:**

```cpp
// contract.hpp
namespace webcpp::codecs {
template <class... Formats>
struct format_list {};

enum class direction : unsigned char { encode, decode };

// Declared, not defined (its Doc Comment states the members of design D9).
template <class Value>
struct value_formats;

// Does nothing when the pair converts in Direction (design D9); else the refusal of D10.
template <direction Direction, class Value, class Format>
constexpr void check_conversion() noexcept;
}  // namespace webcpp::codecs

namespace webcpp::codecs::detail {
// Whether value_formats<std::remove_cvref_t<Value>> is complete (declared).
template <class Value>
inline constexpr bool declared_v = /* requires { sizeof(value_formats<V>); } */;
// False for every pair: the requirement of D10's second refusal, which prints List.
template <class Format, class Value, class List>
inline constexpr bool format_listed = false;
// D9's three conditions, the composition through its inner link; true for an undeclared Value
// whose value codec converts (the genesis' rule).
template <direction Direction, class Format, class Value>
consteval bool pair_converts() noexcept;
// D10: the declaration's refuse, else the list, else "lists the format, and no value_codec",
// else the genesis' refuse<Value, Format>(); for a composition, its inner link's refusal.
template <direction Direction, class Value, class Format>
constexpr void refuse_conversion() noexcept;
}  // namespace webcpp::codecs::detail

// encodable<V, F>: ... || (detail::value_encodable<V, F> && detail::pair_converts<direction::encode, F, V>())
// decodable<V, F>: ... || (detail::value_decodable<V, F> && detail::pair_converts<direction::decode, F, V>())
// operations.hpp, sizes.hpp: every place that calls detail::refuse<Value or Input, F>() for a value
// pair calls detail::refuse_conversion<...>() instead; the buffer forms of encode admit a declared
// value type whose pair does not convert and refuse it in their body; every refused form's
// exception specification is true and its return type well-formed (the build's only error).
// The typed decode's wrong input kind (a byte input to a value codec of text, a text to one of
// bytes) asserts R25's sentences instead of refuse<Input, F>().
```

`test/support/declared_values.hpp`, namespace `webcpp::codecs::test`: the formats `toy_raw_t`,
`toy_spki_t`, `toy_der_t` (bytes) and their objects; `toy_point` (8 bytes) with value codecs for
all three formats in both directions, `toy_der` encode-only; `toy_signature` with `toy_raw`
alone; one declaration by a partial specialization constrained by the concept
`toy_value<T>` (true for both types), whose `formats` is `format_list<toy_raw_t, toy_spki_t>` for
`toy_point` and `format_list<toy_raw_t>` for `toy_signature`, whose `has_reason` is true for
(`toy_raw_t`, `toy_point`, `direction::decode`) only when a test macro asks it
(`WEBCPP_CODECS_TEST_DECODE_REASON`), and for every `over<formats::armor_t, toy_spki_t, A>`, with
`refuse` asserting "webcpp::codecs::test: a point decodes from its spki form" and
"webcpp::codecs::test: a point's armor is the toy's own"; and `toy_label` (`value` `"TOY KEY"`).

- [ ] **Step 1: Write the failing tests.**
  - `value_formats_test.cpp`: `static_assert`s that `encodable` and `decodable` are true for
    (`toy_point`, `toy_raw_t`), (`toy_point`, `toy_spki_t`), (`toy_signature`, `toy_raw_t`),
    `over<formats::base64_t, toy_spki_t>` and `over<formats::hex_t, toy_raw_t>` of `toy_point`,
    and false for (`toy_point`, `toy_der_t`) (a value codec exists, the list lacks it),
    (`toy_signature`, `toy_spki_t`), `over<formats::hex_t, toy_der_t>` and
    `over<formats::armor_t, toy_spki_t>` of `toy_point`; that the `be16` number (undeclared) keeps
    its concepts; run time: `codecs::encode(over{formats::base64, toy_spki}, point)` gives the
    base64 of the SPKI bytes, and decodes back; `codecs::check_conversion<direction::encode,
    toy_point, toy_raw_t>()` builds and does nothing; the same bytes as before the declaration
    for every listed pair (the declaration changes no conversion).
  - The message tests, each `alone` (Review Focus 8), each a `compile-diagnostic` on native,
    wasip2 and wasip3 and its `compile-fail` twin on native and Emscripten:
    - `declared_unlisted`: `codecs::encode(toy_der, point)`;
      `// expected-error@webcpp/codecs/detail/core/contract.hpp:* {{static assertion failed due to requirement 'webcpp::codecs::detail::format_listed<webcpp::codecs::test::toy_der_t, webcpp::codecs::test::toy_point, webcpp::codecs::format_list<webcpp::codecs::test::toy_raw_t, webcpp::codecs::test::toy_spki_t>>': webcpp::codecs: this type has no such format; the formats it has are the format_list named in this assertion}}`
      (the requirement's spelling as clang prints it, read from the first failing run);
    - `declared_unlisted_buffer`: the same pair into a `std::span<std::uint8_t>`, the same error
      (never "no matching function");
    - `declared_unlisted_token`: into `codecs::tokens::fixed<16>`, the same error;
    - `declared_unlisted_size`: `codecs::encoded_size(toy_der, point)`, the same error;
    - `declared_reason_decode`: with `WEBCPP_CODECS_TEST_DECODE_REASON`,
      `codecs::decode<toy_point>(toy_raw, bytes)`;
      `// expected-error@*:* {{webcpp::codecs::test: a point decodes from its spki form}}`
      reported in `declared_values.hpp`; the same file's encode of the pair builds (a second
      source, `declared_reason_encode_builds_test.cpp`, a `run` test);
    - `declared_reason_composition`: `codecs::encode(over{formats::armor("CERTIFICATE"), toy_spki}, point)`,
      the reason's sentence alone;
    - `declared_without_value_codec`: a declaration of the file's own that lists `toy_der_t` for
      `toy_signature`, which has no value codec of it, decoded: "webcpp::codecs: this type lists
      the format, and no value_codec of the pair decodes it";
    - `declared_composition_inner`: `codecs::encode(over{formats::hex, toy_der}, point)`, the list's
      error of (`toy_der_t`, `toy_point`);
    - `declared_check_conversion`: `codecs::check_conversion<direction::decode, toy_point, toy_der_t>()`,
      the list's error;
    - `typed_decode_text_from_bytes`: a value codec of text of the file's own given a
      `std::span<std::uint8_t const>`: "webcpp::codecs: this value codec decodes from text: a
      std::string_view, or a contiguous sized range of char"; and `refused_input`'s expected text
      becomes "webcpp::codecs: this value codec decodes from bytes: a std::span<std::uint8_t
      const>, or a byte input".
  - The existing message tests of undeclared pairs (`refused_pair`, `refused_decode`,
    `refused_encode`, `refused_encode_only`, `refused_token`, `forgotten_header`) are unchanged
    (Review Focus 10).
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/codecs/test//value_formats libs/codecs/test/messages`:
  `value_formats` is not declared; the message tests see the genesis' message or "no matching
  function".
- [ ] **Step 3: Implement** the interfaces above and the Doc Comments of `value_formats`,
  `format_list`, `direction`, `check_conversion`, the concepts and every verb whose refusal
  changed.
- [ ] **Step 4: Run.** The five local lanes over `libs/codecs/test`; the doc; MSVC 14.3 and 14.5
  x64 debug over `libs/codecs/test//value_formats libs/codecs/test//contract libs/codecs/test//typed_decode libs/codecs/test//noexcept libs/codecs/test//over`
  and the `compile-fail` twins of the new message tests. Expected: pass.
- [ ] **Step 5: Commit, lint.** `codecs: a library declares a value type's formats and its pairs' reasons, and every value operation refuses a pair through the declaration, one error`. Lint step.

**Lanes:** the five local lanes, the doc, MSVC 14.3 and 14.5 x64 debug.

---

### Task 5: The armor's label in its type

Model tier: standard. Size: M.

**Files:**
- Modify: `libs/codecs/include/webcpp/codecs/armor.hpp` (and its detail implementation where
  `armor_t`'s codec lives)
- Modify: `libs/codecs/test/armor_test.cpp`, `armor_stream_test.cpp`, `armor_openssl_test.cpp`,
  `libs/codecs/test/noexcept_test.cpp`, `libs/codecs/test/default_result_test.cpp`
- Create: `libs/codecs/test/messages/armor_label_invalid/{Jamfile,armor_label_invalid.cpp}`

**Interfaces:**

```cpp
namespace webcpp::codecs::formats {
// RFC 7468's armor with the label Label::value, fixed by the type (design D11).
template <class Label>
struct basic_armor {
    static constexpr std::string_view name = "armor";
};
}  // namespace webcpp::codecs::formats
// codec<formats::basic_armor<Label>>: armor_t's codec with the label Label::value;
// static_assert(detail::armor_label_is_valid(Label::value),
//               "webcpp::codecs: an armor's label is 1 to 64 characters of RFC 7468's grammar");
// no configuration_fault, no encode_fault; max_encoded_size(n) exact for Label::value's length;
// max_decoded_size(n) as armor_t's; the stream transformer as armor_t's.
```

- [ ] **Step 1: Write the failing tests.** In `armor_test.cpp`, with labels of the file's own
  (`public_key_label`, `private_key_label`, `certificate_label`): every vector `armor_t`'s tests
  run with `armor(label)` gives the same text, the same bytes and the same error through
  `basic_armor<L>` of the same label; RFC 7468's certificate example decoded with
  `basic_armor<public_key_label>` is `invalid_prefix`; `codecs::decode<formats::armor_parts>`
  gives the label; `noexcept` and no heap as `armor_t`'s for a static text; the capacity
  (Review Focus 11): `decltype(codecs::encode(codecs::over{formats::basic_armor<private_key_label>{}, test::bounded_138}, value))`
  is `result<text<241>>` and over `formats::armor("PRIVATE KEY")` `result<text<347>>`
  (`bounded_138` a value codec of the tests' own with `max_encoded_size = 138`), and the exact
  bound of 0, 1, 48, 49 and 138 bytes equals the encoded size. `armor_openssl_test.cpp`:
  OpenSSL's `PEM_write_bio` texts through `basic_armor`. `armor_stream_test.cpp`: every chunking
  of the encoder and decoder of `basic_armor<public_key_label>` equals its one-shot form. The
  message test `armor_label_invalid`: `basic_armor<bad_label>` with `value` `"public  key!"`
  (two spaces, as built: `"public key!"` is a valid RFC 7468 label), used by an encode,
  `// expected-error@webcpp/codecs/armor.hpp:* {{webcpp::codecs: an armor's label is 1 to 64 characters of RFC 7468's grammar}}`.
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/codecs/test//armor`: `basic_armor`
  is not declared.
- [ ] **Step 3: Implement** `basic_armor` sharing `armor_t`'s codec (builder's call: a label
  policy in `detail` or a common base), with its Doc Comment (D11's text); `armor_t`'s pinned
  outputs, sizes and errors unchanged.
- [ ] **Step 4: Run.** The five local lanes over `libs/codecs/test`; the doc; MSVC 14.3 and 14.5
  x64 debug over `libs/codecs/test//armor libs/codecs/test//armor_stream libs/codecs/test//noexcept libs/codecs/test//default_result`;
  `$W/heavy.sh one-verb $W/one-verb/ct-run/linux.sh codecs constant-time` (the armor's paths run
  `basic_armor` too: add `basic_armor<test_secret_label>` beside `armor("TEST SECRET")` in
  `test/constant_time/paths.hpp`'s armor paths). Expected: pass.
- [ ] **Step 5: Commit, lint.** `codecs: basic_armor, the armor whose label is in its type, exactly as long as its longest text`. Lint step.

**Lanes:** the five local lanes, the doc, MSVC 14.3 and 14.5 x64 debug, codecs' constant-time
lane.

---

### Task 6: The page

Model tier: standard. Size: M.

**Files:**
- Modify: `libs/codecs/doc/composition.adoc`, `libs/codecs/doc/writing_a_format.adoc`,
  `libs/codecs/doc/formats.adoc`, `libs/codecs/doc/allocators.adoc`,
  `libs/codecs/doc/changelog.adoc`, `libs/codecs/example/Jamfile`, `libs/codecs/example/pem.cpp`,
  `libs/codecs/example/pem.expected`
- Create: `libs/codecs/example/over_value.cpp`, `libs/codecs/example/over_value.expected`,
  `libs/codecs/example/value_formats.cpp`, `libs/codecs/example/value_formats.expected`

- [ ] **Step 1: The examples.** `over_value.cpp`: a value of its own (a 12-byte record, as the
  tests' `short_record` but the example's), its `value_codec` with `max_encoded_size = 12` and
  `max_decode_input_size = 16`, encoded through `over{formats::armor("RECORD"), format}`, printed,
  decoded from a `std::string` (the tagged region `example`), the 16-byte form decoded, a 17-byte
  payload refused (`input_too_long`), and the line `decoded with no heap: yes` from
  `noexcept(codecs::decode<record>(chain, std::string_view{}))`. `value_formats.cpp`: a point of
  its own with two formats and a reason, declared by `value_formats` (the tagged region
  `declaration`), encoded and decoded through both, and the lines `point in raw: encodable` and
  `point in der: refused` from `codecs::encodable`. `pem.cpp` gains the region `fixed_label`: the
  same DER through `basic_armor<public_key_label>`, the same text printed. Their `.expected` and
  `example/Jamfile` lines.
- [ ] **Step 2: The chapters.** composition's "Where the intermediate lives": a third case, the
  decode of a value whose value codec states `max_decode_input_size`, in place under it up to
  4096 bytes, the smaller of it and a static text's bound, refused past it; the region of
  `over_value.cpp`; its "Errors": the order of D3; its "Pitfalls": a chain of chains is in place
  only at the level whose inner link is a bounded value codec. writing_a_format's value codec
  section: the member, what it promises (decode refuses every longer input), never below
  `max_encoded_size` (the build stops), that it is the value codec's acceptance contract (the
  core refuses every longer input with `input_too_long` on every path, so a format author pins
  with a test that the largest valid input decodes), and that it sizes `over`'s intermediate.
  writing_a_format's new section "Declaring a value type's formats" (design D9 and D10): codecs'
  verbs are every library's, a library adds none; the declaration and its members; a family by
  a constrained partial specialization; the order of the refusal and its one error; a
  composition through its inner link and refused by a reason; `check_conversion` for a library's
  own entry point; the region of `value_formats.cpp`. formats' armor section: `basic_armor`, when
  a label follows from what the bytes are (a key's PEM), its exact capacity against `armor_t`'s
  every-label bound, the region `fixed_label`. composition's errors section: `input_too_long`
  for an input past a value codec's bound, whatever the path. allocators: `over`'s allocator is
  no longer used for a decode under a decode bound of at most 4096. Each sentence says what the
  headers' Doc Comments say (codecs' AGENTS.md).
- [ ] **Step 3: The changelog's lines** under "Unreleased":
  `* Added value_formats: a library declares its value types' formats and reasons, and codecs' verbs refuse a pair with the type's list or the library's sentence.`,
  `* Added basic_armor: the armor whose label is in its type.`,
  `* Added max_decode_input_size to value codecs: a longer input is input_too_long on every path.`,
  `* Changed over: a value decodes in place under its value codec's max_decode_input_size, with no heap.`,
  `* Changed the typed decode's message for an input its value codec does not read.`
  (As built: codecs is unreleased, so the two "Changed" lines were dropped and the three "Added"
  lines folded into the existing `codecs.hpp` and `armor.hpp` lines, under the ten-line cap.)
- [ ] **Step 4: Run.** The five local lanes over `libs/codecs/example`; the doc; MSVC 14.3 and
  14.5 x64 debug over `libs/codecs/example//over_value libs/codecs/example//value_formats libs/codecs/example//pem`.
  Expected: pass, the doc build clean.
- [ ] **Step 5: Commit, lint.** `codecs: the page says how a library declares its value types' formats, the armor with its label in its type, and where a value's intermediate lives under its decode bound`. Lint step.

**Lanes:** the five local lanes over the examples, the doc, MSVC 14.3 and 14.5 x64 debug.

---

### Tasks C1 to C4: crypto's one verb

In crypto's plan, `libraries/crypto/openspec/changes/one-verb/reference/plan.md`. Run after
Task 6, in `$S/libs/crypto` on branch `crypto/one-verb`, over Tasks 1 to 6's codecs at its branch
head.

---

### Task 7: The superproject

Model tier: standard. Size: S.

- [ ] **Step 1:** `libs/codecs` and `libs/crypto` gitlinks at their branch heads (moved to the
  merged `main`s in the delivery); commits `libs/codecs: the gitlink at one-verb (<sha>)`,
  `libs/crypto: the gitlink at one-verb (<sha>)`.
- [ ] **Step 2:** The superproject's own files: `grep -rnE 'crypto::(encode|decode)\b'` over the
  superproject's own files (`tools/`, `doc/`, the root's pages, every other library's submodule
  checked out): nothing is expected (webcpp::trystero on `main` calls neither); a hit is migrated
  here, in the superproject or in a pull request of that library, recorded in `STATUS.md`.
  `python3 tools/test/crypto_jamfiles_test.py`, `crypto_jamfiles_format_test.py`, `doc_test.py`
  and `python3 tools/ci/matrix_test.py` pass; a fixture that names crypto's removed message tests
  or codecs' new ones and examples is updated in this task.
- [ ] **Step 3:** Commit, lint (the files touched, if any).

**Lanes:** the tools' tests above.

---

### Task 8: The delivery (a checklist the controller runs)

Model tier: the controller; the final review by the most capable model.

- [ ] Every repository: `git fetch origin`; if `origin/main` moved (codecs, crypto, superproject,
  proposals), merge it into the branch (never rebase), re-run the lanes it touches, commit.
- [ ] Commit everything; `$W/one-verb/refresh-tree.sh`.
- [ ] Lanes, each from scratch, one build directory each, through heavy.sh, over
  `libs/codecs/test libs/codecs/example libs/codecs/test/fuzz libs/crypto/test libs/crypto/example libs/crypto/test/fuzz`:

```bash
B2="env -u CPATH -u CPLUS_INCLUDE_PATH -u C_INCLUDE_PATH b2 --user-config=.local/user-config.jam"
H="$W/heavy.sh one-verb"; T="libs/codecs/test libs/codecs/example libs/codecs/test/fuzz libs/crypto/test libs/crypto/example libs/crypto/test/fuzz"
$H $B2 -a --dump-tests --build-dir=bin/lane-clang --out-xml=clang.one-verb.xml toolset=clang $T
$H $B2 -a --dump-tests --build-dir=bin/lane-gcc-15 --out-xml=gcc-15.one-verb.xml toolset=gcc-15 $T
$H $B2 -a --dump-tests --build-dir=bin/lane-wasip2 --out-xml=wasip2.one-verb.xml toolset=clang-wasip2 testing.launcher=tools/boost/asio-wasip2/run.sh $T
$H $B2 -a --dump-tests --build-dir=bin/lane-wasip3 --out-xml=wasip3.one-verb.xml toolset=clang-wasip3 testing.launcher=tools/boost/asio-wasip3/run.sh $T
$H $B2 -a --dump-tests --build-dir=bin/lane-emscripten --out-xml=emscripten.one-verb.xml toolset=emscripten $T
$H $B2 doc
```
  (wasip2 and wasip3 with `WEBCPP_WASIP2_TEST_TIMEOUT=1800 WEBCPP_WASIP3_TEST_TIMEOUT=1800`);
  every test with its `_no_exceptions` twin.
- [ ] The own lanes: `$H $W/one-verb/ct-run/linux.sh codecs constant-time`,
  `$H $W/one-verb/ct-run/linux.sh codecs fuzz`, `$H $W/one-verb/ct-run/linux.sh crypto constant-time`,
  `$H $W/one-verb/ct-run/linux.sh crypto fuzz`; natively on this Mac the dudect programs of
  codecs and crypto (release).
- [ ] MSVC on the VM, the essential set: `run-lane.sh 14.3` and `14.5`, x64 debug, over
  `libs/codecs/test libs/codecs/example libs/crypto/test libs/crypto/example`; `14.5 --arch arm64`
  debug over crypto's timing set (`libs/crypto/test//timing libs/crypto/test//timing_sodium libs/crypto/test//timing_coverage_sodium libs/crypto/test//timing_coverage_bearssl libs/crypto/test//timing_coverage_secp256k1 libs/crypto/test//timing_coverage_openssl`,
  as built after `formats`; `constant_time//dudect` does not exist, F13). Each `summarize.sh`: `new failures:` empty.
- [ ] Docs and tools: crypto's `generate.py --check` and `generate_test.py`;
  `python3 tools/test/crypto_jamfiles_test.py`, `crypto_jamfiles_format_test.py`, `doc_test.py`;
  `python3 tools/ci/matrix_test.py`.
- [ ] The report: `python3 tools/report/report.py` over the XML files, every cell green.
- [ ] Lints: macOS full `$H tools/lint/lint.sh --clang-format .local/wasi-sdk/bin/clang-format --clang-tidy .local/wasi-sdk/bin/clang-tidy`;
  Linux full `$H $W/linux-lint/run.sh --full $W/one-verb/lane-tree`. Clean.
- [ ] The final whole-branch review (most capable model) over codecs, crypto and the
  superproject; fixes in their own commits; the lanes a fix touches re-run (scoped), then the
  final head's lanes above again if a fix touched a header.
- [ ] The proposals: this change's and crypto's `one-verb` `tasks.md` ticked, `.openspec.yaml`
  status `implementing` with `implementation:` the repositories, design and spec true to the
  build, `reference/STATUS.md` dated; `python3 tools/proposals.py readme` and `check` (0
  problems), `python3 tools/proposals_test.py`; OpenSpec 1.10.0's
  `openspec validate --all --strict --no-interactive` in `libraries/codecs` and
  `libraries/crypto`.
- [ ] Pull requests, in merge order: codecs (`codecs/one-verb`), crypto (`crypto/one-verb`), the
  superproject (both gitlinks at the merged `main`s, in one pull request, design R13), then the
  proposals; each merged with a merge commit by the stream under the owner's autopilot
  instruction; no CI gates them; one CI at the end on the superproject's `main`, every job green,
  and its failures fixed in follow-up commits as the autopilot rule says.
- [ ] HANDBACK: `$W/one-verb/HANDBACK.md` with the merged SHAs, the lanes' results, the findings
  of the final review and their fixes, owner decisions 29 to 31 as built, and the notes for the
  streams that follow:
  - `hpke`: write `codecs::encode` and `codecs::decode` with crypto's formats; `crypto::encode`
    and `crypto::decode` no longer exist; a PEM decode allocates nothing through codecs' verb; a
    new value type of crypto's joins crypto's declaration (its curve's `formats_of` and reasons),
    nothing else.
  - webcpp::trystero (out of scope here; it migrates when its 0.27 port merges): its phase 3
    builds and reads typed keys with `codecs::encode(crypto::formats::..., key)` and
    `codecs::decode<T>(crypto::formats::..., input)` or the members, never `crypto::encode` or
    `crypto::decode`; a test that pinned a PEM result's capacity reads `text<N>` with the exact
    size (P-256's `pem(spki)` 178, `pem(pkcs8)` 241); its port's plan and code rename the verbs
    when that stream resumes.

## Self-review (the planner's)

- Spec coverage: the value codec's member, its order check and the core's refusal on every
  direct path, public and secret, every caller's buffer (Task 1); `over`'s in-place decode,
  the refusal and its order, `noexcept`, the wipe, the cap and the fallback, `over`'s own value
  codec without a decode bound (Task 2); the constant-time path and the fuzz target (Task 3); the
  declaration, its refusal in every value operation, its one error, the concepts, the
  composition, `check_conversion`, R25's sentences (Task 4); `basic_armor` (Task 5); the page
  (Task 6); crypto's one verb (Tasks C1 to C4). No requirement without a task.
- Names checked against codecs' `main` at `80d90d0`: `over_value_decode`,
  `over_value_decode_is_noexcept`, `decoded_bound`, `past_bound`, `in_place_intermediate`,
  `heap_intermediate`, `over_intermediate`, `next_bytes`, `next_text`, `value_decode`,
  `check_secret_value_overloads`, `view_bound_v`, `has_encoded_bound` (operations.hpp),
  `in_place_scratch_limit` (tokens.hpp), `size_maximum`, `error::input_too_long`,
  `fuzz_allocations`, `format_paths`, `traced_and_equal`, `test/support/arena.hpp`,
  `counting.hpp`, `be16.hpp`, `detail::refuse`, `detail::converts`, `value_encodable`,
  `value_decodable`, `armor_t`, `armor_label_is_valid`, the message tests `refused_pair`,
  `refused_input`, `forgotten_header` and their Jamfiles' layout; against crypto's merged
  `formats`: `detail::decode_pem`, `detail::refuse_pair`, `detail::pair_accepted`,
  `detail::refusal_reason_v`, `detail::decode_refusal_reason_v`, `detail::pem_armor_of`,
  `detail::fixes_pem_label_v`, `max_decode_input_size<Format, T>`,
  `test/support/formats_toy.hpp`, `formats_pem_test.cpp` (the preflight re-reads them).
- The encode side, the bytes decode of `over`, `codec<F>`'s pairs and `armor_t` are untouched
  (R12, R26, Global Constraints' scope).
