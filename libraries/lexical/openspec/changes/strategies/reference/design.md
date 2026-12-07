---
title: "webcpp::lexical: one entry point, strategies and judges"
tags: [webcpp, lexical, design, spec, strategies, regex]
status: draft
created: 2026-10-13
---

# webcpp::lexical: one entry point, strategies and judges

A design proposal for the next version of `webcpp::lexical` (published as
0.1.0 on 2026-10-13, formerly `webcpp::formats`). It is written for the
owner's review; nothing here is built yet. Decisions the owner has not taken
are listed in section 12 and marked "open" where they appear.

## 1. What the owner asked for

In the owner's words (2026-10-13, translated):

- Every function of the library has the same signature, so that everything
  can be done through templates: `bool is<rule>(std::string_view s, functor)`.
- The rule decides with which parameters it instantiates the functor.
- The library ships a list of helper functors, so that a developer can use
  webcpp's own implementations, or choose another.
- `is_regex` receives a pattern written in ECMA-262. A developer who chooses
  the Boost.Regex strategy has the functor receive the pattern in the form
  Boost.Regex takes, so that the developer calls Boost.Regex themselves.
- The functor is the function that receives the `string_view` to validate
  together with every parameter it needs, which come from the strategy.

On 2026-12-06 the owner replaced the Boost.Regex strategy of the fourth point
(option B): lexical stays free of every regex library, and offers instead an
engine-neutral parse walk, a feature report and ECMA-262's class queries
(section 6), on which an engine's adapter, json_schema's Boost.Regex backend
first, is built outside lexical.

Today the 22 functions have four shapes: `is_x(s)` for 17 of them,
`is_time(s, leap_seconds)`, `is_relative_json_pointer(s, index_manipulation)`,
and `is_iri(s)` / `is_iri(s, memory_resource&)` with the same pair for
`is_iri_reference`. `is_regex` imposes webcpp's own validator.

## 2. Vocabulary

| Term | What it is | Who writes it |
| --- | --- | --- |
| **format** | A tag type naming one string format (`lexical::time`, `lexical::regex`). It fixes the input's language (for `regex`, an ECMA-262 `Pattern` in `u` mode) and names its default strategy. | webcpp |
| **strategy** | A callable `bool(std::string_view) const`, the whole answer for one format. It holds its configuration as data members (`leap`, `resource`), and may prepare arguments and hand them to a judge. | webcpp ships one or more per format; a developer may write their own |
| **judge** | The callable a strategy hands its prepared arguments to: the input, transformed or not, and every parameter the strategy computed. Its signature is set by the strategy that calls it. | the developer, or webcpp's ready judges |

A strategy that needs no judge is complete by itself (webcpp's own
implementations). A strategy that takes a judge is an adapter: it turns the
format's input into what the judge's engine reads, and lets the developer
decide with that engine. lexical ships no such adapter since the owner's
decision of 2026-12-06: an engine's adapter is built over the walk of
section 6, outside lexical, or as a developer's own strategy (section 6.7).

## 3. The entry point

```cpp
namespace webcpp::lexical {

/** Whether `s` is an instance of `Format`, as `strategy` judges it. */
template <class Format, class Strategy = typename Format::default_strategy>
    requires strategy_for<Strategy, Format>
[[nodiscard]] constexpr bool is(std::string_view s, Strategy const& strategy = Strategy{})
    noexcept(std::is_nothrow_invocable_v<Strategy const&, std::string_view>)
{
    return std::invoke(strategy, s);
}

}  // namespace webcpp::lexical
```

Every format is called the same way:

```cpp
lexical::is<lexical::email>(s);                                       // webcpp's default
lexical::is<lexical::time>(s, lexical::time::rfc3339{.leap = lexical::leap_seconds::refused});
lexical::is<lexical::iri>(s, lexical::iri::rfc3987{.resource = &arena});
lexical::is<lexical::regex>(s, lexical::regex::ecma262{.max_nesting = 16});
lexical::is<lexical::uuid>(s, [](std::string_view text) { return my_uuid_check(text); });
```

`is` adds nothing to the strategy's answer: it is the one signature, the
default, and the check that a strategy belongs to the format. Its `noexcept`
is the strategy's. It is `constexpr` so that a strategy that is constexpr
stays so; webcpp's strategies on Boost.URL are not.

### 3.1 The concept

```cpp
template <class Strategy, class Format>
concept strategy_for =
    std::predicate<Strategy const&, std::string_view> &&
    (!requires { typename Strategy::format; } ||
     std::same_as<typename Strategy::format, Format>);
```

- Any callable `bool(std::string_view)` is a strategy for any format: a
  lambda, a function pointer, a developer's own class. The developer takes
  the whole answer in their hands.
- A strategy that declares `using format = F;`, which every strategy webcpp
  ships does, is a strategy for `F` alone. `is<lexical::email>(s,
  lexical::time::rfc3339{})` does not compile, with a message that names the
  two formats.

### 3.2 Tables of formats

With one signature, a program builds a table of formats with no wrapper per
format, which a JSON Schema validator's `format` keyword needs:

```cpp
using check = bool (*)(std::string_view);
constexpr std::array<std::pair<std::string_view, check>, 3> checks{{
    {"date-time", [](std::string_view s) { return lexical::is<lexical::date_time>(s); }},
    {"email", [](std::string_view s) { return lexical::is<lexical::email>(s); }},
    {"regex", [](std::string_view s) { return lexical::is<lexical::regex>(s); }},
}};
```

## 4. Formats and the strategies webcpp ships

Each format is an empty struct in `webcpp::lexical` that nests its
strategies and names its default (naming: open question O4). Every strategy
webcpp ships is an aggregate, so its configuration is set by designated
initializers, and declares `using format`.

| Format tag | Default strategy | Its configuration | Other strategies | `noexcept` |
| --- | --- | --- | --- | --- |
| `date_time` | `date_time::rfc3339` | `leap_seconds leap = allowed` | | yes |
| `date` | `date::rfc3339` | | | yes |
| `time` | `time::rfc3339` | `leap_seconds leap = allowed` | | yes |
| `duration` | `duration::rfc3339` | | | yes |
| `email` | `email::rfc5321` | | | yes |
| `idn_email` | `idn_email::rfc6531` | | | yes |
| `hostname` | `hostname::rfc1123` | | | yes |
| `idn_hostname` | `idn_hostname::idna2008` | | | yes |
| `ipv4` | `ipv4::rfc2673` | | | yes |
| `ipv6` | `ipv6::rfc4291` | | | yes |
| `uri` | `uri::rfc3986` | | | yes |
| `uri_reference` | `uri_reference::rfc3986` | | | yes |
| `iri` | `iri::rfc3987` | `std::pmr::memory_resource* resource = nullptr` (the default resource) | | no: `std::bad_alloc` beyond 1,024 mapped octets |
| `iri_reference` | `iri_reference::rfc3987` | as `iri` | | no |
| `uri_template` | `uri_template::rfc6570` | | | yes |
| `json_pointer` | `json_pointer::rfc6901` | | | yes |
| `relative_json_pointer` | `relative_json_pointer::draft` | `index_manipulation manipulation = allowed` | | yes |
| `uuid` | `uuid::rfc4122` | | | yes |
| `regex` | `regex::ecma262` | `std::size_t max_length = 65536`, `std::size_t max_nesting = 32` (clamped to 64, section 6.1) | a developer's own over the walk (section 6.7) | yes |

`date_time::rfc3339` gains the `leap` member that `time::rfc3339` has today
alone: a `date-time` holds a `time`, and today `is_date_time` cannot refuse
second 60 for JSON Schema v1. This is a correction the uniform design makes
visible, and it is tested (section 10).

The strategy of today's default behaviour is the default strategy of its
format, so `is<F>(s)` gives, for every `s`, the answer `is_f(s)` gives in
0.1.0. The one exception is the correction above, which keeps `allowed` as
its default and so changes no answer by default.

### 4.1 A strategy and its grammar rule

Every strategy webcpp ships for a format that has a Boost.URL rule (all but
`ipv4`, `ipv6` and `regex`, whose rules are Boost.URL's own or none) gives
that rule, configured as the strategy is:

```cpp
struct time {
    struct rfc3339 {
        using format = time;
        leap_seconds leap = leap_seconds::allowed;

        [[nodiscard]] constexpr grammar::time_rule_t rule() const noexcept { return {leap}; }
        [[nodiscard]] bool operator()(std::string_view s) const noexcept;
    };
    using default_strategy = rfc3339;
};
```

The guarantee of 0.1.0's page, "for every format but `regex`, `is_x(s)` and
`parse(s, x_rule)` give the same answer", becomes: for every strategy `S`
webcpp ships that has `rule()`, and every configuration of it,
`is<F>(s, S{...})` equals `parse(s, S{...}.rule()).has_value()`. A
developer's own strategy carries no such guarantee.

## 5. A developer's own strategy

The whole answer, for any format:

```cpp
// A company's stricter e-mail rule: webcpp's, and no IP literal.
struct no_ip_literal {
    using format = lexical::email;   // optional: binds it to email alone
    bool operator()(std::string_view s) const noexcept {
        return lexical::is<lexical::email>(s) && s.find('[') == std::string_view::npos;
    }
};
lexical::is<lexical::email>(s, no_ip_literal{});
```

A developer's strategy may call webcpp's (as above), wrap it, or replace it.
The documentation states that `is` then answers what the developer's
strategy answers, and no guarantee of the page applies to it.

## 6. Regular expressions: the parse walk, the feature report and the class queries

This section replaces the first design's Boost.Regex strategy (`via_boost_regex`,
`boost_regex_compiles`, `ecma262_traits`, the matching interface), which the owner dropped on
2026-12-06 (option B): lexical stays free of every regex library, and offers two engine-neutral
interfaces on which any engine's adapter is built. json_schema's Boost.Regex backend
(`regex/boost_regex.hpp` in json_schema) is the first user: its emitter is a visitor of the walk,
its traits are built on the class queries.

Everything here is in namespace `webcpp::lexical::ecma262`, named after the standard. Inside the
format tag's scope, `regex::ecma262` names the strategy; the two live in different scopes.

### 6.1 One parser, two passes

`walk(pattern, visitor, scratch, limits)` reads an ECMA-262 `Pattern[+UnicodeMode]` and reports
each construct to the visitor. It runs the same reader twice:

1. **Pass 1** is the validator, `is_regex`'s: it answers the verdict and calls nobody.
2. **Pass 2** runs only when pass 1 answered `valid`: the same code, instantiated with the
   caller's visitor, delivers the events.

So a visitor only ever sees a valid pattern; the verdict never depends on the visitor (a visitor
that stops ends its own events, not the verdict); `walk(p)` with no visitor is exactly
`is_regex(p)`, so validity, the walk and the feature report cannot disagree with each other or
with V8 (`regex_v8` is the oracle of pass 1). The cost is a second parse of a pattern of at most
`max_length` bytes, once per pattern.

```cpp
// <webcpp/lexical/regex/walk.hpp>
namespace webcpp::lexical::ecma262 {

/** The bounds of a walk. A `max_nesting` above `nesting_ceiling` is clamped to it, and the
    result says so. */
struct limits {
    /** The most a walk reads: the validator keeps two arrays of this many places. */
    static constexpr std::size_t nesting_ceiling = 64;
    std::size_t max_length = max_regex_length;    // 65,536 bytes; longer is never read
    std::size_t max_nesting = max_regex_nesting;  // 32
};

/** What a walk answers of a pattern. */
enum class verdict : std::uint8_t {
    valid,          // an ECMA-262 Pattern[+UnicodeMode]
    invalid,        // a SyntaxError in JavaScript, or ill-formed UTF-8
    too_long,       // longer than max_length: not read
    beyond_bounds,  // nested deeper than the nesting applied, or a scratch table too small: not judged
};

struct walk_result {
    ecma262::verdict verdict = verdict::valid;
    std::string_view why;                       // a literal naming the first fault; empty when valid
    std::size_t offset = 0;                     // the byte where it was found
    bool stopped = false;                       // the visitor stopped its events
    boost::system::error_code visitor_error;    // what the visitor stopped with, if it returned one
    std::size_t groups = 0;                     // capturing groups, from pass 1
    std::size_t nesting_applied = 0;            // min(max_nesting, nesting_ceiling)
};

/** Pass 1 alone: what is_regex answers, with the reason, the place and the group count. */
constexpr walk_result walk(std::string_view pattern, limits = {}) noexcept;

/** Both passes; the visitor's events only for a valid pattern. */
template <visitor V>
constexpr walk_result walk(std::string_view pattern, V& visitor, std::span<group_facts> scratch,
                           limits = {}) noexcept(/* every on_* member V has is noexcept */);

/** The capturing groups of a pattern, by a linear scan that judges nothing: the size of the
    scratch table. */
constexpr std::size_t capturing_groups(std::string_view pattern) noexcept;

}  // namespace webcpp::lexical::ecma262
```

`why` tells the causes of `beyond_bounds` apart: "groups nested deeper than the bound" (the
caller's `max_nesting`), "groups nested deeper than lexical's ceiling of 64" (the clamp), "the
scratch table is smaller than the pattern's groups". A caller that asked for more than 64 learns
it from `nesting_applied` even when no pattern reaches it.

### 6.2 The visitor

A visitor is a class with one named member per event it handles, `on_<event>`, each taking its
event struct by `const&`. An event the visitor has no member for does nothing: the empty struct
is `is_regex`. No `operator()` and no overloading: every event has its own name. The visitor
MUST declare the events it handles, and the concept checks the declaration both ways, so a
misspelled member or a wrong parameter type is a compile error, never a silently ignored event:

```cpp
struct lookbehind_counter {
    static constexpr ecma262::event_set handles = ecma262::event_kind::lookaround_begin;
    std::size_t count = 0;
    void on_lookaround_begin(ecma262::event::lookaround_begin const& e) noexcept {
        if (e.behind) ++count;
    }
};
```

- `event_kind` is an enum of the 17 events below, `event_set` a bitmask of them.
- `visitor<V>` holds when `V::handles` is an `event_set`; for every event `E` in `handles`,
  `v.on_E(e)` is well-formed and returns one of the three types below; and for every event `E`
  not in `handles`, `V` has no member `on_E`.
- A member returns `void` (continue), `walk_control` (`proceed` or `stop`) or
  `boost::system::result<void>` (an error stops the walk and is returned in
  `walk_result::visitor_error`). Errors are values; a visitor never needs to throw.
- `walk`'s `noexcept` is the conjunction of the members' (an allocation in a visitor may still
  throw `std::bad_alloc`, as every webcpp allocation may); `constexpr` follows the members too.
- The walk computes the facts that need the scratch table only when `handles` holds
  `backreference`; a visitor without it passes an empty span.

### 6.3 The events

Every event carries a `place`:

```cpp
struct modifiers { bool i = false; bool m = false; bool s = false; };
struct width { std::size_t min = 0; std::size_t max = 0;
               static constexpr std::size_t unbounded = SIZE_MAX; };  // code points, saturating
struct place {
    std::size_t first = 0, last = 0;  // byte offsets [first, last) in the pattern
    modifiers in_force;                 // i, m, s at this point
    std::uint8_t depth = 0;             // groups and lookarounds open
    bool in_lookbehind = false;
    bool in_class = false;
};
```

| Event (`on_<name>`) | Fields besides `at` | Emitted for |
| --- | --- | --- |
| `pattern_begin` | `capturing_groups` | the start |
| `pattern_end` | `width w` | the end |
| `alternative` | `index` | each `\|`: the alternative it opens |
| `literal` | `char32_t code_point`, `escape_form form` (none, identity, control letter, `\cX`, `\0`, `\x`, `\u`, surrogate pair, `\u{...}`) | a character, in or out of a class; a surrogate pair is one code point |
| `dot` | | `.` |
| `assertion` | `kind` (start, end, word boundary, not word boundary) | `^ $ \b \B` |
| `class_escape` | `kind` (digit, word, space), `negated` | `\d \D \w \W \s \S`, in or out of a class |
| `property` | `ecma262::property value`, `negated` | `\p{...} \P{...}`, resolved by `lookup_property` |
| `class_begin` | `inverted` | `[` or `[^` |
| `class_range` | `first`, `last` | `a-z` inside a class (not two literals) |
| `class_end` | `items` | `]`; `[]` and `[^]` are a begin and an end with 0 items |
| `group_begin` | `kind` (capturing, named, non-capturing, modifiers), `number`, `raw_name`, `set`, `cleared` | `(`, `(?<n>`, `(?:`, `(?ims-ims:` |
| `group_end` | `kind`, `number`, `width w` | its `)` |
| `lookaround_begin` | `behind`, `negative` | `(?=`, `(?!`, `(?<=`, `(?<!` |
| `lookaround_end` | `behind`, `negative`, `width w`, `alternatives`, `equal_widths` | its `)` |
| `backreference` | `group`, `groups_of_name`, `raw_name`, `forward`, `into_quantified` | `\1`, `\k<n>` |
| `quantifier` | `min`, `max`, `greedy`, `atom_first`, `width atom_width`, `first_group`, `end_group` | `* + ? {n} {n,} {n,m}` and their lazy forms, after the atom they repeat |

Nesting is told by the begin and end events and by `place::depth`; positions by `place::first`
and `last`. A quantifier comes after its atom, as in the source, and names where the atom starts
and the groups inside it, so an emitter can rewrite what it already wrote. `raw_name` is the
name as written (it may hold `\u` escapes); `ecma262::decode_name(raw_name)` is a constexpr view
of its code points.

Facts that a construct's own text does not give, computed by lexical so that every feature is a
function of one event (6.5):

- `width` of a group, a lookaround, a quantified atom and the pattern: returned up the
  recursion, without storage.
- On a backreference: `group` (the number; for a name, its first group), `groups_of_name`
  (several under ES2025's duplicate names), `forward` (its group has not closed before it: ECMA
  matches the empty string there), `into_quantified` (its group lies inside a quantified atom:
  ECMA resets the group at each iteration). These need the whole pattern; pass 2 fills the
  caller's scratch table (`group_facts`, one small entry per capturing group, sized by
  `capturing_groups`) before its first event, so the walk is linear in the pattern's length.
  lexical allocates nothing: the table is the caller's (json_schema takes it from the schema's
  allocator). A table smaller than the groups answers `beyond_bounds` and is never read past.

### 6.4 Stack, allocation, bounds

- The walk allocates nothing. Its stack is one frame per nesting level, at most
  `nesting_applied` levels, plus the visitor's frames above the deepest; task 0.3 measures the
  frame on wasm32-wasip2 at `-O0` with no visitor and with `feature_report`, and the page states
  both.
- A pattern longer than `max_length` is `too_long` before a byte is read, and no event is sent.
- The time is linear in the pattern's length, plus the comparisons of named groups by name; the
  worst case at `max_length` is measured and stated.
- The functions read no `std::locale` and no global state.

### 6.5 The feature report

A feature is a construct where regex engines were seen to differ (json_schema's spike, sections
2.5, 2.6 and appendix A; lexical's feasibility study, sections 5.1 and 6). lexical labels a
pattern with the set of features it uses; json_schema compares that set with a backend's
committed table (verified, wrong, not measured, refused) to call a pattern "dangerous:
unverified". The rules:

- Each feature has a fixed number; a new one is only appended, never renumbered or reused.
- `features` holds 128 bits, of which 48 are used.
- `core` is set for every valid pattern, so a backend that verified nothing passes nothing.
- Each feature is a function of one event: `feature_report`, a visitor of lexical's, sets its
  bits from each event alone.

```cpp
// <webcpp/lexical/regex/features.hpp>
namespace webcpp::lexical::ecma262 {
enum class feature : std::uint8_t {
    core = 0,                        // BMP literals, concatenation, alternation, greedy * + ?, (?:)
    literal_astral = 1,              // a code point above U+FFFF, literal or escaped
    escape_unicode_brace = 2,        // \u{...}
    escape_surrogate_pair = 3,       // 🐲
    escape_control = 4,              // \cX, \0
    dot = 5,
    class_digit = 6,                 // \d
    class_word = 7,                  // \w
    class_space = 8,                 // \s
    class_escape_negated = 9,        // \D \W \S
    class_inverted = 10,             // [^...]
    class_empty = 11,                // []
    class_inverted_empty = 12,       // [^]
    class_range_astral = 13,
    class_holds_escape = 14,         // [\d\s], [^\W\d]
    property_general_category = 15,
    property_script = 16,
    property_script_extensions = 17,
    property_binary = 18,
    property_negated = 19,           // \P
    anchor_start = 20,
    anchor_end = 21,
    word_boundary = 22,              // \b \B
    modifier_group = 23,             // (?i:) (?-i:)
    multiline = 24,                  // ^ $ under m
    dot_all = 25,                    // . under s
    ignore_case = 26,
    ignore_case_non_ascii = 27,      // an orbit leaves ASCII: K and U+212A, s and U+017F
    ignore_case_class = 28,          // \w \W \b \p under i
    group_capturing = 29,
    group_named = 30,
    group_named_duplicate = 31,      // ES2025
    lookahead = 32,
    lookaround_negative = 33,
    lookbehind_fixed = 34,
    lookbehind_variable = 35,        // bounded
    lookbehind_unbounded = 36,
    lookbehind_unequal_alternatives = 37,
    lookbehind_capture = 38,         // a capture or a backreference inside
    backreference = 39,
    backreference_named = 40,
    backreference_forward = 41,      // to a group not yet matched: the empty string
    backreference_into_quantified = 42,  // capture reset
    backreference_ignore_case = 43,
    quantifier_lazy = 44,
    quantifier_counted = 45,         // {n,m}
    quantifier_large = 46,           // a bound over 1,000
    quantified_nullable = 47,        // an atom that can match the empty string
};

class features;          // 128 bits: has, set, |=, &, subset_of, intersects, empty; constexpr
struct feature_report;   // a visitor: handles every event; `features found`
struct report { walk_result walk; features found; };
constexpr report report_features(std::string_view pattern, std::span<group_facts> scratch,
                                 limits = {}) noexcept;
}  // namespace webcpp::lexical::ecma262
```

Each row's evidence (the engines seen to differ) is in json_schema's genesis,
`reference/research/JSON_SCHEMA_ENGINE_SPIKE.md`, and in `feasibility.md`. A backend's table is
json_schema's (its conformance test); lexical only labels.

### 6.6 The class queries

ECMA-262's character classes over lexical's Unicode tables, for any engine's traits or emitter:

```cpp
// <webcpp/lexical/regex/property.hpp>  (names only: what the walk needs)
namespace webcpp::lexical::ecma262 {
class property {          // trivially copyable: a kind and a value's index
public:
    enum class kind : std::uint8_t { general_category, script, script_extensions, binary };
    constexpr kind which() const noexcept;
    constexpr std::string_view short_name() const noexcept;  // "Nd": what an emitter writes
    constexpr std::string_view long_name() const noexcept;   // "Decimal_Number"
};
constexpr std::optional<property> lookup_property(std::string_view lone) noexcept;
constexpr std::optional<property> lookup_property(std::string_view name,
                                                  std::string_view value) noexcept;
}

// <webcpp/lexical/regex/classes.hpp>  (the membership tables)
namespace webcpp::lexical::ecma262 {
inline constexpr std::string_view unicode_version = "17.0.0";
struct code_point_range { char32_t first, last; };
class char_class {        // \d, \w, \s, or a property; always the positive set
public:
    static constexpr char_class digit() noexcept;
    static constexpr char_class word(bool unicode_ignore_case = false) noexcept;  // + U+017F, U+212A
    static constexpr char_class space() noexcept;                                 // WhiteSpace + LineTerminator
    static constexpr char_class of(property) noexcept;
};
constexpr bool contains(char_class, char32_t) noexcept;
constexpr bool contains_ignoring_case(char_class, bool complement, char32_t) noexcept;
constexpr range_view ranges(char_class) noexcept;     // lazy, sorted, merged; no allocation
constexpr char32_t canonicalize(char32_t) noexcept;   // u-mode Canonicalize: simple case folding (C+S)
constexpr fold_orbit case_orbit(char32_t) noexcept;   // every c' of the same folding, fixed capacity
}
```

- **One name table, one lookup.** The walk resolves `\p{...}` through `lookup_property`, so
  `is_regex` accepts `\p{X}` exactly when `lookup_property("X")` succeeds. Lookup is exact and
  case-sensitive, with the aliases ECMA-262's tables allow. `short_name()` lets an emitter write
  a name every engine knows (`\p{Nd}` for `\p{digit}`).
- **Case folding as ECMA-262 says.** A negated escape (`\W`, `\P{...}`) under `i` is the
  complement first, then matched case-insensitively: `contains_ignoring_case(c, true, cp)`. An
  inverted class `[^...]` is "no item matches": `!contains_ignoring_case(...)` over its union.
- **Cheap in a matcher's inner loop**: ASCII directly, else a binary search over runs; the
  handle hides the layout, so a two-level table can replace it without an API change. A
  micro-benchmark states the cost.
- **No locale, by construction**: `constexpr` functions over `constexpr` tables, no lazy
  initialization, no global state; the include boundary forbids `<locale>`, `<clocale>`,
  `<cctype>` and `<cwctype>` in the regex headers.
- **Unicode 17.0.0**, pinned by `tools/unicode.json` (URL and SHA-256), as idna's; one run of
  `tools/generate_tables.py` writes the names and the membership, so they cannot disagree. A
  surrogate or a value above U+10FFFF is in no class and folds to itself.
- Whether V8 is the oracle of the classes, through the `oracle` lane, is open question O7.

### 6.7 What the format's strategy and a developer's do with it

`regex::ecma262{.max_length, .max_nesting}`, the default strategy, answers
`walk(s, limits{...}).verdict == verdict::valid`. The old question "valid, and my engine runs
it" is a strategy a developer writes over the walk, with no engine in lexical:

```cpp
constexpr ecma262::features re2_refuses = /* lookbehind_*, backreference*, ... */;
auto runnable_by_re2 = [](std::string_view p) noexcept {
    std::array<ecma262::group_facts, 64> facts{};
    if (ecma262::capturing_groups(p) > facts.size()) return false;
    auto r = ecma262::report_features(p, facts);
    return r.walk.verdict == ecma262::verdict::valid && !r.found.intersects(re2_refuses);
};
lexical::is<lexical::regex>(p, runnable_by_re2);
```

### 6.8 Headers

| Header | Declares | Includes |
| --- | --- | --- |
| `<webcpp/lexical/regex.hpp>` | `is_regex`, `max_regex_length`, `max_regex_nesting`, the tag `regex` and `regex::ecma262` | as today |
| `<webcpp/lexical/regex/property.hpp>` | `property`, `lookup_property` | the names tables, through `detail/regex_unicode.hpp` as today |
| `<webcpp/lexical/regex/walk.hpp>` | `limits`, `verdict`, `walk_result`, `place`, `event::*`, `event_kind`, `event_set`, `visitor`, `walk_control`, `group_facts`, `walk`, `capturing_groups`, `decode_name` | `property.hpp`, the reader |
| `<webcpp/lexical/regex/features.hpp>` | `feature`, `features`, `feature_report`, `report`, `report_features` | `walk.hpp` |
| `<webcpp/lexical/regex/classes.hpp>` | `unicode_version`, `char_class`, `contains`, `contains_ignoring_case`, `ranges`, `canonicalize`, `case_orbit` | `property.hpp`, the generated membership tables |

`<webcpp/lexical.hpp>` includes none of them. No header of lexical includes `boost/regex`,
`webcpp/regex` or `srell`, with no exception.

## 7. Composition (staged)

Some formats contain others: an `email`'s domain is a `hostname` or an
address literal, an `idn_hostname` is a sequence of labels judged by
`webcpp::idna`, a `date_time` holds a `date` and a `time`. A later step may
let a strategy take the strategies of its parts, as Boost.Math's policies
travel through the functions they configure:

```cpp
lexical::is<lexical::email>(s, lexical::email::rfc5321{.domain = my_hostname_strategy});
```

This document does not specify it: whether composition comes in the same
version is open question O2. The first step's strategies take no part
strategies, and nothing in section 3 or 4 prevents adding them as members
with defaults later, which changes no existing call.

## 8. What changes from 0.1.0

| 0.1.0 | This design |
| --- | --- |
| `is_date_time(s)` | `is<date_time>(s)` |
| `is_time(s, leap_seconds::refused)` | `is<time>(s, time::rfc3339{.leap = leap_seconds::refused})` |
| `is_relative_json_pointer(s, index_manipulation::refused)` | `is<relative_json_pointer>(s, relative_json_pointer::draft{.manipulation = index_manipulation::refused})` |
| `is_iri(s, resource)` | `is<iri>(s, iri::rfc3987{.resource = &resource})` |
| `is_regex(s)` | `is<regex>(s)` |
| (none) | `ecma262::walk(s, visitor, scratch)`, `ecma262::report_features`, the class queries (section 6) |
| (none) | `is<F>(s, any_callable)` for every format |
| `grammar::time_rule_t{leap}` | unchanged, and also `time::rfc3339{leap}.rule()` |

The 22 `is_x` functions stay (O1, decided by the owner on 2026-12-06: remove
nothing), each answering what `is<F>` with the default strategy answers. The enums `leap_seconds` and `index_manipulation`, the
constants `max_regex_length` and `max_regex_nesting`, the grammar rules and
`grammar::text` / `grammar::result` stay as they are.

## 9. Headers

| Header | Declares |
| --- | --- |
| `<webcpp/lexical/is.hpp>` | `is`, `strategy_for` |
| each format's header (`date_time.hpp`, `email.hpp`, ...) | its tag and strategies, beside its rule; it includes `is.hpp` |
| `<webcpp/lexical.hpp>` | every header but the regex ones, as today |
| `<webcpp/lexical/regex.hpp>` | `regex`, `regex::ecma262`, the constants |
| `<webcpp/lexical/regex/*.hpp>` | the walk, the features and the class queries (section 6.8) |

## 10. Tests

Tests first, each red before its code, under the library's own rules.

- **Default equivalence.** For every format, every string of the existing
  tests and of the JSON Schema Test Suite: `is<F>(s)` equals 0.1.0's
  `is_f(s)`, kept as the oracle while the two exist.
- **Rule equivalence.** For every shipped strategy with `rule()`, over the
  same strings and each configuration value: `is<F>(s, S{c})` equals
  `parse(s, S{c}.rule()).has_value()`.
- **`date_time` leap seconds.** `1998-12-31T23:59:60Z` is a `date-time` with
  `leap = allowed` and is not with `refused`; JSON Schema v1's `date-time`
  tests run with `refused`.
- **The concept.** Compile-fail tests (`webcpp.compile-fail`): a strategy of
  another format; a callable that does not take a `string_view`; one that
  returns no `bool`.
- **`noexcept` follows the strategy.** `static_assert`s: `is<email>` is
  `noexcept`, `is<iri>` is not, `is<F>` with a `noexcept` lambda is, without
  is not.
- **A developer's strategy.** A lambda and a class with `using format`, for
  a format with a rule and for `regex`.
- **The walk.** Over the generated patterns `regex_v8` already compares:
  `walk(p)` answers what `is_regex(p)` answers, and a counting visitor is
  called for exactly the patterns V8 accepts; the events of every valid
  pattern are checked against what the prototype's `translate()` reads
  (literals, classes, groups, lookarounds, backreferences, quantifiers and
  their places); the facts (widths, `forward`, `into_quantified`,
  `groups_of_name`) against hand-written cases and the prototype's own
  `quantified_groups_`; the visitor concept by compile-fail tests (a
  misspelled member, a wrong parameter type, a member not declared in
  `handles`); the clamp and its report; a scratch table too small.
- **The feature report.** A test per feature, with a pattern that sets it
  and one that does not; `core` on every valid pattern; the numbers pinned.
- **The class queries.** `contains` against the generated tables for every
  code point; `lookup_property` accepts exactly the names `is_regex`
  accepts; `ranges` sorted and merged; case folding against CaseFolding.txt
  (C and S); a test that changes the global locale and sees no difference.
- **Allocation.** The existing allocation test, through `is<F>`: every
  default strategy allocates nothing but the IRI ones beyond 1,024 octets;
  the walk, the feature report and the class queries allocate nothing, with
  every visitor of the tests.
- **Measurements.** The walk's frame per nesting level (task 0.3), the cost
  of a visitor's error return (a micro-benchmark), the worst-case time at
  `max_regex_length`, the class queries' cost per code point.
- **Targets.** Everything on native, wasm32-wasip2, wasm32-wasip3 and
  emscripten, with and without exceptions, as today; MSVC and Apple Clang on
  CI.

## 11. Documentation

- The page gains a chapter "Strategies": the vocabulary of section 2, the
  entry point, the table of section 4, writing one's own strategy.
- A chapter "Regular expressions for engines": the walk and a visitor, the
  feature report, the class queries, the strategy of section 6.7 as an
  example, and the stack and time each costs.
- The migration table of section 8 goes to the changelog as one line per
  change, in the library's changelog form.
- The reference lists every tag, strategy and judge with Doc Comments.

## 12. Open questions for the owner

- **O1. The `is_x` functions.** Decided by the owner on 2026-12-06: remove
  nothing; they stay, each answering what `is<F>` answers.
- **O2. Composition (section 7)** in the same version, or after?
  Recommendation: after, as nothing here prevents it.
- **O3. Boost.Regex as an optional dependency.** Moot since 2026-12-06:
  lexical depends on no regex library (section 6).
- **O4. Names.** Tags directly in `webcpp::lexical` (`lexical::time`,
  `lexical::regex`), as above, or in a namespace of their own
  (`lexical::format::time`)? And strategies named by their standard
  (`time::rfc3339`, `regex::ecma262`), as above?
- **O5. ECMA-262's classes.** Decided on 2026-12-06: lexical ships the
  engine-neutral class queries (section 6.6); `ecma262_traits`, Boost.Regex's
  traits built on them, is json_schema's.
- **O6. The matching interface.** Decided on 2026-11-29: compiling and
  searching are json_schema's, not lexical's.
- **O7. V8 as the oracle of the classes**: open, in `../design.md`.
- **O8. The feature list**: decided on 2026-12-06, section 6.5.

## 13. Where the design comes from

- **Boost.Geometry's strategies**: `bg::distance(a, b)` with a default
  strategy chosen for the geometry types, `bg::distance(a, b,
  strategy::haversine{})` with another; the library ships strategies and a
  developer may write their own. `is<F>(s, strategy)` follows it.
- **Boost.Math's policies**: one object carries several decisions and each
  function reads those it needs; the model for composition (section 7).
- **Boost.URL's rules**: a rule is an object that carries its
  configuration (`time_rule_t{leap}`), which strategies keep through
  `rule()`.
- **`std::invoke` and `std::predicate`**: a strategy is anything invocable
  as a predicate on the input.
