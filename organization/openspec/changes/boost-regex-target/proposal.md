## Why

webcpp::json_schema runs a schema's `pattern` and `patternProperties` on Boost.Regex 1.92,
header-only, by default (json_schema's genesis, `design.md` D5). Boost.Regex reads its limits
from macros: `BOOST_REGEX_MAX_BLOCKS` caps the backtracking stack of one search, and the block
cache (`BOOST_REGEX_MAX_CACHE_BLOCKS`) is process-wide state shared by every search. Two
translation units of one program that see two values of one of these macros compile two
definitions of the same inline code, an ODR violation with no diagnostic. And json_schema needs
the values to be chosen, not defaulted: the block cap is the ceiling it states for one search's
memory (a search that reaches the cap aborts without exceptions), and its compiled patterns
are searched from several threads at once, so the cache must be safe to share or not be there.

The configuration therefore belongs to the superproject, in one target every user of Boost.Regex
names, as `/webcpp//boost_json` carries Boost.JSON's. The Jamroot has no such target today. The
owner decided on 2026-12-06 that it is the organization's change, in a pull request of its own.

## What Changes

- **`/webcpp//boost_regex`**: an explicit, header-only alias of the Jamroot whose usage
  requirements are Boost's headers and Boost.Regex's one configuration:
  `BOOST_REGEX_MAX_BLOCKS` at 1024, Boost's default written out: a search ends at json_schema's
  step budget or at the cap, whichever comes first, as it measured on every target; and
  the block cache either synchronised (Boost's
  own, on a target with threads) or off (`BOOST_REGEX_MAX_CACHE_BLOCKS=0`), whichever
  json_schema's threads test proves under ThreadSanitizer. A library that includes Boost.Regex
  names this target, never `/boost//regex` nor its own macros.
- **The sanitizer runtimes for the threads lanes**: json_schema declares two own lanes
  (`threads-tsan`, `threads-asan`) that run its threads test natively under ThreadSanitizer and
  AddressSanitizer with Clang 18; `tools/ci/matrix.py`'s `OWN_LANE_PACKAGES` gains their
  packages (`llvm-18`, `libclang-rt-18-dev`), as for crypto's and codecs' sanitizer lanes, and
  those of its lane `fuzz`, the same.
- **The ECMA-262 regex test data**: the submodule `third_party/libs/ecma262-regex-test-data`
  (corvus-dotnet's corpus at `e3041c1`, shallow, MIT, its test262 files under BSD-3-Clause),
  V8's answers to the validity of patterns and to their matches, which json_schema's regex
  conformance test reads; `third_party/Jamfile`'s target `ecma262-regex-test-data` defines
  `WEBCPP_TEST_ECMA262_REGEX_TEST_DATA`, its row in `CODING-GUIDELINES.md`, chapter 10, and its
  name in `AGENTS.md`'s tree.
- The organization's specification: "Build: The aggregates and the explicit targets" names
  `boost_regex` among the explicit targets, and a new requirement states the target and its
  configuration.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `organization`: the requirement "Build: The aggregates and the explicit targets" is modified,
  and the requirement "Build: Boost.Regex in one configuration" is added.

## Impact

- **Kind:** the organization (the superproject's build and CI).
- **Implementation:** a pull request on `webcpporg/webcpp` (the Jamroot, `third_party/`,
  `tools/ci/matrix.py`, `CODING-GUIDELINES.md`, `AGENTS.md`, a test of the target), opened by the
  owner. Written in a local superproject worktree, not committed: `reference/superproject.diff`.
- **Status:** draft: the target, the test data and the threads lanes are written and used by
  json_schema's tests; the target's test remains (`reference/STATUS.md`).
- **Dependencies:** Boost.Regex 1.92, which Boost 1.92's headers already hold; no download, no
  compiled library.
- **Other proposals:** json_schema's genesis (`libraries/json_schema/openspec/changes/genesis/`)
  names `/webcpp//boost_regex` in its build target and declares the two threads lanes; its task
  1.4b (the Boost backend) waits for this change. lexical names no regex library and is not
  affected (its change `strategies`).
- **Breaking changes:** none; no library names Boost.Regex today.
