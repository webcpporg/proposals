# Tasks

None is started. The values of the target come from json_schema's measurements (its task 1.4b);
the target can be merged first with Boost's defaults and a stated "to be measured", or after
them, as the owner prefers.

## 1. The target

- [ ] 1.1 A test first (`tools/test/`): a program naming `/webcpp//boost_regex` sees the configured `BOOST_REGEX_MAX_BLOCKS` and cache macros, and a program naming `/boost//regex` is not webcpp's route (the test documents the target to name)
- [ ] 1.2 The Jamroot: `alias boost_regex` with `<library>/boost//headers` and the two macros, in the `explicit` list beside `boost_json`, with a comment naming json_schema's measurement
- [ ] 1.3 `BOOST_REGEX_MAX_BLOCKS`: the value json_schema's measurement gives (its default step budget ends every search first, on native, wasip2, wasip3 and Emscripten), recorded with the measurement's reference
- [ ] 1.4 The block cache: synchronised or `BOOST_REGEX_MAX_CACHE_BLOCKS=0`, as json_schema's threads test under ThreadSanitizer proves, recorded with the test's reference

## 2. The CI

- [ ] 2.1 `tools/ci/matrix.py`'s `OWN_LANE_PACKAGES`: `('json_schema', 'threads-tsan', 'native')` and `('json_schema', 'threads-asan', 'native')` with `llvm-18` and `libclang-rt-18-dev`, and its comment; `tools/ci/matrix_test.py` updated
- [ ] 2.2 The lint job installs them (`lint-packages`), checked by its test

## 3. The rules and the specification

- [ ] 3.1 `CODING-GUIDELINES.md`: Boost.Regex is named by `/webcpp//boost_regex`, never by its own macros or `/boost//regex`; chapter 15 or 17 as the owner places it
- [ ] 3.2 Validate with `openspec validate --all --strict --no-interactive`, `tools/proposals.py readme`, `tools/proposals.py check` and `tools/proposals_test.py`
- [ ] 3.3 The superproject's pull request, opened by the owner; CI green on `main`; the change archived, which writes the requirements into `specs/organization/spec.md`
