# codecs Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** webcpp::codecs, a header-only library holding webcpp's conversion contract (the one-shot
and stream transformer concepts, `pipe`, `drain`, `each`, `buffered`), the codec contract over it
(`codec`, `value_codec`, tokens, fixed and secret results, `over`, allocators) and seven formats
(hex, base32, base58, base64, bech32, percent, armor) with their streams, built on webcpp::secure,
tested on every lane and its own lanes `constant-time` and `fuzz`, documented and registered.

**Architecture:** the core `<webcpp/codecs.hpp>` is written first, one responsibility a task, over
two formats of the tests' own (`letters`, every byte as two letters `a` to `p`, and `be16`, a
16-bit value codec), so that the contract is proven before any real format exists. The stream
contract follows on the same test formats and on toy media types. Then each format is one task,
in the order hex, base64, bech32, base32, base58, percent, armor; the constant-time and fuzz lanes
are built right after hex, and every later format adds its paths and targets to them. The
documentation and the superproject's registration close the library; the delivery is the
controller's checklist.

**Tech Stack:** C++20 header-only, b2 5.5.3, Boost 1.92 (System's `result` and `error_code`,
Core's LightweightTest, Boost.URL for `percent.hpp` alone), webcpp::secure (merged), clang (Apple),
gcc 15, wasi-sdk 34 (wasip2, wasip3), Emscripten 6.0.11, MSVC 14.3 and 14.5 (the owner's Windows
11 ARM64 VM), Valgrind, clang 18's MemorySanitizer and libFuzzer (Linux container), dudect
(secure's harness, copied), Python and Node tools of the superproject.

**Spec:** this change, `libraries/codecs/openspec/changes/genesis/` of webcpporg/proposals at
`b8c4407`: `proposal.md`, `design.md` (owner decisions 1 to 27, D1 to D22, B1 to B47, all
binding but where a ruling below changes a builder's call), `specs/codecs/spec.md` (binding),
`tasks.md`. Read design.md and spec.md before any task, and secure's design
(`libraries/secure/openspec/changes/genesis/design.md`) for the API codecs builds on.

**Paths:** `$W` is the owner's workspace directory, the folder that holds `heavy.sh`,
`msvc-lane/`, `linux-lint/` and this stream's folder `codecs/` (a plan in the proposals repository
names no machine path). `$S` is `$W/codecs/webcpp`, the superproject worktree on branch
`codecs/genesis`; its `libs/codecs` is on branch `codecs/genesis` of webcpporg/codecs. Every command
runs from `$S`. Never create another worktree or tree; never touch `libs/secure` or `libs/config`
(both are read at their merged `main`).

**Commands:** `B2` means
`env -u CPATH -u CPLUS_INCLUDE_PATH -u C_INCLUDE_PATH b2 --user-config=.local/user-config.jam`.
The local lanes:
- native: `B2 toolset=clang <targets>`; `B2 toolset=gcc-15 <targets>`
- wasip2: `B2 toolset=clang-wasip2 testing.launcher=tools/boost/asio-wasip2/run.sh <targets>`
- wasip3: `B2 toolset=clang-wasip3 testing.launcher=tools/boost/asio-wasip3/run.sh <targets>`
- Emscripten: `B2 toolset=emscripten <targets>`
- "the five local lanes" means all of the above over the task's targets (incremental while
  iterating; `-a` only in the delivery).
- MSVC (the essential set, owner's rule): `$W/heavy.sh codecs $W/msvc-lane/run-lane.sh <14.3|14.5> --tree $W/codecs/lane-tree [--arch arm64] -- <targets>`,
  read with `$W/msvc-lane/summarize.sh <14.3|14.5> <console>` (`new failures:` empty). x64 debug on
  14.3 and 14.5 over the changed libraries; arm64 on 14.5 only for the DIT and timing tests; no
  release unless a step names it. Commit, then `$W/codecs/refresh-tree.sh`, before a run: the lane
  tree is built from committed heads.
- The constant-time and fuzz lanes on Linux: `$W/heavy.sh codecs $W/codecs/ct-run/linux.sh codecs <constant-time|fuzz>`.
- A whole library from scratch, the full lints and the MSVC lane are heavy: only through
  `$W/heavy.sh codecs <command>`.

**The lint step of every task (owner's rule):** before reporting DONE, commit, then run
`$W/codecs/lint.sh $W/codecs/lint-task<N>.log <every file the task touched, superproject-relative>`,
which runs the macOS half (clang-format's check and clang-tidy, `.local/wasi-sdk/bin/`, over the
files' translation units of the compilation database) and then the Linux lint
(`$W/linux-lint/run.sh --files` on the lane tree, through heavy.sh); fix every finding of one run
in the task's own commit (`codecs: ... lint fix`), run once more; a task reaches review lint-clean.
Format C++ first with `.local/wasi-sdk/bin/clang-format -i <files>`. Deleted files are not passed.

## Preflight (the controller, before Task 1)

- [ ] webcpp::secure is merged: `git -C $W/webcpp fetch origin` shows the superproject's
  `origin/main` with `libs/secure` at secure's merged `main`, and `.gitmodules` names it.
- [ ] `$S`: `git -C $W/webcpp worktree add $W/codecs/webcpp -b codecs/genesis origin/main`;
  `git -C $S submodule update --init libs/config libs/secure` and every submodule the tests' lanes
  need (as secure's stream did: `third_party/libs/bitcoin`, `third_party/libs/openssl`, Boost);
  `ln -sfn $W/webcpp/.local $S/.local`.
- [ ] The library's repository: `git init -b main $S/libs/codecs`; its first commit, "codecs: the
  repository's files (licence, README, attributes, ignore list, CI)": `LICENSE_1_0.txt` (secure's),
  `README.md` (what codecs is, "being built", how to build inside the superproject, its licence),
  `.gitattributes` and `.gitignore` (secure's; `.gitignore` adds `node_modules` and
  `.node-modules/`, the constant-time and fuzz lanes' Node packages),
  `.github/workflows/ci.yml` (secure's with `library: codecs`); then branch `codecs/genesis`.
  `git -C $S submodule add ../codecs.git libs/codecs` (it adopts the local repository) and commit
  `libs/codecs: webcpp::codecs as a submodule` (`.gitmodules` and the gitlink only).
- [ ] Record in `reference/STATUS.md` of this change (proposals) the base SHAs: superproject,
  secure, config, and codecs' first commit.
- [ ] The stream's tools (not committed), copied from `$W/secure/` with `secure` -> `codecs`:
  `refresh-tree.sh` (its loop over `codecs` alone; `libs/secure` comes at the gitlink),
  `lint.sh` (as above: the macOS half is new, `python3 tools/lint/compile_commands.py . bin/lint-db`
  when a Jamfile changed since its last run, then clang-format `--dry-run --Werror` and clang-tidy
  `-p bin/lint-db` over each `.cpp` passed and over `bin/aggregate/codecs.cpp` when a header is
  passed; then the Linux half), and `ct-run/linux.sh` and `inside.sh` (container `ct-codecs`,
  volume `ct-codecs-work`, a second argument naming the lane, `constant-time` or `fuzz`). Check
  `lint.sh` on Task 1's files before dispatching Task 2.

## Global Constraints

- English in files; never the em dash character, use "-"; commit messages with no trailer at all;
  never hand-edit CHANGELOG.md or generated files (regenerate with their generators);
  "Copyright (c) 2026 WebCpp.org" BSL-1.0 headers; heavy work only through heavy.sh; implementers
  lint every file their task touched (macOS and Linux) before DONE; flaky tests and lint warnings
  are defects to fix; no measurement in this genesis (B22), and any measurement later from a
  release build only; never contact upstream projects; merge origin/main into branches, never
  rebase; no GitHub CI run until the owner's final CI.
- Commit subjects in each repository's style: `codecs: ...`; superproject `build: ...`,
  `ci: ...`, `tools: ...`, `third_party: ...`, `guidelines: ...`, and for the gitlink
  `libs/codecs: the gitlink at <what> (<sha>)`. Never `git add -A` or `git add libs` in the
  superproject.
- Scope: codecs' genesis alone. trystero's `protocol/text.hpp`, document's base64 policies, hash's
  base58 checksum (`base58_with_checksum`) and crypto's formats are later changes (Follow-ups, at the end), never tasks here.
- Dependencies (D1): the target `/webcpp/codecs//codecs` is `<include>include`,
  `/boost//headers`, `/webcpp/config//config` and `/webcpp/secure//secure`; the target
  `/webcpp/codecs//percent` is `codecs` and `/webcpp//boost_url`. No header of the library includes
  another webcpp library's header but config's and secure's; only `percent.hpp` includes a
  Boost.URL header (percent has no `detail/formats/` file); no header of `detail/core/` includes a
  format's header. Tests may also name test-data targets of `/webcpp/third_party` and, natively,
  `/webcpp/third_party//openssl` (ruling R8).
- Names, verbatim from the spec: namespace `webcpp::codecs` with `codecs::formats`,
  `codecs::tokens`, `codecs::pmr`, `codecs::detail`, and `codecs::test` for test support; headers
  `<webcpp/codecs.hpp>` and `<webcpp/codecs/{config,hex,base32,base58,base64,bech32,percent,armor}.hpp>`;
  include guards `WEBCPP_CODECS_<PATH>_HPP`; macros `WEBCPP_CODECS_NO_EXCEPTIONS`; category
  `webcpp.codecs`; every public name spelled out (B19: `human_readable_part`, never `hrp`).
- Exceptions (owner decision 24, D1, D22): data and configuration errors are values in every
  build, and codecs throws nothing of its own; an allocator's exception propagates unchanged out
  of the allocating functions, which are not `noexcept`; every other function is `noexcept`;
  nothing of codecs sits behind `WEBCPP_CODECS_NO_EXCEPTIONS` for allocation failures; a token is
  untouched and every secret buffer wiped when an allocation throws (a scope guard that calls
  `secure::erase_secret`).
- Secure's API, used as merged (secure's design D2 to D8): `secure::timing_guard{engaged}`,
  `secure::erase_secret(range)`, `secure::secret<N>` (`bytes()`, `writable()`, `size()`,
  `clone()`), `secure::declassify(value)`, the blocks of `secure::constant_time`
  (`value_barrier`, `mask_from_bit`, `is_zero_mask`, `is_equal_mask`, `is_less_mask`,
  `is_in_range_mask`, `select`, `lookup`, `select_bytes`, `equal_mask`, `less_mask`), whose word
  type is `detail::mask_word` (any unsigned integral type but `bool`), and the test seams
  `WEBCPP_SECURE_TIMING_ENTERED(where)` and `WEBCPP_SECURE_TEST_WIPE_RECORD` /
  `secure::test::wipe_record`. codecs keeps no guard, wipe, secret type or constant-time
  primitive of its own.
- Every test runs with exceptions on and off (`codecs-run`, `codecs-compile`), on the five local
  lanes, but where its Jamfile line names fewer targets with the reason; a test that defines a
  seam includes it before any webcpp header, in every translation unit of its program.
- The `nodiscard-results` lint rule is on for codecs (`meta/lint.json`): every function of
  `include/` that returns `boost::system::result` is `[[nodiscard]]`.
- The owner's VM: never shut it down, suspend or reconfigure it; `$W/msvc-lane/known-failures.txt`
  is never edited.

## Review Focus

1. **Every byte value as a character, `char` signed.** A text from outside holds NUL, `0x80` to
   `0xFF` and bytes one past each alphabet range (`/`, `:`, `@`, `[`, `` ` ``, `{`); with `char`
   signed, a mask built from `static_cast<unsigned>(character)` without a cast to `std::uint8_t`
   first turns `0xC1` into a huge value that can land in a range. Expected: `invalid_character`
   for each, never a decoded byte. Each format task's test decodes a text holding each of the 256
   values at each position class and checks the verdict against a plain table.
2. **Sizes that overflow `std::size_t` on wasm32.** `max_encoded_size(n)` of base64 is about
   `n * 4 / 3`: on a 32-bit `std::size_t` an input of 3.3 GB wraps and the bound becomes small.
   Expected: every bound saturates at `SIZE_MAX`, and every form refuses an input whose bound
   saturates with `input_too_long`, before reading it. Task 2 pins the core's check
   (`detail::input_size_fault`) and each format task its bounds at `SIZE_MAX / k + 1` for its
   own ratio `k`.
3. **Empty input, in every form.** `encode` of zero bytes and `decode` of `""` give an empty
   result (bech32: the human-readable part, `1` and the checksum; armor: the two boundary lines);
   a stream that is flushed with nothing sent gives the same; `transform` of empty spans returns
   0. Each format task pins all three.
4. **Decoding in place.** A program decodes hex or base64 text into the bytes of the same buffer
   (`decode(format, std::string_view{buffer}, std::span{buffer})`): the output never runs ahead of
   the input for hex, base32 and base64 decode, but a verdict pass that writes before it checks, or
   a temporary placed in the output, breaks it. Expected: the right bytes. hex's, base64's and
   base32's tasks pin it; the other formats' pages say input and output must not overlap.
5. **A moved-from stream used again.** The spec says a moved-from transformer is in `reset`'s
   state; a caller reuses it. Expected: it converts a valid input from the start. Tasks 9, 10, 11
   and 12 pin it for `piped`, `buffered`, `each`, `format_encoder` and `format_decoder`, public and
   secret.

## The core's files

The core is one public header, `<webcpp/codecs.hpp>`, which includes its parts
`include/webcpp/codecs/detail/core/*.hpp`, one responsibility each (ruling R1); a program includes
`<webcpp/codecs.hpp>` and never a part. Each part includes what it uses and compiles alone (the
`headers-alone` test). Formats' headers include `<webcpp/codecs.hpp>` and their own
`detail/formats/*.hpp`.

| Part | Holds | Task |
| --- | --- | --- |
| `detail/core/error.hpp` | `result`, `error`, `category()`, `make_error_code` | 1 |
| `detail/core/contract.hpp` | `codec`, `value_codec`, `output_kind`, `format`, `encodable`, `decodable`, `static_input_size_v`, the byte and text input concepts, the refusal | 2 |
| `detail/core/sizes.hpp` | `encoded_size`, `max_decoded_size`, the buffer forms, `detail::saturating` arithmetic | 2 |
| `detail/core/results.hpp` | `text<N>`, `bytes<N>`, `fixed_byte_storage` | 3 |
| `detail/core/tokens.hpp` | the token concepts, `codecs::tokens` | 4 |
| `detail/core/secret_types.hpp` | `secret_text<N>`, `secret_bytes<N>`, `basic_secret_string`, `basic_secret_byte_vector`, `codecs::pmr` | 5 |
| `detail/core/secrecy.hpp` | `is_secret`, the `secure::secret<N>` specializations, the operation's secrecy | 6 |
| `detail/core/operations.hpp` | the token, default and typed forms of `encode` and `decode` | 3, 4, 6 |
| `detail/core/over.hpp` | `over` | 7 |
| `detail/core/transformer.hpp` | the two concepts, `flow`, `step`, `capacity`, `secret_operation`, `is_constant_time_v`, `default_capacity_v` | 8 |
| `detail/core/pipe.hpp` | `piped`, `pipe`, `drain` | 9 |
| `detail/core/adapters.hpp` | `each`, `buffered` | 10 |
| `detail/core/format_transformer.hpp` | `stream_codec`, `stream_options`, `format_encoder`, `format_decoder`, `encoder`, `decoder` | 11 |

Tests' support, in `test/support/` (namespace `webcpp::codecs::test`): `letters.hpp` (Task 2),
`be16.hpp` (Task 3), `counting.hpp` (secure's, copied, Task 2), `doubler.hpp` (Task 8), `arena.hpp` and `allocators.hpp`
(Task 4), `wipe_recorder.hpp` (Task 5), `timing_seam.hpp` and `timing_dit.hpp` (secure's recorder
and DIT helper with `timing_library = "codecs"`, Task 6), `toy_media.hpp` (Task 8),
`chunkings.hpp` (Task 11), `constant_time_marks.hpp` (secure's, Task 14), `fuzz_replay_main.cpp`
(Task 15).

---

### Task 1: The library's skeleton, its configuration and its errors

Model tier: standard. Covers tasks.md 1.1, 1.2 (chapter 17's entry moves to Task 23, ruling R11),
1.3.

**Files:**
- Create (libs/codecs): `meta/libraries.json`, `meta/lint.json`, `meta/include-boundaries.json`,
  `build.jam`, `AGENTS.md`, `include/webcpp/codecs.hpp`, `include/webcpp/codecs/config.hpp`,
  `include/webcpp/codecs/detail/core/error.hpp`, `test/Jamfile`, `test/config_test.cpp`,
  `test/error_test.cpp`, `test/.clang-tidy`, `example/Jamfile`, `example/.clang-tidy`,
  `doc/Jamfile`, `doc/codecs.adoc`, `doc/changelog.adoc`
- Copy: `test/.clang-tidy`, `example/.clang-tidy`, `test/config_test.cpp`'s form from libs/secure

**Interfaces:**
- Produces: targets `/webcpp/codecs//codecs` and `/webcpp/codecs//percent`; test rules
  `codecs-run` and `codecs-compile` (each also as `<name>_no_exceptions` with
  `<exception-handling>off`);

```cpp
// <webcpp/codecs/config.hpp>: guard WEBCPP_CODECS_CONFIG_HPP; includes <webcpp/config.hpp> first;
// WEBCPP_CODECS_NO_EXCEPTIONS by chapter 6's rule; the __MRDOCS__ define-then-undef of secure's;
// declares the namespaces webcpp::codecs and webcpp::codecs::formats (each documented), so that a
// format named without its header is "no member named '<name>' in namespace 'webcpp::codecs::formats'".
namespace webcpp::codecs {
template <class T> using result = boost::system::result<T>;
enum class error : int {
    invalid_character = 1, invalid_length = 2, invalid_padding = 3, checksum_mismatch = 4,
    invalid_prefix = 5, mixed_case = 6, output_too_small = 7, input_too_long = 8,
};
[[nodiscard]] boost::system::error_category const& category() noexcept;  // name() "webcpp.codecs"
[[nodiscard]] boost::system::error_code make_error_code(error error_value) noexcept;
}
template <> struct boost::system::is_error_code_enum<webcpp::codecs::error> : std::true_type {};
```
  The category is hash's form (`libs/hash/include/webcpp/hash/error.hpp`): a `final` class in
  `detail` with the fixed id `0x636f646563730000ULL` ("codecs"), an `inline constexpr` instance,
  `message(value)` from a switch, "unknown webcpp.codecs error" otherwise. Messages, exact:
  "a character is outside the format's alphabet", "the length is one no encoding of the format
  has", "the padding is missing, misplaced or not zero", "the checksum does not match",
  "the prefix or label is not the format's", "the text mixes upper and lower case",
  "the output is shorter than the result", "the input is longer than the format or the buffer
  allows".

- [ ] **Step 1: Write the failing tests.** `config_test.cpp`: secure's with `SECURE` -> `CODECS`,
  `secure` -> `codecs`, and a check that `webcpp::codecs::formats` is a declared namespace
  (`namespace probe = webcpp::codecs::formats;`). `error_test.cpp`: for each of the eight values,
  `make_error_code(v).value() == int(v)`, `category().name() == std::string_view{"webcpp.codecs"}`,
  each message non-empty and the eight distinct, `message(9)` is the unknown text,
  `boost::system::error_code{codecs::error::mixed_case} == codecs::error::mixed_case`, and
  `&category() == &category()`. `test/Jamfile`: secure's head (project requirement
  `<library>/webcpp/codecs//codecs`, `webcpp.targets native wasip2 wasip3 emscripten ;`, the two
  rules with `codecs-` names,
  `webcpp.headers-alone codecs : ../include : codecs.hpp codecs/config.hpp codecs/detail/core/*.hpp ;`,
  to whose list Task 13 adds `codecs/detail/formats/*.hpp` and each format task its public header,
  percent's alone in a second call with `<library>/webcpp/codecs//percent` (Task 20)), the four
  `config` lines as secure's, and `codecs-run error : error_test.cpp ;`.
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/codecs/test//error`: the target
  `/webcpp/codecs//codecs` does not exist.
- [ ] **Step 3: Write the skeleton.** `build.jam`: secure's with `codecs`, the comment "codecs: one
  contract for converting bytes and values to text and back, and any data through streams; a
  program names /webcpp/codecs//codecs, and /webcpp/codecs//percent for percent-encoding", and

```jam
# tag::codecs[]
alias codecs : : : : <include>include <library>/boost//headers <library>/webcpp/config//config
    <library>/webcpp/secure//secure ;
# end::codecs[]
# percent.hpp adapts Boost.URL's percent-encoding: a program that includes it
# names this target, which links Boost.URL built from Boost's sources.
# tag::percent[]
alias percent : : : : <library>codecs <library>/webcpp//boost_url ;
# end::percent[]
```
  `meta/libraries.json`: secure's form, key and name `codecs`, `"description": "One contract for
  converting bytes and typed values to text and back, and any data through one-shot and stream
  transformers, with hex, base32, base58, base64, bech32, percent-encoding and RFC 7468's armor."`,
  `"category": ["String", "Cryptography"]`, `"port-of": null`. `meta/lint.json`: the
  `nodiscard-results` key, reason "a dropped result is a refused text or a short buffer that
  would pass as a conversion". `meta/include-boundaries.json`: three boundaries, (1) headers
  `include/webcpp/codecs.hpp`, `include/webcpp/codecs/detail/core/*.hpp` must not include
  `webcpp/codecs/hex`, `.../base32`, `.../base58`, `.../base64`, `.../bech32`, `.../percent`,
  `.../armor`, `webcpp/codecs/detail/formats`, `boost/url` (why: "the core registers no format and
  needs no Boost.URL"); (2) every header but `percent.hpp` must not include `boost/url` (why: "only percent depends on Boost.URL"); (3) every header must not include
  `webcpp/` other than `webcpp/config`, `webcpp/secure`, `webcpp/codecs` (why: "codecs depends on
  config and secure alone"). `codecs.hpp`: its Doc Comment says it is the core and includes no
  format (the recorded departure from chapter 3, D1); it includes `config.hpp` then
  `detail/core/error.hpp` (each later task adds its part). `example/Jamfile` and `doc/Jamfile`:
  secure's with `codecs`. `doc/codecs.adoc`: secure's page frame (title "codecs: bytes and values
  to text and back, and streams of any data, for {cpp}"), one paragraph of what codecs is,
  the reference section, the changelog include. `doc/changelog.adoc`: "Unreleased" with "Added
  webcpp::codecs' skeleton, its configuration and its errors." `AGENTS.md`: secure's form: what
  codecs is (own, header-only, the conversion contract and seven formats, on secure), cautions
  (tests through `codecs-run`; a test that defines a seam includes it first; the core includes no
  format; constant-time code uses secure's blocks only; `detail` is not API).
- [ ] **Step 4: Run.** The five local lanes over `libs/codecs/test libs/codecs/example`;
  `B2 libs/codecs/doc doc`. Expected: pass; the index lists codecs.
- [ ] **Step 5: Commit, lint.** `codecs: the library's skeleton, its configuration, its errors and the test rules codecs-run and codecs-compile`. Lint step.

---

### Task 2: The format contract, the concepts, the refusal, the sizes and the buffer forms

Model tier: most capable (the contract every later task stands on). Covers tasks.md 2.1, 2.2.

**Files:**
- Create: `include/webcpp/codecs/detail/core/contract.hpp`, `.../detail/core/sizes.hpp`;
  `test/support/letters.hpp`, `test/support/counting.hpp` (secure's, namespace
  `webcpp::codecs::test`), `test/contract_test.cpp`, `test/sizes_test.cpp`,
  `test/allocation_test.cpp`, `test/noexcept_test.cpp`, `test/messages/Jamfile`,
  `test/messages/refused_pair/refused_pair.cpp`, `test/messages/forgotten_header/forgotten_header.cpp`
- Modify: `test/Jamfile`, `include/webcpp/codecs.hpp`

**Interfaces:**
- Produces:

```cpp
namespace webcpp::codecs {
template <class Format> struct codec;                       // declared, never defined (D3)
template <class Format, class Value> struct value_codec;    // declared, never defined (D4)
enum class output_kind : unsigned char { bytes = 1, text = 2 };
template <class F> concept format = std::copyable<F> &&
    requires { { F::name } -> std::convertible_to<std::string_view>; };
template <class T> inline constexpr std::size_t static_input_size_v = /* D7, else std::dynamic_extent */;
template <class V, class F> concept encodable = /* D5 */;
template <class V, class F> concept decodable = /* D5 */;
namespace detail {
template <class T> concept byte_input = /* D7: a contiguous sized range of std::uint8_t, unsigned
    char, char or std::byte (a string literal read as a std::string_view, B5), or a type with a
    static constexpr size() that converts to std::span<std::uint8_t const, size()> (secure::secret) */;
template <class T> concept text_input = std::convertible_to<T const&, std::string_view>;
template <class F> concept has_codec = requires { sizeof(codec<F>); };
template <class Value, class Format> inline constexpr bool converts = false;  // the refusal's requirement
constexpr std::size_t saturating_add(std::size_t, std::size_t) noexcept;     // SIZE_MAX on overflow
constexpr std::size_t saturating_multiply(std::size_t, std::size_t) noexcept;
}
template <format F, class Input> requires encodable<Input, F>
[[nodiscard]] constexpr std::size_t encoded_size(F const& format, Input const& input) noexcept;
template <format F, detail::text_input Text>
[[nodiscard]] constexpr std::size_t max_decoded_size(F const& format, Text const& text) noexcept;
template <format F, detail::byte_input Input>
[[nodiscard]] result<std::size_t> encode(F const& format, Input const& input, std::span<char> output) noexcept;
template <format F, detail::text_input Text>
[[nodiscard]] result<std::size_t> decode(F const& format, Text const& text, std::span<std::uint8_t> output) noexcept;
}
// test/support/letters.hpp: struct letters_t { static constexpr std::string_view name = "letters"; };
// inline constexpr letters_t letters{}; codec<letters_t> writes byte b as 'a' + (b >> 4), 'a' + (b & 15);
// constant_time = false; decode refuses an odd length (invalid_length) and a letter past 'p'
// (invalid_character), the lowest value winning (B23).
```
  `encoded_size` calls `codec<F>::encoded_size` (or the value codec's); `max_decoded_size` is
  `codec<F>::max_decoded_size(text.size())`. Every codec's bounds saturate at `SIZE_MAX`
  (`detail::saturating_*`), and `SIZE_MAX` means "does not fit": the core's
  `detail::input_size_fault(format, input_size)` (a `constexpr` `noexcept` function returning
  `error::input_too_long` or no error) refuses such an input in every form before reading it. The
  buffer `encode` checks it, then `output_too_small` when `output.size() < encoded_size`, writing
  nothing, then calls `codec<F>::encode`; `decode` likewise with `decoded_size` first (B23's order: the codec's own
  data errors, then `output_too_small`). The refusal: the typed and token forms' bodies hold
  `static_assert(detail::converts<Value, Format>, "webcpp::codecs: this format does not convert this type; include the format's header, or specialize webcpp::codecs::value_codec for the format and the type");`
  where `detail::converts` is `encodable` or `decodable` as the direction says, so that clang's
  "static assertion failed due to requirement 'webcpp::codecs::detail::converts<...>'" line names
  the format's type (ruling R2).

- [ ] **Step 1: Write the failing tests.**
  - `contract_test.cpp`: `static_assert(codecs::format<test::letters_t>)`,
    `!codecs::format<int>`; `static_input_size_v` is 32 for `std::array<std::uint8_t, 32>`,
    `std::uint8_t[32]`, `std::span<std::byte const, 32>` and `secure::secret<32>`,
    `std::dynamic_extent` for `std::vector<std::uint8_t>`, `std::string_view` and `"abc"` (B5);
    `encodable<std::vector<std::uint8_t>, test::letters_t>`,
    `encodable<std::array<std::byte, 4>, test::letters_t>`, `!encodable<int, test::letters_t>`,
    `decodable<std::vector<std::uint8_t>, test::letters_t>`, `!decodable<std::chrono::seconds, test::letters_t>`.
  - `sizes_test.cpp`: `static_assert(codecs::encoded_size(test::letters, std::array<std::uint8_t, 3>{}) == 6)`,
    `static_assert(codecs::max_decoded_size(test::letters, std::string_view{"abcd"}) == 2)`; the
    buffer forms: `{0x01, 0xff}` encodes to `"abpp"` (4), decodes back (2); a 63-character span
    for 32 bytes is `output_too_small` with the span unchanged (filled with `'#'` before); a text
    `"abq"` is `invalid_character` (lowest wins over the odd length) and writes nothing; an empty
    input gives 0 and writes nothing (Review Focus 3); `detail::saturating_multiply(SIZE_MAX / 2, 3) == SIZE_MAX`;
    `codec<test::letters_t>::max_encoded_size(SIZE_MAX / 2 + 1) == SIZE_MAX` and
    `detail::input_size_fault(test::letters, SIZE_MAX / 2 + 1)` is `input_too_long`, while
    `SIZE_MAX / 4` passes (Review Focus 2).
  - `allocation_test.cpp` (secure's form, `support/counting.hpp`): every buffer-form call above,
    the counter zero after each. Later tasks add rows.
  - `noexcept_test.cpp`: `static_assert(noexcept(codecs::encode(test::letters, std::span<std::uint8_t const>{}, std::span<char>{})))`
    and likewise `decode`, `encoded_size`, `max_decoded_size`. Later tasks add rows, both ways
    (`!noexcept(...)` for the allocating forms).
  - `messages/refused_pair`: `codecs::decode<std::chrono::seconds>(test::letters, std::string_view{"ab"})`;
    expected error (clang) `static assertion failed due to requirement 'webcpp::codecs::detail::converts<std::chrono::duration<long long>, webcpp::codecs::test::letters_t>'`
    as `webcpp.compile-diagnostic` prints it (the implementer pastes clang's exact line).
    `messages/forgotten_header`: includes `<webcpp/codecs.hpp>` alone and calls
    `codecs::encode(codecs::formats::base64, std::vector<std::uint8_t>{})`; expected error
    `no member named 'base64' in namespace 'webcpp::codecs::formats'`. `messages/Jamfile`:
    secure's form, project requirement `<library>/webcpp/codecs//codecs`, each case
    `webcpp.compile-diagnostic` native wasip2 wasip3.
  - `test/Jamfile` gains `codecs-run contract`, `sizes`, `allocation`; `codecs-compile noexcept`;
    `build-project messages ;`, each with a one-line comment of what it checks.
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/codecs/test//contract`.
- [ ] **Step 3: Write the two parts** (interfaces above, Doc Comments for every public name);
  `codecs.hpp` includes them.
- [ ] **Step 4: Run** the five local lanes over `libs/codecs/test`. Expected: pass, the messages
  included (clang lanes).
- [ ] **Step 5: Commit, lint.** `codecs: the format contract, its concepts and refusal, the sizes and the buffer forms, over a format of the tests' own`. Lint step.

---

### Task 3: The fixed results, the default results and the typed decode into fixed bytes

Model tier: standard. Covers tasks.md 2.3.

**Files:**
- Create: `include/webcpp/codecs/detail/core/results.hpp`, `.../detail/core/operations.hpp`;
  `test/support/be16.hpp`, `test/results_test.cpp`, `test/default_result_test.cpp`,
  `test/typed_decode_test.cpp`, `test/value_codec_test.cpp`
- Modify: `test/Jamfile`, `test/allocation_test.cpp`, `test/noexcept_test.cpp`, `codecs.hpp`

**Interfaces:**
- Consumes: Task 2.
- Produces:

```cpp
namespace webcpp::codecs {
template <std::size_t N> class text {     // N chars in place and a size; regular; == by content
public:
    constexpr text() noexcept;
    [[nodiscard]] constexpr std::size_t size() const noexcept;
    [[nodiscard]] constexpr char const* data() const noexcept;
    [[nodiscard]] static constexpr std::size_t capacity() noexcept;   // N
    [[nodiscard]] constexpr std::string_view view() const& noexcept;
    std::string_view view() const&& = delete;
    constexpr operator std::string_view() const& noexcept;            // implicit, lvalue only (B8)
    operator std::string_view() const&& = delete;
    friend constexpr bool operator==(text const&, text const&) noexcept;
};
template <std::size_t N> class bytes;     // the same over std::uint8_t, view() a std::span<std::uint8_t const>
template <class T> struct fixed_byte_storage;   // declared; a specialization has
    // static constexpr std::size_t size; static std::span<std::uint8_t, size> writable(T&) noexcept;
namespace detail { template <class T> concept fixed_target = /* fixed_byte_storage<T> is specialized */; }

// operations.hpp, the default token (tokens::automatic arrives in Task 4: here the overloads take
// no token)
template <format F, class Input> requires encodable<Input, F>
[[nodiscard]] auto encode(F const& format, Input const& input) /* -> result<D9's type> */;
template <format F, detail::text_input Text>
[[nodiscard]] auto decode(F const& format, Text const& text);
template <class Value, class F, class Input>
[[nodiscard]] result<Value> decode(F const& format, Input const& input);   // the typed decode
}
```
  Bytes past `size()` are zero; the members are `constexpr`. The default result is D9's table;
  `noexcept` exactly when the result is a fixed type (the value codec's and `text<N>`'s rows).
  Typed decode into `std::array<std::uint8_t, N>` is exactly `N` bytes (`invalid_length`);
  `bytes<N>`: up to `N` (`output_too_small`); a `fixed_target`: exactly its size
  (`invalid_length`); `std::string` and `std::vector<std::uint8_t>`: the heap (their allocator
  forms arrive in Task 4).
  `test/support/be16.hpp`: `struct be16_t { static constexpr std::string_view name = "be16"; }`,
  `struct number { std::uint16_t value; bool operator==(number const&) const = default; }`, and
  `value_codec<be16_t, number>` with `output = output_kind::bytes`, `max_encoded_size = 2`,
  big-endian `encode` and `decode` (decode of any length but 2 is `invalid_length`).

- [ ] **Step 1: Write the failing tests.**
  - `results_test.cpp`: `text<8>` built by a decode-free helper (the test fills it through
    `codecs::encode(test::letters, std::array<std::uint8_t, 4>{...})`): `size() == 8`,
    `capacity() == 8`, `view()` equals the eight letters of the four bytes, two equal results compare equal, a different one
    not; a concept probe `requires { std::string_view{std::declval<text<8>>()}; }` is false (the
    rvalue conversion is deleted) and true on an lvalue; `bytes<4>` the same with a span;
    `text<8>{}` holds eight zero bytes and size 0.
  - `default_result_test.cpp`: `std::is_same_v` of every row of D9 with `letters` and `be16`:
    `encode(letters, std::array<std::uint8_t, 32>)` is `result<text<64>>`; `std::span<std::uint8_t const, 32>`
    and `std::uint8_t[32]` the same; `std::vector<std::uint8_t>` is `result<std::string>`;
    `decode(letters, text<64>)` is `result<bytes<32>>` and equals the array; `decode(letters, std::string)`
    is `result<std::vector<std::uint8_t>>`; `encode(be16, number{0x1234})` is
    `result<bytes<2>>` holding `{0x12, 0x34}` (the spec's scenario "A typed value round-trips").
  - `typed_decode_test.cpp`: `decode<std::array<std::uint8_t, 2>>(letters, "abpp")` gives
    `{0x01, 0xff}`, of `"ab"` `invalid_length`; `decode<bytes<1>>(letters, "abpp")`
    `output_too_small`; a test type `key16` with `fixed_byte_storage<key16>` (16 bytes) decodes
    32 letters and refuses 30 (`invalid_length`); `decode<number>(be16, std::array<std::uint8_t, 2>{0x12, 0x34})`
    gives `number{0x1234}`, of 3 bytes `invalid_length`; `decode<std::string>` gives the bytes as
    chars.
  - `value_codec_test.cpp`: `encodable<number, be16_t>`, `decodable<number, be16_t>`, a value
    codec with `encode` only is `encodable` and not `decodable`, its typed decode is refused at
    compile time (a `requires` probe on the call is false).
  - `allocation_test.cpp` gains the fixed results and the typed decodes into fixed types;
    `noexcept_test.cpp` gains `noexcept` of the fixed-result `encode` and `!noexcept` of the
    `std::string` one.
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/codecs/test//results`.
- [ ] **Step 3: Write `results.hpp` and `operations.hpp`**; `codecs.hpp` includes them.
- [ ] **Step 4: Run** the five local lanes over `libs/codecs/test`. Expected: pass.
- [ ] **Step 5: Commit, lint.** `codecs: text<N> and bytes<N>, the default results, and the typed decode into fixed byte types and value codecs`. Lint step.

---

### Task 4: Tokens

Model tier: standard. Covers tasks.md 2.4 (and the allocator tests of 2.7 that tokens own).

**Files:**
- Create: `include/webcpp/codecs/detail/core/tokens.hpp`; `test/support/arena.hpp`,
  `test/support/allocators.hpp`, `test/tokens_test.cpp`, `test/tokens_boost_url_test.cpp`,
  `test/allocator_test.cpp`, `test/allocator_throw_test.cpp`
- Modify: `detail/core/operations.hpp`, `test/Jamfile`, `test/allocation_test.cpp`,
  `test/noexcept_test.cpp`

**Interfaces:**
- Consumes: Tasks 2, 3.
- Produces:

```cpp
namespace webcpp::codecs {
namespace detail {
template <class T> concept text_token = requires(T& token, std::size_t size) {
    typename T::result_type; { token.prepare(size) } -> std::same_as<char*>; token.result(); };
template <class T> concept byte_token = /* the same, prepare returning a pointer to char,
    unsigned char, std::uint8_t or std::byte */;
}
namespace tokens {
struct automatic {};                                              // the default (B7)
template <class Allocator = std::allocator<char>> struct return_string_t {
    Allocator allocator;
    template <class Other> constexpr return_string_t<Other> operator()(Other const& other) const noexcept;
};
inline constexpr return_string_t<> return_string{};               // B40
template <class Traits, class Allocator> auto append_to(std::basic_string<char, Traits, Allocator>& target) noexcept;
template <class Allocator> auto append_to(std::vector<std::uint8_t, Allocator>& target) noexcept;  // decode only
template <class Traits, class Allocator> auto assign_to(std::basic_string<char, Traits, Allocator>& target) noexcept;
template <class Allocator> auto assign_to(std::vector<std::uint8_t, Allocator>& target) noexcept;
template <std::size_t N> struct fixed { static constexpr std::size_t capacity = N; };
}
template <format F, class Input, class Token> requires encodable<Input, F>
[[nodiscard]] auto encode(F const& format, Input const& input, Token&& token);  // result<result_type>
template <format F, detail::text_input Text, class Token>
[[nodiscard]] auto decode(F const& format, Text const& text, Token&& token);
template <class Value, class F, class Input, class Allocator>
[[nodiscard]] result<Value> decode(F const& format, Input const& input, Allocator const& allocator);
}
```
  The core turns a tag into the direction's concrete token (B6): `return_string` gives
  `std::basic_string<char, std::char_traits<char>, A>` both ways; `append_to` and `assign_to`
  give `result<Container&>` (Boost.URL's form) and use the container's allocator; `fixed<N>`
  gives `text<N>` or `bytes<N>`; a type that is already a `text_token` or `byte_token` (Boost.URL's)
  is used as given. The order: every check of the input, then `capacity` against the exact size
  (`output_too_small`), then one `prepare(exact)`, the conversion, one `result()`. The allocating
  token forms are not `noexcept` (owner decision 24); a token with `get_allocator()` exposes it
  to the core (used by `over`, Task 7). `tokens::secret` arrives in Task 6.
  `test/support/arena.hpp`: `class recording_resource : public std::pmr::memory_resource`
  (upstream `std::pmr::monotonic_buffer_resource` over a 64 KiB buffer; counts and records each
  allocation's size and pointer). `test/support/allocators.hpp`: `throwing_allocator<T>` (throws
  `std::bad_alloc` on its `fail_at`-th allocation, a shared counter; under
  `WEBCPP_CODECS_NO_EXCEPTIONS` it is not declared), `non_propagating_allocator<T>`
  (`propagate_on_container_move_assignment` false, unequal instances), and
  `wipe_checking_allocator<T>` (counts allocations and deallocations and records whether every
  byte read zero at `deallocate`).

- [ ] **Step 1: Write the failing tests.**
  - `tokens_test.cpp`: over `letters`: each row of D8's table both ways (`return_string` gives
    `std::string`; `append_to(s)` with `s == "kept"` appends and returns `s` by reference;
    `assign_to(s)` replaces; `append_to(vector)` on decode appends bytes; `fixed<8>{}` gives
    `text<8>`); a failed decode (`"abq"`) leaves `s == "kept"` and calls no `prepare` (a counting
    token of the test's own: `prepare_calls == 0`, `result_calls == 0`); a successful one calls
    each once with the exact size; `fixed<54>{}` for 40 bytes of a format whose exact size is 80
    is `output_too_small` with no `prepare` (the spec's scenario, here on `letters`; Task 16 adds
    base64's); `decode<std::pmr::vector<std::uint8_t>>(letters, text)` uses the default resource.
  - `tokens_boost_url_test.cpp` (requirement `<library>/webcpp/codecs//percent`, which brings
    Boost.URL): `boost::urls::string_token::return_string{}`, `append_to(text)` and
    `assign_to(text)` on encode, and on decode, where they give the bytes as a `std::string`;
    an invalid decode leaves the string unchanged.
  - `allocator_test.cpp`: a `recording_resource arena`; `encode(letters, bytes32, tokens::return_string(std::pmr::polymorphic_allocator<char>{&arena}))`
    is `result<std::pmr::string>` equal to the `std::string` form; `append_to` of a
    `std::pmr::string` and `assign_to` of a `std::pmr::vector<std::uint8_t>` over the arena; and
    `decode<std::pmr::vector<std::uint8_t>>(letters, text, std::pmr::polymorphic_allocator<std::uint8_t>{&arena})`;
    after each the arena has recorded an allocation and the global counter (`counting.hpp`) none.
    Later tasks add rows. The `_no_exceptions` twin is the spec's scenario "Without exceptions
    every allocating form compiles".
  - `allocator_throw_test.cpp` (built with `<exception-handling>on`, a program that needs
    exceptions, chapter 6): for N from 1 while the operation throws: `return_string(throwing)` and
    `append_to` of a `std::basic_string<char, std::char_traits<char>, throwing_allocator<char>>`
    holding "kept": the `std::bad_alloc` reaches the test, the string still reads "kept"; then
    the first N that does not throw gives the right text. Later tasks add rows.
  - `noexcept_test.cpp`: `!noexcept` of the `return_string`, `append_to` and allocator typed
    forms, `noexcept` of `fixed<N>`'s.
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/codecs/test//tokens`.
- [ ] **Step 3: Write `tokens.hpp` and the token forms** in `operations.hpp`.
- [ ] **Step 4: Run** the five local lanes over `libs/codecs/test`. Expected: pass;
  `allocator_throw` is built with exceptions on every lane (no twin).
- [ ] **Step 5: Commit, lint.** `codecs: tokens, Boost.URL's and codecs' own, with allocators, the arena and the throwing allocator`. Lint step.

---

### Task 5: The secret result types

Model tier: most capable (allocator propagation, wiping on growth, strong guarantee). Covers
tasks.md 2.5's types.

**Files:**
- Create: `include/webcpp/codecs/detail/core/secret_types.hpp`; `test/support/wipe_recorder.hpp`,
  `test/secret_fixed_test.cpp`, `test/secret_heap_test.cpp`
- Modify: `test/Jamfile`, `test/allocator_test.cpp`, `test/allocator_throw_test.cpp`,
  `test/allocation_test.cpp`, `test/noexcept_test.cpp`, `codecs.hpp`

**Interfaces:**
- Consumes: secure's `erase_secret`.
- Produces:

```cpp
namespace webcpp::codecs {
template <std::size_t N> class secret_text;    // in place, move-only; size, data, capacity,
template <std::size_t N> class secret_bytes;   // view() (lvalue only), clone(); no operator==;
    // wiped on destruction and on move (the source) by secure::erase_secret
template <class Allocator = std::allocator<char>> class basic_secret_string;
template <class Allocator = std::allocator<std::uint8_t>> class basic_secret_byte_vector;
using secret_string = basic_secret_string<>;
using secret_byte_vector = basic_secret_byte_vector<>;
namespace pmr {
using secret_string = basic_secret_string<std::pmr::polymorphic_allocator<char>>;
using secret_byte_vector = basic_secret_byte_vector<std::pmr::polymorphic_allocator<std::uint8_t>>;
}
}
// basic_secret_byte_vector<A> (basic_secret_string<A> the same over char, view() a string_view):
//   explicit basic_secret_byte_vector(A const& allocator = A()) noexcept;
//   move constructor (noexcept), move assignment (std::allocator_traits' propagation; between
//   unequal non-propagating allocators: copies into the target's memory, wipes the source's);
//   copy deleted; clone() const; ~ wipes then deallocates;
//   size(), capacity(), empty(), data(), view() const& (&& deleted), get_allocator();
//   append(std::span<std::uint8_t const>), reserve(n), resize_for_overwrite(n) (the token's prepare),
//   clear() (wipes), shrink_to_fit(): every growth allocates the new buffer, copies, wipes the old
//   one, then deallocates it; a throwing allocation leaves the value as it was.
```
  Every wipe is `secure::erase_secret` over the bytes before `deallocate` (the whole capacity, not
  the size). The allocating members are not `noexcept`. `test/support/wipe_recorder.hpp`: defines
  `webcpp::secure::test::wipe_record` recording each wipe's address, size and whether it read zero,
  for a program built with `<define>WEBCPP_SECURE_TEST_WIPE_RECORD`.

- [ ] **Step 1: Write the failing tests.**
  - `secret_fixed_test.cpp` (with the wipe seam): `secret_text<64>` and `secret_bytes<32>` are
    not copyable (`!std::is_copy_constructible_v`), are movable; a move leaves the source size 0
    and records one wipe of its storage; `clone()` equals; destruction in placement storage
    records one wipe of the object's storage, zero at the record (the spec's scenario's "after its
    destruction its storage reads zero through the test seam").
  - `secret_heap_test.cpp`: with `wipe_checking_allocator`: a `basic_secret_byte_vector` given 32
    bytes, then appended past its capacity twice, then destroyed: three deallocations, every
    buffer zero at its deallocation; the same for `basic_secret_string`; `shrink_to_fit` and
    `clear` wipe; a move between unequal `non_propagating_allocator`s copies into the target's
    memory and wipes the source's buffer; `secret_string` is
    `basic_secret_string<std::allocator<char>>` (`std::is_same_v`, the spec's scenario "The
    approved spelling is unchanged").
  - `allocator_test.cpp` gains `codecs::pmr::secret_byte_vector` and `codecs::pmr::secret_string`
    over the arena: the arena records, the global counter does not.
  - `allocator_throw_test.cpp` gains: a `basic_secret_byte_vector<throwing_allocator<std::uint8_t>>`
    holding 16 bytes whose growth throws keeps its 16 bytes, and the new buffer, if one was
    allocated, is deallocated zero.
  - `allocation_test.cpp` gains the fixed secret types; `noexcept_test.cpp` gains `noexcept` of
    the fixed secret types' members and of the heap types' move constructor, `!noexcept` of
    `append`, `reserve`, `clone`.
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/codecs/test//secret_heap`.
- [ ] **Step 3: Write `secret_types.hpp`.**
- [ ] **Step 4: Run** the five local lanes over `libs/codecs/test`. Expected: pass.
- [ ] **Step 5: Commit, lint.** `codecs: the secret results, in place and on the heap with any allocator, every buffer wiped before it is returned`. Lint step.

---

### Task 6: Secret operations

Model tier: most capable. Covers tasks.md 2.5's operations.

**Files:**
- Create: `include/webcpp/codecs/detail/core/secrecy.hpp`; `test/support/timing_seam.hpp`,
  `test/support/timing_dit.hpp` (secure's, `timing_library = "codecs"`, namespace
  `webcpp::codecs::test`, `#define WEBCPP_SECURE_TIMING_ENTERED(where) (::webcpp::codecs::test::timing_entered(where))`),
  `test/secret_operation_test.cpp`, `test/timing_test.cpp`
- Modify: `detail/core/operations.hpp`, `detail/core/tokens.hpp` (`tokens::secret`),
  `test/Jamfile`, `test/allocator_test.cpp`, `test/allocator_throw_test.cpp`,
  `test/allocation_test.cpp`, `test/noexcept_test.cpp`, `codecs.hpp`

**Interfaces:**
- Consumes: Tasks 3 to 5; secure's `timing_guard`, `secret<N>`, `erase_secret`.
- Produces:

```cpp
namespace webcpp::codecs {
template <class T> struct is_secret : std::false_type {};
template <class T> inline constexpr bool is_secret_v = is_secret<std::remove_cvref_t<T>>::value;
template <std::size_t N> struct is_secret<secure::secret<N>> : std::true_type {};
template <std::size_t N> struct fixed_byte_storage<secure::secret<N>>;   // writable() through secret's
template <std::size_t N> struct is_secret<secret_text<N>> : std::true_type {};   // and secret_bytes,
template <class A> struct is_secret<basic_secret_string<A>> : std::true_type {};  // the heap types
namespace tokens {
template <class Allocator = std::allocator<char>> struct secret_t {
    static constexpr bool secret = true;
    Allocator allocator;
    template <class Other> constexpr secret_t<Other> operator()(Other const& other) const noexcept;
};
inline constexpr secret_t<> secret{};
}
namespace detail {
template <class Format, class Value, class Token> inline constexpr bool secret_operation_v = /* D10 */;
}
}
```
  A secret operation (D10): returns D9's secret column; holds `secure::timing_guard const timing_scope{true};`
  in the core's function that runs it (the codec runs inside it), and a public one holds none
  (B11); every temporary of the core (a typed decode's buffer before it is moved into the result)
  is wiped by `secure::erase_secret` through a scope guard, also when an allocation throws.
  `tokens::secret` gives the fixed form when the bound is static (ignoring its allocator), else
  `basic_secret_string<A>` or `basic_secret_byte_vector<A>`.

- [ ] **Step 1: Write the failing tests.**
  - `secret_operation_test.cpp` (wipe seam defined): a test type `key32` with `is_secret` and a
    static `size()` of 32 encodes with `letters` to `result<secret_text<64>>` (the spec's scenario
    "A secret type encodes to a wiped text", here on `letters`; Task 13 adds hex's);
    `encode(letters, secure::secret<32>)` is `result<secret_text<64>>`;
    `decode<secure::secret<32>>(letters, text)` gives the secret and records the wipe of its
    temporary; `decode<secret_bytes<32>>(letters, text)` is secret; `decode(letters, text, tokens::secret)`
    of a run-time text is `result<secret_byte_vector>`; of a `text<64>` `result<secret_bytes<32>>`;
    a value codec with `secret = true` (a `be16` variant of the test's own) gives `secret_bytes<2>`;
    the counting `operator new` sees no allocation in the fixed secret forms.
  - `timing_test.cpp` (seam first): encoding `key32` with `letters` raises `timing_entries` by
    exactly one and `timing_first_entry` names codecs' `encode`; encoding public bytes raises it
    by none (the spec's scenario "A secret operation sets DIT through secure", here on `letters`;
    Task 13 adds hex's); where `WEBCPP_SECURE_TIMING_COVERED` and `secure::cpu_has_dit()`, DIT
    reads set inside a value codec of the test's own that records `secure::dit_is_set()` during a
    secret encode, and clear after it.
  - `allocator_test.cpp` gains `tokens::secret(std::pmr::polymorphic_allocator<char>{&arena})`;
    `allocator_throw_test.cpp` gains `tokens::secret(throwing)` on a secret encode: the exception
    reaches the test and every buffer it had allocated was deallocated zero;
    `noexcept_test.cpp` gains the fixed secret forms (`noexcept`) and the heap ones (`!noexcept`).
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/codecs/test//secret_operation`.
- [ ] **Step 3: Write `secrecy.hpp`, `tokens::secret` and the secret paths** of `operations.hpp`.
- [ ] **Step 4: Run** the five local lanes over `libs/codecs/test`. Expected: pass; on this Mac
  (arm64, FEAT_DIT) the DIT check runs.
- [ ] **Step 5: Commit, lint.** `codecs: secret operations, by the value's type, the value codec, the token or the requested type, under secure's guard, every temporary wiped`. Lint step.

---

### Task 7: Composition: `over`

Model tier: standard. Covers tasks.md 2.6. Ends with MSVC checkpoint 1.

**Files:**
- Create: `include/webcpp/codecs/detail/core/over.hpp`; `test/over_test.cpp`
- Modify: `test/Jamfile`, `test/allocator_test.cpp`, `test/allocator_throw_test.cpp`,
  `test/allocation_test.cpp`, `test/noexcept_test.cpp`, `codecs.hpp`

**Interfaces:**
- Consumes: Tasks 2 to 6.
- Produces:

```cpp
namespace webcpp::codecs {
template <format Outer, class Inner, class Allocator = std::allocator<std::uint8_t>>
struct over {
    Outer outer;
    Inner inner;
    Allocator allocator;   // used for the heap intermediate alone
    static constexpr std::string_view name = /* Outer::name, " over ", Inner::name, in a static array */;
};
template <class Outer, class Inner> over(Outer, Inner) -> over<Outer, Inner>;
template <class Outer, class Inner, class Allocator> over(Outer, Inner, Allocator) -> over<Outer, Inner, Allocator>;
template <class Outer, class Inner, class Allocator> struct codec<over<Outer, Inner, Allocator>>;
}
```
  `over` is a format through `codec<over<...>>` (and a value codec's `over` through
  `value_codec<over<...>, Value>`), whose bounds compose the links'. Its intermediate is in place
  (`std::array`) when the links' bound is static, else from `allocator`; it is wiped when the
  chain is secret. Its exact `encoded_size` and `decoded_size` run the inner link into the
  intermediate (ruling R3): with a heap intermediate they allocate, so those, and `over`'s
  encode and decode with a heap intermediate, are not `noexcept`; with a static bound they are
  `noexcept` and allocate nothing. A chain is constant time when both links are, secret when any
  link's operation is.

- [ ] **Step 1: Write the failing tests** (`over_test.cpp`): `over{letters, letters}` has `name`
  "letters over letters"; 16 bytes encode to the letters of the letters (64 characters) and
  decode back, with no allocation for a `std::array` input (the spec's scenario "Hex over base64",
  here on test formats; Task 16 adds the real one); `over{letters, be16}` encodes `number{0x1234}`
  to `"bcde"` and decodes back; a secret chain (`key32` inside) gives `secret_text<128>` and
  records the wipe of its intermediate; `over{letters, letters, std::pmr::polymorphic_allocator<std::uint8_t>{&arena}}`
  on a `std::vector` input takes its intermediate from the arena (allocator_test row);
  `allocator_throw_test.cpp` row: a throwing intermediate allocation on a secret chain leaves no
  unwiped buffer; `noexcept_test.cpp` rows for both intermediates.
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/codecs/test//over`.
- [ ] **Step 3: Write `over.hpp`.**
- [ ] **Step 4: Run** the five local lanes over `libs/codecs/test`. Expected: pass.
- [ ] **Step 5: Commit, lint.** `codecs: over, a format of two links, its intermediate in place or from its allocator and wiped when secret`. Lint step.
- [ ] **Step 6: MSVC checkpoint 1.** After `$W/codecs/refresh-tree.sh`: x64 debug on 14.3 and 14.5
  over `libs/codecs/test`. Expected: `new failures:` empty, no warning at `/W4 /WX`. A failure is
  fixed in this task's area, committed, and the checkpoint re-run.

---

### Task 8: The transformer contract and the toy media types

Model tier: most capable (the contract of all of webcpp). Covers tasks.md 2.8, 2.9's types.

**Files:**
- Create: `include/webcpp/codecs/detail/core/transformer.hpp`; `test/support/toy_media.hpp`,
  `test/support/doubler.hpp`, `test/transformer_test.cpp`, `test/toy_media_test.cpp`
- Modify: `test/Jamfile`, `test/allocation_test.cpp`, `codecs.hpp`

**Interfaces:**
- Produces (D17, D18, verbatim):

```cpp
namespace webcpp::codecs {
namespace detail { template <class T> concept transformer_types = /* D17 */; }
template <class T> concept one_shot_transformer = /* D17 */;
template <class T> concept stream_transformer = /* D17 */;
enum class flow : unsigned char { needs_input = 1, output_pending = 2, finished = 3 };
struct step { std::size_t count; codecs::flow flow; };
template <std::size_t N> struct capacity_t { static constexpr std::size_t value = N; };
template <std::size_t N> inline constexpr capacity_t<N> capacity{};
struct secret_operation_t {};
inline constexpr secret_operation_t secret_operation{};
template <class T> inline constexpr bool is_constant_time_v = /* T::constant_time when present, else false */;
template <class Element> inline constexpr std::size_t default_capacity_v =
    sizeof(Element) >= 512 ? 1 : 512 / sizeof(Element);   // B32
namespace detail {
template <class From, class To> concept compatible_elements = /* D19 */;
template <class T> concept has_max_output_size = /* T::max_output_size(std::size_t) */;
template <class T> concept has_constant_max_output_size = /* usable in a constant expression */;
}
}
// test/support/toy_media.hpp, namespace webcpp::codecs::test:
// struct packet { std::uint32_t index; std::uint8_t frames; };   // frames: 0, 1 or 2
// struct frame { std::uint32_t index; std::array<std::uint16_t, 4> pixels; };
// struct image { std::uint32_t index; std::uint64_t checksum; };
// class packets_to_frames: a stream_transformer of packet to frame, stateful: each packet yields
//   `frames` frames whose index is the packet's index times 2 plus their rank, pixels
//   {index, index + 1, index + 2, index + 3}, and holds the last frame back until the next packet or
//   flush (a B-frame's reordering): frames come out in index order;
// struct frame_to_bytes: one-shot, frame to std::uint8_t, writes 2 + (index % 3) bytes
//   (the index's low byte, then pixels' low bytes), no max_output_size (variable);
// struct frame_to_bytes_bounded: the same with static constexpr max_output_size(n) = 4 * n;
// struct frame_to_image: one-shot, frame to image, one image a frame,
//   static constexpr max_output_size(n) = n.
```

- [ ] **Step 1: Write the failing tests.**
  - `transformer_test.cpp`: a stream transformer of the test's own, `test::doubler` in
    `support/doubler.hpp`, which Task 9 also uses (char to char,
    writes each character twice, holds the second when the output had room for one; its pending
    state one character): `stream_transformer<doubler>`, `!one_shot_transformer<doubler>`; the
    protocol's states (D18): starts in `needs_input`; `send("ab")` gives `{2, output_pending}`;
    a second `send` gives `{0, output_pending}`; `receive` into a span of 3 gives `{3, output_pending}`
    with "aab"; into 8 gives `{1, needs_input}` with "b"; `receive` of an empty span gives
    `{0, state}`; `flush()` gives `finished`; `send` after it `{0, finished}`; a second `flush`
    returns the state; `reset()` returns to `needs_input` and `send` is accepted;
    `is_constant_time_v<doubler>` is false and true for a type with `constant_time = true`;
    `default_capacity_v<char> == 512`, `default_capacity_v<std::uint32_t> == 128`,
    `default_capacity_v<std::array<char, 1024>> == 1`; `flow` is never an `error_code`
    (`!boost::system::is_error_code_enum<flow>::value`).
  - `toy_media_test.cpp`: `stream_transformer<test::packets_to_frames>`,
    `one_shot_transformer<test::frame_to_bytes>`, `one_shot_transformer<test::frame_to_image>`;
    five packets with frames {1, 0, 2, 1, 2} streamed one a send, received one frame a receive,
    give frames 0, 4, 5, 6, 8, 9 in order (the hold-back delays frame 9 until `flush`); the one-shot
    transformers' outputs for frame 4.
  - `allocation_test.cpp` gains the toy transformers' calls (no allocation).
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/codecs/test//transformer`.
- [ ] **Step 3: Write `transformer.hpp`.**
- [ ] **Step 4: Run** the five local lanes over `libs/codecs/test`. Expected: pass.
- [ ] **Step 5: Commit, lint.** `codecs: the conversion contract, one-shot and stream transformers of any data, the flow and the toy media types that prove it`. Lint step.

---

### Task 9: `pipe` and `drain`

Model tier: most capable. Covers tasks.md 2.10 (public; secrecy in Task 12).

**Files:**
- Create: `include/webcpp/codecs/detail/core/pipe.hpp`; `test/pipe_test.cpp`,
  `test/drain_test.cpp`, `test/messages/pipe_incompatible/`, `test/messages/pipe_one_shot/`
- Modify: `test/Jamfile`, `test/messages/Jamfile`, `test/allocation_test.cpp`,
  `test/noexcept_test.cpp`, `codecs.hpp`

**Interfaces:**
- Consumes: Task 8.
- Produces:

```cpp
namespace webcpp::codecs {
template <stream_transformer First, stream_transformer Second, std::size_t Capacity>
class piped;    // input_type First::input_type, output_type Second::output_type; constant_time
                // when both are; every member noexcept; moved-from is reset
template <class First, class Second>
[[nodiscard]] auto pipe(First first, Second second) noexcept;   // Capacity default_capacity_v
template <class First, class Second, std::size_t N>
[[nodiscard]] auto pipe(First first, Second second, capacity_t<N>) noexcept;
template <class First, class Second, class Third, class... Rest>
[[nodiscard]] auto pipe(First first, Second second, Third third, Rest... rest) noexcept;  // left fold
template <stream_transformer T, class Sink>
[[nodiscard]] result<flow> drain(T& transformer, Sink&& sink);   // noexcept when the sink is
template <stream_transformer T, class Sink, std::size_t N>
[[nodiscard]] result<flow> drain(T& transformer, Sink&& sink, capacity_t<N>);
template <stream_transformer T, class Sink>
[[nodiscard]] result<flow> drain(T& transformer, Sink&& sink, std::span<typename T::output_type> buffer);
}
```
  `pipe`'s refusals, in its body: `static_assert(stream_transformer<First> && stream_transformer<Second>, "webcpp::codecs: pipe and drain take stream transformers; make a one-shot transformer one with codecs::each (per item) or codecs::buffered (accumulating)");`
  then `static_assert(detail::compatible_elements<typename First::output_type, typename Second::input_type>, "webcpp::codecs: the first transformer's output_type is not the second's input_type");`
  (the requirement line names both types, ruling R2); `drain` holds the first. The pipe's
  algorithm is D19's: `receive` moves `first`'s output into the intermediate, sends it to
  `second`, and receives `second`'s output into the caller's span while it has room; the first
  error of either is the pipe's and is returned by every later call until `reset`. A sink
  returns `void` or `result<void>`; its error stops the drain and is returned.

- [ ] **Step 1: Write the failing tests.**
  - `pipe_test.cpp`: `pipe(doubler, doubler)` quadruples each character, for every input split
    into chunks of 1, 2 and 7, and output spans of 1 and 1024; `pipe(a, b, capacity<1>)` the same
    (the intermediate of one element); `pipe(a, b, c)` is `piped<piped<A, B, 512>, C, 512>`;
    `compatible_elements<char, std::uint8_t>` and `<std::byte, char>` hold, `<char, std::uint16_t>`
    does not; an error transformer of the test's own (`failing`, which reports
    `invalid_character` at `flush`) as `second` makes the pipe return it, then again on every call
    until `reset`; a moved-from pipe, after a move mid-stream, converts a new input from the
    start (Review Focus 5); the toy `pipe(packets_to_frames, each(...))` waits for Task 10.
  - `drain_test.cpp`: `drain` stops at `needs_input` after a send and at `finished` after
    `flush`; the sink sees non-empty pieces whose concatenation is the output; with `capacity<3>`
    pieces are at most 3; with a caller's span of 5, at most 5; a sink that returns an error at its
    second piece stops the drain, which returns that error, and is not called again (the spec's
    scenario).
  - `messages/pipe_incompatible`: `pipe(doubler, test::packets_to_frames{})`, expected error the
    requirement line `detail::compatible_elements<char, webcpp::codecs::test::packet>`.
    `messages/pipe_one_shot`: `pipe(doubler, test::frame_to_image{})`, the first message.
  - `allocation_test.cpp`: `pipe` and `drain` after construction allocate nothing;
    `noexcept_test.cpp`: `piped`'s members and `drain` with a `noexcept` sink are `noexcept`.
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/codecs/test//pipe`.
- [ ] **Step 3: Write `pipe.hpp`.**
- [ ] **Step 4: Run** the five local lanes over `libs/codecs/test`. Expected: pass.
- [ ] **Step 5: Commit, lint.** `codecs: pipe and drain, composed by element types alone, in place, with their refusals`. Lint step.

---

### Task 10: `each` and `buffered`

Model tier: most capable. Covers tasks.md 2.11 (public; secrecy in Task 12).

**Files:**
- Create: `include/webcpp/codecs/detail/core/adapters.hpp`; `test/each_test.cpp`,
  `test/buffered_test.cpp`, `test/messages/each_capacity_too_small/`,
  `test/messages/buffered_without_bound/`
- Modify: `test/toy_media_test.cpp`, `test/Jamfile`, `test/messages/Jamfile`,
  `test/allocator_test.cpp`, `test/allocator_throw_test.cpp`, `test/allocation_test.cpp`,
  `test/noexcept_test.cpp`, `codecs.hpp`

**Interfaces:**
- Consumes: Tasks 8, 9.
- Produces (D19, D22):

```cpp
namespace webcpp::codecs {
template <one_shot_transformer T, class Storage = std::allocator<typename T::output_type>>
class each;      // + [[nodiscard]] std::size_t completed_items() const noexcept;
template <one_shot_transformer T, class Storage = std::allocator<typename T::input_type>>
class buffered;
template <class T> each(T) -> each<T>;
template <class T, std::size_t N> each(T, capacity_t<N>) -> each<T, capacity_t<N>>;
template <class T, class Allocator> each(T, Allocator) -> each<T, Allocator>;
// buffered: the same three guides
}
```
  `each` and `buffered` with `capacity_t<N>` allocate nothing and every member is `noexcept`;
  with an allocator, construction, `send`, `receive` and `flush` may allocate and are not
  `noexcept`, and a `send` that throws accepts nothing. `each<T, capacity_t<N>>` holds
  `static_assert(detail::has_constant_max_output_size<T> && N >= T::max_output_size(1), "webcpp::codecs: each(transformer, capacity<N>) needs T::max_output_size(1) as a constant expression and N >= it; declare max_output_size, raise N, or pass an allocator");`
  `buffered<T, capacity_t<N>>`: `static_assert(detail::has_constant_max_output_size<T>, "webcpp::codecs: buffered(transformer, capacity<N>) needs T::max_output_size(N) as a constant expression; declare it, or pass an allocator");`
  An input past `N` is accepted, counted, and `flush` reports `input_too_long`. The heap forms
  grow by `output_size`, then `max_output_size`, then doubling while `transform` reports
  `output_too_small` (D19). The allocator is rebound through `std::allocator_traits` for the
  other element.

- [ ] **Step 1: Write the failing tests.**
  - `each_test.cpp`: five frames through `each(frame_to_image)` into a span of one image a
    receive give five images in order (the spec's scenario "Per item"); `each(frame_to_bytes_bounded, capacity<64>)`
    into spans of 3 bytes gives each frame's bytes, no receive mixing two frames, and
    `completed_items()` counting 1 to 5 at the boundaries; `flush` after the last item gives
    `finished` at once; an item whose `transform` fails is reported by the receive that
    transforms it; `each(frame_to_bytes, std::pmr::polymorphic_allocator<std::uint8_t>{&arena})`
    (no constant bound) works and the arena records; a moved-from `each` restarts.
  - `buffered_test.cpp`: `buffered(letters_one_shot{}, capacity<64>)` (a one-shot transformer
    of `std::uint8_t` to `char` over `letters`' codec, written in the test,
    `static constexpr max_output_size(n) = 2 * n`) over 40 bytes in chunks of 7:
    every receive before `flush` gives nothing, the output after `flush` equals the one-shot form,
    no allocation counted (the spec's scenario "Accumulating", here on `letters`; Task 19 adds
    base58's); 65 bytes into `capacity<64>` give `input_too_long` at `flush`; the heap form with
    the arena; a moved-from `buffered` restarts.
  - `toy_media_test.cpp` gains `pipe(packets_to_frames, each(frame_to_image, capacity<1>))`
    (frames to images through a pipe, no allocation).
  - `messages/each_capacity_too_small`: `each(frame_to_bytes_bounded{}, capacity<2>)`;
    `messages/buffered_without_bound`: `buffered(frame_to_bytes{}, capacity<8>)`.
  - `allocator_throw_test.cpp`: `buffered` and `each` with `throwing_allocator`: a throwing
    `send` accepts nothing and the stream converts the same input after the exception; a
    throwing `flush` leaves it resettable.
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/codecs/test//each`.
- [ ] **Step 3: Write `adapters.hpp`.**
- [ ] **Step 4: Run** the five local lanes over `libs/codecs/test`. Expected: pass.
- [ ] **Step 5: Commit, lint.** `codecs: each and buffered, a one-shot transformer as a stream per item or accumulating, in place or with an allocator`. Lint step.

---

### Task 11: Formats as transformers: `stream_codec`, `encoder`, `decoder`

Model tier: most capable (B23, B43, B44, the protocol's error rules). Covers tasks.md 2.12.

**Files:**
- Create: `include/webcpp/codecs/detail/core/format_transformer.hpp`;
  `test/support/chunkings.hpp`, `test/format_transformer_test.cpp`,
  `test/messages/encoder_of_value_format/`, `test/messages/capacity_without_hold/`,
  `test/messages/drain_of_one_shot/`
- Modify: `test/support/letters.hpp` (its `stream_codec`, and a configurable variant), 
  `test/Jamfile`, `test/messages/Jamfile`, `test/allocation_test.cpp`, `test/noexcept_test.cpp`,
  `codecs.hpp`

**Interfaces:**
- Consumes: Tasks 2, 7 to 10.
- Produces (D20):

```cpp
namespace webcpp::codecs {
struct stream_options { bool secret = false; std::size_t capacity = 0; };   // structural
template <class Format> struct stream_codec;    // declared, never defined
// a specialization: template <stream_options Options> class encoder; ... decoder;
//   each a stream_transformer constructed from Format const&; a decoder that holds its input
//   declares static constexpr bool holds = true and takes Options.capacity (0: its default)
template <class Format, stream_options Options> class format_encoder;  // std::uint8_t -> char
template <class Format, stream_options Options> class format_decoder;  // char -> std::uint8_t
template <format F> [[nodiscard]] auto encoder(F const& format) noexcept;
template <format F> [[nodiscard]] auto encoder(F const& format, secret_operation_t) noexcept;
template <format F> [[nodiscard]] auto decoder(F const& format) noexcept;
template <format F> [[nodiscard]] auto decoder(F const& format, secret_operation_t) noexcept;
template <format F, std::size_t N> [[nodiscard]] auto decoder(F const& format, capacity_t<N>) noexcept;
template <format F, std::size_t N> [[nodiscard]] auto decoder(F const& format, secret_operation_t, capacity_t<N>) noexcept;
template <format F, std::size_t N> [[nodiscard]] auto decoder(F const& format, capacity_t<N>, secret_operation_t) noexcept;
}
// test/support/chunkings.hpp: for_each_chunking(std::span<T const>, callback) calls back with every
// split into two and three chunks, chunks of one element, and 32 random chunkings
// (std::mt19937_64{20261126}); stream_whole(transformer, chunks, output_span_size) -> result<std::vector<output_type>>.
```
  `format_encoder` is a `one_shot_transformer` always (`transform` is `codec<F>::encode` into the
  span, `max_output_size` is `codec<F>::max_encoded_size`, `output_size(input)` is
  `codec<F>::encoded_size`) and a `stream_transformer` through members constrained on
  `stream_codec<F>` being specialized; its `constant_time` is `codec<F>::constant_time`. It
  forwards `human_readable_part()` and `label()` when the stream decoder has them (B39).
  `encoder(over{outer, inner})` streams through a held `pipe(encoder(inner), encoder(outer))`
  when both links stream, and `decoder` through `pipe(decoder(outer), decoder(inner))` (B43).
  Refusals: `encoder` and `decoder` of a value codec's format:
  `"webcpp::codecs: a value codec's format has no transformer; typed values are converted whole by codecs::encode and codecs::decode"`;
  `decoder(format, capacity<N>)` of a format whose decoder does not hold:
  `"webcpp::codecs: codecs::capacity<N> sets the hold of a decoder that holds its input, as bech32's; this format's decoder holds nothing"`.
  The error rules every `stream_codec` keeps (D18, B23, B44), which this task's test pins on
  `letters` and every format task on its own: a configuration fault is reported by the first
  call; data faults after `flush` by the first call that processed the whole input, the
  one-shot form's error; that call writes nothing; after an error every call returns it until
  `reset`.
  `letters`' `stream_codec`: the encoder holds one letter the output had no room for; the decoder
  holds one letter of a pair and the error mask. The configurable variant, `letters_t` with a
  `bool configured_fault` member set by `letters(true)`, reports `invalid_prefix` before any data.

- [ ] **Step 1: Write the failing tests** (`format_transformer_test.cpp`):
  `one_shot_transformer<decltype(encoder(letters))>` and `stream_transformer<...>`;
  `test::whole_letters` (in `support/letters.hpp`: `letters`' codec, under the name
  "whole_letters", with no `stream_codec`) gives a one-shot transformer only
  (`!stream_transformer`); `encoder(letters)` over every chunking of 0, 1, 31, 32, 33 and 1000
  random bytes, with output spans of 1 and 1024, equals `encode(letters, bytes)`; `decoder` the
  same over valid texts and over invalid ones (`"abq"` split everywhere: `invalid_character`
  after `flush`, the one-shot's error); `send` 64 bytes then 4 more before any receive gives
  `{64, output_pending}` then `{0, output_pending}` (the spec's scenario, here on `letters`; Task
  13 adds hex's); a decoder sent 4000 valid letters and drained, then 96 letters whose last is
  `z`, flushed, and received into a span of 1024 returns `invalid_character` with the span
  unchanged (B44, the spec's scenario on `letters`; Task 16 adds base64's); the configured
  fault is reported by the first `send`, before data, in both forms (B23); after an error both
  receives return it and after `reset` a valid text decodes; `encoder(over{letters, letters})` is
  a stream transformer equal to the one-shot `over` for every chunking; `encoder(over{letters, be16})`
  stops the build (a `requires` probe is false); a moved-from encoder restarts.
  Messages: `encoder_of_value_format` (`encoder(test::be16)`), `capacity_without_hold`
  (`decoder(test::letters, capacity<8>)`), `drain_of_one_shot` (`drain(encoder(test::whole_letters), sink)`,
  the `pipe` message of Task 9). `allocation_test.cpp`: every stream call allocates nothing.
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/codecs/test//format_transformer`.
- [ ] **Step 3: Write `format_transformer.hpp`** and `letters`' `stream_codec`.
- [ ] **Step 4: Run** the five local lanes over `libs/codecs/test`. Expected: pass.
- [ ] **Step 5: Commit, lint.** `codecs: encoder and decoder, a format's one-shot transformer always and its stream through stream_codec, with the protocol's error rules`. Lint step.

---

### Task 12: Secret streams

Model tier: most capable. Covers tasks.md 2.13 and D21's secrecy. Ends with MSVC checkpoint 2.

**Files:**
- Create: `test/secret_stream_test.cpp`
- Modify: `detail/core/pipe.hpp`, `detail/core/adapters.hpp`,
  `detail/core/format_transformer.hpp`, `test/support/letters.hpp` (its stream codec wipes its
  pending state when `Options.secret`), `test/Jamfile`, `test/allocation_test.cpp`

**Interfaces:**
- Produces: `is_secret<format_encoder<F, O>>` and `is_secret<format_decoder<F, O>>` true when
  `O.secret`; `is_secret<piped<A, B, N>>` when either part is; `is_secret<each<T, S>>` and
  `is_secret<buffered<T, S>>` when `T` is. A secret transformer is move-only; each of its
  public calls holds `secure::timing_guard const timing_scope{true};` (nesting with its parts');
  `reset`, the destructor and the moved-from object wipe its pending state, `pipe`'s
  intermediate, `buffered`'s and `each`'s storage with `secure::erase_secret`; `drain` wipes its
  buffer before it returns when the transformer is secret. A `stream_codec` sees `Options.secret`
  and wipes its own carries.

- [ ] **Step 1: Write the failing tests** (`secret_stream_test.cpp`, both seams first, a probe
  transformer of the test's own, `dit_probe` (`std::uint8_t` to `std::uint8_t`, copies, records
  `secure::dit_is_set()` in each call, `is_secret` specialized)):
  - `pipe(encoder(letters, secret_operation), encoder(letters, secret_operation))` over 31 bytes:
    `timing_entries` grows by at least one per call of the pipe, `std::is_copy_constructible_v`
    is false; where `WEBCPP_SECURE_TIMING_COVERED` and `secure::cpu_has_dit()`,
    `pipe(dit_probe, dit_probe)` records DIT set in every call and `secure::dit_is_set()` is clear
    after each (the "count back to zero" of D15, ruling R4); `each` and `buffered` over secret
    parts the same;
  - 31 secret bytes into a secret encoder of `letters` with output spans of one letter (leaving
    one letter pending), then a move, `reset` of the target and destruction of both: the wipe
    seam records the pending state's wipe in the source after the move, at `reset` and at
    destruction (the spec's scenario "A secret stream's state is wiped", here on `letters`; Task
    16 adds base64's); `pipe`'s intermediate, `buffered`'s storage and `drain`'s buffer are
    recorded wiped likewise; a moved-from secret encoder restarts (Review Focus 5).
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/codecs/test//secret_stream`.
- [ ] **Step 3: Implement** the secrecy of the four transformers and `drain`.
- [ ] **Step 4: Run** the five local lanes over `libs/codecs/test`. Expected: pass.
- [ ] **Step 5: Commit, lint.** `codecs: secret streams, move-only, a guard in every call nesting with their parts', their pending state wiped on reset, move and destruction`. Lint step.
- [ ] **Step 6: MSVC checkpoint 2.** x64 debug on 14.3 and 14.5 over `libs/codecs/test`, and
  arm64 debug on 14.5 over `libs/codecs/test//timing libs/codecs/test//secret_stream libs/codecs/test//secret_operation`.
  Expected: `new failures:` empty; on arm64 the DIT checks run.

---

### Task 13: hex

Model tier: standard (the first real format sets the pattern). Covers tasks.md 3.1.

**Files:**
- Create: `include/webcpp/codecs/hex.hpp`, `include/webcpp/codecs/detail/formats/hex.hpp`;
  `test/hex_test.cpp`, `test/hex_stream_test.cpp`, `test/messages/refused_pair_hex/`,
  `test/messages/pipe_char_to_packet/`
- Modify: `test/toy_media_test.cpp`, `test/secret_operation_test.cpp`, `test/timing_test.cpp`,
  `test/format_transformer_test.cpp`, `test/Jamfile` (its headers-alone list gains
  `codecs/hex.hpp codecs/detail/formats/*.hpp`), `test/messages/Jamfile`,
  `test/allocation_test.cpp`

**Interfaces:**
- Produces:

```cpp
namespace webcpp::codecs::formats {
enum class letter_case : unsigned char { lower = 1, upper = 2 };
struct hex_t {
    static constexpr std::string_view name = "hex";
    letter_case written_case = letter_case::lower;
    [[nodiscard]] constexpr hex_t operator()(letter_case chosen) const noexcept;
};
inline constexpr hex_t hex{};
}
// codec<formats::hex_t>: constant_time = true; max_encoded_size(n) = 2n (saturating),
// max_decoded_size(n) = n / 2; stream_codec<formats::hex_t> (D20's table).
```
  The arithmetic is libsodium's `sodium_bin2hex` and `sodium_hex2bin` over secure's blocks: a
  nibble `v` to its character by `select(is_less_mask(v, 10), '0' + v, base + v - 10)` (`base`
  `'a'` or `'A'`, public); a character to its nibble by `is_in_range_mask` over `'0'..'9'`,
  `'a'..'f'` and `'A'..'F'` (each byte cast to `std::uint8_t` first, Review Focus 1), the error
  mask OR-accumulated and passed to `secure::declassify` before the one branch; an odd length is
  `invalid_length`, reported after the mask (B23: `invalid_character` wins).

- [ ] **Step 1: Write the failing tests.**
  - `hex_test.cpp`: RFC 4648 section 10's base16 vectors ("" -> "", "f" -> "66", ... "foobar" ->
    "666F6F626172") with `hex(letter_case::upper)`, lower case by default, each decoding back
    from either case and from mixed case (the spec's scenario); 32 bytes in 63 characters
    `output_too_small` (the spec's scenario "A short buffer"); `std::array<std::uint8_t, 32>`
    round trip as `text<64>` and `bytes<32>` with no allocation (the spec's scenario "A digest's
    hex with no heap"); `decode<std::array<std::uint8_t, 32>>` of 64 and of 62 digits (the spec's
    scenario); `boost::urls::string_token::append_to` (the spec's scenario "Boost.URL's token",
    the test's requirement naming `/webcpp/codecs//percent`); `tokens::append_to` of a
    `std::pmr::string` and `return_string(pmr)` over an arena (the spec's scenario "A pmr string
    token"); every one of the 256 byte values at the first and the second position of a pair:
    the verdict equals a plain table's (Review Focus 1); `"abc\n"` is `invalid_character`;
    decoding in place into the text's own buffer (Review Focus 4); empty input in each form
    (Review Focus 3); `max_encoded_size(SIZE_MAX) == SIZE_MAX`.
  - `hex_stream_test.cpp`: every vector and 1000 random bytes through `encoder(hex)` and
    `decoder(hex)` for every chunking (`chunkings.hpp`) equal the one-shot forms, errors
    included; `send` 64 bytes then 4 more (the spec's scenario "Send while output is pending");
    a finished encoder's `send` is `{0, finished}`, and a decoder whose `flush` reported
    `invalid_character` returns it twice and decodes after `reset` (the spec's scenario "After
    the end and after an error"); reading a "file" of 64 KiB in 4096-byte chunks into one buffer,
    sending each, draining into a fixed span before the next: equal to the one-shot form, no
    allocation (the spec's "A file ... with no heap", here on hex; Task 16 adds base64's).
  - `secret_operation_test.cpp` and `timing_test.cpp` gain the spec's scenarios on hex: `key32`
    encodes to `secret_text<64>`, whose storage reads zero through the wipe seam after its
    destruction; `secure::secret<32>` to `secret_text<64>` and back with
    `decode<secure::secret<32>>`, both secret, no heap; `decode<secret_bytes<32>>(formats::hex, text)`
    secret, its temporaries recorded wiped, no heap; one guard entered for the secret call, in
    codecs' function, none for the public one.
  - `toy_media_test.cpp` gains the spec's scenario "A toy media transformer satisfies the
    contract": `pipe(pipe(packets_to_frames, each(frame_to_bytes_bounded, capacity<16>)), encoder(hex))`
    compiles and five packets give the hex of the frames' bytes in order.
  - Messages: `refused_pair_hex` (`decode<std::chrono::seconds>(formats::hex, text)`, the
    requirement line names `webcpp::codecs::formats::hex_t`), `pipe_char_to_packet`
    (`pipe(encoder(formats::hex), test::packets_to_frames{})`, names `char` and
    `webcpp::codecs::test::packet`).
  - `allocation_test.cpp`: hex's buffer, fixed and secret fixed forms and its streams.
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/codecs/test//hex`.
- [ ] **Step 3: Write `hex.hpp`** (format, codec, stream codec; the arithmetic in
  `detail/formats/hex.hpp`, shared with no one).
- [ ] **Step 4: Run** the five local lanes over `libs/codecs/test`. Expected: pass.
- [ ] **Step 5: Commit, lint.** `codecs: hex, constant time, its stream, RFC 4648's base16 vectors`. Lint step.

---

### Task 14: The constant-time lane

Model tier: most capable (checkers' semantics, planted leaks, CI wiring). Covers tasks.md 4.1's
lane, over hex; each later format task adds its paths.

**Files (libs/codecs/test/constant_time/):**
- Create: `Jamfile`, `paths.hpp`, `ctgrind_test.cpp`, `ctgrind_planted_test.cpp`,
  `msan_test.cpp`, `msan_planted_test.cpp`, `dudect.hpp`, `dudect_test.cpp`,
  `dudect_planted_test.cpp`, `dudect_harness_test.cpp`, `dudect_judge.py`, `valgrind.mjs`,
  `msan_report.mjs`, `package.json`, `package-lock.json` (secure's lane copied, `secure` ->
  `codecs` in names, `webcpp-codecs-constant-time`)
- Create: `test/support/constant_time_marks.hpp` (secure's, namespace `webcpp::codecs::test`, O5)
- Modify: `libs/codecs/test/Jamfile` (`build-project constant_time ;`)
- Modify (superproject): `tools/ci/matrix.py` (`OWN_LANE_PACKAGES` gains
  `('codecs', 'constant-time', 'native'): ('valgrind', 'llvm-18', 'libclang-rt-18-dev')`),
  `tools/ci/matrix_test.py`, `.github/workflows/library.yml` (the "Judge dudect" step also for
  `matrix.library == 'codecs'`), `tools/test/codecs_dudect_judge_test.py` (secure's form)

**Interfaces:**
- Consumes: hex (Task 13), secret streams (Task 12), secure's `declassify` and blocks.
- Produces: the own lane `constant-time` of codecs; `paths.hpp`'s
  `template <class Checker> int format_paths()`, to which each format task adds its block.

- [ ] **Step 1: Write the lane, planted leak first.** `paths.hpp`: for hex, encode and decode of
  64 secret bytes (one-shot, buffer form and `secret_text`), the stream form in chunks of 7
  (fixed, public) with output spans of 5, every input marked secret with
  `Checker::mark_secret`; a decode's verdict reaches `Checker::verdict` only after
  `secure::declassify` (the library's own branch); an invalid text's error mask likewise.
  Planted, each `[[gnu::noinline]]`: `planted_hex` (a hex encode that indexes
  `"0123456789abcdef"[nibble]`), under `WEBCPP_TEST_CODECS_PLANTED_HEX`. `dudect_test.cpp`:
  hex decode of 64 characters (class 0: all `'0'`; class 1: random valid), hex encode (zeros vs
  random), each with the A/A control; `dudect_planted_test.cpp`: the planted hex, which must
  exceed the threshold. The Jamfile is secure's (CTGRIND, MSAN, DUDECT blocks, `webcpp.lane
  constant-time : ... : native ;`) with codecs' names and `WEBCPP_SECURE_CT_VALGRIND` /
  `WEBCPP_SECURE_CT_MSAN` as the defines (secure's `declassify` reads them).
- [ ] **Step 2: See the planted leak fail and the rest pass, natively on Linux.**
  `$W/heavy.sh codecs $W/codecs/ct-run/linux.sh codecs constant-time` (commit and refresh first).
  Expected: the lane exits 0: memcheck and MemorySanitizer pass on the paths and report
  `planted_hex` in its own frame; dudect below the threshold with its A/A control, the planted
  one above.
- [ ] **Step 3: On this Mac** (dudect only):
  `B2 toolset=clang libs/codecs/test/constant_time//dudect libs/codecs/test/constant_time//dudect_planted libs/codecs/test/constant_time//dudect_harness`.
  Expected: pass.
- [ ] **Step 4: The superproject's wiring.** `python3 tools/ci/matrix_test.py`,
  `python3 tools/test/codecs_dudect_judge_test.py`,
  `python3 tools/ci/matrix.py own-lanes --library codecs --user-config .local/user-config.jam`.
  Expected: pass.
- [ ] **Step 5: Commit, lint.** codecs: `codecs: the constant-time lane, memcheck, MemorySanitizer and dudect over hex, with a planted leak that must fail`; superproject: `ci: codecs' constant-time lane, its packages and dudect's judge`. Lint step.

---

### Task 15: The fuzz lane

Model tier: most capable (a lane webcpp has not had before, ruling R5). Covers tasks.md 4.2's
lane, over hex and `over`; each later format task adds its target.

**Files (libs/codecs/test/fuzz/):**
- Create: `Jamfile`, `fuzz.mjs`, `package.json`, `package-lock.json`, `target.hpp`,
  `hex_fuzz.cpp`, `over_fuzz.cpp`, `corpus/hex/*`, `corpus/over/*`
- Create: `test/support/fuzz_replay_main.cpp`
- Modify: `libs/codecs/test/Jamfile` (`build-project fuzz ;`)
- Modify (superproject): `tools/ci/matrix.py` (`('codecs', 'fuzz', 'native'): ('llvm-18', 'libclang-rt-18-dev')`),
  `tools/ci/matrix_test.py`

**Interfaces:**
- Produces: the own lane `fuzz`; `target.hpp`'s helpers, which every target uses:

```cpp
namespace webcpp::codecs::test {
// Decodes `input` as text one-shot (buffer form, no allocation counted), and as a stream split at
// the points the next input bytes choose; asserts both give the same bytes and error; if it
// decoded, encodes the bytes and asserts the text equals `input` (case folded where the format
// decodes either case). Aborts (__builtin_trap) on a mismatch.
template <class Format>
void check_decoder(Format const& format, std::span<std::uint8_t const> input, bool fold_case);
}
// each <format>_fuzz.cpp: extern "C" int LLVMFuzzerTestOneInput(std::uint8_t const*, std::size_t)
```
  No-heap: under libFuzzer, `__sanitizer_install_malloc_and_free_hooks` counts allocations inside
  the buffer form; in the replay build, `support/counting.hpp`. The Jamfile:

```jam
project : requirements <library>/webcpp/codecs//codecs ;
import webcpp regex ;
webcpp.targets native wasip2 wasip3 emscripten ;
webcpp.original node ;
# clang-on-linux: secure's test/constant_time/Jamfile rule, copied.
FUZZ = <cxxflags>-fsanitize=fuzzer,address,undefined <linkflags>-fsanitize=fuzzer,address,undefined
    <variant>release <debug-symbols>on <conditional>@clang-on-linux ;
path-constant FUZZ_CORPUS : corpus ;
.corpus = [ regex.replace $(FUZZ_CORPUS) "\\\\" "/" ] ;
# Each target is replayed on every lane, with exceptions on and off, over its
# corpus and 4096 inputs of a fixed xorshift stream: the assertions run
# everywhere with no fuzzing engine. libFuzzer runs it natively on Linux.
rule codecs-fuzz ( name )
{
    local replay = $(name)_fuzz.cpp ../support/fuzz_replay_main.cpp ;
    local data = <define>"\"WEBCPP_TEST_CODECS_FUZZ_CORPUS=\\\"$(.corpus)/$(name)\\\"\""
        [ webcpp.data $(FUZZ_CORPUS)/$(name) ] <dependency>[ glob corpus/$(name)/* ] ;
    webcpp.run $(name)_replay : $(replay) : $(data) ;
    webcpp.run $(name)_replay_no_exceptions : $(replay) : $(data) <exception-handling>off ;
    webcpp.drive $(name)_fuzz : $(name)_fuzz.cpp : $(FUZZ) : fuzz.mjs
      : --corpus $(FUZZ_CORPUS)/$(name) --seconds 60 : native ;
}
codecs-fuzz hex ;
codecs-fuzz over ;
webcpp.lane fuzz : hex_fuzz over_fuzz : native ;
```
  (the define's quoting is blake3_vectors' in `third_party/Jamfile`, chapter 8's form; the
  implementer checks it on Windows paths' backslashes.) `fuzz.mjs` runs the program with
  `-max_total_time=<seconds> -seed=20261126 -timeout=10 <a scratch copy of the corpus>` and passes
  with its exit status; a crash's input is printed in base64. `over_fuzz.cpp` fuzzes
  `over{formats::hex, formats::hex}`.

- [ ] **Step 1: Write the targets and the replay**; the corpus: hex's RFC vectors' texts, an odd
  text, a text with each invalid class, one file each.
- [ ] **Step 2: Run the replays** on the five local lanes
  (`libs/codecs/test/fuzz//hex_replay libs/codecs/test/fuzz//over_replay`). Expected: pass. Plant
  a defect (hex decode accepting `'g'` as 16) locally, see `hex_replay` fail, revert.
- [ ] **Step 3: The lane on Linux.** `$W/heavy.sh codecs $W/codecs/ct-run/linux.sh codecs fuzz`.
  Expected: both targets run their 60 seconds, exit 0.
- [ ] **Step 4: The superproject's wiring.** `python3 tools/ci/matrix_test.py`,
  `python3 tools/ci/matrix.py own-lanes --library codecs --user-config .local/user-config.jam`
  (two entries). Expected: pass.
- [ ] **Step 5: Commit, lint.** codecs: `codecs: the fuzz lane, libFuzzer on Linux and a replay on every lane, over hex and over`; superproject: `ci: codecs' fuzz lane and its packages`. Lint step.

---

### Tasks 16 to 21: the formats (one pattern)

Each format task writes, beside its own vectors and refusals, the same set of checks, which its
steps name as "the format checks":
- `<format>_test.cpp`: its vectors through the buffer, token, default and typed forms; every
  error of the spec's requirement for the format, one input each, and an input with two faults
  giving the lowest value (B23); every one of the 256 byte values in each position class against
  a plain table (Review Focus 1); in-place decode where the format allows it (Review Focus 4);
  empty input (Review Focus 3); its bounds saturating at `SIZE_MAX` (Review Focus 2);
  `codec<F>::constant_time` as the spec says.
- `<format>_stream_test.cpp`: every vector, valid and invalid, and 1000 random inputs, through
  its stream encoder and decoder for every chunking (`chunkings.hpp`), output spans of 1 and 1024,
  equal to the one-shot forms, errors after `flush` (B29); a configuration fault (where the
  format has one) by the first call in both forms (B23); a failing call writes nothing (B44); a
  secret encoder's and decoder's pending state recorded wiped on `reset`, move and destruction.
- `allocation_test.cpp`: its buffer, fixed, secret fixed and `tokens::fixed<N>` forms, and its
  stream encoder and decoder over 1 MiB of random bytes (or their text) in random chunks, nothing
  counted after construction.
- The constant-time lane: its block in `paths.hpp` (one-shot, and the stream made with
  `codecs::secret_operation` at fixed chunk sizes, every input secret, every verdict
  declassified) and its dudect case, the lane run on Linux
  (`ct-run/linux.sh codecs constant-time`, exit 0) and dudect on this Mac.
- The fuzz lane: `<format>_fuzz.cpp` (each name of the header its own target), its corpus, its
  `codecs-fuzz` line and `webcpp.lane fuzz` entry; replays on the five local lanes; the lane run
  on Linux (`ct-run/linux.sh codecs fuzz`, exit 0).
- `test/Jamfile`: its tests, and its public header in the headers-alone list.
- Runs: the five local lanes over `libs/codecs/test`; then the commit and the lint step.

### Task 16: base64 and base64url

Model tier: standard. Covers tasks.md 3.2.

**Files:** create `include/webcpp/codecs/base64.hpp`, `include/webcpp/codecs/detail/formats/base64.hpp`
(the 6-bit arithmetic, which armor reuses), `include/webcpp/codecs/detail/formats/options.hpp`
(`formats::padding`, shared with base32), `test/base64_test.cpp`, `test/base64_stream_test.cpp`,
`test/constant_time/` additions, `test/fuzz/base64_fuzz.cpp`, `test/fuzz/base64url_fuzz.cpp`,
corpora; modify `test/over_test.cpp`, `test/tokens_test.cpp`, `test/format_transformer_test.cpp`,
`test/secret_stream_test.cpp`, `test/Jamfile`, the lanes' Jamfiles.

**Interfaces:**

```cpp
namespace webcpp::codecs::formats {
enum class padding : unsigned char { written = 1, omitted = 2 };
struct base64_t {                    // base64url_t the same, name "base64url", padding omitted
    static constexpr std::string_view name = "base64";
    formats::padding padding_option = padding::written;
    [[nodiscard]] constexpr base64_t operator()(formats::padding chosen) const noexcept;
};
inline constexpr base64_t base64{};
inline constexpr base64url_t base64url{};
}
namespace webcpp::codecs::detail::base64_arithmetic {   // used by base64.hpp and armor.hpp
template <bool Url> constexpr std::uint8_t symbol_of(std::uint8_t six_bits) noexcept;
template <bool Url> constexpr std::uint8_t six_bits_of(std::uint8_t symbol, std::uint8_t& error_mask) noexcept;
}
```
  libsodium's `sodium_bin2base64` and `sodium_base642bin` arithmetic over secure's blocks.
  Decode is canonical (D13); with padding written the length is a multiple of 4
  (`invalid_length` otherwise), with padding omitted a length of 4k+1 is `invalid_length`.

- [ ] **Step 1: Write the failing tests:** the format checks, with RFC 4648 section 10's vectors
  both paddings, `{0xfb, 0xff}` as `"+/8="` and `"-_8"` (the spec's scenario), `"Zh=="`
  `invalid_padding` (the spec's scenario), `"Zm9v\n"` and `"Zm9v Zm9v"` `invalid_character`,
  `"Zm9"` with padding written `invalid_length`, a base64url character in base64
  `invalid_character`; `encoded_size(base64, "foob" as bytes)` 8 and `max_decoded_size(base64, "Zm9vYg==")`
  6 in a `static_assert`, the decode writing 4 (the spec's scenario "The exact size and the
  bound"); `tokens::fixed<54>{}` for 40 bytes `output_too_small` with no `prepare` (the spec's
  scenario); a `std::vector` input gives `result<std::string>` (the spec's scenario "A run-time
  input"); `over{hex, base64}` of 16 bytes is the hex of the base64 and allocates nothing (the
  spec's scenario "Hex over base64"); `pipe(encoder(base64), encoder(hex))` over 1000 random
  bytes in chunks of 7 drained into a `std::string` equals `encode(over{hex, base64}, bytes)`
  (the spec's scenario "A stream over equals the one-shot over"); the base64 decoder's B44
  scenario (4000 valid characters, then 96 whose last is `*`); the file of 64 KiB through
  `encoder(base64)` with no allocation (the spec's scenario "A file in base64 with no heap");
  31 secret bytes into `encoder(base64, secret_operation)` leaving one byte pending, then move,
  `reset` and destruction (the spec's scenario "A secret stream's state is wiped"); and the
  guard-nesting pipe of base64 and hex encoders (the spec's scenario "Guards nest in a secret
  pipe").
- [ ] **Step 2: Run, expect failure;** **Step 3: write the header;** **Step 4: run** the format
  checks' runs. Expected: pass.
- [ ] **Step 5: Commit, lint.** `codecs: base64 and base64url, constant time, canonical, their streams`. Lint step.

### Task 17: bech32 and bech32m

Model tier: most capable (the hold, the checksum by masks, the parts). Covers tasks.md 3.3.

**Files:** create `include/webcpp/codecs/bech32.hpp`, `include/webcpp/codecs/detail/formats/bech32.hpp`,
`include/webcpp/codecs/detail/formats/bounded_label.hpp` (shared with armor),
`test/bech32_test.cpp`, `test/bech32_vectors.hpp` (BIP-173's and BIP-350's valid and invalid
lists and their segwit addresses with their scriptPubKeys, and BOLT 11's first example invoice,
each cited, ruling R8: no file of `third_party/libs` holds a BOLT 11 invoice, `bips` has BIP-173
and BIP-350 only), `test/bech32_stream_test.cpp`, `test/messages/bech32_maximum_length_too_small/`,
the lanes' additions (`bech32_fuzz.cpp`, `bech32m_fuzz.cpp`, `bech32_words_fuzz.cpp`); modify
`test/Jamfile`, `test/messages/Jamfile`.

**Interfaces:**

```cpp
namespace webcpp::codecs::detail {
template <std::size_t N> class bounded_label {   // up to N chars in place; constexpr from string_view
public:                                          // longer: holds nothing and overflowed() is true
    constexpr bounded_label() noexcept = default;
    constexpr explicit bounded_label(std::string_view label) noexcept;
    [[nodiscard]] constexpr std::string_view view() const noexcept;
    [[nodiscard]] constexpr bool empty() const noexcept;
    [[nodiscard]] constexpr bool overflowed() const noexcept;
};
}
namespace webcpp::codecs::formats {
enum class bech32_variant : unsigned char { bech32 = 1, bech32m = 2 };  // the checksum's constant: 1, 0x2bc830a3
struct bech32_bytes {};   // the default: bytes, 8 to 5 bits with zero padding, padding checked on decode
struct bech32_words {};   // each element one 5-bit value, 0 to 31, as it is (a word is 5 bits, not a machine word)

template <class Data, std::size_t MaximumLength = 90>
struct bech32_parts {
    text<83> human_readable_part;
    bytes<detail::bech32_data_capacity<Data>(MaximumLength)> data;  // MaximumLength - 8 words, or their whole bytes
};

template <bech32_variant Variant, std::size_t MaximumLength = 90, class Data = bech32_bytes>
class basic_bech32 {
    static_assert(MaximumLength >= 8, "webcpp::codecs: a bech32 maximum length is at least 8 characters");
public:
    static constexpr std::string_view name = Variant == bech32_variant::bech32 ? "bech32" : "bech32m";
    static constexpr std::size_t maximum_length = MaximumLength;
    using data_type = Data;
    using parts_type = bech32_parts<Data, MaximumLength>;
    constexpr basic_bech32() noexcept = default;  // no human-readable part: decodes any
    [[nodiscard]] constexpr basic_bech32 operator()(std::string_view chosen_part) const noexcept;
    [[nodiscard]] constexpr basic_bech32<Variant, MaximumLength, bech32_words> words() const noexcept;
    [[nodiscard]] constexpr std::string_view human_readable_part() const noexcept;
private:
    detail::bounded_label<83> part_;
};
using bech32_t = basic_bech32<bech32_variant::bech32>;
using bech32m_t = basic_bech32<bech32_variant::bech32m>;
inline constexpr bech32_t bech32{};
inline constexpr bech32m_t bech32m{};

// BIP-173's convertbits from 8 to 5 with zero padding, appended to any container with push_back.
template <class Words> void append_words_from_bytes(Words& words, std::span<std::uint8_t const> bytes);
// From 5 to 8: a value above 31 invalid_character; more than 4 padding bits or a non-zero one
// invalid_padding; output_too_small. Constant time, as the format.
[[nodiscard]] result<std::size_t> bytes_from_words(std::span<std::uint8_t const> words,
                                                   std::span<std::uint8_t> out) noexcept;
}
// codec<formats::basic_bech32<V, M, D>> for every instance; value_codec<basic_bech32<V, M, D>,
// bech32_parts<D, M>>: decode only (output_kind::text input), any human-readable part when the
// format has none (R12). stream_codec: the encoder writes as it goes and the checksum at flush;
// the decoder holds raw characters in place (Options.capacity, MaximumLength when 0, B47; a
// capacity above MaximumLength stops the build in decoder's static_assert) and gives
// human_readable_part() after a successful flush.
```
  The parameter is `chosen_part` (F14, MSVC's C4458); `chosen_maximum` is gone with the run-time
  maximum. F25 is replaced: a maximum length below the shortest valid text (8) can no longer
  exist at run time; `basic_bech32`'s `static_assert` stops the build, tested by the message case
  `messages/bech32_maximum_length_too_small` (owner decision 27). The configuration's one fault,
  checked first (B23): a human-readable part over 83 characters (`overflowed()`), outside 33 to
  126, or empty on encode: `invalid_prefix`. `polymod`'s conditional XOR is `select` by a mask
  over the five generator words (D12), its final constant the variant's; the alphabet by `lookup`
  over the 32-entry table and its inverse by masks; in words mode the encoder's verdict on a
  value above 31 is accumulated by a mask, as a decode's. Every bound comes from `MaximumLength`
  and 83 characters of human-readable part: the scratch, the hold and `bech32_parts` are in place,
  and no form allocates. Decode with no human-readable part in the format accepts any (D20's rule
  for the stream, the same one-shot, R12).

- [ ] **Step 1: Write the failing tests:** the format checks, with every valid string of BIP-173
  decoded with `bech32` and of BIP-350 with `bech32m` (each passes the checksum and case checks;
  those whose data regroup with at most 4 zero padding bits decode and encode back to their
  lower-case form; the others are `invalid_padding`), every invalid string refused with the error
  the test's table maps its reason to (the spec's scenario "BIP-173's and BIP-350's lists");
  32 bytes with `bech32("npub")` give a text of 63 characters starting `npub1` that decodes back
  (the spec's scenario); `decode<formats::bech32_t::parts_type>(formats::bech32, text)` gives the
  part and the data, with no allocation counted. Words mode (owner decision 27): every valid
  segwit address of BIP-173 (version 0) and BIP-350, built from its scriptPubKey as the version
  word (`OP_0` is 0, `OP_1` to `OP_16` are 1 to 16) followed by `append_words_from_bytes(program)`
  into a `std::vector<std::uint8_t>`, encoded with `formats::bech32(prefix).words()` for version 0
  and `formats::bech32m(prefix).words()` above, gives the address in lower case, and its decode
  gives the words back, `bytes_from_words` of all but the first giving the program (the spec's
  scenario "Segwit addresses in words mode"); a word of 32 on encode is `invalid_character`; the
  Taproot address `bc1p0xlxvlhemja6c4dqv22uapctqupfhlxm9h8z3k2e72q4k9hcz7vqzk5jj0` from its
  program in words mode, and a different text from the byte 0x01 followed by the program in bytes
  mode (the spec's scenario "A version as a byte is another text"). `bytes_from_words`: 8 words
  give 5 bytes with no padding; 2 words (2 padding bits, zero) give 1 byte; 3 words (7 padding
  bits) are `invalid_padding`; a non-zero padding bit is `invalid_padding`; a value of 32 is
  `invalid_character`; an output one byte short is `output_too_small`.
  `basic_bech32<bech32_variant::bech32, 2048>{}("lnbc").words()` decodes BOLT 11's first example
  invoice ("Please make a donation of any amount using payment_hash 0001...0102", the text
  copied from BOLT 11's "Examples" section with its source cited) to its words, the first seven
  reading 1496314658, the example's timestamp, one-shot and through its stream decoder; the same
  text through `formats::bech32("lnbc").words()` is `input_too_long`, its stream having delivered
  nothing (the spec's scenario "A Lightning invoice through a larger instance");
  `messages/bech32_maximum_length_too_small`: names `basic_bech32<bech32_variant::bech32, 7>`,
  the expected line holding "a bech32 maximum length is at least 8 characters" (the spec's
  scenario "A maximum length below the shortest text"). A valid text sent to
  `decoder(formats::bech32("bc"))` one character at a time, receiving after each, gives zero bytes
  before `flush` and the data after it; with its last character changed, `checksum_mismatch` with
  no byte ever delivered (the spec's scenario "The stream decoder holds until the checksum");
  `decoder(basic_bech32<bech32_variant::bech32, 1023>{}("lnbc"), capacity<128>)` holds 128
  characters, a 300-character text giving `input_too_long` at `flush`; a text with an invalid
  character and a bad checksum, under a human-readable part of 84 characters, gives
  `invalid_prefix` by the stream's first call and one-shot (the spec's scenario "A configuration
  fault wins"). The fuzz targets `bech32`, `bech32m` and `bech32_words` (over
  `formats::bech32.words()`), each re-encoding what decodes with the human-readable part its
  `parts_type` decode returned (F8).
- [ ] **Steps 2 to 4** as the pattern. Expected: pass.
- [ ] **Step 5: Commit, lint.** `codecs: bech32 and bech32m as a template over the variant, the maximum length and the data, constant time, the parts and the word helpers, a stream encoder and a decoder that holds until its checksum passes`. Lint step.

### Task 18: base32 and base32hex

Model tier: standard. Covers tasks.md 3.4.

**Files:** create `include/webcpp/codecs/base32.hpp`, `include/webcpp/codecs/detail/formats/base32.hpp`,
`test/base32_test.cpp`, `test/base32_stream_test.cpp`, the lanes' additions (`base32_fuzz.cpp`,
`base32hex_fuzz.cpp`); modify `test/Jamfile`.

**Interfaces:** `formats::base32_t` (name "base32", RFC 4648 section 6) and `formats::base32hex_t`
(name "base32hex", section 7), each with `formats::padding padding_option = padding::written`
and `operator()(padding)`; `inline constexpr` objects `base32`, `base32hex`. The 5-bit arithmetic
by the same masks as base64's (D12); encode writes upper case, decode takes either (B13); a length
no encoding has (with padding: not a multiple of 8, or a padding run of other than 1, 3, 4 or 6
characters; without: a remainder of 1, 3 or 6) is `invalid_length`; non-zero trailing bits and
padding against the option `invalid_padding`.

- [ ] **Step 1: Write the failing tests:** the format checks, with RFC 4648 section 10's base32
  and base32hex vectors, padded and unpadded (the spec's scenario "RFC 4648's vectors"), each
  decoding back from lower case; `"MZXW6==="` with padding omitted `invalid_padding`; `"MZXW6YQ"`
  unpadded decodes and padded is `invalid_length`; `"MY======"` decodes to "f" and `"MZ======"`
  (a non-zero trailing bit) is `invalid_padding`.
- [ ] **Steps 2 to 4** as the pattern. Expected: pass.
- [ ] **Step 5: Commit, lint.** `codecs: base32 and base32hex, constant time, their streams`. Lint step.

### Task 19: base58, its vectors and a format registered outside codecs

Model tier: most capable (the secret constant-time conversion beside Bitcoin Core's). Covers
tasks.md 3.5 and 3.8's interoperation test.

**Files:** create `include/webcpp/codecs/base58.hpp`, `include/webcpp/codecs/detail/formats/base58.hpp`,
`test/base58_test.cpp`, `test/base58_buffered_test.cpp`, `test/interoperation_test.cpp`,
`test/support/base58_checksum.hpp` (the tests' own checksum policy, since codecs has no hash,
owner decision 26: `test::rotate_xor_checksum`, `size` 4, a 32-bit state from 0, for each byte
`state = std::rotl(state, 5) ^ byte`, written big-endian, no branch and no table on the data; and
`test::base58_with_checksum`, of the type `formats::basic_base58<100, formats::bitcoin_alphabet,
test::rotate_xor_checksum>`, the form of hash's follow-up), `test/messages/drain_of_base58/`,
`test/messages/base58_alphabet_not_distinct/`, `test/messages/base58_with_checksum_unseen/`
(F13), the lanes' additions (`base58_fuzz.cpp`, `base58_with_checksum_fuzz.cpp`); modify
`test/Jamfile`, `test/messages/Jamfile`, `test/allocator_test.cpp`, `test/allocator_throw_test.cpp`.
Modify (superproject): `third_party/Jamfile` (the target `bitcoin_base58_vectors`, blake3_vectors'
form: `WEBCPP_TEST_BITCOIN_BASE58_VECTORS`, `[ webcpp.data $(BITCOIN)/src/test/data ]`,
`<dependency>libs/bitcoin/src/test/data/base58_encode_decode.json`, `<conditional>@bitcoin-checked-out`,
explicit; its comment: Bitcoin Core's base58 vectors, MIT, read at run time by codecs' tests),
`CODING-GUIDELINES.md` chapter 10's table (a row `bitcoin_base58_vectors`).

**Interfaces:**

```cpp
namespace webcpp::codecs::formats {
// An alphabet is a type (owner decision 25); its tables are built at compile time.
template <class Alphabet>
concept base58_alphabet = std::same_as<decltype(Alphabet::characters), std::string_view const>;

// A checksum is a policy type (owner decision 26); codecs defines none but no_checksum.
struct no_checksum {};
template <class Checksum>
concept base58_checksum = std::same_as<Checksum, no_checksum>
    || (std::same_as<decltype(Checksum::size), std::size_t const>
        && requires(std::span<std::uint8_t const> payload, std::span<std::uint8_t, Checksum::size> out) {
               { Checksum::compute(payload, out) } noexcept -> std::same_as<void>;  // constant time: it runs on secrets
           });

template <std::size_t MaximumBytes, base58_alphabet Alphabet, base58_checksum Checksum = no_checksum>
struct basic_base58 {
    static_assert(detail::is_base58_alphabet(Alphabet::characters),
                  "a base58 alphabet is 58 distinct characters");
    using alphabet_type = Alphabet;
    using checksum_type = Checksum;
    static constexpr std::string_view name = "base58";
    static constexpr std::size_t maximum_bytes = MaximumBytes;   // the payload, without the checksum
    static constexpr std::size_t checksum_size = detail::base58_checksum_size<Checksum>;  // 0 for no_checksum
    static constexpr std::size_t maximum_characters =            // derived, never a parameter
        detail::base58_encoded_length(MaximumBytes + checksum_size);
};

struct bitcoin_alphabet {
    static constexpr std::string_view characters = "123456789ABCDEFGHJKLMNPQRSTUVWXYZabcdefghijkmnopqrstuvwxyz";
};
struct ripple_alphabet {
    static constexpr std::string_view characters = "rpshnaf39wBUDNEGHJKLM4PQRST7VWXYZ2bcdeCg65jkm8oFqi1tuvAxyz";
};
struct flickr_alphabet {
    static constexpr std::string_view characters = "123456789abcdefghijkmnopqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ";
};

using base58_bitcoin_t = basic_base58<100, bitcoin_alphabet>;
using base58_ripple_t = basic_base58<100, ripple_alphabet>;
using base58_flickr_t = basic_base58<100, flickr_alphabet>;
inline constexpr base58_bitcoin_t base58_bitcoin{};
inline constexpr base58_ripple_t base58_ripple{};
inline constexpr base58_flickr_t base58_flickr{};
inline constexpr base58_bitcoin_t base58{};  // the default: base58_bitcoin
}
// codec<formats::basic_base58<MaximumBytes, Alphabet, Checksum>>, every instance:
// constant_time = false; constant_time_when_secret = true (B24); no stream_codec.
```
  `detail::base58_encoded_length(n)` is the number of base-58 digits of 256^n - 1,
  ceil(n * log(256) / log(58)), computed at compile time in integers: a rational bound of
  log(256) / log(58) from below and one from above must give the same ceiling for `n`, or a
  `static_assert` stops the build. The leading-zero rule never gives more (k leading zero bytes
  write k characters, fewer than their share of the ceiling). Its values: 137 for 100 bytes, 143
  for 104, 350 for 256, 1399 for 1024, 22375 for 16384.
  Every operation of every instance works in an in-place scratch sized by the template for the
  larger of the two bounds (owner decision 25, F12), so that the sizes are exact, `noexcept` and
  allocation-free for each instance: an input longer than `maximum_bytes` or a text longer than
  `maximum_characters` is `input_too_long`, checked by its length before any read (then the only
  fault reported); a decode whose payload would be longer than `maximum_bytes` is `input_too_long`
  too, found after the conversion, its length public (D12), since a text within
  `maximum_characters` can decode to more (F12: 137 `1`s give 137 zero bytes, 137 `z`s 101 bytes);
  within the bounds the faults follow B23. A decode into a token converts once into the scratch
  and gives the token the exact size: it allocates only through the token's `prepare`, never from
  its `get_allocator()` (F18). Public: Bitcoin Core's `EncodeBase58` and `DecodeBase58`
  (quadratic, early exits). Secret (the core passes the operation's secrecy to the codec through a
  `detail::secret_tag` overload of `encode`, `decode`, `encoded_size` and `decoded_size`, ruling
  R7): every limb of the scratch's bound for the input's length processed, no early exit, leading
  zero bytes and characters counted by a mask scan, the alphabet by `lookup` over the type's
  compile-time table and its inverse by masks; the scratch wiped. With a checksum (owner decision
  26): encode writes `Checksum::compute(payload, out)` into the scratch after the payload and
  converts both; decode converts, refuses fewer than `checksum_size` bytes with `invalid_length`,
  recomputes the checksum of the payload into a local (wiped when secret), compares the two with
  `secure::constant_time_equal`, inside the engaged guard in a secret operation, passes the
  verdict through `secure::declassify` before the branch that reports `checksum_mismatch`, and
  writes the payload alone; `encoded_size` counts the checksum's characters and `decoded_size`
  leaves its bytes out.

- [ ] **Step 1: Write the failing tests:** `base58_test.cpp`: Bitcoin Core's
  `base58_encode_decode.json` (read through `WEBCPP_TEST_BITCOIN_BASE58_VECTORS`, test
  requirement `<library>/webcpp/third_party//bitcoin_base58_vectors`) holds 21 pairs; its largest
  input is 256 bytes (the bytes 0x00 to 0xFF, a 348-character text), the only one past 100 bytes,
  the next largest 98. The 20 pairs of at most 100 bytes are encoded and decoded through
  `formats::base58`, and all 21 through `formats::basic_base58<256, formats::bitcoin_alphabet>{}`,
  public and secret (a `key32`-like secret type of each length the file holds, through
  `tokens::secret`), each text and byte string the file's; the 256-byte input and its text through
  `formats::base58` are `input_too_long` (the spec's scenario "Bitcoin Core's vectors"). The three
  named alphabets on one input through `base58_bitcoin`, `base58_ripple` and `base58_flickr`
  (Ripple's and Flickr's texts are Bitcoin's with each character replaced by the character of the
  same digit in their alphabet). An alphabet of the test's own, `test::reversed_alphabet`
  (Bitcoin's characters reversed), through `formats::basic_base58<100, test::reversed_alphabet>{}`:
  a round trip, its text Bitcoin's with each character replaced by the character of the same
  digit, `'0'` `invalid_character` (the spec's scenario "An alphabet of the program's own", its
  first half); `static_assert(!formats::base58_alphabet<int>)`. `'0'`, `'O'`, `'I'`, `'l'` and
  every byte outside the alphabet `invalid_character`. The bounds of each instance (owner decision
  25, F12): `static_assert`s of `maximum_characters`, 137 for `base58`, `base58_ripple` and
  `base58_flickr`, 350 for `basic_base58<256, bitcoin_alphabet>`, 1399 for
  `basic_base58<1024, bitcoin_alphabet>`, 22375 for `basic_base58<16384, bitcoin_alphabet>` and
  143 for `test::base58_with_checksum`; through `formats::base58`, 100 bytes of `0xFF` round trip
  (137 characters), 101 bytes are `input_too_long` from `encode`, `encoded_size` and the buffer
  form, and 138 characters, 137 `1`s (137 zero bytes) and 137 `z`s (101 bytes) are
  `input_too_long` from `decode`; through `formats::basic_base58<1024, formats::bitcoin_alphabet>{}`,
  the same 101 bytes round trip (the spec's scenario "The default's bound and a larger
  instance"), 1024 bytes of `0xFF` round trip (1399 characters), and 1025 bytes, 1400 characters,
  1399 `1`s and 1399 `z`s (1025 bytes) are `input_too_long`; the size functions and the buffer
  forms of `basic_base58<16384, bitcoin_alphabet>` are `noexcept` (`static_assert`s; its stack
  scratch is not run on the wasm lanes). Review Focus 1 to 3 (no in-place decode: the page says
  so). `messages/base58_alphabet_not_distinct`: names `formats::basic_base58<100, repeated>`,
  where `repeated` is Bitcoin's alphabet with `z` replaced by `1`; the expected line holds "a
  base58 alphabet is 58 distinct characters" (the spec's scenario "An alphabet of the program's
  own", its second half; a message case, as F2 rules for every refusal).
  `base58_buffered_test.cpp`: 40 bytes into `buffered(encoder(formats::base58), capacity<64>)` in
  chunks of 7 give nothing before `flush` and the one-shot text after it, no allocation (the
  spec's scenario "Accumulating: base58 over byte chunks"); every vector through
  `buffered(encoder(formats::basic_base58<256, formats::bitcoin_alphabet>{}), capacity<1024>)`
  (the spec's scenario "base58 streams only through buffered", its second half);
  `messages/drain_of_base58`: `drain(encoder(formats::base58), sink)`, the message names
  `codecs::buffered` (its first half). `allocator_test.cpp`: `buffered(encoder(base58), pmr)`
  and a base58 decode into a `std::pmr::vector` token over the arena (the token's own allocation,
  no scratch), the global counter none; `over{formats::hex, formats::base58, pmr}`;
  `allocator_throw_test.cpp`: a base58 decode of a secret text into a `tokens::secret(throwing)`
  token and `over`'s heap intermediate with base58, the exception reaching the test and every
  buffer deallocated zero. `interoperation_test.cpp`, one translation unit (F13): includes
  `"support/base58_checksum.hpp"`; `static_assert(formats::base58_checksum<test::rotate_xor_checksum>)`,
  and `!formats::base58_checksum` of a type whose `compute` is not `noexcept` and of one with no
  `size`; `encode(test::base58_with_checksum, payload)` equals
  `encode(formats::basic_base58<104, formats::bitcoin_alphabet>{}, payload followed by its checksum)`
  and decodes back to the payload alone; an empty payload encodes its checksum alone and decodes
  back to nothing; a changed character is `checksum_mismatch`; `"2g"` (one byte) is
  `invalid_length`; 101 bytes, 144 characters and 143 `z`s (105 bytes) are `input_too_long`; a
  `secure::secret<32>` payload encoded and decoded through `tokens::secret` as secret operations,
  the seam recording the guard in each, and a changed character `checksum_mismatch` in the secret
  decode (the spec's scenarios "A checksum as the third parameter" and "A base58 checksum of
  hash's kind"). `messages/base58_with_checksum_unseen` (F13): a source that includes
  `<webcpp/codecs/base58.hpp>` alone and names `codecs::test::base58_with_checksum`, the expected
  line "no member named 'base58_with_checksum' in namespace 'webcpp::codecs::test'" (the
  `forgotten_header` form; the spec's scenario "A base58 checksum of hash's kind", its last
  clause).
  The constant-time lane: base58's secret encode and decode of a fixed length in `paths.hpp`, and
  `test::base58_with_checksum`'s secret decode (its checksum compared inside the guard, the
  verdict declassified), and its dudect case (secret decode of a fixed length, two classes). The
  fuzz targets `base58` (over `formats::base58`) and `base58_with_checksum` (over the test's
  instance), each stream form `buffered(decoder(format), capacity<Format::maximum_characters>)`
  (F8), inputs past the bounds included.
- [ ] **Steps 2 to 4** as the pattern, and `python3 tools/test/third_party_test.py`. Expected:
  pass.
- [ ] **Step 5: Commit, lint.** codecs: `codecs: base58 as a template over its bound, alphabet and checksum, Bitcoin Core's algorithm and a constant-time one for secrets, its vectors, and a checksum registered outside codecs`; superproject: `third_party: Bitcoin Core's base58 vectors, test data of codecs`. Lint step.

### Task 20: percent over Boost.URL

Model tier: standard. Covers tasks.md 3.6.

**Files:** create `include/webcpp/codecs/percent.hpp` (all of percent, no `detail/formats/` file,
so that the first headers-alone call's glob stays free of Boost.URL), `test/percent_test.cpp`, `test/percent_stream_test.cpp`, `test/fuzz/percent_fuzz.cpp` (requirement
`<library>/webcpp/codecs//percent`); modify `test/Jamfile` (the percent tests name
`/webcpp/codecs//percent`; `webcpp.headers-alone codecs : ../include : codecs/percent.hpp : <library>/webcpp/codecs//percent ;`), `test/allocation_test.cpp` (a second program,
`allocation_percent_test.cpp`, with the percent target, so the core's allocation test does not
link Boost.URL).

**Interfaces:**

```cpp
namespace webcpp::codecs::formats {
struct percent_t {
    static constexpr std::string_view name = "percent";
    boost::urls::grammar::lut_chars char_set = boost::urls::unreserved_chars;
    boost::urls::encoding_opts options{};
    template <class CharSet>                     // any Boost.URL CharSet, held as lut_chars (ruling R9)
    [[nodiscard]] constexpr percent_t operator()(CharSet const& chosen,
                                                 boost::urls::encoding_opts options = {}) const noexcept;
};
inline constexpr percent_t percent{};
}
// codec<formats::percent_t>: constant_time = false; encoded_size and encode call
// boost::urls::encoded_size and boost::urls::encode (after the size check); decoded_size and decode
// call boost::urls::decoded_size and boost::urls::decode; bad_pct_hexdig -> invalid_character,
// incomplete_encoding -> invalid_length, any other Boost.URL error -> invalid_character (B20).
// stream_codec (D20's table): the same CharSet and options character by character.
```

- [ ] **Step 1: Write the failing tests:** the format checks but the constant-time lane (percent
  is not constant time), with: 1000 random byte strings encoded and decoded with
  `percent(unreserved_chars)`, `percent(pchars)` and `percent(pchars, encoding_opts(true))`,
  every text and byte string equal to Boost.URL's own functions' (the spec's scenario
  "Boost.URL as the oracle"), and every `CharSet` Boost.URL's `rfc/` headers name; the examples of
  Boost.URL's documentation of `encode` and `decode`; `"%4"` `invalid_length`, `"%4g"`
  `invalid_character`; the stream forms on every chunking equal to Boost.URL's one-shot
  functions. A program that includes `<webcpp/codecs/hex.hpp>` and names `/webcpp/codecs//codecs`
  builds no Boost.URL (Task 23's user Jamfile fixture checks it, the spec's scenario).
- [ ] **Steps 2 to 4** as the pattern (no constant-time block). Expected: pass.
- [ ] **Step 5: Commit, lint.** `codecs: percent, an adapter over Boost.URL's percent-encoding with any CharSet, and its stream`. Lint step.

### Task 21: armor (RFC 7468)

Model tier: most capable (a structure that is public around a payload that is not). Covers
tasks.md 3.7. Ends with MSVC checkpoint 3.

**Files:** create `include/webcpp/codecs/armor.hpp`, `include/webcpp/codecs/detail/formats/armor.hpp`,
`test/armor_test.cpp`, `test/armor_stream_test.cpp`, `test/armor_openssl_test.cpp`,
`test/data/armor/` (RFC 7468's examples, cited, with their DER; and the PEM files the OpenSSL
oracle wrote, each with the `openssl` command line in a comment file, ruling R8), the lanes'
additions (`armor_fuzz.cpp`); modify `test/Jamfile`.

**Interfaces:**

```cpp
namespace webcpp::codecs::formats {
struct armor_t {
    static constexpr std::string_view name = "armor";
    detail::bounded_label<64> label;
    [[nodiscard]] constexpr armor_t operator()(std::string_view label) const noexcept;
};
inline constexpr armor_t armor{};
struct armor_parts { text<64> label; std::vector<std::uint8_t> data; };
}
// value_codec<formats::armor_t, formats::armor_parts>: decode only. stream_codec: D20's table,
// label() after a successful flush. Its payload through detail::base64_arithmetic's
// symbol_of<false> and six_bits_of<false>.
```
  The configuration's faults, first (B23): a label over 64 characters or outside RFC 7468's
  `label` grammar, or none on encode: `invalid_prefix`. Public (B45): line endings, the final
  line ending, the boundaries and their positions, the label; the decoder may branch on them.
  `over<armor, Inner>` works for any bytes format.

- [ ] **Step 1: Write the failing tests:** the format checks (the constant-time block covers the
  payload only, the structure being public), with: each RFC 7468 example decoded with `armor`
  configured with its label gives its DER, and the certificate example with `armor("PUBLIC KEY")`
  is `invalid_prefix` (the spec's scenario); CRLF lines, no final line ending, a 65-character
  line and a short line before the last (`invalid_length`), explanatory text before the BEGIN
  line, an RFC 1421 header, a space in a line, `-----END PRIVATE KEY-----` under a BEGIN of
  `PUBLIC KEY` (`invalid_prefix`); `decode<formats::armor_parts>(formats::armor, text)` gives
  the label and the data; encode with no label is `invalid_prefix`;
  `over{formats::armor("PUBLIC KEY"), formats::hex}` round trips; a DER streamed through
  `encoder(formats::armor("PUBLIC KEY"))` in chunks of 5 bytes equals the one-shot armor, and
  through `decoder(formats::armor)` gives the DER and `label() == "PUBLIC KEY"` (the spec's
  scenario "Armor as a stream"). `armor_openssl_test.cpp` (requirement
  `<library>/webcpp/third_party//openssl`, native, `<toolset>msvc:<build>no`, ruling R8): a P-256
  public key's SPKI DER and three other DERs (1, 48 and 1000 bytes) encoded with `armor` equal, byte
  for byte, `PEM_write_bio`'s output for the same DER and label, and decode back (the spec's
  scenario "OpenSSL's PEM"); `armor_test.cpp` checks the PEM files of `test/data/armor/` on every
  lane.
- [ ] **Steps 2 to 4** as the pattern. Expected: pass.
- [ ] **Step 5: Commit, lint.** `codecs: armor, RFC 7468's strict textual encoding, constant time over its payload, its parts and its stream, OpenSSL as its oracle`. Lint step.
- [ ] **Step 6: MSVC checkpoint 3.** x64 debug on 14.3 and 14.5 over `libs/codecs/test`
  (`/webcpp//boost_url` built for percent's tests). Expected: `new failures:` empty.

---

### Task 22: The documentation and the examples

Model tier: standard. Covers tasks.md 5.1.

**Files:**
- Create: `doc/overview.adoc`, `doc/formats.adoc` (one section per format: what it is, an
  example, its pitfalls: base58's quadratic cost, its bound (100 bytes for `formats::base58`, a
  larger instance named by `basic_base58<N, Alphabet>`, its scratch in place, on the stack), an
  alphabet of a program's own as a type, its checksum parameter (webcpp::hash's
  `base58_with_checksum` is what Bitcoin calls Base58Check; a checksum's `compute` must be
  constant time) and its constant time only when secret; bech32's maximum length as a template
  parameter (a larger instance for Lightning) and its hold, its bytes and words modes (a word is a
  5-bit value, not a machine word; a segwit version is a word, never a byte, the pitfall shown by
  BIP-350's Taproot address), and what it leaves to a future webcpp::bitcoin (versions, program
  sizes, networks' prefixes, Lightning's fields); percent's `CharSet` and its own target; the armor's
  strict form; which formats decode in place), `doc/tokens.adoc` (with Boost.URL's), `doc/results.adoc`
  (default and fixed results, typed decode), `doc/secrecy.adoc`, `doc/composition.adoc` (`over`),
  `doc/streams.adoc` (the two concepts, the flow, the borrowed input first, `pipe`, `drain`,
  `each`, `buffered`, which formats stream natively, errors after `flush` and discarding what was
  received), `doc/allocators.adoc` (`codecs::pmr`, tokens with an allocator, what allocates, what
  happens when an allocator throws), `doc/writing_a_format.adoc` (`codec`, `value_codec`,
  `is_secret`, `fixed_byte_storage`, `stream_codec`), `doc/writing_a_transformer.adoc` (the toy
  frames as the example), included by `codecs.adoc`
- Create: `example/{digest_hex,key_base64,nostr_bech32,pem,stream_file,toy_frames,percent_segment,base58_address}.cpp`,
  each with `.expected`, each `webcpp.example` in `example/Jamfile` (`percent_segment` with
  `<library>/webcpp/codecs//percent`), quoted in the pages by tags
- Modify: `doc/changelog.adoc` (Unreleased: one line per public header and one for the stream
  contract, AGENTS.md chapter 5's form), `README.md` (no longer "being built"), `AGENTS.md`

- [ ] **Step 1: Write the failing examples:** the `.expected` files; `B2 toolset=clang libs/codecs/example`
  fails (missing programs).
- [ ] **Step 2: Write the examples and the pages; run** the examples on the five local lanes and
  `B2 libs/codecs/doc doc`. Expected: pass; the page has every section of the spec's requirement
  "Documentation: the page", the reference strict, the index entry.
- [ ] **Step 3: Commit, lint.** `codecs: the page, one section per format, tokens, secrecy, streams, allocators and writing a format or a transformer, every example run`. Lint step.

---

### Task 23: The superproject

Model tier: standard. Every place the superproject names a library, as secure's Task 12 found:

| File | Change | Task |
| --- | --- | --- |
| `.gitmodules`, `libs/codecs` | the submodule | preflight |
| `AGENTS.md` | the libraries table gains codecs' row ("one contract for converting bytes and values to text and back, and any data through streams; seven formats; webcpp's own" / native, wasip2, wasip3, emscripten; its own lanes `constant-time` and `fuzz` / a submodule at `libs/codecs`; depends on config and secure, percent also on Boost.URL); the layout's list of `libs/<name>/` gains codecs | 23 |
| `doc/releases/0.1.0.adoc` (or the version in preparation) | New Libraries: codecs, one sentence; Tools and build: `codecs_jamfiles_test.py`, `codecs_dudect_judge_test.py`, the two own lanes in `matrix.py`, `bitcoin_base58_vectors` | 23 |
| `CODING-GUIDELINES.md` | chapter 17: "### codecs (bytes and values to text and back, and the conversion contract; own; accepted 2026-11-26, built, not merged)" with its decisions (owner decisions 1 to 27, D1 to D22, B1 to B47 with this plan's rulings) each with its `Source:`; chapter 1's list of tools tests gains codecs' | 23 |
| `tools/ci/matrix.py`, `tools/ci/matrix_test.py`, `.github/workflows/library.yml` | the two own lanes, packages, judge | 14, 15 |
| `third_party/Jamfile`, chapter 10's table | `bitcoin_base58_vectors` | 19 |
| `tools/test/codecs_jamfiles_test.py`, `tools/test/fixtures/codecs_jamfiles/` | new (below) | 23 |
| `tools/test/codecs_dudect_judge_test.py` | new | 14 |

**Files (superproject):** `tools/test/codecs_jamfiles_test.py` (secure_jamfiles_test.py's form,
libraries `('config', 'secure', 'codecs')`); fixtures `program/` (`exe app : app.cpp /webcpp/codecs//codecs ;`,
`app.cpp` includes `<webcpp/codecs/hex.hpp>`, encodes and decodes a digest, prints the hex and
`round trip`; outcome: targets native wasip2 wasip3 emscripten, build succeeds, run prints both
lines, `not-contains: boost_url`: the spec's scenario "A program that encodes hex builds no
compiled library"), `program_no_exceptions/` (the same with `<exception-handling>off`),
`percent/` (`exe app : app.cpp /webcpp/codecs//percent ;`, a path segment encoded with `pchars`;
every target; the spec's scenario "percent needs its own target").

- [ ] **Step 1: Write** the fixtures and the test; `python3 tools/test/codecs_jamfiles_test.py`
  passes.
- [ ] **Step 2: Write** the table's changes for Task 23.
- [ ] **Step 3: The gitlink.** `git add libs/codecs` (nothing else) and commit
  `libs/codecs: the gitlink at codecs built (<sha>)`.
- [ ] **Step 4: Run.** `B2 doc`, `python3 tools/test/doc_test.py`, `python3 tools/release/release.py`'s
  check of the notes if it runs offline. Expected: pass.
- [ ] **Step 5: Commit, lint.** `build: register codecs, a library of the superproject`,
  `tools: codecs_jamfiles_test, a user's Jamfile of webcpp::codecs on every target`,
  `guidelines: codecs is accepted and built, in chapter 17`. Lint step.

---

### Task 24: The delivery (a checklist the controller runs)

Model tier: the controller; the final review by the most capable model.

- [ ] The superproject: `git fetch origin`; if `origin/main` moved, merge it (never rebase),
  re-run the tasks' lanes it touches, commit.
- [ ] Commit everything; `$W/codecs/refresh-tree.sh`.
- [ ] Lanes, each from scratch, one build directory each, through heavy.sh:

```bash
B2="env -u CPATH -u CPLUS_INCLUDE_PATH -u C_INCLUDE_PATH b2 --user-config=.local/user-config.jam"
H="$W/heavy.sh codecs"; L=codecs
$H $B2 -a --dump-tests --build-dir=bin/lane-clang --out-xml=clang.$L.xml toolset=clang libs/$L/test libs/$L/example
$H $B2 -a --dump-tests --build-dir=bin/lane-gcc-15 --out-xml=gcc-15.$L.xml toolset=gcc-15 libs/$L/test libs/$L/example
$H $B2 -a --dump-tests --build-dir=bin/lane-wasip2 --out-xml=wasip2.$L.xml toolset=clang-wasip2 testing.launcher=tools/boost/asio-wasip2/run.sh libs/$L/test libs/$L/example
$H $B2 -a --dump-tests --build-dir=bin/lane-wasip3 --out-xml=wasip3.$L.xml toolset=clang-wasip3 testing.launcher=tools/boost/asio-wasip3/run.sh libs/$L/test libs/$L/example
$H $B2 -a --dump-tests --build-dir=bin/lane-emscripten --out-xml=emscripten.$L.xml toolset=emscripten libs/$L/test libs/$L/example
```
  (wasip2 and wasip3 with `WEBCPP_WASIP2_TEST_TIMEOUT=1800 WEBCPP_WASIP3_TEST_TIMEOUT=1800`);
  every test with its `_no_exceptions` twin.
- [ ] The own lanes: `$H $W/codecs/ct-run/linux.sh codecs constant-time`,
  `$H $W/codecs/ct-run/linux.sh codecs fuzz`; natively on this Mac the dudect programs.
- [ ] MSVC on the VM, the essential set: `run-lane.sh 14.3` and `14.5`, x64 debug, over
  `libs/codecs/test libs/codecs/example`; `14.5 --arch arm64` debug over the timing and secret
  tests (`//timing //secret_operation //secret_stream`) and
  `libs/codecs/test/constant_time//dudect` (its Jamfile builds it at release). Each
  `summarize.sh`: `new failures:` empty.
- [ ] Docs and tools: `$B2 doc`, every `tools/test/*_test.py` the stream touched
  (`codecs_jamfiles_test.py`, `codecs_dudect_judge_test.py`, `third_party_test.py`,
  `doc_test.py`), `python3 tools/ci/matrix_test.py`.
- [ ] The report: `python3 tools/report/report.py` over the XML files, every cell green.
- [ ] Lints: macOS full `$H tools/lint/lint.sh --clang-format .local/wasi-sdk/bin/clang-format --clang-tidy .local/wasi-sdk/bin/clang-tidy`;
  Linux full `$H $W/linux-lint/run.sh --full $W/codecs/lane-tree`. Clean.
- [ ] The final whole-branch review (most capable model) over codecs and the superproject; fixes
  in their own commits; lanes a fix touches re-run.
- [ ] This change in proposals: `tasks.md`'s items ticked, `.openspec.yaml` status `implementing`
  and `implementation: https://github.com/webcpporg/codecs`, `design.md` and `spec.md` true to
  the build (this plan's rulings R3 and R7 written into D11, D22 and the requirements they touch;
  R6 needs nothing more, owner decisions 25 and 26 having written base58's bound into D13, D22
  and the spec), `reference/STATUS.md` dated; `python3 tools/proposals.py readme`
  and `check` (0 problems).
- [ ] Pull requests, in merge order: codecs (its first commit pushed as `main` of the empty
  repository, then `codecs/genesis` onto it, merged with a merge commit), then the superproject
  (gitlink at codecs' merged `main`, `tools/`, `third_party/`, guidelines, notes), then the
  proposals; merged by the owner's standing instruction or by the owner; no CI gates them; one
  CI at the end on the superproject's `main`.

## Rulings (the planner's)

- **R1:** the core is one public header, `<webcpp/codecs.hpp>`, split into internal parts under
  `include/webcpp/codecs/detail/core/`, whose public names are documented in `webcpp::codecs`; a
  program never includes a part. This keeps D1's file list (core, config, seven formats, detail)
  and chapter 3's one-responsibility files; `meta/include-boundaries.json` enforces that the core
  includes no format and no Boost.URL.
- **R2:** a refusal's `static_assert` names the types through its requirement
  (`detail::converts<Value, Format>`, `detail::compatible_elements<From, To>`): C++20's message
  is a literal and cannot embed `F::name`, and clang's "static assertion failed due to
  requirement '...'" line, which `webcpp.compile-diagnostic` matches, prints the format's or the
  elements' type in full. The core also declares the empty namespace `codecs::formats`, so that a
  forgotten header is "no member named 'base64' in namespace 'webcpp::codecs::formats'".
- **R3:** `over`'s exact `encoded_size` and `decoded_size` run the inner link into the
  intermediate; with a heap intermediate they allocate and are not `noexcept` (D22's list gains
  them), with a static bound they are `noexcept` and allocate nothing.
- **R4:** the spec's "the count of engaged guards returns to zero after each call" is checked as
  `secure::dit_is_set()` reading clear after each call on a covered CPU (the guard's only
  observable exit), and the guards' entry by the seam recorder (`timing_entries`), since secure's
  seam reports entries, not exits.
- **R5:** the fuzz lane is new to webcpp: libFuzzer (clang 18 on Linux, `-fsanitize=fuzzer,address,undefined`,
  a release build, 60 seconds a target, a fixed seed) driven by `fuzz.mjs`, and every target also
  built as a replay program on every lane over its corpus and 4096 fixed pseudo-random inputs, so
  that the assertions run on every lane and a target that does not compile is seen at once. The
  no-heap assertion uses ASan's allocation hooks under libFuzzer and the counting `operator new`
  in the replay.
- **R6 (superseded by owner decisions 25 and 26, 2026-11-26; owner question Q1, answered):** the
  ruling was a fixed ceiling, `maximum_bytes = 1024` and `maximum_characters = 1400`, changing
  B15. Its reason stands: without a bound the approved contract cannot hold for base58
  (`codec<F>::encoded_size` and `decoded_size` must be exact, `noexcept` and allocation-free, D3
  and the spec, and base58's exact size exists only after a quadratic conversion that needs a
  working number as long as the input), and a bound caps the quadratic cost a text from outside
  can force. The owner put the bound in the type: base58 is
  `basic_base58<MaximumBytes, Alphabet, Checksum = no_checksum>`, `maximum_characters` derived
  from `MaximumBytes` and the checksum's size, the alphabet a type satisfying `base58_alphabet`,
  the checksum a type satisfying `base58_checksum`; `formats::base58` is `base58_bitcoin`, 100
  bytes of Bitcoin's alphabet, and a caller who needs more names a larger instance. Every
  instance works in an in-place scratch sized by its template; past either bound every operation
  is `input_too_long`, and F12 adds the decoded payload's bound. base58's decode into a token
  allocates only through the token's own `prepare`, never a scratch: D13 and D22 say so (owner
  decision 25), and the tests keep the arena row (the token's allocation goes to the arena).
- **R7:** a codec whose arithmetic differs when the operation is secret (base58, every instance of
  `basic_base58`) offers overloads
  of its functions taking `detail::secret_tag` first; the core calls them in a secret operation
  when they exist. It is the one extension of D3's six functions, internal to the core and the
  format, and invisible to a format that does not need it.
- **R8:** test data follows chapter 10. Bitcoin Core's `base58_encode_decode.json` is read at run
  time from the superproject's existing submodule `third_party/libs/bitcoin` through a new
  test-data target, `bitcoin_base58_vectors` (blake3_vectors' form), rather than copied into
  `test/data/` as D15 said. BIP-173's and BIP-350's vectors, RFC 4648's and RFC 7468's examples are
  written in the tests with their source cited, as webcpp's tests write RFC vectors (the BIPs
  hold them in prose, not in a file). OpenSSL's `PEM_write_bio` runs as the armor's oracle
  natively on clang and gcc (`/webcpp/third_party//openssl`, a test-only target; not on MSVC,
  where the essential set does not build OpenSSL for codecs), and the PEM files it wrote are kept
  in `test/data/armor/`, so that every lane compares against them.
- **R9:** `percent_t` holds Boost.URL's `lut_chars` and `percent(char_set, options)` converts any
  `CharSet` to it (Boost.URL's own constructor from a predicate): one format type, identical
  membership, `inline constexpr` objects.
- **R10:** the default token is the type `tokens::automatic` (so that `token = {}` names it) and
  `tokens::fixed<N>` a class template (the spec writes `tokens::fixed<54>{}`); `return_string` and
  `secret` are objects callable with an allocator (B40); `append_to` and `assign_to` functions.
- **R11:** tasks.md 1.2's chapter 17 entry moves to Task 23, with every other superproject
  registration, so that it records the library as built.
- **R12:** a bech32 or armor format with no human-readable part or label (a default-constructed
  `basic_bech32`, owner decision 27) decodes any, one-shot as the stream (D20 says so for the stream; the one-shot form follows, since every stream equals
  its one-shot form).
- **R13:** the order of the formats: hex first, then the constant-time and fuzz lanes, so that
  every later format is checked by both lanes in its own task; base64 before bech32 and armor
  (armor reuses its arithmetic); tasks.md's 2.7, 2.9, 2.13 and 3.8 are folded into the tasks
  whose forms they test (2.7's allocator and allocation tests grow in Tasks 2 to 11; 2.9's toy
  types in Task 8, its pipelines in Tasks 10 and 13; 2.13 in Task 12; 3.8's allocation rows in
  each format task and its interoperation test in Task 19).

### Where the build departed (2026-11-30)

Each line names a place where the build differs from this plan's text; the ruling behind it, with
its cost if wrong, is in `STATUS.md` (beside this file), section "Rulings during implementation",
and `design.md` and the spec carry the change.

- **R2:** as ruled; the message cases match the requirement line, and a compile-fail twin of each is built off clang (F19).
- **R3:** widened by F17: the core's buffer forms over a heap `over` allocate and are not `noexcept` too.
- **R7:** extended to value codecs (Task 7), and joined by two optional hooks of D3, `configuration_fault` (Task 11) and `encode_fault` (Task 24), with one size sentinel rule (Task 24).
- **Tasks 3 to 7, the two-word rule and `user_globals` (F15):** never applied, by the owner's ruling of 2026-11-26.
- **Task 4, `get_allocator`:** no token allocator hook (F18), under owner decision 25.
- **Task 6, `assign_to`:** a scratch first, in place up to 4096 elements, by the owner's ruling of 2026-11-26; a secret operation into an explicit token returns the token's type.
- **Task 7, the inputs of a codec:** a static input reaches a codec as a bounded view that converts to D3's span types.
- **Task 13, include boundary 1:** narrowed so that `detail/formats/` headers include one another.
- **Task 14, `dudect_planted`:** an early-exit hex validation, not the table-indexed hex, which memcheck and MemorySanitizer keep.
- **Task 15, the fuzz split:** from a seed prefix the fuzzer controls, with a checking `std::pmr` resource for `over`.
- **Task 16, base64's padded decoder:** holds a group's last places until the next character or `flush`; the padding's layout is never declassified per group.
- **Task 18, base32's runs of `=`:** `invalid_padding`, not `invalid_length`, at a valid length; `maximum_hold` added to the core for bech32's hold.
- **Task 18, random chunkings:** every chunking for the first 40 random inputs, random chunkings beyond.
- **Task 19, base58's token decode:** converts twice (`decoded_size`, then `decode`), not once; its bound faults come before the lowest-value rule.
- **Task 21, the armor's errors:** structure first (boundaries, then lines), then base64's by the lowest value.
- **Tasks 21 to 24, the fix rounds:** verified scoped by the owner's ruling of 2026-11-30; full lanes on the final head.

## Owner's questions

- **Q1 (R6), answered by the owner on 2026-11-26 (owner decisions 25 and 26):** the question was
  base58 with a ceiling of 1024 bytes and 1400 characters, past which it is `input_too_long`,
  instead of no ceiling (B15) and a scratch from the token's allocator (D13, D22, owner decision
  23's "base58's decode into a token"). The answer: base58 is a template over its bound, its
  alphabet and its checksum, `basic_base58<MaximumBytes, Alphabet, Checksum = no_checksum>`,
  100 bytes for `formats::base58`, its scratch in place, `input_too_long` past its bound. The
  design and the spec say so already; Task 19 builds it.

## Follow-ups (not tasks of this change)

Each is a change of its own library, written after codecs is accepted and merged (proposal,
"Other proposals"):
- `libraries/trystero`: `protocol/text.hpp`'s `to_hex`, `from_hex`, `base64_encode` and
  `base64_decode` replaced by codecs' hex and base64.
- `libraries/document`: its `base64` and `base64url` byte policies over codecs' formats.
- `libraries/hash`: `hash::checksums::double_sha256`, a `codecs::formats::base58_checksum` (4
  bytes, the first four of SHA-256 applied twice), and `hash::formats::base58_with_checksum`,
  `codecs::formats::basic_base58<100, codecs::formats::bitcoin_alphabet, hash::checksums::double_sha256>`,
  what Bitcoin calls Base58Check (owner decision 26), in a header of hash's that its change names;
  hash then depends on codecs, never the reverse.
- `libraries/crypto`: its approved `formats` change revised onto codecs: key formats through
  `value_codec` in each curve's formats header, PEM as `over<armor, der>`, `crypto::encode` and
  `crypto::decode` removed.
