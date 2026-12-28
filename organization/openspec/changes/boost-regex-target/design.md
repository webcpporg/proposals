## Context

Boost.Regex 1.92 is header-only and ships with Boost's headers, so a library can include
`<boost/regex.hpp>` with `/boost//headers` alone. Its behaviour, though, depends on macros read
in its headers:

- `BOOST_REGEX_MAX_BLOCKS`: how many 4 KiB blocks one search's backtracking stack may take.
  Past it Boost raises `error_stack`, which without exceptions aborts the program.
- `BOOST_REGEX_MAX_CACHE_BLOCKS`: how many freed blocks a process-wide cache keeps for the next
  search (16 by default). The cache is global state shared by every thread; Boost guards it
  with atomics when it is built with thread support.

webcpp::json_schema's genesis (D5, decided by the owner on 2026-12-03 and 2026-12-06) runs
patterns on Boost.Regex through a counting iterator that ends a search at a step budget, and
states a ceiling on what a search allocates: per search, `BOOST_REGEX_MAX_BLOCKS` times 4 KiB;
a search ends at the budget or at the cap, whichever comes first, measured together on every
target. Its compiled schema is shared between threads (`specs/json_schema/spec.md`, "The
compiled schema"), and the Boost backend's thread strategy is "shared", on three conditions: the traits never read
the locale, the block cache is synchronised or off, and a threads test passes under
ThreadSanitizer and AddressSanitizer.

## Goals / Non-Goals

**Goals:**

- One configuration of Boost.Regex in every program of webcpp, set in one place.
- The values json_schema's guarantees rest on: a cap that bounds a search's memory, a cache
  safe to share.
- The sanitizer runtimes json_schema's threads lanes need, installed by the CI.

**Non-Goals:**

- Building Boost.Regex from sources, or ICU (`boost/regex/icu.hpp`): webcpp uses it header-only,
  over its own traits class.
- The step budget's value, the traits class, the threads test itself: json_schema's genesis.
- A sanitizer lane for every library: the own lanes are json_schema's, declared in its
  `test/Jamfile`.

## Decisions

### D1. One explicit alias at the root carries the configuration

`alias boost_regex : : : : <library>/boost//headers <define>BOOST_REGEX_MAX_BLOCKS=<value>
<define>...` in the Jamroot, named in the `explicit` list beside `boost_json`. Usage
requirements reach every program that names the target, so every translation unit sees the same
values. `BOOST_REGEX_MAX_BLOCKS` is 1024, Boost's default, written in the Jamroot with the
reference of json_schema's measurement (its page "Regular expressions").

The cap does not always come after json_schema's step budget (10,000,000 steps plus 64 per
byte), and no finite value makes it so (owner, 2026-12-15): for a repeat of backtracking
alternatives (`^(?:a|ab)*$`, `^(?:a+?)*$`) Boost.Regex keeps about 100 bytes of its stack per
code point while spending few steps, so the cap is reached from about 64 KiB of text natively
and 128 KiB on the 32-bit wasm targets. With exceptions json_schema answers `limit`; without
them it states no heap ceiling and treats the backend as dangerous, reason `unbounded`.

Rejected: a larger cap (more memory per search for the same failure on a longer text); the
configuration in json_schema's `build.jam` (a second library including Boost.Regex
would bring its own values, an ODR violation with no diagnostic); the configuration in a header
of json_schema defining the macros before `<boost/regex.hpp>` (any other include of Boost.Regex
first breaks it silently); `/boost//regex` (the system's compiled Boost.Regex, which webcpp does
not use, and no configuration).

### D2. The block cache: synchronised or off, whichever the threads test proves

On a target with threads, Boost's cache is guarded by atomics when Boost.Regex is configured for
threads; on Emscripten (single-threaded) the question does not arise. The target sets the cache
to what json_schema's threads test proves safe under ThreadSanitizer: Boost's synchronised cache
if it passes, else `BOOST_REGEX_MAX_CACHE_BLOCKS=0`, which Boost supports and which costs one
allocation per block instead of a reuse. The decision of the owner (2026-12-06) is that either is
acceptable and that the test decides; the Jamroot records which one, with the test's reference.

### D3. The sanitizer lanes are json_schema's own lanes; the superproject installs their runtime

The superproject already runs own lanes with sanitizers (crypto's and codecs' `fuzz`, the
`constant-time` lanes): a library declares the lane with `webcpp.lane` in its `test/Jamfile`,
and `tools/ci/matrix.py`'s `OWN_LANE_PACKAGES` names the packages the lane's job installs. The
threads lanes follow it: json_schema declares `threads-tsan` and `threads-asan` (native, Clang
18), and `OWN_LANE_PACKAGES` gains `('json_schema', 'threads-tsan', 'native')` and
`('json_schema', 'threads-asan', 'native')` with `llvm-18` and `libclang-rt-18-dev`. Its lane
`fuzz`, added on 2026-12-23, has the entry that crypto's and codecs' have.

Rejected: two new lanes in `LANES` for every library (a cost every library pays for one
library's need); the threads test in an ordinary lane without sanitizers (a data race passes
unseen).

## Risks / Trade-offs

- [A search reaches the cap before the step budget] -> a `limit` with exceptions, which
  json_schema's test checks; without them its patterns are refused as `unbounded` unless the
  caller accepts that (D1).
- [A cache off costs speed] -> one allocation per 4 KiB block of a search; measured by
  json_schema's benchmark if D2 chooses it.
- [A program includes Boost.Regex without the target] -> it compiles Boost's defaults; webcpp's
  libraries never do so, since json_schema's include boundaries allow `boost/regex` in one
  header, whose library names the target.

## Migration Plan

None: no library names Boost.Regex today. json_schema's task 1.4b names the target once it is
merged.

## Open Questions

- The block cache: json_schema's threads test passes under ThreadSanitizer and AddressSanitizer
  with Boost's synchronised cache of 16 blocks, so D2's question is answered by keeping it.
