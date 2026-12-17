# Tasks

None is started. Group 0 is what 0.1.0 left open; group 1 builds `design.md` D1 and D2; groups 2
and 3 build D3 and D4, which json_schema's task 1.4b (its Boost backend) waits for; group 4
releases them. `reference/design.md` holds the detail each task needs.

## 0. Before: what 0.1.0 left open

- [x] 0.1 MSVC 14.3 and 14.5 green: the superproject loads every Jamfile on Windows (`path.exists` given native paths) and the allocation test counts through the program's own heap; seen green on 2026-10-13 in CI run 38437880165
- [ ] 0.2 `AGENTS.md`'s bullet on the regex bounds still names `max_regex_alternatives`, which the validator no longer has: reword it
- [ ] 0.3 Measure the stack `is_regex` needs at `max_regex_nesting` on wasm32-wasip2 at `-O0` for the current validator, and state it in `AGENTS.md` and the page; after group 2, measure it again per nesting level for the walk with no visitor and with `feature_report`

## 1. The entry point and the strategies (design D1, D2)

- [ ] 1.1 Decide O2 (composition) and O4 (names) with the owner (O1 decided on 2026-12-06: the `is_x` functions stay)
- [ ] 1.2 `<webcpp/lexical/is.hpp>`: `is`, `strategy_for`; compile-fail tests for a strategy of another format, a callable without a `string_view`, one without a `bool`
- [ ] 1.3 The format tags and their default strategies for every format, each with `rule()` where a rule exists; the default-equivalence and rule-equivalence tests over every string of the unit tests and the suite
- [ ] 1.4 The configured strategies: `time::rfc3339{leap}`, `date_time::rfc3339{leap}` (D10, with JSON Schema v1's `date-time` run with `refused`), `relative_json_pointer::draft{manipulation}`, `iri::rfc3987{resource}`, `iri_reference::rfc3987{resource}`, `regex::ecma262{max_length, max_nesting}`
- [ ] 1.5 `noexcept` follows the strategy: the `static_assert`s of `reference/design.md` section 10
- [ ] 1.6 The suite runner, the allocation test and the examples through `is<F>`; the `is_x` functions kept (O1), each checked equal to `is<F>` over every string
- [ ] 1.7 The page's chapter "Strategies", the reference, the changelog lines of the migration

## 2. The parse walk and the feature report (design D3)

Decided by the owner on 2026-12-06: O3 moot, O5 and O8 (option B: no regex library; the class
queries in lexical, the traits in json_schema; the 48 features).

- [ ] 2.1 Tests first: the walk's verdict against `is_regex` and V8 over the generated patterns (`regex_v8`), a counting visitor called for exactly the valid ones, the clamp and `nesting_applied`, `too_long` never read, an invalid pattern reaching no visitor
- [ ] 2.2 The visitor concept and its compile-fail tests: a misspelled member, a wrong parameter type, a member not in `handles`; the empty visitor; the three return types, `stopped` and `visitor_error`; `noexcept` and `constexpr` following the members
- [ ] 2.3 The validator refactored into `walk<V>` (pass 1 with no visitor is `is_regex`, pass 2 the same code with the visitor), `capturing_groups`, `decode_name`; `is_regex` and `check_regex` unchanged in answer
- [ ] 2.4 The 17 events with their places; tests of the events against the reading of the prototype's `translate()` over `regex_test`'s cases and the valid generated patterns
- [ ] 2.5 The facts: widths up the recursion; the scratch table (`group_facts`) filled before the first event, `forward`, `into_quantified`, `groups_of_name`; a scratch too small is `beyond_bounds` and never overrun
- [ ] 2.6 `<webcpp/lexical/regex/features.hpp>`: the 48 features with their numbers pinned, `features` of 128 bits, `feature_report`, `report_features`; a test per feature with a pattern that sets it and one that does not
- [ ] 2.7 Measurements, stated on the page: the frame per nesting level (task 0.3), a micro-benchmark of a member's error return against `void`, the worst-case time at `max_regex_length` (named groups included); the allocation test with every visitor of the tests

## 3. ECMA-262's character classes (design D4)

- [ ] 3.1 `tools/generate_tables.py` extended: the membership of every class `lookup_property` resolves and simple case folding (C and S), in the same run as the names, into a generated header read only by `regex/classes.hpp`; the `generated` lane compares it byte for byte
- [ ] 3.2 `<webcpp/lexical/regex/property.hpp>`: `property`, `lookup_property` (the walk's one lookup), `short_name`, `long_name`; a test that the lookup and `is_regex` agree on every generated name and on each with one letter's case changed
- [ ] 3.3 `<webcpp/lexical/regex/classes.hpp>`: `char_class`, `contains`, `contains_ignoring_case`, `ranges`, `canonicalize`, `case_orbit`; tests against the generated tables for every code point, ECMA-262's `\s`, `\d` and `\w` (with and without u+i), the two negations under `i`, surrogates and values above U+10FFFF
- [ ] 3.4 The include boundaries: the `except` lists gain `regex/*.hpp`; the regex headers refuse `locale`, `clocale`, `cctype` and `cwctype`; the ban on `boost/regex`, `webcpp/regex` and `srell` has no exception; a test that changes the global and the C locale and sees no difference
- [ ] 3.5 A micro-benchmark of `contains` per code point, stated on the page
- [ ] 3.6 O7, when the owner decides it: V8 as the oracle of the classes in the `oracle` lane

## 4. The next version

- [ ] 4.1 The version's changelog, the page reviewed, the lint and the site checked locally, CI green on every lane, the tag
