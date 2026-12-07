## Why

lexical 0.1.0's 22 functions have four shapes: `is_x(s)` for 17 of them,
`is_time(s, leap_seconds)`, `is_relative_json_pointer(s, index_manipulation)`, and `is_iri(s)` /
`is_iri(s, memory_resource&)` with the same pair for `is_iri_reference`. A program cannot treat
the formats alike (a table of formats needs a wrapper per format), cannot choose another
implementation of a format, and must accept lexical's own regex validator. `is_date_time`
cannot refuse second 60, which JSON Schema v1 asks. And webcpp::json_schema's pluggable regex
backend needs, from the one ECMA-262 parser webcpp has, what an engine's adapter is built on:
each construct of a pattern, the features it uses, and ECMA-262's character classes. lexical
offers them without becoming a regex engine: by the owner's decision of 2026-12-06, it depends
on no regex library.

## What Changes

- **One entry point:** `lexical::is<Format>(std::string_view s, Strategy const& strategy =
  Format::default_strategy{})` for every format, any callable `bool(std::string_view)` accepted
  as a strategy, the strategies webcpp ships bound to their format.
- **Configuration moves into strategies:** `time::rfc3339{.leap}`, `date_time::rfc3339{.leap}`
  (new), `relative_json_pointer::draft{.manipulation}`, `iri::rfc3987{.resource}`,
  `regex::ecma262{.max_length, .max_nesting}`; each shipped strategy gives its grammar rule.
- **The parse walk** (`ecma262::walk`): the validator reports each construct of a valid pattern
  to a visitor of named `on_*` members, which declares the events it handles; two passes, so
  that `is_regex` is the walk without a visitor; the facts a construct's text does not give,
  through a scratch table the caller owns; errors as values; the nesting clamp reported.
- **The feature report:** 48 numbered features, where regex engines were seen to differ, set by
  a visitor of lexical's.
- **ECMA-262's character classes:** `\d`, `\w`, `\s`, `\p{...}`, simple case folding, as
  `constexpr` queries over lexical's Unicode tables, without locale.
- **No regex library:** the first design's Boost.Regex strategy (`via_boost_regex`,
  `boost_regex_compiles`, `ecma262_traits`) and matching interface are dropped; they are
  json_schema's Boost backend.
- The 22 `is_x` functions stay (O1, decided), each equal to `is<F>` with the default strategy.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `lexical`: adds the entry point, the strategies, the parse walk, the feature report and the
  class queries; modifies the public headers and the include boundaries for the headers under
  `regex/`.

## Impact

- **Kind:** a change to a library of webcpp's own.
- **Implementation:** not started. `reference/design.md` is the design, written on 2026-10-13
  from the owner's request and revised on 2026-12-06 (section 6); `reference/prototype/` is the
  ECMA-262 to Boost.Regex translator of the feasibility study (`reference/feasibility.md`:
  identical to V8 on 20,130 fuzzed patterns), whose reading of a pattern the walk's tests compare
  with, and whose Boost-specific half json_schema's Boost backend takes.
- **Status:** draft: designed; O1, O3, O5, O6 and O8 decided, O2, O4 and O7 open; nothing built.
- **Dependencies:** none new; no regex library.
- **Other proposals:** json_schema's genesis: its task 1.4b (the Boost backend) waits for
  groups 2 (the walk and the features) and 3 (the class queries). lexical needs neither
  Boost.Regex nor the organization's change `boost-regex-target`, which json_schema's Boost
  backend needs.
