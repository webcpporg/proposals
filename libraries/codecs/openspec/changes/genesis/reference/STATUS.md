# webcpp::codecs: where the implementation stands

2026-11-30: implemented, verified locally, merging. Every task of `plan.md` (1 to 24) is done on
the branch `codecs/genesis` of each repository, the final review is closed, and every local lane
is green on the final heads; the pull requests (webcpporg/codecs, the superproject and this
repository) and the one CI at the end follow. `tasks.md` ticks every item built.

## The heads

| Repository | Branch | Head | Base |
| --- | --- | --- | --- |
| webcpporg/codecs (`libs/codecs`) | `codecs/genesis` | `9e1baee` | `9da1249`, its first commit, the repository's files |
| webcpporg/webcpp | `codecs/genesis` | `c703e6e` (the gitlink at `9e1baee`) | `601de5c` (`origin/main` after secure's merge), `origin/main` `b6316ce` merged in at `b592ae4` |
| webcpporg/proposals | `codecs/genesis` | this commit | `0180a43` |
| webcpporg/secure | (read only) | `951401a`, its merged `main` | |
| webcpporg/config | (read only) | `9fb4210`, the superproject's gitlink | |

## The verification on the final heads

Run on 2026-11-30 over codecs `9e1baee` and the superproject `c703e6e`, each lane from scratch
(`b2 -a`, a build directory of its own). Two defects the first pass found were fixed, each in a
commit of its own, and every lane they could touch was run again: `4848c23` (the doc build:
`encode_fault`'s brief held two sentences) and `9e1baee` (MSVC C4458 in `example/own_format.cpp`,
a parameter hiding a member).

| Lane or check | Result |
| --- | --- |
| clang (native), `libs/codecs/test` and `libs/codecs/example` | 191 passed, 0 failed |
| gcc 15 (native) | 191 passed, 0 failed |
| wasip2 | 185 passed, 0 failed |
| wasip3 | 185 passed, 0 failed |
| Emscripten | 185 passed, 0 failed |
| `tools/report/report.py` over the 5 lanes | every test and example built in 5 lanes passed |
| Linux constant-time lane | 8 passed (ctgrind, ctgrind_space, ctgrind_planted_hex, msan, msan_planted_hex, dudect_formats, dudect_planted, dudect_harness), the judge exit 0 (run on `bb8d0f6`; no later change touches it) |
| Linux fuzz lane | every target passed, exit 0 (run on `bb8d0f6`) |
| dudect on the Mac (arm64, DIT) | dudect_formats, dudect_planted, dudect_harness passed, no case at the threshold |
| MSVC 14.3 x64 debug | 164 passed, 0 new failures, 0 known failures (first pass: 1 new, `own_format` C4458, fixed) |
| MSVC 14.5 x64 debug | 164 passed, 0 new failures, 0 known failures (first pass: the same, fixed) |
| MSVC 14.5 arm64 debug, `//timing //secret_operation //secret_stream` | 3 passed, 0 new failures; dudect not run on MSVC (it builds at release, and the owner's rule is no MSVC release) |
| `b2 libs/codecs/doc doc` | exit 0 |
| `tools/test/{codecs_jamfiles,codecs_dudect_judge,third_party,doc,crypto_jamfiles_format}_test.py`, `tools/ci/matrix_test.py` | ok |
| macOS full lint (clang-format, clang-tidy, the text rules) | clean |
| Linux full lint (the CI's, in Docker) | "CLEAN: the CI lint would pass" on `c703e6e` |

The lanes' consoles, the XML reports and the MSVC summaries are kept outside the repositories by
the controller; the numbers above are theirs.

## What stays open

- **The names `max_encoded_size`, `max_decoded_size` and `max_output_size`** keep the approved D3
  names (the standard library's "max" idiom) against the naming rule's spelled-out names; an open
  item for the owner, since a rename later breaks the API.
- **One group-stream template for base32, base64 and the armor** is a follow-up for the
  coordinator, not this genesis: the three are reviewed and tested, and a refactor now would risk
  their constant-time evidence (about 1100 lines of the same shape stay).
- The follow-up changes of trystero, document, hash and crypto (`plan.md`, "Follow-ups").

## Rulings during implementation

Every ruling made while the plan was built, one line each, with what it costs if it is wrong.
CODING-GUIDELINES chapter 17 (codecs' entry) cites this section. `design.md` and
`specs/codecs/spec.md` carry each ruling that changes a requirement or a decision, marked "changed
2026-11-30, as built".

### The pre-flight's findings (2026-11-26, before Task 1)

The controller adopted every proposed ruling as written (they follow the spec over the plan's
text, or a fact of the real files); later rulings amended or withdrew some, as each line says.

- **F1, adopted:** the first refusal message (`refused_pair`) moves to Task 3, written with the typed decode. Cost if wrong: Task 2 could not finish, or a stub typed decode early.
- **F2, adopted:** entry points that refuse are constrained at most on `format<F>` and refuse in their bodies; refusals are tested by message cases only; `drain` messages pass a named object. Cost if wrong: the spec's refusal messages never shown for `encode` and `drain`.
- **F3, adopted:** the `duration` message cases match libstdc++'s and libc++'s spelling (`expected-error-re`). Cost if wrong: two messages fail on the Linux CI lane only.
- **F4, adopted, amended by the Task 13 ruling below:** the include boundaries are written over files that exist, every other library's prefix listed, grown in Tasks 13 and 20. Cost if wrong: a red lint, or a boundary that checks nothing.
- **F5, adopted:** the fuzz drives take `<webcpp-drive-timeout>240`. Cost if wrong: every fuzz target fails on its first run.
- **F6, adopted:** the fuzz build adds `-fno-sanitize-recover=all`. Cost if wrong: a green lane over undefined behaviour.
- **F7, adopted:** `target.hpp` declares the allocation counter, which the replay's main and a libFuzzer hooks source define. Cost if wrong: a link error on every lane.
- **F8, adopted, written back (D15, the Tests requirement):** the fuzz round trip is the bytes' always, the text's only for canonical formats; percent, armor and `over` normalised. Cost if wrong: targets crash on their first non-canonical input.
- **F9, adopted:** `codecs-fuzz ( name : requirements * )`, so that percent's target links Boost.URL. Cost if wrong: percent's target does not link.
- **F10, adopted:** the dudect program is `dudect_formats`, which the judge reads. Cost if wrong: the CI judges none of codecs' formats.
- **F11, adopted, extended by the Task 7 ruling below:** R7's secret dispatch is written and tested in Task 6 and carried by Tasks 7, 11 and 12. Cost if wrong: base58's secret path reachable from the one-shot form alone.
- **F12, amended by owner decisions 25 and 26:** a decode refuses a payload past the bound with `input_too_long`, per instance of `basic_base58`, its scratch sized for both bounds. Cost if wrong: a scratch overflow, or a result past the bound.
- **F13, adopted (its case named `base58_with_checksum_unseen` after owner decision 26):** the absence of a format outside codecs is checked by a message case. Cost if wrong: a test that does not compile.
- **F14, amended by owner decision 27, kept by the owner's naming ruling:** the call operators' parameters are `chosen_*` (bech32's `chosen_part`, the armor's `chosen_label`), since C4458 fails the library's own MSVC build. Cost if wrong: MSVC fails to compile three headers.
- **F15, withdrawn by the owner (2026-11-26):** no `user_globals` test, since no two-word rule applies. Cost if wrong: a program's global could collide with a header's local on MSVC; the owner accepts it.
- **F16, adopted:** Task 3 adds a value codec's buffer forms. Cost if wrong: a spec requirement unbuilt.
- **F17, adopted, written back (D11, D22, the buffer forms and over requirements):** the buffer forms over a heap `over` allocate and are not `noexcept`. Cost if wrong: a sentence of the spec.
- **F18, adopted, stands under owner decision 25:** no hook for a token's `get_allocator`. Cost if wrong: dead code, or a second allocator source for `over`.
- **F19, adopted:** each message case has a compile-fail twin built off clang; the jamfiles test drops secure's message-fixture check. Cost if wrong: refusals never built on gcc, MSVC and Emscripten.
- **F20, adopted:** MSVC arm64 runs the timing and secret tests at debug, and no dudect. Cost if wrong: an MSVC-arm64-only timing difference unseen.
- **F21, adopted, widened by this write-back:** R8 follows chapter 10 over the spec's "copied", and the delivery writes back R2, R3, R6, R7, R8, R12, F8, F12, F17 and every later ruling that changes the spec. Cost if wrong: the merged spec and the build disagree.
- **F22, adopted:** `LICENSE-BITCOIN.txt` for base58's code derived from Bitcoin Core's; libsodium cited only (no code followed line by line, no notice). Cost if wrong: a notice missing from an installed tree.
- **F23, adopted:** one implementation per format pair, test variants forwarding. Cost if wrong: fixes in one copy miss the other.
- **F24, adopted:** the spec's own hex, base64 and heap-toy scenarios are run, Task 14's stream path secret. Cost if wrong: three spec scenarios unrun as written.
- **F25, superseded by owner decision 27:** bech32's maximum length is a template parameter refused below 8 by a `static_assert` (message case `bech32_maximum_length_too_small`). Cost if wrong: none left.
- **F26, adopted:** `%g` reports `invalid_character`, the lowest value, in both forms. Cost if wrong: the one-shot and stream forms disagree on a corner.
- **F27, adopted:** the files copied from secure are sanctioned (O5) and each names its source. Cost if wrong: review churn.
- **F28, adopted:** the listed file and wording gaps filled as stated. Cost if wrong: small.

### The owner's rulings

- **Owner decision 25 (2026-11-26):** base58 is `basic_base58<MaximumBytes, Alphabet>`, alphabets are types, 100 bytes for `formats::base58`, the scratch in place; answers Q1 and supersedes R6's fixed ceiling. Cost if wrong: a larger instance named by the caller; nothing to undo.
- **Owner decision 26 (2026-11-26):** base58's checksum is its third template parameter, codecs defining no algorithm; Base58Check is hash's follow-up. Cost if wrong: a template parameter.
- **Owner decision 27 (2026-11-26):** bech32 is `basic_bech32<Variant, MaximumLength, Data>`, with the words mode and the word helpers; replaces B18's run-time maximum. Cost if wrong: a template parameter.
- **No two-word naming rule (2026-11-26):** the controller's earlier ruling withdrawn, F15 dropped, the renames already made kept, C4458 still binding. Cost if wrong: a program's global colliding with a header's local on MSVC.
- **`assign_to` leaves its target untouched (2026-11-26):** a scratch first (in place up to 4096 elements, else the target's allocator), assigned only on success, wiped when secret; a foreign token keeps the documented limit. Cost if wrong: a scratch per `assign_to` of a value codec.
- **Scoped verification of fix rounds (2026-11-30):** a fix round runs the affected tests on one lane and the lint, special lanes only when their subject changed; full lanes on a first implementation and on the final head. Cost if wrong: a regression outside the touched tests found at Task 24 instead of its fix round (none was).

### The controller's rulings

- **The pre-flight adopted (Task 1):** F1 to F28 as written. Cost if wrong: localized rework in the named tasks.
- **F18 under Q1 (Task 1):** the token allocator hook would return if the owner chose no ceiling; decision 25 kept the scratch in place, so it did not. Cost if wrong: one small core addition in Task 19.
- **F21's write-back list (Task 1):** R2, R3, R6, R7, R8, R12, F8, F12 and F17 go into the design and the spec at the delivery (this commit). Cost if wrong: the merged spec and the build disagree.
- **The two-word rule (Task 2), withdrawn by the owner the same day:** it bound every header from Task 3; the renames it made stay. Cost if wrong: a rename pass, which the owner's ruling made unnecessary.
- **`text_input` follows D7 (Task 2):** a type `std::string_view` is made from, or a contiguous sized range of `char`. Cost if wrong: one concept widened.
- **Task 2's minors folded into its fix round:** renames, the saturation refusal test, a platform-stable refusal type, the value codec doc example. Cost if wrong: none beyond the round.
- **Task 4's minors folded into its fix round:** a value codec's error after `prepare`, the written count, the token capacity probe, the refusals' advice, Boost.URL's names, missing includes. Cost if wrong: one round.
- **The doc build in every task (Task 5):** the implementer runs `b2 libs/codecs/doc doc` whenever a header changed, since the reference broke silently in Tasks 3 and 4. Cost if wrong: about a minute a task.
- **The heap secret types' forms (Task 5, written back in D22):** a non-explicit default constructor and an explicit allocator constructor (LWG 2193), a member and a free `swap` honouring `propagate_on_container_swap`, no `construct` call for `char` and `std::uint8_t`. Cost if wrong: a constructor or `swap` form changed later.
- **A secret operation into an explicit token that is not secret (Task 6, written back in D10):** it runs guarded and returns the token's own type; only `automatic` and `tokens::secret` give the secret types. Cost if wrong: a refusal added later (small).
- **The sizes and the buffer encode of a secret input are secret (Task 6, written back in D6, D10):** guard and secret arithmetic. Cost if wrong: a guard engaged where it was not needed.
- **The tokens the core makes are wiped (Task 6, written back in D10):** `returning_token`, `fixed<N>` and `append_to`'s tail wipe on abandon and on the cut to the written size. Cost if wrong: the owner asks for refusals or secret twins later (small).
- **`assign_to`'s scratch (Task 6, written back in D8):** a copy into the target (keeping its capacity), in place only up to 4096 elements, the token's allocator above, with no zero fill; R7's mismatched overloads refused. Cost if wrong: a threshold change.
- **R7 extended to value codecs (Task 7, written back in D3, D4):** a value codec's `secret_tag` overloads, called in a secret operation, `over` included. Cost if wrong: an optional overload a value codec must know.
- **`over`'s in-place intermediate stays uncapped (Task 7, written back in D11):** the spec's "a static bound allocates nothing" binds; the stack cost is documented. Cost if wrong: a cap later, a spec change.
- **The bounded views (Task 7, written back in D3):** accepted because a codec of D3's exact signatures keeps working, which a test proves; a codec with a deduced parameter does not, as documented. Cost if wrong: a format author's template codec breaks over static inputs.
- **`secret_operation_t` keeps an explicit default constructor (Task 8):** `std::in_place_t`'s form. Cost if wrong: none.
- **`noexcept` follows owner decision 24 literally (Task 10, written back in D22):** allocating functions not `noexcept`, every other `noexcept`, conditional on a part's code where it runs it. Cost if wrong: none.
- **The heap constructors of `each` and `buffered` are `noexcept` (Task 10, written back in D19, D22):** an allocator's copy may not throw. Cost if wrong: none.
- **The configuration hook (Task 11, written back in D3):** `configuration_fault`, called first in every form and by `over` for both links, reported by a stream from its first call. Cost if wrong: one optional hook.
- **Task 11's minors in its round:** every vector split exhaustively (limit 128), `capacity<0>` refused, empty spans pinned, the chain's links told apart. Cost if wrong: lane time.
- **Task 11's minors into Task 12:** `encoded_size` 0 for a faulted format, `over`'s size probing first, a non-static hook refused. Cost if wrong: none (the size rule was later written as D3's sentinel rule).
- **Include boundary 1 narrowed (Task 13, amends F4):** `detail/formats/` headers may include one another (the armor reuses base64); the core still includes no format. Cost if wrong: none.
- **Task 13's minors:** a hex decoder's delivered bytes before an error are to be discarded; the secret encode of an empty input into a token tested. Cost if wrong: none.
- **`dudect_planted` is an early exit (Task 14, written back in D15):** a leak found on every CPU; memcheck and MemorySanitizer keep the table-indexed planted hex. Cost if wrong: none.
- **The fuzz harness (Task 15, written back in D15):** the split from a seed prefix the fuzzer controls, a checking `std::pmr` resource for `over`'s heap intermediate, valid encodings derived in `check_decoder`, an unopenable corpus refused. Cost if wrong: a corpus format change.
- **The padding's layout is never declassified per group (Task 16, written back in D12, D18, D20):** the one-shot count by masks declassified once, the padded stream holding a group's last places. Cost if wrong: a hold of two bytes in the stream (four places for base32).
- **Task 16's minors:** secret one-shot temporaries wiped, out-of-range padding read as written by a `static_assert`, documentation and labels. Cost if wrong: none.
- **base32's misplaced padding is `invalid_padding` (Task 18, written back in D13):** a valid length with `=` out of place; the plan's text corrected. Cost if wrong: none.
- **`maximum_hold` (Task 18, written back in D20):** a stream codec publishes its longest hold, `decoder(format, capacity<N>)` checks it first in one `static_assert`. Cost if wrong: one optional constant.
- **Random chunkings (Task 18, written back in D15):** every chunking for the first 40 random inputs, random chunkings beyond; every vector exhaustive. Cost if wrong: none.
- **base58's bound faults first (Task 19, written back in D13, B23):** the payload bound is a size fault, outside the lowest-value rule. Cost if wrong: none.
- **A token decode converts twice (Task 19, written back in D8; the plan's "converts once" corrected):** `decoded_size` then `decode`, the core's order. Cost if wrong: twice a quadratic conversion within the 100-byte default bound.
- **Task 19's minors:** the guard nesting pinned to an exact count, base58's fuzz target decoding secret too, `buffered` refusing a saturating `max_output_size(N)`, the README's licence wording. Cost if wrong: none.
- **Scalars are not buffers (Task 20, written back in D10 and the Secrecy requirement):** the wipe rule covers memory the library owns or passes by pointer. Cost if wrong: none.
- **The armor's error order (Task 21, written back in D13, B23 and the armor requirement):** configuration, boundaries (`invalid_prefix`), lines (`invalid_length`), base64's by the lowest value, with the exact mapping. Cost if wrong: spec text only.
- **This section (Task 23):** chapter 17 cites `reference/STATUS.md` rather than files the repository does not track. Cost if wrong: none.
- **The final fix wave (Task 24, written back in D1, D3, D6, D8, D11):** the encode hook `encode_fault`, one size sentinel rule (`SIZE_MAX` refused for size, 0 a configuration or encode fault), `(std::min)` and `(std::max)` with `<windows.h>` tests, the move window documented on the format transformers, and the reviews' other findings. Cost if wrong: one wave.
- **One group-stream template is a follow-up (Task 24):** not in this genesis. Cost if wrong: about 1100 lines of the same shape stay for now.
- **The `max_*` names kept (Task 24):** the approved D3 names; open for the owner. Cost if wrong: a rename later breaks the API.
- **`over`'s decode reports the outer link first (Task 24, written back in D11, B23):** an exception to the lowest-value rule beside base58's and the armor's. Cost if wrong: spec text only.
- **`encode_fault` runs before the size check (Task 24, written back in D3, B23):** the error does not depend on the input's size. Cost if wrong: none.
- **A heap `over`'s outer link fault after `prepare` (Task 24, written back in D8, D11):** a `noexcept` probe cannot allocate; codecs' tokens restored, a foreign token keeps the documented limit. Cost if wrong: a foreign token may be cleared by an `over` of a refusing outer link and a heap inner one.
- **An output size of `SIZE_MAX` is `input_too_long` (Task 24, written back in D3):** before the capacity check and `prepare` in every encode form, the value path included, with the reproducer as a test. Cost if wrong: none.

### The coordinator's process rules

- **Autopilot:** the owner approved continuing to the end; the controller merges its own pull requests at the end, with one CI, the MSVC essential set only.
- **The lint loop (Task 4):** the macOS half of the lint until clean before the first Linux run, every finding of a failing run read, one batch.
- **Merge the superproject's `main` before the delivery:** done at Task 19 (`b592ae4`), touching no file of codecs.

## What the implementation started from

Written 2026-11-26, with the plan, and kept: codecs built on webcpp::secure's merged headers
(`timing_guard`, `erase_secret`, `secret<N>`, `declassify`, the blocks of
`secure::constant_time` and the test seams `WEBCPP_SECURE_TIMING_ENTERED` and
`WEBCPP_SECURE_TEST_WIPE_RECORD`), copied secure's skeleton and its constant-time lane with its
names, took hash's `error.hpp` as the form of an error category, lexical's `build.jam` for
`/webcpp//boost_url` and `third_party/Jamfile`'s `blake3_vectors` as the form of
`bitcoin_base58_vectors`.
