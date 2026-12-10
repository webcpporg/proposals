## Context

lexical 0.1.0 (the change `genesis`) answers each format through a function of its own, in four
shapes. Reviewing that interface on 2026-10-13, the owner asked for one entry point whose
behaviour a developer chooses: a format, a strategy that prepares the arguments, and a functor
(a judge) that receives them, with webcpp's implementations as ready strategies and Boost.Regex
as one a developer may choose for regular expressions, receiving the pattern in the form
Boost.Regex takes. The owner decided the same day that lexical continues as a work-in-progress
specification: nothing of this change is built. `reference/design.md` is the full design, with
the API, the headers, the tests and the documentation; this document records its decisions.

On 2026-12-06, designing webcpp::json_schema's pluggable regex backend, the owner replaced the
Boost.Regex part (option B): lexical stays free of Boost.Regex and of every regex library, and
everything specific to Boost.Regex (the emitter of Boost's syntax, its unsupported constructs,
`ecma262_traits`, compiling and searching) is json_schema's Boost backend. lexical offers
instead two engine-neutral interfaces any engine builds on: a parse walk that reports each
construct of a pattern to a visitor, with a feature report on it, and ECMA-262's character
classes over lexical's Unicode tables. D3 and D4 record them.

## Goals / Non-Goals

**Goals:**

- One signature for every format, so that formats can be handled by templates and tables.
- Webcpp's implementations as ready strategies; any callable as a developer's own.
- One parser for ECMA-262 patterns: validity, the walk and the feature report never disagree
  with each other nor with V8.
- What an emitter for any engine needs from a pattern, and what a matcher needs of ECMA-262's
  classes, without a regex library in lexical.

**Non-Goals:**

- Changing any verdict of 0.1.0's default behaviour (`date_time`'s new option defaults to
  0.1.0's answer).
- Running regular expressions in `is<regex>`: the default strategy still only checks syntax.
- Any regex engine, its syntax, its traits, compiling or searching: json_schema's backend
  (`regex/boost_regex.hpp` there) and any other adapter are built outside lexical.
- Judging what an engine can run: lexical labels a pattern's features; a backend's table of
  them is json_schema's.

## Decisions

### D1. One entry point, strategies and judges

`template <class Format, class Strategy = typename Format::default_strategy> bool
is(std::string_view, Strategy const& = {})`, constrained by `strategy_for<Strategy, Format>`:
any callable `bool(std::string_view)`, and, when it declares `using format`, one of that format
alone. Formats are tags nesting their strategies (`time::rfc3339{.leap = ...}`,
`iri::rfc3987{.resource = ...}`, `regex::ecma262{...}`); a strategy webcpp ships gives its
configured grammar rule through `rule()`, and `is<F>(s, S{c})` equals `parse(s,
S{c}.rule()).has_value()`. `noexcept` follows the strategy. Sources: Boost.Geometry's
strategies (a default per type, others passed in), Boost.Math's policies (one object, several
decisions), Boost.URL's rules (a rule carries its configuration).

### D2. `date_time` takes `leap_seconds`

A `date-time` holds a `time`, and 0.1.0's `date_time_rule_t` always allows second 60, so
JSON Schema v1's `date-time` cannot be checked. `date_time::rfc3339` gains `leap`, defaulting to
`allowed`, which changes no answer by default.

### D3. The parse walk: one parser, a visitor, a feature report

`ecma262::walk(pattern, visitor, scratch, limits)` (`<webcpp/lexical/regex/walk.hpp>`, detail in
`reference/design.md` section 6) runs the validator twice: pass 1 is `is_regex`'s reader and
gives the verdict; only for a valid pattern, pass 2, the same code instantiated with the
visitor, reports every construct. A visitor never sees an invalid pattern, the verdict never
depends on it, and `walk(p)` without a visitor is `is_regex(p)`.

- **The visitor** is a class with one named member per event (`on_literal`, `on_group_begin`,
  `on_quantifier`, ... 17 events), each taking its event struct; a member it lacks does nothing.
  It MUST declare `static constexpr event_set handles`, and the concept `visitor` checks both
  ways (each declared event has its member with the right signature; each `on_` member is
  declared), so a misspelled member or a wrong parameter type does not compile. A member returns
  `void`, `walk_control` (`proceed`, `stop`) or `boost::system::result<void>`, whose error stops
  the walk and is returned in `walk_result::visitor_error`: errors as values. `noexcept` and
  `constexpr` follow the members.
- **The events** have begin and end for groups, lookarounds and classes, one event at each `|`,
  the quantifier after its atom (naming where the atom starts and the groups inside it), and a
  `place` in each (byte offsets, the modifiers in force, the depth). They carry everything an
  emitter for any engine needs: code points with the escape that wrote them, classes, ranges and
  negation, `\d \w \s`, resolved properties, anchors and `\b`, groups of every kind with their
  numbers and names, lookarounds, backreferences, quantifiers greedy and lazy with their bounds,
  alternation, `[]` and `[^]`, the `i`, `m` and `s` modifiers.
- **Facts a construct's text does not give** are computed by lexical, so that every feature is a
  function of one event: widths (returned up the recursion); on a backreference, its group, the
  groups of its name, whether it is `forward` and whether its group is `into_quantified`. These
  need the whole pattern: pass 2 fills a scratch table the caller gives (`group_facts`, one
  entry per capturing group, `capturing_groups(p)` long), which keeps the walk linear and lexical
  without allocation; a table too small answers `beyond_bounds`; a visitor that does not handle
  `backreference` passes an empty one.
- **The verdict** is `valid`, `invalid`, `too_long` (past `max_length`, never read) or
  `beyond_bounds` (past the nesting applied, or a scratch table too small), with `why`, `offset`,
  `stopped`, `visitor_error`, `groups` and `nesting_applied`. A `max_nesting` above the reader's
  ceiling of 64 (`limits::nesting_ceiling`, the arrays of the duplicate-name check) is clamped to
  it, and the caller is told: `nesting_applied`, and a `why` that names the ceiling. The caller
  decides what a pattern past the bounds means (json_schema: `unsupported_regex`).
- **The feature report** (`<webcpp/lexical/regex/features.hpp>`): 48 features, from `core` (0)
  to `quantified_nullable` (47), each a construct where engines were seen to differ
  (json_schema's spike, lexical's feasibility study). Numbers are fixed and only appended, the
  set holds 128 bits, `core` is set for every valid pattern, and `feature_report` is a visitor of
  lexical's that sets them from each event alone. The list is `reference/design.md` section 6.5
  (O8, decided).
- **Sources:** Boost.JSON's `basic_parser` (a handler of named members known at compile time, so
  validation is the walk with an empty handler; its handler keeps its own error); RapidJSON's
  reader (a handler's stop is not a parse error); regexpp, the ECMA-262 parser ESLint uses
  (optional callbacks per construct, enter and leave, offsets; the validator with no callbacks
  is the validation); Rust's `regex-syntax` visitor (pre and post, an event between
  alternatives).
- **Alternatives:** a visitor of virtual functions (an indirect call per event, and `is_regex`
  pays or needs a second parser); one overloaded `operator()` per event struct (rejected by the
  owner: no operator or function overloading); a handler that must write every member
  (Boost.JSON's burden); optional members without the `handles` declaration (a typo is silently
  ignored); a pull reader (the validator rewritten as a state machine, losing what V8 proved);
  one pass that mutes a stopped visitor (a visitor sees a prefix of an invalid pattern, and
  `invalid` must be ordered before the visitor's own refusal by every caller); facts by
  rescanning the pattern per backreference (O(length times backreferences), seconds on a hostile
  pattern of 64 KiB); a fixed work bound instead (a legitimate pattern refused).

### D4. ECMA-262's character classes over lexical's tables

`<webcpp/lexical/regex/property.hpp>` and `<webcpp/lexical/regex/classes.hpp>` give what a
matcher's traits or an emitter needs of ECMA-262's classes: a `property` handle from
`lookup_property` (the one lookup the walk uses, so `\p{X}` is valid exactly when it resolves),
with `short_name()` for an emitter; `char_class` (`digit`, `word`, `space`, `of(property)`);
`contains` and `contains_ignoring_case(class, complement, cp)` for the inner loop; `ranges` (a
lazy, sorted, merged view) for an emitter that writes classes out; `canonicalize` (u-mode
Canonicalize, simple case folding C and S) and `case_orbit`. All are `constexpr` and `noexcept`
over `constexpr` tables: no locale, no global state, no lazy initialization, so they back the
thread-safety and correctness of any engine built on them. Unicode 17.0.0, pinned by
`tools/unicode.json`, as idna's; one run of `tools/generate_tables.py` writes the names and the
membership. The membership tables are in `classes.hpp` alone, so `is_regex` and the walk do not
compile them.

- **Alternatives:** a 512-bit class mask (the prototype's, Boost's traits' business, not an
  engine-neutral interface); names looked up per query (a string search in the inner loop);
  `std::locale` or `<cctype>` (global state and the wrong classes: ECMA-262's `\s` holds U+FEFF,
  its `\w` and `\d` are ASCII).

## Risks / Trade-offs

- [Two APIs during the move to `is<F>`] -> the `is_x` functions stay (O1), each equal to `is<F>`
  with the default strategy, which the tests check over every string.
- [The second pass costs a parse] -> at most `max_length` bytes, once per pattern, at an engine's
  compile; nothing in a search.
- [Named groups compared by name] -> the walk is linear in the pattern plus those comparisons;
  the worst case at `max_regex_length` is measured and stated.
- [A feature added later is "not measured" for every backend] -> a feature comes with its tagged
  test queries in json_schema's conformance corpus and the shipped backends' tables, in the same
  change.
- [The class tables' size] -> they are in `classes.hpp` alone, which only an engine's adapter
  includes.
- [The tables differ from JavaScript's] -> generated from pinned files and checked byte for byte;
  whether V8 also checks them is O7.

## Migration Plan

Mechanical, listed in `reference/design.md` section 8: `is_time(s, leap)` becomes
`is<time>(s, time::rfc3339{.leap = leap})`, and so on for every function, in one version with
its changelog lines, while the `is_x` functions stay. The regex headers under `regex/` are new and
change nothing for a program that does not include them.

## Open Questions

- **O1.** Decided by the owner on 2026-12-06: remove nothing; the `is_x` functions stay, each
  answering what `is<F>` with the default strategy answers.
- **O2.** Composition (a strategy taking the strategies of its parts, `email` its
  `hostname`'s) in the same version, or later? Recommended: later.
- **O3.** Moot since the owner's decision of 2026-12-06 (option B): lexical depends on no regex
  library.
- **O4.** Format tags in `webcpp::lexical` directly, or in a namespace of their own;
  strategies named by their standard (`rfc3339`, `ecma262`)?
- **O5.** Decided on 2026-12-06: lexical ships the engine-neutral class queries (D4);
  `ecma262_traits`, Boost.Regex's traits built on them, is json_schema's.
- **O6.** Decided by the owner on 2026-11-29: compiling and searching are json_schema's, not
  lexical's.
- **O7.** V8 as the oracle of the ECMA-262 character classes. lexical is to offer queries of
  ECMA-262's classes over its own Unicode tables (`\d`, `\w`, `\s`, `\p{...}`, simple case
  folding), which a regex engine's traits build on. `regex_v8` proves the syntax against V8, not
  the classes: a fault of `tools/generate_tables.py` would leave the tables consistent with
  themselves and different from JavaScript. Proposed: the `oracle` lane asks V8, through the
  Node it pins, for every code point of every class (`/^\p{X}$/u.test(c)`, about 450 classes)
  and for the case-folding orbits under `/ui`, commits the answers as ranges, and a test checks
  the queries against them on every target; the lane stops first unless Node's
  `process.versions.unicode` is the Unicode version lexical pins (17.0.0). To decide: whether
  V8 is the oracle of the classes, and the cost of the lane (about 500 million V8 tests). The
  decision is lexical's alone: json_schema's genesis does not wait for it, and a difference it
  finds would change the answers of every engine built on the queries.
- **O8.** Decided by the owner on 2026-12-06: the 48 features of `reference/design.md`
  section 6.5, with their numbers, appended only.
