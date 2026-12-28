# Tasks

Written in a local superproject worktree, not committed; `reference/superproject.diff` holds it
(`reference/STATUS.md`). A box is checked when that work is committed on the superproject.

## 1. The target

- [ ] 1.1 A test first (`tools/test/`): a program naming `/webcpp//boost_regex` sees the configured `BOOST_REGEX_MAX_BLOCKS` and cache macros, and a program naming `/boost//regex` is not webcpp's route (the test documents the target to name)
- [ ] 1.2 The Jamroot: `alias boost_regex` with `<library>/boost//headers` and the two macros, in the `explicit` list beside `boost_json`, with a comment naming json_schema's measurement
- [ ] 1.3 `BOOST_REGEX_MAX_BLOCKS`: 1024, Boost's default, recorded with the reference of json_schema's measurement; the comment says a search may reach it before the step budget
- [ ] 1.4 The block cache: synchronised or `BOOST_REGEX_MAX_CACHE_BLOCKS=0`, as json_schema's threads test under ThreadSanitizer proves, recorded with the test's reference

## 2. The test data

- [ ] 2.1 The submodule `third_party/libs/ecma262-regex-test-data` at `e3041c1`, shallow; `third_party/Jamfile`'s target `ecma262-regex-test-data` (its define `WEBCPP_TEST_ECMA262_REGEX_TEST_DATA`, `webcpp.data`, a stop with the `git submodule update --init` command when it is not checked out); its row in `CODING-GUIDELINES.md`, chapter 10, and its name in `AGENTS.md`'s tree

## 3. The CI

- [ ] 3.1 `tools/ci/matrix.py`'s `OWN_LANE_PACKAGES`: `('json_schema', 'threads-tsan', 'native')`, `('json_schema', 'threads-asan', 'native')` and `('json_schema', 'fuzz', 'native')` with `llvm-18` and `libclang-rt-18-dev`, and its comment; `tools/ci/matrix_test.py` updated
- [ ] 3.2 The lint job installs them (`lint-packages`), checked by its test

## 4. The rules and the specification

- [ ] 4.1 `CODING-GUIDELINES.md`: Boost.Regex is named by `/webcpp//boost_regex`, never by its own macros or `/boost//regex`; chapter 15 or 17 as the owner places it
- [ ] 4.2 Validate with `openspec validate --all --strict --no-interactive`, `tools/proposals.py readme`, `tools/proposals.py check` and `tools/proposals_test.py`
- [ ] 4.3 The superproject's pull request, opened by the owner; CI green on `main`; the change archived, which writes the requirements into `specs/organization/spec.md`
