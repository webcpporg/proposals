# Boost.Regex in one configuration: status

Written 2026-12-06, updated 2026-12-15. Draft: written in a local superproject worktree and used
by json_schema's tests, not committed.

## Decisions it records

- 2026-11-29 and 2026-12-03: Boost.Regex's configuration is shared by every user through one
  superproject target; `BOOST_REGEX_MAX_BLOCKS` was to be set so that json_schema's step budget
  ends a search before the cap (json_schema's genesis, D5); superseded on 2026-12-15.
- 2026-12-06: the block cache is synchronised or off, the threads test under ThreadSanitizer and
  AddressSanitizer decides; the target is the organization's change, in a pull request of its
  own.

- 2026-12-15: no finite cap comes after the budget for every pattern, so the cap stays at
  Boost's default of 1024 blocks and a search ends at whichever comes first (`../design.md`, D1).

## Where things stand on the superproject

Read on 2026-12-06 at `webcpporg/webcpp` `f724089`:

- the Jamroot's `explicit` list is `boost_version throw_exception boost_json boost_url
  boost_charconv boost_locale node-test emscripten-reference` and the aggregates; no
  `boost_regex`;
- no library names Boost.Regex (`git grep -n 'boost/regex' libs` finds only lexical's include
  boundary that forbids it);
- `tools/ci/matrix.py`'s `OWN_LANE_PACKAGES` holds crypto's, secure's and codecs' sanitizer
  lanes, the model of D3.

## What is written (2026-12-09)

`superproject.diff` is the superproject worktree's change against `webcpporg/webcpp` `f724089`,
the submodule `libs/lexical`'s move left out (it belongs to lexical's change `strategies`):

- the Jamroot's `alias boost_regex` with Boost's defaults written out
  (`BOOST_REGEX_MAX_BLOCKS=1024`, `BOOST_REGEX_MAX_CACHE_BLOCKS=16`), in the `explicit` list;
- the submodule `third_party/libs/ecma262-regex-test-data` at `e3041c1` (shallow, about 408 MB
  checked out) and its target in `third_party/Jamfile`, with its row in `CODING-GUIDELINES.md`,
  chapter 10, and its name in `AGENTS.md`;
- `OWN_LANE_PACKAGES` with json_schema's `threads-tsan` and `threads-asan`, and its test.

Apply it with `git apply --index superproject.diff` on a worktree of `f724089`, then
`git submodule update --init third_party/libs/ecma262-regex-test-data`. The threads lanes passed
with the cache of 16 blocks (task 1.4). Not written: the target's own test (task 1.1), the lint
job's packages check (task 3.2) and the guidelines' rule (task 4.1). The cap (task 1.3)
is decided, 1024; the Jamroot's comment in `superproject.diff` still says the budget must end
every search before it and that the values wait for measurement, to be rewritten with task 1.2.

## How to resume

Do `tasks.md` in order once json_schema's task 1.4b has measured the cap and run the threads
test; or merge the target first with the values marked "to be measured", as `tasks.md` allows.
