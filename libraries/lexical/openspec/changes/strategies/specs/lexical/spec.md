## ADDED Requirements

### Requirement: Strategies: one entry point for every format
The library SHALL declare, in `<webcpp/lexical/is.hpp>`, `template <class Format, class Strategy = typename Format::default_strategy> requires strategy_for<Strategy, Format> constexpr bool is(std::string_view s, Strategy const& strategy = Strategy{})`, whose answer is `std::invoke(strategy, s)` and whose `noexcept` is `std::is_nothrow_invocable_v<Strategy const&, std::string_view>`. Every one of the 19 formats MUST be reachable through it, so that every check of the library has this one signature.

#### Scenario: Every format through the same call
- **WHEN** a program calls `lexical::is<lexical::email>(s)`, `lexical::is<lexical::time>(s)` and `lexical::is<lexical::regex>(s)`
- **THEN** each compiles with the same shape and answers what the format's default strategy answers

#### Scenario: A table of formats without wrappers
- **WHEN** a program stores `[](std::string_view s) { return lexical::is<lexical::date_time>(s); }` and the same for other formats in one `std::array` of `bool (*)(std::string_view)`
- **THEN** it compiles, and each entry answers its format

### Requirement: Strategies: the strategy concept
`strategy_for<Strategy, Format>` SHALL hold when `Strategy const&` is a `std::predicate` on `std::string_view` and, if `Strategy` declares a member type `format`, that type is `Format`. A strategy webcpp ships MUST declare `using format`, so that it serves its own format alone.

#### Scenario: A strategy of another format is refused
- **WHEN** a program calls `lexical::is<lexical::email>(s, lexical::time::rfc3339{})`
- **THEN** it fails to compile, the diagnostic naming the unsatisfied `strategy_for`

#### Scenario: A developer's lambda is a strategy of any format
- **WHEN** a program calls `lexical::is<lexical::uuid>(s, [](std::string_view text) { return text.size() == 36; })`
- **THEN** it compiles, and the answer is the lambda's

#### Scenario: A callable that takes no string is refused
- **WHEN** a program calls `lexical::is<lexical::uuid>(s, [](int) { return true; })`
- **THEN** it fails to compile

### Requirement: Strategies: format tags and their default strategies
Each format SHALL be an empty struct in `webcpp::lexical` that nests its strategies and names `default_strategy`: `date_time::rfc3339`, `date::rfc3339`, `time::rfc3339`, `duration::rfc3339`, `email::rfc5321`, `idn_email::rfc6531`, `hostname::rfc1123`, `idn_hostname::idna2008`, `ipv4::rfc2673`, `ipv6::rfc4291`, `uri::rfc3986`, `uri_reference::rfc3986`, `iri::rfc3987`, `iri_reference::rfc3987`, `uri_template::rfc6570`, `json_pointer::rfc6901`, `relative_json_pointer::draft`, `uuid::rfc4122` and `regex::ecma262` (names subject to open question O4). Every default strategy MUST be an aggregate whose configuration is set by designated initializers.

#### Scenario: The default answers as 0.1.0 did
- **WHEN** `is<F>(s)` and 0.1.0's `is_f(s)` are evaluated for every string of the unit tests and of the JSON-Schema-Test-Suite's format tests
- **THEN** they agree on every string, for every format

### Requirement: Strategies: configuration moves into strategies
The configuration of 0.1.0's overloads SHALL be members of the strategies: `time::rfc3339::leap` and `date_time::rfc3339::leap` (`leap_seconds`, default `allowed`), `relative_json_pointer::draft::manipulation` (`index_manipulation`, default `allowed`), `iri::rfc3987::resource` and `iri_reference::rfc3987::resource` (`std::pmr::memory_resource*`, the default resource when null), and `regex::ecma262::max_length` (65,536) and `max_nesting` (32).

#### Scenario: A leap second refused for JSON Schema v1
- **WHEN** a program calls `is<time>("23:59:60Z", time::rfc3339{.leap = leap_seconds::refused})`
- **THEN** the answer is `false`, while `is<time>("23:59:60Z")` answers `true`

#### Scenario: An IRI from the program's arena
- **WHEN** a program calls `is<iri>(s, iri::rfc3987{.resource = &arena})` on a non-ASCII IRI whose mapped URI exceeds 1,024 octets
- **THEN** the mapped copy is taken from `arena` and nothing from the global operator new

### Requirement: Strategies: date-time takes the leap-second policy
`date_time::rfc3339` SHALL have a `leap` member that its `time` part obeys, defaulting to `leap_seconds::allowed`; the suite's JSON Schema v1 `date-time` tests MUST run with `leap_seconds::refused`.

#### Scenario: Second 60 in a date-time
- **WHEN** `is<date_time>("1998-12-31T23:59:60Z", date_time::rfc3339{.leap = leap_seconds::refused})` is evaluated
- **THEN** the answer is `false`, and with the default strategy it is `true`

### Requirement: Strategies: a strategy gives its grammar rule
Every strategy webcpp ships for a format with a grammar rule (all but `ipv4`, `ipv6` and `regex`) SHALL have `rule()`, returning that rule configured as the strategy is, and for every configuration `c` and every string `s`, `is<F>(s, S{c})` MUST equal `boost::urls::grammar::parse(s, S{c}.rule()).has_value()`.

#### Scenario: A configured rule agrees with its strategy
- **WHEN** `time::rfc3339{.leap = leap_seconds::refused}.rule()` parses every time string of the unit tests
- **THEN** each verdict equals that of `is<time>` with the same strategy

### Requirement: Strategies: noexcept follows the strategy
`is` SHALL be `noexcept` exactly when its strategy's call operator is; every strategy webcpp ships MUST be `noexcept` but those of `iri` and `iri_reference`, which may throw `std::bad_alloc`.

#### Scenario: noexcept checked at compile time
- **WHEN** a test evaluates `noexcept(is<email>(s))`, `noexcept(is<iri>(s))` and `noexcept(is<uuid>(s, lambda))` with and without a `noexcept` lambda
- **THEN** they are `true`, `false`, and `true` only with the `noexcept` lambda

### Requirement: Strategies: the is_x functions stay
The 22 functions of 0.1.0 (`is_date_time`, ..., `is_regex`, and the overloads of `is_time`, `is_relative_json_pointer`, `is_iri` and `is_iri_reference`) SHALL stay, with their signatures, and each MUST answer, for every string, what `is<F>` answers with the default strategy configured as the function's arguments say.

#### Scenario: A function and the entry point agree
- **WHEN** `is_time(s, leap_seconds::refused)` and `is<time>(s, time::rfc3339{.leap = leap_seconds::refused})` are evaluated for every time string of the unit tests and of the suite
- **THEN** they agree on every string

### Requirement: Walk: one parser in two passes
`<webcpp/lexical/regex/walk.hpp>` SHALL declare, in `webcpp::lexical::ecma262`, `constexpr walk_result walk(std::string_view pattern, limits = {}) noexcept` and `template <visitor V> constexpr walk_result walk(std::string_view pattern, V& visitor, std::span<group_facts> scratch, limits = {})`. A walk MUST first run the validator of `is_regex` (pass 1), which calls no visitor, and only when its verdict is `valid` run the same reader again with the visitor (pass 2), so that a visitor never sees an invalid pattern and the verdict never depends on the visitor. `walk(p)` MUST answer `valid` exactly when `is_regex(p)` answers `true`, for the default limits.

#### Scenario: The walk agrees with is_regex and with V8
- **WHEN** `regex_v8` runs `walk(p)` and `walk(p, counting_visitor, scratch)` over every generated pattern
- **THEN** the verdict is `valid` exactly when V8 accepts the pattern, and the counting visitor is called for exactly those patterns

#### Scenario: An invalid pattern reaches no visitor
- **WHEN** `(?<=xa+)b\2` is walked with a visitor that handles every event
- **THEN** the verdict is `invalid`, `offset` is the byte of `\2`, and the visitor received no event

### Requirement: Walk: the verdict and its bounds
`walk_result` SHALL hold `verdict` (`valid`, `invalid`, `too_long`, `beyond_bounds`), `why` (a string literal, empty exactly when `valid`), `offset` (the byte where the fault was found), `stopped`, `visitor_error` (a `boost::system::error_code`), `groups` (the capturing groups) and `nesting_applied`. `limits` SHALL hold `max_length` (default `max_regex_length`) and `max_nesting` (default `max_regex_nesting`) and the constant `nesting_ceiling`, 64. A pattern longer than `max_length` MUST be `too_long` without being read; a `max_nesting` above `nesting_ceiling` MUST be clamped to it, `nesting_applied` MUST say so, and a pattern nested past the nesting applied MUST be `beyond_bounds` with a `why` that names the cause: the caller's bound or lexical's ceiling of 64.

#### Scenario: A clamp is reported
- **WHEN** a pattern of `a` inside 70 groups is walked with `limits{.max_nesting = 100}`
- **THEN** the verdict is `beyond_bounds`, `nesting_applied` is 64, and `why` names lexical's ceiling of 64

#### Scenario: The clamp is visible without a fault
- **WHEN** `(a)` is walked with `limits{.max_nesting = 100}`
- **THEN** the verdict is `valid` and `nesting_applied` is 64

#### Scenario: Too long is never read
- **WHEN** a pattern of `max_regex_length + 1` bytes, the last of them ill-formed UTF-8, is walked
- **THEN** the verdict is `too_long`, not `invalid`

### Requirement: Walk: the visitor concept
A visitor SHALL be a class that declares `static constexpr event_set handles` and has, for each event it handles, a member `on_<event>` taking the event's struct by `const&`; an event the visitor does not handle does nothing. `visitor<V>` MUST hold exactly when, for each of the 17 events, `V` declares the event in `handles` and `v.on_<event>(e)` is well-formed and returns `void`, `walk_control` or `boost::system::result<void>`, or `V` neither declares it nor has a member `on_<event>`. The walk MUST call no `operator()` of the visitor and the interface MUST use no overloading to tell events apart.

#### Scenario: A misspelled member does not compile
- **WHEN** a visitor declares `event_kind::literal` in `handles` and names its member `on_litteral`
- **THEN** `walk` with it fails to compile, the diagnostic naming the unsatisfied `visitor`

#### Scenario: A member not declared does not compile
- **WHEN** a visitor has `on_quantifier` but does not declare `event_kind::quantifier`
- **THEN** `walk` with it fails to compile

#### Scenario: The empty visitor is is_regex
- **WHEN** `struct none { static constexpr ecma262::event_set handles{}; };` walks a pattern
- **THEN** it compiles, receives nothing, and the verdict is `is_regex`'s

### Requirement: Walk: what a visitor's member returns
A member returning `void` SHALL let the walk proceed; one returning `walk_control::stop` SHALL end the visitor's events, with `stopped` set and the verdict unchanged; one returning a `boost::system::result<void>` holding an error SHALL end them, with `stopped` set and the error in `visitor_error`. `walk` MUST be `noexcept` exactly when every `on_` member the visitor has is, and `constexpr` when they are.

#### Scenario: An error as a value
- **WHEN** a visitor's `on_lookaround_end` returns an error code for a lookbehind it cannot run
- **THEN** the walk ends its events there, `verdict` is `valid`, `stopped` is true and `visitor_error` is that code

#### Scenario: noexcept follows the members
- **WHEN** `noexcept(walk(p, v, scratch))` is evaluated for a visitor whose members are all `noexcept`, and for one with a member that is not
- **THEN** it is `true`, then `false`

### Requirement: Walk: the events
The walk SHALL report, in source order, the 17 events `pattern_begin`, `pattern_end`, `alternative`, `literal`, `dot`, `assertion`, `class_escape`, `property`, `class_begin`, `class_range`, `class_end`, `group_begin`, `group_end`, `lookaround_begin`, `lookaround_end`, `backreference` and `quantifier`, each with a `place` (the byte offsets `first` and `last`, the modifiers `i`, `m` and `s` in force, the depth, whether it is inside a lookbehind and inside a class). A literal MUST carry its code point (a surrogate pair joined) and the escape form that wrote it; a property its resolved `property` and negation; a class its inversion and, at its end, its number of items (0 for `[]` and `[^]`); a group its kind, number, raw name and the modifiers it sets and clears; a quantifier, after its atom, its bounds, greediness, the byte where the atom starts, the atom's width and the range of groups inside it.

#### Scenario: The events of a pattern
- **WHEN** `(ab)+c` is walked with a recording visitor
- **THEN** it records `pattern_begin` (1 group), `group_begin` (capturing, 1), `literal` `a`, `literal` `b`, `group_end` (1, width 2 to 2), `quantifier` (1 to unbounded, greedy, atom at 0, groups 1 to 2), `literal` `c`, `pattern_end` (width 3 to unbounded)

#### Scenario: Every construct an emitter needs
- **WHEN** the walk's test runs over the cases of `regex_test` and the patterns V8 accepts
- **THEN** each pattern's events give back the reading of the feasibility prototype's `translate()`: literals, classes and ranges, escapes, anchors and `\b`, groups, lookarounds, backreferences, quantifiers, alternation, `[]` and `[^]`, and the modifiers

### Requirement: Walk: facts through a scratch table
The walk SHALL give each group, lookaround, quantified atom and the pattern its width in code points (minimum and maximum, saturating), and each backreference its group, the number of groups of its name, whether it is `forward` (its group has not closed before it) and whether its group is `into_quantified` (inside a quantified atom). For these, pass 2 MUST fill the caller's `scratch` (one `group_facts` per capturing group, `capturing_groups(pattern)` of them) before its first event, keeping the walk's time linear in the pattern's length plus the comparisons of named groups; a scratch smaller than the groups MUST answer `beyond_bounds` and never be read or written past its end; a visitor that does not handle `backreference` MAY pass an empty span.

#### Scenario: A reference to a repeated group
- **WHEN** `^(?:(a)|b)+\1$` is walked with a scratch of one entry
- **THEN** the backreference has group 1, `into_quantified` true and `forward` false

#### Scenario: A forward reference and duplicate names
- **WHEN** `\k<n>(?:(?<n>a)|(?<n>b))` is walked
- **THEN** the backreference is `forward`, has group 1 and two groups of its name

#### Scenario: A scratch too small
- **WHEN** `(a)(b)` is walked by a visitor handling `backreference` with a scratch of one entry
- **THEN** the verdict is `beyond_bounds`, its `why` names the scratch, and the entry past the span is untouched

### Requirement: Walk: no allocation, bounded stack
The walk SHALL allocate nothing, read no `std::locale` and no global state, and hold on the stack one frame per nesting level, at most `nesting_applied` levels, plus what the visitor's members take. The page MUST state the frame measured at `-O0` on wasm32-wasip2 with no visitor and with `feature_report`, the cost of a member's error return measured by a micro-benchmark, and the worst-case time at `max_regex_length`.

#### Scenario: Nothing allocated
- **WHEN** the allocation test walks a megabyte pattern and every pattern of `regex_test` with `feature_report` and a recording visitor of fixed storage
- **THEN** the global `operator new` is never called

### Requirement: Features: numbered, appended only
`<webcpp/lexical/regex/features.hpp>` SHALL declare `enum class feature : std::uint8_t` with the 48 values of the design (`reference/design.md` section 6.5), from `core` 0 to `quantified_nullable` 47, and `features`, a `constexpr` set of 128 bits. A value MUST never be renumbered or reused; a new feature MUST take the next value.

#### Scenario: The numbers are pinned
- **WHEN** `features_test` runs
- **THEN** each enumerator has its value, and `core` is 0 and `quantified_nullable` 47

### Requirement: Features: the report
`feature_report` SHALL be a visitor that handles every event and sets each feature from one event alone, and `report_features(pattern, scratch, limits)` SHALL return the walk's result and the set. `core` MUST be set for every valid pattern, and a feature MUST be set exactly when the pattern uses the construct the design names for it.

#### Scenario: One pattern per feature
- **WHEN** `features_test` reports, for each feature, a pattern that uses it and one that does not
- **THEN** the feature is set in the first and not in the second, and `core` in both

#### Scenario: A lookbehind of unbounded width, not leading
- **WHEN** `(?<=\$\d*)x` is reported
- **THEN** the set holds `lookbehind_unbounded`, `class_digit` and `core`, and not `lookbehind_fixed`

### Requirement: Classes: one lookup for properties
`<webcpp/lexical/regex/property.hpp>` SHALL declare `property` (its kind: General_Category, Script, Script_Extensions or binary; `short_name()` and `long_name()`) and `lookup_property(lone)` and `lookup_property(name, value)`, exact and case-sensitive, with the aliases ECMA-262's tables allow. The walk MUST resolve `\p{...}` and `\P{...}` through `lookup_property`, so that `is_regex` accepts `\p{X}` exactly when the lookup succeeds.

#### Scenario: An alias and its short name
- **WHEN** `lookup_property("digit")` and `lookup_property("sc", "Grek")` are called
- **THEN** the first is General_Category with `short_name()` `Nd`, the second Script with `short_name()` `Grek` and `long_name()` `Greek`

#### Scenario: The lookup and the validator agree
- **WHEN** every name of the generated tables, and each with one letter's case changed, is tried as `\p{name}` and through `lookup_property`
- **THEN** `is_regex` and the lookup agree on every one

### Requirement: Classes: membership and case folding
`<webcpp/lexical/regex/classes.hpp>` SHALL declare `char_class` (`digit()`, `word(bool unicode_ignore_case)`, `space()`, `of(property)`), `contains(char_class, char32_t)`, `contains_ignoring_case(char_class, bool complement, char32_t)`, `ranges(char_class)` (a lazy view of sorted, merged `code_point_range`s), `canonicalize(char32_t)` (ECMA-262's Canonicalize in u mode: simple case folding, statuses C and S of CaseFolding.txt) and `case_orbit(char32_t)`. `space()` MUST be ECMA-262's WhiteSpace and LineTerminator, `digit()` `[0-9]`, `word(false)` `[A-Za-z0-9_]` and `word(true)` adds U+017F and U+212A. `contains_ignoring_case(c, true, cp)` MUST answer whether some member of `cp`'s orbit is outside `c` (a negated escape under `i`). A surrogate or a value above U+10FFFF MUST be in no class and fold to itself. All SHALL be `constexpr` and `noexcept`.

#### Scenario: ECMA-262's classes, not Unicode's
- **WHEN** `contains` is asked of U+FEFF in `space()`, of U+07C0 in `digit()` and of `é` in `word(false)`
- **THEN** the answers are `true`, `false` and `false`

#### Scenario: A negated escape under ignoreCase
- **WHEN** `contains_ignoring_case(char_class::word(true), true, U'ſ')` is evaluated
- **THEN** it is `false`, since every member of the orbit of U+017F is a word character

### Requirement: Classes: no locale, no global state
The class queries and the walk SHALL read no `std::locale`, no C locale and no mutable state: they are `constexpr` functions over `constexpr` tables with no lazy initialization. The include boundaries MUST forbid `<locale>`, `<clocale>`, `<cctype>` and `<cwctype>` in `include/webcpp/lexical/regex.hpp`, `include/webcpp/lexical/regex/*.hpp` and `include/webcpp/lexical/detail/regex_*.hpp`.

#### Scenario: The global locale changes nothing
- **WHEN** a test changes `std::locale::global` and the C locale between two runs of every class query over every code point
- **THEN** every answer is the same

### Requirement: Classes: the membership tables
`tools/generate_tables.py` SHALL write, in the same run as the names, a generated header of the membership of every class `lookup_property` resolves and of simple case folding, from the Unicode 17.0.0 files that `tools/unicode.json` pins, read only by `regex/classes.hpp` through a `detail/regex_*.hpp` reader, so that `is_regex`, the walk and the feature report do not compile it. `ecma262::unicode_version` SHALL be `17.0.0`. The `generated` lane MUST compare the header with a fresh run byte for byte.

#### Scenario: The walk does not bring the membership
- **WHEN** a program includes `<webcpp/lexical/regex/walk.hpp>` and `<webcpp/lexical/regex/features.hpp>`
- **THEN** the generated membership header is not included

## MODIFIED Requirements

### Requirement: Library: Public headers and the convenience header
The library SHALL ship these public headers under `include/webcpp/lexical/`: `config.hpp`, `grammar.hpp`, `date_time.hpp`, `json_pointer.hpp`, `uuid.hpp`, `ip.hpp`, `uri.hpp`, `uri_template.hpp`, `hostname.hpp`, `email.hpp`, `is.hpp` and `regex.hpp`, and under `include/webcpp/lexical/regex/`: `property.hpp`, `walk.hpp`, `features.hpp` and `classes.hpp`; and the convenience header `include/webcpp/lexical.hpp`, which MUST include `config.hpp`, `date_time.hpp`, `email.hpp`, `grammar.hpp`, `hostname.hpp`, `ip.hpp`, `is.hpp`, `json_pointer.hpp`, `uri.hpp`, `uri_template.hpp` and `uuid.hpp` but not `regex.hpp` nor any header under `regex/`. `regex.hpp` and the headers under `regex/` are included by name, because they bring the Unicode tables of ECMA-262's classes, which a program that never validates a regex should not compile. Every public header but `config.hpp` itself, and every header under `detail/`, MUST include `config.hpp` first (`config.hpp` includes `<webcpp/config.hpp>` first). The headers under `detail/` (`charsets.hpp`, `idn_scan.hpp`, `iri_mapping.hpp`, `rules.hpp`, `uri_guard.hpp`, `utf8.hpp`, `regex_validator.hpp`, `regex_tables.hpp`, `regex_unicode.hpp`, and the generated membership tables with their reader) are internals, named but not frozen.

#### Scenario: The convenience header leaves the regex tables out
- **WHEN** a program includes only `<webcpp/lexical.hpp>` and calls `lexical::is_uri("http://a/")`
- **THEN** it compiles, and no header of `detail/regex_*.hpp` nor of `regex/` is included

#### Scenario: The regex header is included by name
- **WHEN** a program includes `<webcpp/lexical/regex.hpp>` and calls `lexical::is_regex("a")`
- **THEN** it compiles and returns `true`

### Requirement: Library: Include boundaries
`meta/include-boundaries.json` SHALL keep, for `include/webcpp/lexical.hpp`, `include/webcpp/lexical/*.hpp`, `include/webcpp/lexical/regex/*.hpp` and `include/webcpp/lexical/detail/*.hpp`: the headers other than `regex.hpp`, `regex/*.hpp` and `detail/regex_*.hpp` from including `webcpp/lexical/regex` and `webcpp/lexical/detail/regex_` (only the regex headers bring the Unicode tables, which `lexical.hpp` leaves out); `regex.hpp`, `regex/*.hpp` and `detail/regex_*.hpp` from including `locale`, `clocale`, `cctype` and `cwctype` (ECMA-262's classes never read a locale); every header from including `webcpp/idna/detail` (lexical uses idna's public interface); every header from including `boost/json` (JSON is the tests', not the library's); and every header, with no exception, from including `boost/regex`, `webcpp/regex` and `srell` (lexical's walk and classes are its own and depend on no regex library). Each boundary carries its reason, which the superproject's lint prints.

#### Scenario: The lint refuses a header crossing a boundary
- **WHEN** `include/webcpp/lexical/hostname.hpp` includes `<webcpp/lexical/detail/regex_tables.hpp>`
- **THEN** the superproject's lint fails, naming the header and "only the regex headers bring the Unicode tables of ECMA-262's classes, which lexical.hpp leaves out"

#### Scenario: idna's detail is off limits
- **WHEN** a lexical header includes `<webcpp/idna/detail/...>`
- **THEN** the lint fails with "lexical uses idna's public interface"

#### Scenario: A regex header reaches a locale
- **WHEN** `include/webcpp/lexical/regex/classes.hpp` includes `<cctype>`
- **THEN** the lint fails, naming the header and "ECMA-262's classes never read a locale"

### Requirement: Regex: the header is outside the convenience header
`<webcpp/lexical.hpp>` SHALL NOT include `<webcpp/lexical/regex.hpp>` nor any header under `<webcpp/lexical/regex/>`, so that a program that never validates a pattern does not compile the Unicode tables of ECMA-262's classes. `meta/include-boundaries.json` SHALL state that no header of lexical but `include/webcpp/lexical/regex.hpp`, `include/webcpp/lexical/regex/*.hpp` and `include/webcpp/lexical/detail/regex_*.hpp` includes `webcpp/lexical/regex` or `webcpp/lexical/detail/regex_`, and that no header of lexical includes `boost/regex`, `webcpp/regex` or `srell`: lexical runs no regular expression and depends on no regex library, and its walk and class queries are what an engine's adapter, outside lexical, is built on. `build.jam` SHALL name no regex target.

#### Scenario: The boundary file forbids a regex engine
- **WHEN** `meta/include-boundaries.json` is read
- **THEN** it holds a boundary whose `must-not-include` is `["boost/regex", "webcpp/regex", "srell"]` for every header of lexical with no `except`, and a boundary with the `except` list `regex.hpp`, `regex/*.hpp` and `detail/regex_*.hpp` whose `must-not-include` is `["webcpp/lexical/regex", "webcpp/lexical/detail/regex_"]`

#### Scenario: The superseded engine is gone
- **WHEN** the original specification's design of `is_regex` over `webcpp::regex` and SRELL is compared with the code
- **THEN** it is superseded: `is_regex` compiles nothing, takes no resource, and `regex.hpp` includes no header of another webcpp library
