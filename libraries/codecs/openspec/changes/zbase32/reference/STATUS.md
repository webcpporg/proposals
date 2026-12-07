# webcpp::codecs zbase32: where the implementation stands

2026-12-04: built, verified locally and merged in codecs. Tasks 1 to 4 and 5.1 are done: codecs#6's
CI was green on every check and it is merged, and the CI of codecs' `main` at the merge is green.
5.2 is done: the superproject's part rode in webcpp#65 (the owner's one-CI batch), whose CI was green
and which merged as `cb0bf50`; main's CI at that head is green (run 47372798914).

## The heads

| Repository | Branch | Head | Base |
| --- | --- | --- | --- |
| webcpporg/codecs (`libs/codecs`) | `codecs/zbase32` (deleted after the merge) | `e55940b`, merged as `85061b2` (codecs#6) | `2577892`, its `main` (codecs#5) |
| webcpporg/webcpp | `zbase32` | `ba302a4`: the gitlink at `85061b2`, `AGENTS.md`, `CODING-GUIDELINES.md`, the release notes; `origin/main` merged in after webcpp#65 | `fb1e021`, its `main` (webcpp#64) |
| webcpporg/proposals | `codecs/zbase32` | this commit | `f90af53`, its `main` |
| webcpporg/secure (`libs/secure`) | (read only) | `44b1557`, the superproject's gitlink | |
| webcpporg/config (`libs/config`) | (read only) | `9fb4210`, the superproject's gitlink | |

## The commits of codecs

1. `8c3279b` base32's one implementation takes its alphabet as a type, its codec and stream codec
   in `detail/formats/base32_codec.hpp` (D1): base32's tests pass, unchanged but for the detail
   names.
2. `683bd40` z-base-32: the alphabet by masks, the format, its tests against pkarr's vectors, the
   `noexcept`, allocation and `<windows.h>` tests, the include boundaries, `meta/libraries.json`.
3. `1a4365b` the own lanes: the constant-time paths, dudect's two cases, the fuzz target and its
   corpus.
4. `cb8afe5` the page: its section, the example `zbase32_pkarr.cpp`, the tables, the changelog.
5. `e55940b` the lint's findings on the tests (trailing commas, a function split).

## The verification (head `e55940b`, superproject `fb1e021`)

| Lane | Result |
| --- | --- |
| clang, gcc-15, wasip2, wasip3, Emscripten over codecs' test, example and fuzz | 0 failed, 0 skipped |
| `b2 libs/codecs/doc` | built, the example's region included |
| Native dudect, release (macOS arm64) | every case below 10; zbase32_decode 2.15 (A/A 3.05), zbase32_encode 1.70 (A/A 1.16) |
| Linux constant-time (ctgrind, ctgrind_space, msan, dudect, planted leaks) | status 0, judge 0 |
| Linux fuzz (every target, zbase32's among them) | status 0 |
| MSVC 14.3 and 14.5 x64 debug, codecs' test and example | 220 passed each, new failures 0 |
| macOS lint (clang-format, clang-tidy, the text rules) | clean |
| Linux lint (files mode) | CLEAN: the CI lint would pass |

## Rulings made while building

- The decode bound of z-base-32 is exact, so `max_encoded_size` reaches `SIZE_MAX`, the size
  sentinel, at `5 * (SIZE_MAX / 8) + 4` bytes (a text of exactly `SIZE_MAX` characters): that input
  is refused as too long, one byte below base32's padded limit. No such input fits in memory.
- `secure::constant_time::lookup` gives a value's symbol, as bech32's character does; the inverse is
  the masks against the 32 symbols, as bech32's value is.
- codecs' changelog keeps ten lines: z-base-32 joins base32's line.
- pkarr's own invalid key of `keys.rs` (`c1bkg8...mbus`) is a non-canonical text: codecs refuses it
  with `invalid_padding` (design R5), recorded in the vectors.

## The pull requests and CI

| Repository | Pull request | CI | Merge commit |
| --- | --- | --- | --- |
| webcpporg/codecs | #6 | run 47264909011: 28 passed, 1 skipped (the tools' tests, not run for a library) | `85061b2`; `main`'s run 47274253723 green |
| webcpporg/proposals | #38 | check, front-matter: passed | this branch's merge |
| webcpporg/webcpp | #65 (the batch) | run 47338939870: green (one job rerun after the runner lost its connection) | `cb0bf50`; `main`'s run 47372798914 green |
