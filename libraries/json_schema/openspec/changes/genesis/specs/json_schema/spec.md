## Purpose

webcpp::json_schema is a header-only C++20 JSON Schema validator of webcpp's own, covering drafts
2020-12, 2019-09, 7, 6 and 4 and OpenAPI 3.0's Schema Object, on native, wasip2, wasip3 and
Emscripten, proven by the official JSON-Schema-Test-Suite. These requirements are the structured
form of `reference/spec.md` in the change that introduced it.

## ADDED Requirements

### Requirement: Header-only library in its namespace
The library SHALL be header-only C++20, in namespace `webcpp::json_schema`, with public headers under `<webcpp/json_schema/...>`, one per responsibility, internals in `webcpp::json_schema::detail`, macros prefixed `WEBCPP_JSON_SCHEMA_` and include guards `WEBCPP_JSON_SCHEMA_<PATH>_HPP`. A program MUST reach it through the b2 target `/webcpp/json_schema//json_schema`.

#### Scenario: A program uses the library without building it
- **WHEN** a b2 program names `/webcpp/json_schema//json_schema` and includes `<webcpp/json_schema.hpp>`
- **THEN** it compiles and links without any library of json_schema's own being built

### Requirement: Build target and its dependencies
`build.jam` SHALL declare `project /webcpp/json_schema` and one alias `json_schema` whose usage requirements are `<include>include`, `/boost//headers`, `/webcpp/config//config`, `/webcpp//boost_json`, `/webcpp//boost_url`, `/webcpp//boost_regex` (Boost.Regex's one configuration, the superproject's) and `/webcpp/lexical//lexical`. It MUST NOT name `/webcpp/regex//regex`, SRELL, `/boost//regex` or `/boost//url`, nor define Boost.Regex's macros itself; Boost.Locale is linked only by the locale header's users.

#### Scenario: No abandoned engine in the build
- **WHEN** `build.jam` is read
- **THEN** it names neither `/webcpp/regex//regex` nor any SRELL target, and names `/webcpp/config//config`

### Requirement: Convenience header
`include/webcpp/json_schema.hpp` SHALL include every public header except `<webcpp/json_schema/output/locale.hpp>`, which a program includes itself because it needs Boost.Locale and exceptions.

#### Scenario: The convenience header leaves Boost.Locale out
- **WHEN** a program built without exceptions includes `<webcpp/json_schema.hpp>`
- **THEN** it compiles, and no Boost.Locale header is included

### Requirement: Include boundaries
`meta/include-boundaries.json` SHALL keep: the IR from the compiler, the VM, the output, the emitter, Boost.URL and Boost.Regex; the emitter from the compiler and the VM; `boost/locale` inside `output/locale.hpp`; `boost/url` inside `url/boost_url.hpp`; webcpp::lexical inside `formats/default_formats.hpp` (`webcpp/lexical`) and, its public regex headers only, inside the Boost backend (`regex/boost_regex.hpp`, `regex/ecma262_traits.hpp`, `detail/regex/boost_emitter.hpp` and `detail/regex/boost_regex_table.hpp`); lexical's walk and feature report also inside `regex/regex_policy.hpp`, `detail/regex/judge.hpp` and `detail/compiler/compile.hpp` (`webcpp/lexical/regex/walk.hpp` and `features.hpp`); lexical's walk and events inside `detail/regex/both.hpp`; `boost/regex` inside `regex/boost_regex.hpp` and `regex/ecma262_traits.hpp` alone; and `webcpp/lexical/detail` out of every header. The other headers MUST name lexical's features through `json_schema::regex_features`, declared in `regex/regex_policy.hpp`. No header MUST include `srell` or `webcpp/regex`.

#### Scenario: The lint refuses a header crossing a boundary
- **WHEN** a header under `ir/` includes `<webcpp/json_schema/detail/vm/sink.hpp>`
- **THEN** the superproject's lint fails, naming the header and the boundary's reason

### Requirement: Repository files of a webcpp library
The repository SHALL hold `build.jam`, `meta/libraries.json` (`"port-of": null`, category `["Parsing", "Correctness"]`), `meta/include-boundaries.json`, `README.md`, `AGENTS.md` (only what is specific to json_schema), `LICENSE_1_0.txt`, `doc/changelog.adoc`, `.gitignore` (at least `doc/html/`), `.gitattributes` and `.github/workflows/ci.yml` calling the superproject's `library.yml`.

#### Scenario: The index page lists the library
- **WHEN** the superproject's `b2 doc` runs with `libs/json_schema` present
- **THEN** the index lists json_schema from its `meta/libraries.json`, linked to its page

### Requirement: Licence notice and text rules
Every source file (`.hpp`, `.cpp`, `.py`, `.sh`, `.jam`, `Jamfile`, `build.jam`, `.yml`, `.adoc`, `.html`, a Dockerfile) SHALL open with the notice "Copyright (c) 2026 WebCpp.org" and the BSL-1.0 lines, `//` for C++ and AsciiDoc, `#` for the rest, a `#!` line first. Every file MUST be English, without the em dash, and without the banned word the superproject's lint checks.

#### Scenario: A file without the notice fails the lint
- **WHEN** a new `.hpp` is added without the licence notice
- **THEN** the lint fails, naming the file

### Requirement: Configuration macro for exceptions
`config.hpp` SHALL include `<webcpp/config.hpp>` first and define `WEBCPP_JSON_SCHEMA_NO_EXCEPTIONS` when `WEBCPP_HAS_EXCEPTIONS` is not defined, keeping it when the developer defines it alone. Every public header MUST include `config.hpp` first. Under `__MRDOCS__` the macro is defined and undefined at once, so the reference lists it.

#### Scenario: The three builds of the configuration test
- **WHEN** `test/config_test.cpp` is built as the build asks, with `WEBCPP_NO_EXCEPTIONS`, and with `WEBCPP_JSON_SCHEMA_NO_EXCEPTIONS` on the command line
- **THEN** the macro is defined exactly when `WEBCPP_HAS_EXCEPTIONS` is not, in the second build, and in the third

### Requirement: Throwing APIs only with exceptions
Every API that throws SHALL sit behind `#ifndef WEBCPP_JSON_SCHEMA_NO_EXCEPTIONS`: `basic_validator::compile_or_throw` and the whole of `output/locale.hpp`. Every raise MUST go through `boost::throw_exception`; no header holds a bare `throw`, and the library never calls `.value()` on a `result`.

#### Scenario: compile_or_throw absent without exceptions
- **WHEN** a program built with `exception-handling=off` calls `validator.compile_or_throw(schema)`
- **THEN** it fails to compile, while `validator.compile(schema)` compiles and returns a `result`

### Requirement: Error codes are fixed values
`errc` SHALL have the values: `not_a_schema` 1, `invalid_keyword_value` 2, `meta_schema_violation` 3, `unknown_dialect` 4, `unknown_vocabulary` 5, `unknown_keyword` 6, `invalid_uri` 7, `unresolvable_reference` 8, `resolver_failed` 9, `invalid_json_pointer` 10, `duplicate_resource` 11, `duplicate_anchor` 12, `reference_cycle` 13, `invalid_regex` 14, `schema_too_deep` 15, and the values of the next requirement.

#### Scenario: The values are pinned
- **WHEN** `test/errors_test.cpp` runs
- **THEN** each enumerator has the value listed, and no value is reused

### Requirement: Error codes after 15, and the category
`errc` SHALL continue with `invalid_number` 16, `invalid_ir` 17, `unrepresentable` 18, `output_not_collected` 19, `vocabulary_conflict` 20, `unsupported_regex` 21, `dangerous_regex` 22, `duplicate_keyword` 23, `schema_analysis_limit` 24, `unsupported_encoding` 25, `not_enough_memory` 26 and `work_limit` 27. A new error MUST take the next value. The category's name SHALL be `webcpp.json_schema` and its fixed identity `0x6a736368656d6100`, with `make_error_code` and the `is_error_code_enum` specialization.

#### Scenario: The two regex error messages
- **WHEN** a caller requests the category message for `unsupported_regex` or `dangerous_regex`
- **THEN** the messages are respectively "the pattern exceeds a regex limit or uses an unsupported feature" and "the regex backend is not proven safe for the pattern"

#### Scenario: An errc converts to an error code of the category
- **WHEN** `make_error_code(errc::invalid_regex)` is compared with `error_category()`
- **THEN** the code's category is the one named `webcpp.json_schema`, with id `0x6a736368656d6100`

### Requirement: Results carry a diagnostic
Every operation that can fail SHALL return `result<T>`, `boost::system::result<T, diagnostic>`, where `diagnostic` holds `code`, `where` (a keyword location or a URI) and `what` (the dialect, keyword or detail named), each a `static_string<256>` cut with `...` on a UTF-8 code point boundary. Building a diagnostic MUST NOT allocate.

#### Scenario: A refusal names its place under an exhausted allocator
- **WHEN** a load fails with `unknown_dialect` while the schema's allocator can give nothing more
- **THEN** the `diagnostic` still holds the code, the place and the dialect's URI

### Requirement: Default traits
`default_traits` SHALL define `number_type` as `boost::decimal::decimal64_t`, `allocator_type` as `std::pmr::polymorphic_allocator<std::byte>`, `regex_policy` as `boost_regex` and `url_policy` as `boost_url<>`. The `traits` concept MUST check the allocator of `std::byte` first, then the number concept, the regex policy over that allocator twice, and the URL policy.

#### Scenario: A traits type replaces one member
- **WHEN** a program derives `struct wide : default_traits { using number_type = boost::decimal::decimal128_t; }`
- **THEN** `wide` models `traits`, and its validators hold `decimal128_t` bounds

### Requirement: The number concept
`Number` SHALL model `number`: regular, totally ordered, constructible from `int64_t` and `uint64_t`, with `number_traits<N>` giving `from_chars(text)`, `decompose(n)` (sign, 128-bit coefficient, exponent), `is_integer(n)` and `to_chars(span, n)`. Specializations MUST exist for `decimal64_t` and `decimal128_t`; none for floating point.

#### Scenario: A floating-point Number is refused
- **WHEN** a traits type names `double` as its `number_type`
- **THEN** it does not model `traits`, since `number_traits<double>` is not specialized

### Requirement: The regex policy concept
A regex policy `R` SHALL provide `R::compile(text, schema_allocator, step_budget)` returning `result<R::compiled<SchemaAlloc>>` and `R::search(re, text, validation_allocator)` returning `match_result` (`found`, `not_found`, `limit`), and SHALL state, as `constexpr` members, what json_schema judges it by: `limits` (whether it proves a time limit, a heap ceiling and a native stack depth, each enforced inside the engine and ending as `limit` in the build at hand, with or without exceptions), `threading` (`shared`, `per_call`, `per_thread_copy`, `pool` or `serialised`, and whether the threads test proves it), and `features`, its committed table giving each of lexical's features (`lexical::ecma262::feature`) the status `verified`, `wrong`, `not_measured` or `refused`, with the Unicode version of its property features. The pattern is ECMA-262 in `u` mode, unanchored, over UTF-8, already judged valid by lexical's walk; the searched text is well-formed UTF-8, which json_schema MUST make sure of before each search, as "A text that is not UTF-8" says. json_schema SHALL provide wrappers that give a policy the `per_thread_copy`, `pool` and `serialised` strategies, a copy being made by compiling the text again.

A policy MAY provide `R::search(re, text, validation_allocator, taken)`, the same search, which leaves in the `std::uint64_t` `taken` the steps it took, for "The work of a validation is bounded". A search of a policy without it SHALL count one of its steps for each byte of the text. The wrappers and `boost_regex` MUST provide it.

A policy MAY provide `R::compile(text, schema_allocator, step_budget, taken)` too, the same compile, which leaves in `taken` the steps it took, in the same unit; `boost_regex` MUST count what its emitter writes and folds, and the alternatives and repeats Boost makes a table for, not the pattern's length alone, and `serialised` MUST pass on what its policy says. A compile of a policy without it SHALL count one step of the validation for each byte of the pattern, and 32 more. A search of `pool` or `per_thread_copy` that compiles a copy MUST add the compile's steps to its own.

#### Scenario: The default policy models the concept
- **WHEN** `regex_policy<boost_regex, alloc, alloc>` is asked with the default allocator, and with a non-polymorphic validation allocator
- **THEN** both hold, and `boost_regex` states all three limits with exceptions, the time and the stack but no heap ceiling without them, the `shared` strategy and a table of all 48 features

#### Scenario: More patterns than a thread keeps copies
- **WHEN** a schema of three patterns of 1,000 bytes, under `per_thread_copy<boost_regex, 2>`, checks an array of 100 strings with `work_budget` 200,000
- **THEN** the instance is invalid at the budget, and it is valid under `per_thread_copy<boost_regex, 3>` and under `boost_regex`

#### Scenario: A policy that states no stack limit
- **WHEN** a policy whose `limits` lacks the native stack depth is used to compile a schema with a pattern
- **THEN** the compile fails with `dangerous_regex`, reason `unbounded`, unless the options accept that reason

### Requirement: The default regex engine
The default policy, `boost_regex` in `regex/boost_regex.hpp`, SHALL run patterns on Boost.Regex 1.92, header-only and unmodified, configured by `/webcpp//boost_regex`. Its emitter MUST be a visitor of `lexical::ecma262::walk` that writes Boost's Perl syntax over code points with ECMA-262's semantics, compiled with `perl`, `no_mod_m` and `no_mod_s` (and `icase` as the modifiers ask), and its traits, `ecma262_traits`, MUST be built on lexical's class queries and never read a locale. One walk per pattern MUST feed both the emitter and lexical's `feature_report`, through json_schema's adaptor of two visitors. A search MUST run over the UTF-8 text through a decoding iterator that spends the step budget. json_schema MUST NOT copy lexical's reader nor include any header under `webcpp/lexical/detail/`; it MUST NOT depend on SRELL or webcpp::regex.

#### Scenario: ECMA-262 semantics in u mode
- **WHEN** `^\p{Letter}+$` is searched in "École", `b` in "abc", and `^abc$` in "abc\n"
- **THEN** the answers are `found`, `found` (unanchored) and `not_found`

#### Scenario: A counted repeat matches at its minimum
- **WHEN** `(?:ab){1,2}` is searched in "ab"
- **THEN** the answer is `found`

#### Scenario: The traits never read the locale
- **WHEN** a test changes `std::locale::global` while eight threads search patterns with `\w`, `\s` and `\p{L}` under `i`
- **THEN** every answer equals a single-threaded run's under the classic locale

### Requirement: Patterns compiled once, refusals as values
Every `pattern` and every `patternProperties` key SHALL be compiled once, at schema compile, one compiled regex per distinct text, after lexical's walk has judged it, whatever the backend. A pattern ECMA-262 refuses MUST fail the compile with `errc::invalid_regex`, before any backend sees it, so that the verdict is the same on every backend; a valid pattern the backend cannot run as ECMA-262 does, or past `compile_options::regex_limits` (lexical's `too_long` or `beyond_bounds`), with `errc::unsupported_regex`; a runnable pattern the backend is not proven safe for, with `errc::dangerous_regex` unless its reason is accepted; each with `where` the keyword's location and `what` the pattern.

#### Scenario: An invalid pattern is named by place
- **WHEN** `{"properties": {"a": {"pattern": "("}}}` is compiled
- **THEN** the result is `invalid_regex` with `where` `/properties/a/pattern` and `what` `(`

#### Scenario: Invalid wins over unsupported
- **WHEN** a schema holds `"pattern": "(?<=xa+)b\\2"`, which Boost cannot run and ECMA-262 refuses
- **THEN** the compile fails with `invalid_regex` on every backend, and no backend's emitter was called

#### Scenario: An unsupported lookbehind
- **WHEN** a schema holds `"pattern": "(?<=\\$\\d*)x"`
- **THEN** the compile fails with `unsupported_regex`, naming the keyword and the pattern

### Requirement: Runaway searches are errors
A search SHALL spend a step budget, `compile_options::regex_step_budget` in steps per search, 0 meaning 10,000,000 plus 64 per byte of the text; there is no unlimited budget. A spent budget MUST answer `match_result::limit`, which the keyword reports as an error of kind `pattern_limit`; a search MUST NOT hang. A search of `boost_regex` ends with an answer, at the budget, or at Boost's block cap (`BOOST_REGEX_MAX_BLOCKS`, set by `/webcpp//boost_regex`), whichever comes first: a repeat of alternatives that may backtrack keeps about 100 bytes a code point and spends few steps, so on a long text the cap comes first, whatever its value. With exceptions, Boost's `error_stack` MUST be caught and answered `limit`, and a `std::bad_alloc` MUST go through, since memory that ran out is not a runaway search. Without them the cap ends the program, so `boost_regex` MUST NOT state a heap ceiling there and its patterns are dangerous, reason `unbounded`: a schema with a pattern compiles only where the caller accepts that reason. The page MUST state both limits, measured together on every target, and that a higher budget does not move the cap.

#### Scenario: Catastrophic backtracking
- **WHEN** `(a*)*b` is searched in 40 `a`, or `(x+x+)+y` in 30 `x`
- **THEN** the answer is `limit` within a bounded time, on every target, with and without exceptions

#### Scenario: The block cap before the budget
- **WHEN** `^(?:a|ab)*$` is searched in 100,000 `a` with the default budget, natively and with exceptions
- **THEN** the answer is `limit`, through Boost's block cap

#### Scenario: A pattern without exceptions
- **WHEN** a schema with a `pattern` is compiled with `boost_regex` in a build without exceptions
- **THEN** the compile fails with `dangerous_regex`, reason `unbounded`, unless `accept_dangerous_regex` holds `regex_danger::unbounded`

### Requirement: Dangerous patterns and their reasons
A runnable pattern SHALL be dangerous for one of three reasons: `unverified` (it uses a feature the backend's table marks `wrong` or `not_measured`), `unbounded` (the backend does not prove all three limits) or `unsynchronised` (the backend's thread strategy is not proven). `compile_options::accept_dangerous_regex` SHALL accept each reason separately (`regex_danger::unverified`, `unbounded`, `unsynchronised`, combinable, none by default); a dangerous pattern whose reason is not accepted MUST fail the compile with `errc::dangerous_regex`, its message naming the reason and, for `unverified`, the features; an accepted one MUST compile, and `explain` and the conformance report MUST list it with its reason. A feature the table marks `refused` MUST be `unsupported_regex`.

#### Scenario: An unverified feature
- **WHEN** a backend's table marks `lookbehind_variable` as `not_measured` and a schema's pattern holds `(?<=ab?)c`
- **THEN** the compile fails with `dangerous_regex`, reason `unverified`, naming `lookbehind_variable`; with `accept_dangerous_regex = regex_danger::unverified` it compiles, and `explain` lists the pattern and the reason

#### Scenario: Reasons are accepted apart
- **WHEN** a backend is both unbounded and unverified for a pattern, and only `regex_danger::unbounded` is accepted
- **THEN** the compile fails with `dangerous_regex`, reason `unverified`

#### Scenario: Dangers accepted for the meta-schema too
- **WHEN** `{"type": "string"}` is compiled with `pool<boost_regex>`, whose thread strategy is not proven, with `accept_dangerous_regex = regex_danger::unsynchronised`, and then without it, both with one registry
- **THEN** the first compiles, and the second fails with `dangerous_regex`, `where` the pattern in the meta-schema

### Requirement: The regex limits and the clamp
`compile_options::regex_limits` SHALL hold `max_length` (65,536) and `max_nesting` (32) and be given to lexical's walk for every pattern. `regex_limits::nesting_ceiling` SHALL name lexical's ceiling of the nesting. The caller MAY raise `max_length` for a schema with longer patterns. A `max_nesting` above lexical's ceiling of 64 is clamped by lexical; json_schema MUST tell the user: a pattern that reaches the ceiling fails with `unsupported_regex` and a message naming the ceiling, the nesting asked and that it was clamped, and `explain` MUST note once that the requested nesting was clamped to 64. These limits SHALL be judged once, before the backend: `R::compile` is not given them and MUST NOT judge a pattern by the defaults of `regex_limits` or of lexical, though it MAY refuse one its engine cannot run, and `boost_regex` MUST compile the same patterns under a wrapper as without one.

#### Scenario: A clamped nesting
- **WHEN** `regex_limits.max_nesting` is 100 and a pattern nests groups 70 deep
- **THEN** the compile fails with `unsupported_regex`, the message saying that 100 was clamped to lexical's ceiling of 64

#### Scenario: A clamp that no pattern reaches
- **WHEN** `regex_limits.max_nesting` is 100 and every pattern nests less than 64 deep
- **THEN** the schema compiles, and `explain` notes once that the nesting was clamped to 64

#### Scenario: Raised limits under a wrapper
- **WHEN** `regex_limits` holds a `max_length` of 100,000 and a `max_nesting` of 64, and a schema's pattern has 70,002 bytes or nests groups 64 deep
- **THEN** it compiles with `boost_regex` and with its `serialised`, `pool` and `per_thread_copy`, and a copy compiled again for a search is not refused

### Requirement: The conformance test of a regex backend
json_schema SHALL ship a conformance test any backend's author runs: every regex-dependent test of the JSON-Schema-Test-Suite (never sampled), a corpus tagged by lexical's features (the suite's patterns, a fuzz with V8's answers committed, the cases of the spike's section 2.6), reported per draft, for required and for required plus optional tests, per target, as fail % = (failed + errors) / (total - skipped), wrong answers and refusals apart. It MUST produce the backend's feature table, which is committed and checked against the measured result; a backend fails the test over 10% of refusals, and any wrong answer marks its feature `wrong`. The default backend MUST pass at 100% but a committed list of `unsupported_regex` refusals, on every target, and its report MUST be on the page. Nothing of the test runs in a user's program.

#### Scenario: The default backend's table is what is measured
- **WHEN** the conformance test runs `boost_regex` on native, wasip2, wasip3 and Emscripten
- **THEN** the measured table equals the committed one, no answer is wrong, and the refusals are exactly the committed list

#### Scenario: A wrong answer
- **WHEN** a backend answers one query of a feature differently from V8
- **THEN** that feature is `wrong` in the measured table, and a pattern using it is dangerous, reason `unverified`

### Requirement: The threads test of a regex backend
A backend whose strategy is `shared` SHALL pass a threads test, eight threads searching shared compiled patterns while the global locale changes, under ThreadSanitizer and under AddressSanitizer, in json_schema's own native lanes `threads-tsan` and `threads-asan`; a strategy no such test proves MUST be `unsynchronised`. `boost_regex` is `shared` only with its traits reading no locale, Boost's block cache synchronised or off (`/webcpp//boost_regex`), and the test passing.

#### Scenario: The threads lanes
- **WHEN** the own lanes `threads-tsan` and `threads-asan` run json_schema's threads test
- **THEN** both pass with no report from either sanitizer

### Requirement: The URL policy
A URL policy SHALL resolve a reference against a base as a strict parser does (RFC 3986 5.2), normalize it (6.2.2) with the fragment kept apart, and answer `is_absolute`, whether a reference has a scheme, writing into a `static_string<Capacity>`. Normalization SHALL preserve percent encodings for reserved octets and decode unreserved octets before removing dot segments. The default, `boost_url<4096>`, reads with Boost.URL, normalizes in the output buffer and allocates nothing on the heap. It MUST avoid `boost::urls::resolve` and MUST refuse URIs that RFC 3986 forbids and Boost.URL accepts. No text of a schema may make it raise or end the program. A policy answers `boost::system::errc::value_too_large` when the joined URI exceeds the capacity with dot segments counted. The schema that holds one MUST fail with `errc::invalid_uri`.

#### Scenario: A relative $id resolves against its base
- **WHEN** a resource with base `http://example.com/root.json` holds `"$id": "nested/a.json"`
- **THEN** the nested resource's URI is `http://example.com/nested/a.json`

#### Scenario: A reference with the base's scheme
- **WHEN** `urn:x` is resolved against `urn:a/b/c`
- **THEN** the result is `urn:x`, not `urn:a/b/x`

#### Scenario: Dot segments above the root
- **WHEN** `%2e%2E/%2e%2e/g` is resolved against `http://a/b/`
- **THEN** the result is `http://a/g`

#### Scenario: Mixed encoded and literal dot segments
- **WHEN** `%2e/../g` is resolved against `http://a/b/`
- **THEN** the result is `http://a/g`, as it is for `./../g`

#### Scenario: Escaped reserved characters
- **WHEN** `http://a/p%3aq?x=%2f` is normalized
- **THEN** the result is `http://a/p%3Aq?x=%2F`

#### Scenario: A base Boost.URL's resolve stops at
- **WHEN** `//h` is resolved against `x:%7e`
- **THEN** the result is `x://h`, and no assertion fails

### Requirement: Dialect tags and values
`dialect` SHALL have the fixed values `draft4` 1, `draft6` 2, `draft7` 3, `draft2019_09` 4, `draft2020_12` 5, `openapi3_0` 6, appended only (v1 when published), with one empty tag type per value whose `id` names it, and `uri_of(dialect)` giving the `$schema` URI, empty for OpenAPI 3.0.

#### Scenario: The URI of a dialect
- **WHEN** `uri_of(dialect::draft2020_12)` is called
- **THEN** it returns `https://json-schema.org/draft/2020-12/schema`

### Requirement: The dialect set is chosen at instantiation
`basic_validator<Traits, Dialects...>` SHALL accept one or more tags modelling `dialect_policy`, which reads `detail::has_machinery<D>` stated beside the tags, so its answer MUST NOT depend on include order. `validator` SHALL carry all six dialects (2020-12 first) once each has its machinery; `validator_for<D...>` a chosen set.

#### Scenario: The answer is the same whatever was included first
- **WHEN** `dialect_policy<draft2020_12>` is asked before and after `validator.hpp` is included
- **THEN** both answers are true

### Requirement: Each resource's $schema picks its dialect
A resource's dialect SHALL be its `$schema`, else the enclosing resource's, else `default_dialect`, else the validator's first dialect. A dialect outside the set MUST be `errc::unknown_dialect` with `what` the URI as written. Each official URI is accepted with and without its empty fragment; any other spelling is refused.

#### Scenario: Spellings of $schema
- **WHEN** draft 7's URI is given without `#`, and 2020-12's with `#`
- **THEN** both load in a validator holding those dialects

#### Scenario: A dialect outside the set
- **WHEN** `validator_for<draft2020_12>` loads `{"$schema": "http://json-schema.org/draft-07/schema#"}`
- **THEN** the load fails with `unknown_dialect`, `what` holding that URI

### Requirement: Exact JSON text
`js::parse(text, allocator, options)` SHALL return a `basic_parsed_json` holding the `boost::json::value` and, for every number whose double does not denote its lexeme's value, the exact `Number` keyed by its JSON Pointer; duplicate keys keep the last. Boost.JSON's recursive parser MUST be bounded by `max_depth` clamped to a depth measured safe on every target; deeper text is an error value.

#### Scenario: A bound beyond the double's precision
- **WHEN** the traits use `decimal128_t` and `{"minimum": 0.10000000000000000001}` is parsed and compiled
- **THEN** the bound compares as that exact decimal, not as the double `0.1`

### Requirement: A stateless validator with load and compile
`basic_validator` SHALL hold no state and be `final`. `load` SHALL return the IR document of a schema given as a `boost::json::value` or a `basic_parsed_json`; `compile` SHALL accept the same two and a built document, whose `check()` runs first so a hand-built IR's fault is `errc::invalid_ir`, a value. A `default_dialect` outside the set MUST be `unknown_dialect`.

#### Scenario: Compiling a temporary
- **WHEN** `validator.compile(boost::json::parse(text))` is called with a temporary value
- **THEN** the compiled schema stays valid after the temporary is destroyed

### Requirement: Compile options
`basic_compile_options` SHALL hold, with designated initializers: `registry` (null), `resolver` (none), `base_uri` (empty, meaning `urn:webcpp:root`), `default_dialect` (none), `format_assertion` (false), `formats` (`default_formats()`), `content_assertion` (false), `regex_step_budget` (0), `work_budget` (0, meaning 10,000,000), `regex_limits` (65,536 bytes, nesting 32), `accept_dangerous_regex` (none), `unknown` (`dialect_default`), `compatibility_keywords` (true), `validate_schema` (true), `vocabularies` (empty), `max_schema_depth` (measured default) and `max_schema_analysis_steps` (1,048,576).

#### Scenario: Default options
- **WHEN** a schema is compiled with `compile_options()`
- **THEN** it is checked against its meta-schema, formats annotate, and `definitions` and `dependencies` are honoured

### Requirement: The compiled schema
`basic_schema` SHALL be a shared handle on an immutable, self-contained compiled schema: neither the registry, nor values a resolver returned, nor the source value MUST outlive the compile. It SHALL be safe to validate with one compiled schema from many threads at once, each with its own allocator, and give `ir()` and `get_allocator()`.

#### Scenario: Eight threads share one schema
- **WHEN** eight threads validate the same instances against one compiled schema, each with its own resource
- **THEN** every verdict and every outcome is identical to a single-threaded run

### Requirement: is_valid
`basic_schema::is_valid(instance, options, allocator)` SHALL return `bool`, stop at the first failure (`allOf` at the first failing child, `anyOf` at the first passing one unless an `unevaluated*` consumer needs its annotations, `oneOf` at the second passing one), record nothing and build no message. A user keyword's own error, where it reaches one, MUST make it `false`, whatever applicator is around it, and so MUST, in a build with exceptions, storage that runs out. Both `is_valid` and `validate` SHALL also take what `parse` returned, as "Instance numbers compare exactly" says.

#### Scenario: A failing instance
- **WHEN** `{"type": "object", "required": ["name"]}` checks `{"age": 3}` with `is_valid`
- **THEN** it returns `false`, and no error or message is built

### Requirement: validate
`basic_schema::validate(instance, options, allocator)` SHALL return `result<outcome>` collecting what `validate_options::what` asks (`errors`, `errors_and_annotations`, `everything`), evaluating failing branches in full so every error is reported. It MUST fail as a `result` in four cases alone: with a user keyword's own error, wherever in the schema that keyword is, with the error's code, the keyword's location and its name; with `errc::invalid_number`, for an instance that `parse` returned and an assertion that needs a number the traits cannot represent, wherever in the schema it is, `where` the number's place and `what` the keyword; with `errc::work_limit`, `where` and `what` empty, for a valid instance whose annotations were asked for and lost at the budget of work; and, in a build with exceptions, with `errc::not_enough_memory`, `where` and `what` empty, when an allocation of its allocator throws `std::bad_alloc`, whichever allocation that is, everything it took being given back. A `std::bad_alloc` of a user's function is the same error, and the page MUST say that the error does not tell whose memory ran out. A verdict is never an error, and storage that ran out is never a verdict. Without exceptions it ends the program, which the page MUST say.

#### Scenario: Every error is reported
- **WHEN** `{"properties": {"a": {"type": "string"}, "b": {"minimum": 3}}}` validates `{"a": 1, "b": 1}`
- **THEN** the outcome is invalid with two errors, at `/a` and `/b`

#### Scenario: Storage that runs out
- **WHEN** a build with exceptions validates with an allocator that refuses its n-th allocation, for each n up to as many as the validation makes
- **THEN** each time `validate` fails with `not_enough_memory`, `is_valid` answers `false`, and nothing is left allocated

### Requirement: The two modes agree
For every instance and schema to which `validate` gives an outcome, `is_valid` SHALL return the same verdict as `validate(...)->valid()`. Where `validate` fails with a user keyword's own error, `is_valid` is `false`, or `true` when its verdict was known before it reached that keyword; where storage runs out, `true` when it needed none that was refused; where a number cannot be represented, `false`, or `true` when its verdict was known before it needed that number; and where the annotations were lost at the budget of work, `true`. The suite runner MUST check this on every test of every runner.

#### Scenario: Agreement over the suite
- **WHEN** a suite runner validates a test
- **THEN** it fails the test if `is_valid` and `validate` disagree

### Requirement: The outcome
`basic_outcome` SHALL give `valid()`, `errors()`, `annotations()`, `message(error)` (the hook's text or the template's) and `to_json(format, storage)`. It MUST keep the compiled schema alive; the instance MUST outlive it (documented), since `received()` refers into it; `to_json` copies both into the report.

#### Scenario: An outcome outlives its schema handle
- **WHEN** the last `basic_schema` handle is destroyed while an outcome is kept
- **THEN** the outcome's errors, messages and `to_json` stay valid

### Requirement: The error type
`error` SHALL give `kind()`, `keyword()` as written, `instance_location()` and `keyword_location()` as JSON Pointers (the latter the evaluation path with `$ref` segments), `absolute_keyword_location()` (canonical URI and pointer), `expected()` (the keyword's value), `received()` (into the instance) and `details()`, all views into the outcome's and schema's storage.

#### Scenario: Locations of an error through a reference
- **WHEN** `{"$ref": "#/$defs/a", "$defs": {"a": {"maxItems": 1}}}` validates `[1, 2]`
- **THEN** the error's `keyword_location` is `/$ref/maxItems` and its absolute location ends with `#/$defs/a/maxItems`

### Requirement: Error kinds are fixed values
`error_kind` SHALL hold, values fixed and appended only: `false_schema` 1, `type` 2, `enum_value` 3, `const_value` 4, `multiple_of` 5, `maximum` 6, `exclusive_maximum` 7, `minimum` 8, `exclusive_minimum` 9, `max_length` 10, `min_length` 11, `pattern` 12, `pattern_limit` 13, `format` 14, `max_items` 15, `min_items` 16, `unique_items` 17, `contains` 18, `min_contains` 19, `max_contains` 20, and the next requirement's.

#### Scenario: A runaway pattern's kind
- **WHEN** a search reaches its step budget
- **THEN** the error's kind is `pattern_limit` (13), not `pattern` (12)

### Requirement: Error kinds from 21
`error_kind` SHALL continue: `max_properties` 21, `min_properties` 22, `required` 23, `dependent_required` 24, `properties` 25, `pattern_properties` 26, `additional_properties` 27, `property_names` 28, `dependent_schemas` 29, `prefix_items` 30, `items` 31, `unevaluated_items` 32, `unevaluated_properties` 33, `all_of` 34, `any_of` 35, `one_of` 36, `not_schema` 37, `if_then_else` 38, `reference` 39, `content` 40, `schema` 41 (reserved), `user` 42, `depth_limit` 43, `work_limit` 44, `invalid_utf8` 45.

#### Scenario: The reserved kind is never raised
- **WHEN** the whole suite is validated
- **THEN** no error has kind `schema`

### Requirement: Error details
`error_details` SHALL hold one alternative per kind that has more to say: the missing or offending names (`required`, `dependent_required`, `additional_*`, `unevaluated_*`), indices (`unique_items`: the two equal; `one_of`: the matching ones), a count (length, item, property or match count), or the user keyword's own `error_code`.

#### Scenario: Missing names of required
- **WHEN** `{"required": ["a", "b"]}` validates `{}`
- **THEN** the error's details hold the names `a` and `b`

### Requirement: Annotations
`annotation` SHALL give `keyword()`, `instance_location()`, `keyword_location()`, `absolute_keyword_location()` and `value()`, the schema's constant or a computed value (a set of evaluated property names). The annotations of a failed node MUST be discarded.

The meta-data keywords, `format` and an unknown keyword SHALL annotate their value on every instance, and the content keywords on a string only, `contentSchema` only beside `contentMediaType`. `properties`, `patternProperties` and `additionalProperties` SHALL annotate an object with the names they were applied to, each once, also when there is none; `prefixItems` the largest index it was applied to, and `items` `true`, when they were applied to an item; `contains` (2020-12) an array with the indices it matched, also when there is none. `$comment` MUST NOT annotate, and nothing SHALL be annotated on a name `propertyNames` checks. A node annotates after its subschemas.

#### Scenario: A title is annotated
- **WHEN** `{"title": "T"}` validates `1` with `collect::errors_and_annotations`
- **THEN** `annotations()` holds one annotation with keyword `title` and value `"T"`

#### Scenario: The names an applicator evaluated
- **WHEN** `{"properties": {"a": true}, "additionalProperties": true}` validates `{"a": 1, "b": 2}` with `collect::errors_and_annotations`
- **THEN** `annotations()` holds `["a"]` from `properties` and `["b"]` from `additionalProperties`

#### Scenario: A property name is not annotated
- **WHEN** `{"propertyNames": {"title": "N"}}` validates `{"a": 1}` with `collect::errors_and_annotations`
- **THEN** `annotations()` is empty

### Requirement: Output formats
`to_json` SHALL write 2020-12 section 12's formats: `flag` `{"valid": bool}`; `basic` a flat list of units; `detailed` the hierarchy of failing branches, a node with no children removed and one with a single child replaced by it; `verbose` the full hierarchy with `valid` on every node and annotations. A format needing more than was collected MUST be `errc::output_not_collected`.

#### Scenario: Verbose needs everything
- **WHEN** an outcome collected with `collect::errors` is asked `to_json(output_format::verbose)`
- **THEN** the result is `output_not_collected`

### Requirement: Output units
An output unit SHALL have `valid`, `keywordLocation` (with `$ref` and `$dynamicRef` segments), `absoluteKeywordLocation` (always written), `instanceLocation`, and `error` (the message) or `annotation`, with nested `errors` or `annotations`. Units MUST be written in evaluation order, byte for byte deterministic, by iterative renderers.

#### Scenario: Deterministic output
- **WHEN** the same schema validates the same instance twice and both outcomes render `basic`
- **THEN** the two serialized reports are identical

### Requirement: English messages
Each `error_kind` SHALL have an English template with named parameters in one table in `output/messages.hpp` (`type`: "Expected {expected} but found {received}."; `required`: "Required properties {names} are missing."; `max_length`: "Expected at most {expected} characters but found {count}."). A message MUST be built only when asked (`message`, `to_json`), never by `is_valid`.

#### Scenario: The default message of type
- **WHEN** `{"type": "string"}` validates `1` and `message(e)` is asked
- **THEN** the text follows the `type` template with `string` and the received type

#### Scenario: A number that draft 4 does not take for an integer
- **WHEN** draft 4's `{"type": "integer"}` validates `1.0` and `message(e)` is asked
- **THEN** the text is "Expected integer but found number."

### Requirement: The message hook
`validate_options::messages` SHALL accept a `basic_message_hook`, a `function_ref` receiving the `error` and a `basic_string` of the traits' allocator to write into; when given it MUST replace the templates entirely. `output/message_hook.hpp` holds the alias alone.

#### Scenario: A hook replaces the templates
- **WHEN** a hook writing `"bad"` is passed and a validation fails
- **THEN** every error's message is `"bad"`

### Requirement: The message catalogue is generated
`i18n/webcpp_json_schema.pot` (domain `webcpp_json_schema`, `msgctxt` the kind's name, `msgid` its template) SHALL be printed by `tools/make_pot.cpp`, which includes the template table. The build MUST compare the committed file with the program's output and fail on a difference; the file is never written by hand.

#### Scenario: A template changes without the catalogue
- **WHEN** a template in the table changes and the `.pot` is not regenerated
- **THEN** the build's check fails, naming the file

### Requirement: The Boost.Locale header
`output/locale.hpp` SHALL provide `locale_messages`, a hook translating a template with `boost::locale::translate(context = kind, template)` in the domain and filling it with `boost::locale::format`. It MUST stop compilation under `WEBCPP_JSON_SCHEMA_NO_EXCEPTIONS` with an `#error` naming Boost.Locale, link `/webcpp//boost_locale`, and run natively, on wasip2 and on wasip3.

#### Scenario: Included without exceptions
- **WHEN** a program built without exceptions includes `output/locale.hpp`
- **THEN** compilation stops with the message that it needs exceptions because Boost.Locale throws

### Requirement: The resolver
`resolver_ref` SHALL be a `function_ref` of `result<boost::json::value>(std::string_view uri, const storage_ptr& storage)`, called synchronously, building its value in the schema's storage. The library MUST NOT touch network, disk or clock itself.

#### Scenario: A resolver serves an unknown URI
- **WHEN** a schema refers to `https://example.com/s.json`, unknown elsewhere, and a resolver returns a schema for it
- **THEN** the compile succeeds and the reference validates against that schema

### Requirement: The registry
`basic_registry` SHALL register documents under their retrieval URIs (`add` of a value or a parsed JSON, copied into the registry's allocator), answer `contains`, move taking the source's allocator and never be copied. A retrieval URI SHALL be normalized, so that two spellings are one; one that is not absolute or has a non-empty fragment MUST be `errc::invalid_uri`, and one added twice `errc::duplicate_resource`, the registry unchanged. A compile that checks its schema SHALL keep the meta-schema it compiled in the registry, in the registry's allocator, for later compiles; it is the user's object and MUST NOT be written by two threads at once.

#### Scenario: The suite's remotes
- **WHEN** the suite's `remotes/` are added to a registry under `http://localhost:1234/`
- **THEN** cases referring to them compile with that registry in the options

### Requirement: Reference lookup order
A reference's absolute URI, fragment removed, SHALL be looked up among the document's resources, then in `compile_options::registry`, then among the bundled meta-schemas, then through `compile_options::resolver`, called once per URI. A resolver error MUST be `errc::resolver_failed` naming the URI; no resource found MUST be `errc::unresolvable_reference` naming it. A document found so SHALL be walked whole, in the dialect its `$schema` names, else the referring resource's, and found again by both its retrieval URI and its `$id`.

#### Scenario: No resolver and an unknown URI
- **WHEN** a schema refers to `https://example.com/missing.json` with no registry entry and no resolver
- **THEN** the compile fails with `unresolvable_reference`, `what` holding that URI and `where` the reference's location

### Requirement: Base URIs and resources
The root's base URI SHALL be `compile_options::base_uri`, else `urn:webcpp:root`. A relative path that merges with this initial base SHALL use the supplied path before normalization. The normalized retrieval URI SHALL be used for lookup. A `$id` (draft 4's `id`) that is not an RFC 3986 URI-reference MUST be `errc::invalid_uri` at its `$id`, and a root whose resolved URI is not an RFC 3986 absolute URI (section 4.3) MUST be `errc::unresolvable_reference`. Each `$id` without a fragment MUST open a resource whose URI is resolved against the enclosing base and normalized. In 2019-09 and 2020-12 an empty fragment is dropped and a non-empty one is `errc::invalid_uri`. In drafts 4 to 7 an id that is a fragment alone opens no resource, and a fragment after a URI names the root of the resource the URI opens. Whether an embedded schema's id opens a resource SHALL be read by the dialect around it, and what the resource holds by its own. Two resources with one URI are `errc::duplicate_resource`. A refusal's `where` SHALL be a JSON Pointer in the root's resource, and `<resource URI>#<pointer>` in any other.

#### Scenario: A retrieval URI ends in a dot segment
- **WHEN** the initial base is `http://a/b/..` and the schema has `"$ref": "c"`
- **THEN** the reference selects `http://a/b/c`

#### Scenario: A fragment in a 2020-12 $id
- **WHEN** a 2020-12 schema holds `"$id": "http://example.com/a.json#foo"`
- **THEN** the load fails with `invalid_uri`

#### Scenario: A space in a $id
- **WHEN** a 2020-12 schema holds `"$id": "https://example.test/a b"`
- **THEN** the load fails with `invalid_uri` at `/$id`

### Requirement: Anchors
A node SHALL be reachable by `$anchor` (2019-09, 2020-12), by drafts 4 to 7's `"$id": "#name"`, by `$dynamicAnchor` (2020-12, also a plain anchor of the same name) and by `$recursiveAnchor: true` (2019-09, a dynamic anchor named "") at the root of a resource; elsewhere that keyword names nothing. A name in `$anchor` or `$dynamicAnchor` MUST be one its dialect allows (2019-09: a letter first, `:` allowed; 2020-12: a letter or `_` first, no `:`), else `errc::invalid_keyword_value`; an id's fragment in drafts 4 to 7 that is no plain name, such as a JSON Pointer, SHALL name nothing. Two anchors of one name and kind in one resource MUST be `errc::duplicate_anchor`.

#### Scenario: A plain-name fragment
- **WHEN** `{"$ref": "#item", "$defs": {"a": {"$anchor": "item", "type": "integer"}}}` validates `"x"`
- **THEN** the instance is invalid with a `type` error reached through the anchor

#### Scenario: An id that is a schema's own pointer
- **WHEN** draft 7's `{"properties": {"a": {"$id": "#/properties/a"}}}` is loaded
- **THEN** it loads as one resource without anchors

### Requirement: JSON Pointer fragments
A JSON Pointer fragment SHALL resolve within the resource the URI names, following 2020-12 core 9.2.1 when it crosses into an embedded resource. A fragment that is not a JSON Pointer, or points at nothing, MUST be `errc::invalid_json_pointer`. A pointer into an unknown keyword SHALL load the value there as a schema of the resource around it, whose own `$id` and anchors, and those below it, name nothing, so that what a name means never depends on which references a schema holds.

#### Scenario: A pointer to nothing
- **WHEN** a schema holds `{"$ref": "#/$defs/missing"}`
- **THEN** the compile fails with `invalid_json_pointer`, naming the reference's location

#### Scenario: An `$id` in an unknown keyword
- **WHEN** a schema holds `"x": {"$id": "urn:in"}`, a `$ref` to `#/x` and one to `urn:in`
- **THEN** the first resolves and the second fails with `unresolvable_reference`

### Requirement: Static references
`$ref` SHALL be resolved at compile into a direct jump to its target's block; a recursive schema MUST become a loop of the plan, and no URI is looked up after load. A node referenced from many places exists once.

#### Scenario: A recursive tree
- **WHEN** `{"type": "object", "properties": {"child": {"$ref": "#"}}}` validates an object nested 50 levels through `child`
- **THEN** the verdict is computed without recursion on the C++ stack

### Requirement: Dynamic references
A `$dynamicRef` whose initial target carries the matching `$dynamicAnchor` (bookended) SHALL compile to a runtime lookup taking the outermost resource of the dynamic scope that holds a dynamic anchor of that name; otherwise it MUST compile to a plain jump. `$recursiveRef` SHALL apply 2019-09's `$recursiveAnchor` rule: when the resource root it first resolves to has `"$recursiveAnchor": true`, the target is the root of the outermost resource of the dynamic scope that has it too; otherwise it is a plain jump. Only then does a validation track the dynamic scope: the resources holding a dynamic anchor that is looked up, each entered by the first schema of it applied and left when that schema is done, whatever its verdict.

#### Scenario: The suite's dynamicRef cases
- **WHEN** the 2020-12 runner runs `dynamicRef.json`
- **THEN** every test passes

#### Scenario: A resource left is out of the scope
- **WHEN** the first branch of an `anyOf` goes through a resource with a dynamic anchor and fails, and the second looks that anchor's name up without going through it
- **THEN** the second branch does not find the first's anchor

#### Scenario: A recursive schema extended
- **WHEN** 2019-09's `strict-tree`, `{"$recursiveAnchor": true, "$ref": "tree", "unevaluatedProperties": false}`, whose `tree` has `"$recursiveAnchor": true` and refers to itself through `$recursiveRef`, validates `{"children": [{"daat": 1}]}`
- **THEN** the instance is invalid, and valid when either `$recursiveAnchor` is left out

### Requirement: Reference cycles that consume nothing are refused
Before lowering, the compiler SHALL check the graph of calls that stay on one instance location. The first check MAY consider all nodes and all candidates of a `$dynamicRef`. It MUST share the candidate list of each anchor name across references to that name. When this check finds a possible cycle or an overlong chain, the compiler SHALL recheck states reachable from the root. Each state consists of a node and the outermost dynamic anchor binding for each name. A bookended reference SHALL use the binding of its name or its initial target when that name has no binding. Each child inherits its parent's scope independently of its siblings. Calls on child instance locations SHALL discover reachable states without contributing to a cycle or chain on one location.

The compiler SHALL refuse a cycle of in-place edges between reachable states with `errc::reference_cycle`. The diagnostic SHALL give the first keyword location in `where` and all cycle keyword locations joined by ` -> ` in `what`, with the usual truncation. Reaching one state by two paths does not itself form a cycle. The compiler SHALL treat conditionally applied children as possible. A `then` or `else` without an `if` applies nothing.

The recheck SHALL bound discovery with `max_schema_analysis_steps`, counting attempts to enter a state, inspected keywords, and the bindings inspected when merging a scope. If the budget runs out, compile MUST fail with `errc::schema_analysis_limit`, `where` set to `options` and `what` set to `max_schema_analysis_steps`. A budget of zero permits the first check only.

#### Scenario: A self-reference that consumes nothing
- **WHEN** `{"$ref": "#"}` is compiled
- **THEN** the compile fails with `reference_cycle`

#### Scenario: A dynamic anchor shadows a self-reference
- **WHEN** a reachable resource contains a bookended reference to itself, and an outer resource always binds that name to a schema that ends
- **THEN** compile accepts the schema and validation follows the outer binding

#### Scenario: A cycle only in an unused definition
- **WHEN** a definition refers to itself on one value and the root cannot reach it
- **THEN** that cycle does not cause compile to refuse the root

### Requirement: A chain applied to one value is bounded
`compile` SHALL refuse a reachable path of more than `max_schema_depth` in-place edges with `errc::schema_too_deep`, `where` the first keyword of a path that long. The cycle check SHALL measure these paths with one edge for a `$dynamicRef` to the target selected in that scope. `validate` records an error for each step of a failing path, with its whole location, so its cost grows as the square of the path. The page MUST say so.

#### Scenario: A chain one reference too long
- **WHEN** a chain of 2049 references, the first the root's and each to the next, is compiled with the default options
- **THEN** the compile fails with `schema_too_deep`, and with `max_schema_depth` 2049 it succeeds

### Requirement: Bundled meta-schemas
The official meta-schemas of 2020-12 and its vocabularies, 2019-09 and its vocabularies, drafts 7, 6 and 4, and OpenAPI 3.0's Schema Object SHALL be text in generated headers under `detail/meta_schemas/`, written by `meta_schemas/generate.py` from fetched files whose URL, date and SHA-256 its README records, and found by their URI, with or without an empty fragment. A check MUST fail the build when a header differs, or when a fetched file is not the one the README records; the repository SHALL hold the licences of the files, `LICENSE-JSON-SCHEMA.txt` for JSON Schema's and `LICENSE-OPENAPI.txt` (Apache-2.0) for OpenAPI 3.0's, each header naming its own; they are parsed only when referenced and never validated against themselves.

#### Scenario: A header edited by hand
- **WHEN** a generated meta-schema header is edited without the generator
- **THEN** the generated-file check fails, naming it

#### Scenario: A fetched file edited by hand
- **WHEN** a byte of `meta_schemas/draft-07/schema.json` changes and its README's SHA-256 does not
- **THEN** the generator writes nothing and the check fails, naming the file

#### Scenario: A draft-07 schema's `$schema`
- **WHEN** the bundled meta-schemas are asked for `http://json-schema.org/draft-07/schema#`
- **THEN** the answer is the text of draft 7's meta-schema, as json-schema.org serves it

### Requirement: Meta-schema validation at compile
With `validate_schema` (the default), `compile` SHALL validate the schema, and each document it reaches through the registry or the resolver, against its root's meta-schema, the bundled one of its dialect or the custom one its `$schema` names, before walking it. A violation MUST be `errc::meta_schema_violation` with `where` the instance location, in the schema, of the first error, after the document's URI and a `#` when it is not the schema's own, and `what` its keyword, empty when a `false` of the meta-schema refused it. Where every alternative of an `anyOf` or a `oneOf` failed, the error SHALL be the first one of the alternative whose is about the deepest part of the schema, the earliest of those equally deep, since the schema comes closest to that alternative. A bundled meta-schema SHALL be compiled once for a compile, or once for a registry, with the default options whatever the compile's are, but `accept_dangerous_regex`, which is the compile's, since the same backend searches the patterns of both. A registry MUST NOT give a compile a meta-schema that is dangerous for a reason this compile does not accept: it is refused as without a registry. A custom one SHALL be compiled once for each compile, with that compile's options but `unknown`, which is about the schema and not about what checks it. No registry keeps a compiled custom meta-schema. No meta-schema is checked against its own, so that one compile runs inside another and never more, and a bundled document is never checked. The check MUST descend as deep as a schema within `max_schema_depth` may, a deeper one being `errc::schema_too_deep`. `load`, and `compile` of an IR document, never check. With it off, the loader refuses shapes the meta-schema would refuse with `errc::invalid_keyword_value`; in draft 4 and OpenAPI 3.0 these include a count written with a fraction (`2.0`) and an empty `required`.

An OpenAPI 3.0 schema SHALL be checked against the Schema Object's definition in the bundled schema of OpenAPI 3.0, `#/definitions/Schema`, which needs no other dialect in the validator's set though it is written in draft 4. A root that is a Reference Object SHALL be left to the load, since that definition allows no `$ref`.

Both the verdict and the diagnostic runs SHALL use the exact numbers preserved by `parse` for numeric bounds, `multipleOf`, integer-by-value checks, and equality. Equality SHALL use exact numbers in both documents, including those inside values compared by `const`, `enum`, and `uniqueItems`. When an assertion needs a number the selected traits cannot represent, the check MUST end with `errc::invalid_number` independently of the verdict of its surrounding applicators. The diagnostic SHALL give the number's pointer in `where`, prefixed by its source URI and a `#` when available, and the assertion's keyword in `what`.

#### Scenario: A negative maxLength
- **WHEN** `{"maxLength": -1}` is compiled with the default options
- **THEN** the compile fails with `meta_schema_violation`, `where` `/maxLength`

#### Scenario: A name OpenAPI 3.0 does not have
- **WHEN** `{"const": 1}` is compiled with `default_dialect` `openapi3_0`
- **THEN** the error is `meta_schema_violation` with `where` `/const` and an empty `what`

#### Scenario: The closest alternative
- **WHEN** `{"items": [{"type": "strin"}]}` is compiled as draft 7, whose `items` is a schema or an array of schemas
- **THEN** the compile fails with `meta_schema_violation`, `where` `/items/0/type`, and not `/items`, which is no schema

#### Scenario: A document of the registry
- **WHEN** a schema refers to `http://a/bad`, which the registry holds as `{"items": {"minItems": -1}}`
- **THEN** the compile fails with `meta_schema_violation`, `where` `http://a/bad#/items/minItems`

#### Scenario: A registry given twice
- **WHEN** two schemas are compiled with one registry
- **THEN** the second compile allocates nothing in the registry

#### Scenario: A number no double holds
- **WHEN** `{"multipleOf": 1e-330}`, read by `parse`, is compiled with the default options
- **THEN** it compiles, though its double is 0

#### Scenario: An exact number beside a separate violation
- **WHEN** `{"multipleOf": 1e-330, "$recursiveRef": true}`, read by `parse`, is compiled against the bundled 2020-12 meta-schema
- **THEN** the compile fails with `meta_schema_violation`, `where` `/$recursiveRef`

#### Scenario: A custom meta-schema compares parsed constants
- **WHEN** a custom meta-schema requires a property to equal `1e-330` and the schema supplies `2e-330`, both read by `parse`
- **THEN** the compile fails with `meta_schema_violation` even though both doubles are 0

### Requirement: Vocabularies of a meta-schema
A `$schema` that names no official dialect SHALL name a custom meta-schema, looked up in the registry, among the bundled ones and through the resolver; one that none has, or an official URI in another spelling, MUST be `errc::unknown_dialect`. Its dialect is the one its own `$schema` names, through any number of custom ones up to `max_schema_depth`, past which it is `errc::schema_too_deep`; meta-schemas that name each other are `errc::unknown_dialect`.

`$vocabulary` SHALL be read only from a meta-schema (2019-09, 2020-12). A required vocabulary the validator does not know, official or user, MUST be `errc::unknown_vocabulary` naming its URI; an optional unknown one is ignored; a known vocabulary listed is read whether it is required or not; a known vocabulary left out turns its keywords `unknown` in every resource using that meta-schema, but for the core one, which is always read; 2020-12's `format-assertion`, listed with either value, and 2019-09's `format`, listed `true`, turn format assertion on. A meta-schema without `$vocabulary` has every vocabulary of its dialect. The vocabularies of a meta-schema another one refers to through `$ref` MUST NOT be added to its own. A fault in a custom meta-schema MUST be reported with `where` starting with its URI and a `#`.

#### Scenario: A required unknown vocabulary
- **WHEN** a schema's custom meta-schema requires `https://example.com/vocab/x` and no such vocabulary is registered
- **THEN** the load fails with `unknown_vocabulary` naming that URI

#### Scenario: A vocabulary left out
- **WHEN** a schema's custom meta-schema lists the core and applicator vocabularies alone, and `{"minimum": 10}` written for it validates `1`
- **THEN** the instance is valid, and `minimum` is an unknown keyword of the IR

#### Scenario: 2019-09's format vocabulary
- **WHEN** a custom meta-schema of 2019-09 lists its `format` vocabulary `true`, and `{"format": "date"}` written for it validates `"2026-13-01"`
- **THEN** the instance is invalid with an error of kind `format`, and valid when the vocabulary is listed `false`

#### Scenario: Meta-schemas that name each other
- **WHEN** `urn:one` has the `$schema` `urn:two`, which has the `$schema` `urn:one`, and a schema names `urn:one`
- **THEN** the load fails with `unknown_dialect`, `where` `urn:two#/$schema`

### Requirement: Unknown keywords
An unknown keyword SHALL be, by `unknown_keywords::dialect_default`, an annotation in 2019-09 and 2020-12, inert in drafts 4 to 7, and `errc::unknown_keyword` in OpenAPI 3.0 unless it starts with `x-`. The option MUST also offer `annotate`, `ignore` and `reject`, each for every dialect; `reject` leaves a name that starts with `x-` as the dialect has it. A schema inside an unknown keyword is loaded only when a reference reaches it, and an `$id` inside it registers no resource.

#### Scenario: A non-extension keyword in OpenAPI 3.0
- **WHEN** an OpenAPI 3.0 schema holds `{"foo": 1}` and meta-schema validation is off
- **THEN** the load fails with `unknown_keyword` naming `foo`

#### Scenario: Unknown keywords rejected
- **WHEN** 2020-12's `{"foo": 1}` and `{"x-foo": 1}` are loaded with `unknown_keywords::reject`
- **THEN** the first fails with `unknown_keyword`, `where` `/foo`, and the second loads, `x-foo` an unknown keyword of the IR

### Requirement: The IR's shape
The IR (`webcpp::json_schema::ir`) SHALL hold nodes (`always_valid`, `never_valid`, `object`; a resource, a pointer, a contiguous keyword range), resources (URI, source dialect, root, parent, vocabularies, recursive anchor), anchors, and pointers as steps (parent, name or element index), named only by index types (`node_id`, `keyword_id`, `resource_id`, `string_id`, `value_id`, `number_id`, `pointer_id`). It MUST hold no pointer inside.

#### Scenario: A copy with another allocator
- **WHEN** a document is copied into another allocator and the first is destroyed
- **THEN** the copy is complete and `check()` accepts it

### Requirement: Keyword kinds and payloads
`keyword_kind` SHALL take the values of `reference/spec.md` section 5.2 (`ref` 1 to `user` 92), each with its payload alternative (`subschema`, `subschema_list`, `named_subschemas`, `reference`, `dynamic_reference`, `types`, `constant`, `constants`, `bound`, `count`, `text`, `format_payload`, `names`, `dependencies`, `contains_payload`, `user_payload`). Values MUST be fixed, appended only.

#### Scenario: The values are pinned
- **WHEN** `ir_test` reads `keyword_kind::prefix_items` and `keyword_kind::unevaluated_properties`
- **THEN** they are 18 and 31

### Requirement: IR invariants are checked
`basic_document::check()` SHALL verify invariants 1 to 11, 13 and 15 of `reference/spec.md` 5.3 (closed ids, resolved references, one keyword per kind per node, distinct names, exact finite numbers, valid UTF-8, unique resource URIs, unique anchors, values owned or named in an earlier value, relocatable, pointers as steps), returning `errc::invalid_ir` naming the fault, at a cost linear in the document times a logarithm.

#### Scenario: A dangling node id
- **WHEN** a hand-built document names a `node_id` it never defined and is compiled
- **THEN** the compile fails with `invalid_ir`, naming the place

### Requirement: The IR is dialect-neutral
No consumer of the IR SHALL read `resource::source_dialect` or `resource::vocabularies` for semantics; every semantic difference between dialects MUST be an explicit field (`types::integer_by_value`, `contains_payload::annotates_items`, `format_payload::assertion`, `dynamic_reference::form` and `bookended`, the `ignored` and `unknown` kinds). The dialect serves only the emitter, `$schema` in output, and `explain`.

#### Scenario: The same IR from two drafts
- **WHEN** draft 7's `{"items": [{}], "additionalItems": false}` and 2020-12's `{"prefixItems": [{}], "items": false}` are loaded
- **THEN** both yield a `prefix_items` and an `items` keyword with the same subschemas

### Requirement: Building an IR in code
`basic_document` SHALL offer `reserve`, `add_pointer`, `define` (once per node, keywords contiguous), `set_root`, `add_resource`, `add_anchor`, `intern`, `add_value` (copied), `add_value_at` (named inside an earlier value, resolved through Boost.JSON's object index, never by scanning keys) and the `add_*` range builders. A node built in code MUST get a synthesized pointer through its parent's keyword.

#### Scenario: zod's path
- **WHEN** a document built in code is passed to `compile`
- **THEN** it is checked, compiled, and its errors carry synthesized locations such as `/properties/a/items`

### Requirement: The contract freeze
At the end of E1 the IR headers (`ir/ids.hpp`, `ir/number.hpp`, `ir/keyword.hpp`, `ir/node.hpp`, `ir/document.hpp`), `detail/vm/event.hpp`, `detail/vm/sink.hpp`, `detail/output/record.hpp`, `output/error.hpp`, `output/outcome.hpp` and `output/message_hook.hpp` SHALL freeze under the tag `contract-1`. A later change MUST be proposed and applied to every open branch at once; appending an enum value is not a change.

#### Scenario: A frozen file changes on one branch
- **WHEN** a sub-track's merge finds a frozen file changed since `contract-1` without approval
- **THEN** the merge stops before it fast-forwards

### Requirement: Structural equivalence of IRs
`ir::equivalent(a, node, b, node)` SHALL compare two graphs structurally (kinds, payloads, constants by JSON equality, numbers by value, the reached graph including cycles), ignoring names, sources, pointers, resource URIs, `defs` and `ignored` keywords, and treating a lone `ref` (and an `all_of` of one) as transparent. In OpenAPI 3.0, whose arrays must have an `items`, an empty one beside a `type` of `array` SHALL compare as none, since the emitter supplies it; the page MUST say that such schemas differ in their text and in their annotations.

For a dynamic reference it SHALL compare the form, anchor name, bookended flag and initial target. For a bookended reference it SHALL also compare the target selected by the outermost binding on each path. Every resource entered on the path contributes its dynamic anchors, including resources of transparent nodes. A shadowed initial target is compared structurally.

#### Scenario: Equivalence after a round trip
- **WHEN** a schema is loaded, emitted in its own dialect and reloaded
- **THEN** `equivalent` holds between the two roots

#### Scenario: The items of an array in OpenAPI 3.0
- **WHEN** `{"type": "array"}` and `{"type": "array", "items": {}}` are compared
- **THEN** they are equivalent as OpenAPI 3.0 schemas, which accept the same instances though only the second annotates `items`, and not as schemas of 2020-12

#### Scenario: A scope changes a dynamic reference's target
- **WHEN** the same bookended reference is reached through two callers and one of their resources changes the outermost binding to a different schema
- **THEN** `equivalent` finds the difference even after comparing the reference through the other caller

### Requirement: The loader walks iteratively
`load` SHALL walk the schema with an explicit work list in the document's allocator: determine each resource's dialect on entry, reserve a node, record `$id`, anchors and `$schema`, read every member through the dialect's keyword table, then resolve every reference until none is open. Nesting past `max_schema_depth` MUST be `errc::schema_too_deep`.

#### Scenario: A schema nested 100,000 levels
- **WHEN** a schema of 100,000 nested `not` is loaded
- **THEN** the load fails with `schema_too_deep`, without a stack overflow

### Requirement: Boolean schemas
A boolean schema SHALL be an `always_valid` or `never_valid` node in drafts 6, 7, 2019-09 and 2020-12, and MUST be `errc::not_a_schema` in draft 4 and OpenAPI 3.0, as is a value that is neither object nor boolean where a schema must be. The value of `additionalProperties` in those two, and of `additionalItems` in draft 4, SHALL be a boolean or a schema, as their meta-schemas say, the boolean being such a node.

In those two a `$ref` whose pointer finds a boolean MUST be `errc::not_a_schema`, `where` the boolean's place, also where a keyword such as `additionalProperties` takes that boolean, and whatever the order in which the schema is read. The page MUST say so, that other libraries may accept it, and that `{"not": {}}` and `{}` are how the two are written there.

#### Scenario: false in draft 4
- **WHEN** a draft 4 schema holds `{"not": false}`
- **THEN** the load fails with `not_a_schema`

#### Scenario: additionalProperties false in draft 4
- **WHEN** draft 4's `{"properties": {"a": {}}, "additionalProperties": false}` validates `{"b": 1}`
- **THEN** the instance is invalid

#### Scenario: A reference to a boolean in OpenAPI 3.0
- **WHEN** an OpenAPI 3.0 schema holds `"$ref": "#/properties/a/additionalProperties"`, and that value is `false`
- **THEN** the load fails with `not_a_schema` at `/properties/a/additionalProperties`

### Requirement: Normalizing items
In drafts 4, 6, 7 and 2019-09, an array `items` SHALL load as `prefix_items` named `items`, a schema `items` as `items`, and `additionalItems` beside an array `items` as `items` named `additionalItems`; `additionalItems` beside a schema `items`, or alone, MUST load as `ignored`. An empty array is `errc::invalid_keyword_value`, as each of their meta-schemas has it. In 2020-12, `prefixItems` and `items` load as themselves.

#### Scenario: additionalItems alone
- **WHEN** draft 7's `{"additionalItems": false}` validates `[1]`
- **THEN** the instance is valid

### Requirement: Normalizing exclusive bounds of draft 4
In draft 4 and OpenAPI 3.0, `maximum: n` with `exclusiveMaximum: true` SHALL load as `exclusive_maximum n` named `maximum`, the boolean kept as `ignored`; `exclusiveMaximum: false`, or `true` without `maximum`, keeps `maximum` as written with the boolean `ignored`; the minimum pair likewise. In drafts 6 on, the numeric form MUST load as itself.

#### Scenario: Draft 4's exclusive maximum
- **WHEN** draft 4's `{"maximum": 3, "exclusiveMaximum": true}` validates `3`
- **THEN** the instance is invalid

### Requirement: Compatibility keywords
`definitions` SHALL load as `defs` named `definitions` in drafts 4, 6, 7, and in 2019-09 and 2020-12 when `compatibility_keywords` is on (the default); `dependencies` MUST split each member into a `dependent_required` (array) or `dependent_schemas` (schema) entry named `dependencies`, under the same rule. With the option off they load as an unknown keyword does. An array is read with the validation vocabulary and a schema with the applicator one; a `dependencies` without members is `ignored`.

In 2019-09 and 2020-12 a schema that holds the older name and the new name of one keyword MUST be `errc::duplicate_keyword`, `where` the older one and `what` naming both: `definitions` beside `$defs`, `dependencies` with an array beside `dependentRequired`, and with a schema beside `dependentSchemas`.

#### Scenario: dependencies in 2020-12
- **WHEN** 2020-12's `{"dependencies": {"a": ["b"]}}` validates `{"a": 1}` with default options
- **THEN** the instance is invalid with a `dependent_required` error naming `b`

#### Scenario: Both names of a keyword
- **WHEN** 2020-12's `{"$defs": {}, "definitions": {}}` is loaded with default options, and with `compatibility_keywords` off
- **THEN** the first fails with `duplicate_keyword`, `where` `/definitions`, and the second loads, `definitions` an unknown keyword

### Requirement: References hide their siblings up to draft 7
In drafts 4, 6, 7 and OpenAPI 3.0 a `$ref` SHALL make every sibling keyword `ignored`, an id and `definitions` included, whatever its value and `unknown_keywords` say; a `$schema` beside it at a resource's root still names the dialect, and a JSON Pointer into a sibling still resolves, as into an unknown keyword; in 2019-09 and 2020-12 siblings MUST be evaluated with the reference.

#### Scenario: A sibling of $ref in draft 7
- **WHEN** draft 7's `{"$ref": "#/definitions/a", "maxItems": 0, "definitions": {"a": {}}}` validates `[1]`
- **THEN** the instance is valid

### Requirement: Integers and contains per dialect
`type` with `integer` SHALL set `integer_by_value` false in draft 4 (`1.0` is not an integer) and true elsewhere; a `type` without `integer` SHALL set it true in every dialect. In draft 4 a `double` without a fraction SHALL be an integer when it is at most -2^63 or at least 2^64, since Boost.JSON reads an integer literal that no 64 bits hold as such a `double`. Where `parse` read the text and kept its exact number, the text MUST decide instead, in an instance, in a schema's check against its meta-schema and in a count: it is an integer when written with neither a fraction nor an exponent, whether the traits can represent it or not. `contains` SHALL set `annotates_items` true only in 2020-12. `minContains` and `maxContains` MUST load in 2019-09 and 2020-12.

#### Scenario: 1.0 as an integer
- **WHEN** `{"type": "integer"}` validates `1.0` in draft 7 and in draft 4
- **THEN** it is valid in draft 7 and invalid in draft 4

#### Scenario: An integer past 64 bits in draft 4
- **WHEN** draft 4's `{"type": "integer"}` validates `12345678910111213141516171819202122232425262728293031`
- **THEN** the instance is valid

#### Scenario: A fraction past 64 bits in draft 4
- **WHEN** draft 4's `{"type": "integer"}` validates what `parse` read from `18446744073709551616.5`, and from `18446744073709551616`
- **THEN** the first is invalid and the second valid, with the default traits too, which can represent neither

### Requirement: OpenAPI 3.0's Schema Object
In OpenAPI 3.0, `nullable: true` beside `type` SHALL add `null` to the type set and keep the keyword as `ignored`; `nullable` without `type` is `ignored`; `discriminator`, `example`, `xml` and `externalDocs` MUST load as annotations. OpenAPI 3.0 is chosen only by `default_dialect` or by standing first in the list. It has no resources and no anchors: `$schema`, `id` and `$id` inside a schema are unknown names.

A document of the registry or the resolver whose root has an `openapi` member that begins `3.0.` is a whole OpenAPI document. A JSON Pointer into one, as `#/components/schemas/Pet`, SHALL name the Schema Object there, read and checked as an OpenAPI 3.0 schema whatever the dialect of the schema that refers to it, whose own references resolve in the whole document. It SHALL be checked once, when the first reference reaches it, and a fault MUST name its place in the document. The rest of the document MUST be neither read nor checked. The document itself is no schema, so a reference to its root MUST be `errc::not_a_schema`, and a validator whose set lacks OpenAPI 3.0 MUST answer `errc::unknown_dialect`.

#### Scenario: A nullable string
- **WHEN** an OpenAPI 3.0 schema `{"type": "string", "nullable": true}` validates `null`
- **THEN** the instance is valid

#### Scenario: A reference into a whole document
- **WHEN** an OpenAPI 3.0 schema refers to `urn:api#/components/schemas/a`, the registry holds the whole document as `urn:api`, and `a` refers to `#/components/schemas/b`
- **THEN** the schema compiles, and an instance is judged by both

#### Scenario: A reference to a whole document's root
- **WHEN** an OpenAPI 3.0 schema refers to `urn:api` and the registry holds a whole document there
- **THEN** the compile fails with `not_a_schema`, naming `urn:api`

#### Scenario: A fault in a whole document
- **WHEN** `a` of the whole document `urn:api` has a `maxLength` of `-1`
- **THEN** a schema that reaches `a` fails at `urn:api#/components/schemas/a/maxLength`, and one that reaches only other schemas compiles

### Requirement: Exact numbers inside nested resources
The loader SHALL look a number up in `parse`'s table of exact numbers by its pointer from the document's root, and refusals MUST name that pointer, while a node's `pointer` is from its resource's root; the walk carries both when a nested resource starts its own chain.

#### Scenario: Two bounds at the same relative path
- **WHEN** `/minimum` is `0.10000000000000000001` and an embedded resource's `/minimum` is `0.1`
- **THEN** each bound keeps its own exact value

### Requirement: The compiled plan
`compile` SHALL lower the IR into a plan in the schema's allocator: a flat instruction list (`op`, `flags`, `small`, `a`, `b`, `location`) grouped in blocks, one per node reached, numbered in breadth-first order from the root, with tables of operands, keyword locations and compiled patterns. The plan MUST hold indices only, so it can be copied whole. It SHALL have two lists of the blocks, under the same numbers and over the same instructions and tables: the record list, which `validate` runs, and the flag list, which `is_valid` runs.

#### Scenario: The plan of a small schema
- **WHEN** `{"type": "string", "maxLength": 3}` is compiled and explained
- **THEN** block 0 holds `assert_type_and_guard string 1`, `assert_length max 3` and `ret`, the first two with their locations

### Requirement: Lowering keywords to instructions
Each keyword that applies to one instance type SHALL open with `type_guard <type> <n>`, skipping its `n` instructions for another type. `properties`, `patternProperties` and `additionalProperties` MUST lower to one `loop_properties`; `prefixItems` and `items` to one `loop_items`; `if`, `then`, `else` to one `if_then_else`; `contains` with its bounds to one `loop_contains`; a `false` node to `fail`.

#### Scenario: Fused property loops
- **WHEN** `{"properties": {"a": {}}, "additionalProperties": false}` is compiled
- **THEN** the root block holds one `loop_properties` naming one name and an additional block

### Requirement: Opcode values are fixed
`detail::opcode` SHALL number instructions from 0 (`ret` 0, `type_guard` 1, `fail` 2, `assert_type` 3 to `assert_dependent_required` 17, `all_of` 18 to `if_then_else` 22, `loop_properties` 23 to `loop_contains` 27), each later instruction (`jump` 28, `dynamic_jump` 29, `annotate` 32, `loop_unevaluated_properties` 34, `loop_unevaluated_items` 35, `assert_format` 36, `call_user` 37, `assert_content` 38, `assert_enum_hash` 39, `assert_type_and_guard` 40) MUST take a new value.

#### Scenario: opcode_name
- **WHEN** `opcode_name(opcode::not_)` is called
- **THEN** it returns `not`

### Requirement: The VM evaluates iteratively
`detail::machine<Traits, Sink>` SHALL run a block on an explicit stack of frames (block, instruction, instance value, path token, loop state, partial result, sink mark) in the validation's allocator with an inline buffer first; an applicator pushes a child frame and resumes on its result. No instance or schema depth MUST reach the C++ stack.

#### Scenario: A deep instance against a recursive schema
- **WHEN** an array nested 100,000 levels is validated against `{"items": {"$ref": "#"}}`
- **THEN** the run ends with a `depth_limit` error and no stack overflow

### Requirement: The evaluation sink
The VM SHALL report through a sink modelling `detail::evaluation_sink`: `records`, `enter(at)`, `leave(at, valid)`, `fail(error)`, `annotate(annotation)`, `checkpoint()` and `discard(mark)`. `flag_sink` (`records` false) MUST skip every call and allow short-circuiting; `collecting_sink` records what `collect` asks into the outcome's storage, building JSON Pointers only when it records.

#### Scenario: A failing anyOf branch is discarded
- **WHEN** `{"anyOf": [{"type": "string"}, {"type": "integer"}]}` validates `1` with `validate`
- **THEN** the outcome is valid and holds no error from the first branch

### Requirement: unevaluated keywords
The compiler SHALL find each `unevaluatedProperties` or `unevaluatedItems` node's scope (its own node and every node an in-place applicator reaches from it, never through `not`); only there do the loops mark what they evaluate, and the marks of a failed branch, of a member or an item, and of `not` MUST be dropped. A `contains` that fails its bounds MUST leave earlier marks intact and drop all its own marks. The loop MUST apply its schema to every member or item its node's block left without a mark, and an `anyOf` or a `contains` in the scope MUST run in full also in `is_valid`. `unevaluatedProperties` SHALL annotate the names it was applied to and `unevaluatedItems` `true` when it was applied to an item. A schema without `unevaluated*` pays nothing.

For arrays of at most 64 items, a `contains` that contributes coverage SHALL keep all matched indices in one mark, or leave no mark when it matches none. Its public annotation SHALL still be the matched indices in order.

#### Scenario: Properties evaluated inside allOf
- **WHEN** `{"allOf": [{"properties": {"a": {}}}], "unevaluatedProperties": false}` validates `{"a": 1}` and `{"a": 1, "b": 2}`
- **THEN** the first is valid and the second invalid, naming `b`

#### Scenario: A failed branch evaluates nothing
- **WHEN** `{"anyOf": [{"properties": {"b": true}, "required": ["x"]}, true], "unevaluatedProperties": false}` validates `{"b": 1}`
- **THEN** it is invalid, with `is_valid` and with `validate`

#### Scenario: Not evaluates nothing
- **WHEN** `{"not": {"not": {"properties": {"a": true}}}, "unevaluatedProperties": false}` validates `{"a": 1}`
- **THEN** it is invalid

### Requirement: The instance depth limit
`validate_options::max_depth` SHALL bound instance nesting: descending past it MUST be an error of kind `depth_limit` at that instance location, and "A limit reached rejects the instance" applies. `default_max_depth` is 512. For nested `{"properties": ...}` objects validated against the 2020-12 meta-schema with `collect::errors` on wasip2 at `-O0`, 512 is the largest power of two at which the validation allocator peaks at most 1 MiB. That measurement excludes the input and compiled schema, inline VM scratch space and global regex allocations.

#### Scenario: A limit given by the caller
- **WHEN** `max_depth` is 8 and an instance nests arrays 9 deep against `{"items": {"$ref": "#"}}`
- **THEN** the outcome holds a `depth_limit` error at the ninth level

#### Scenario: A depth limit inside negation
- **WHEN** `{"not":{"items":{"type":"integer"}}}` validates `[1]` with `max_depth = 0`
- **THEN** `is_valid` returns false and `validate` with error collection reports `depth_limit` at `/0`

#### Scenario: An ordinary mismatch inside negation
- **WHEN** the same schema validates `["a"]` with `max_depth = 1`
- **THEN** the item fails the integer check and the instance satisfies `not`

### Requirement: A limit reached rejects the instance
A validation that reaches a limit, the instance depth or the nesting of a content that is parsed (`depth_limit`), a limit of a pattern's search, its step budget or the backend's own cap (`pattern_limit`), or its budget of work (`work_limit`), SHALL find the instance invalid, wherever in the schema it reaches it: under `not`, in an alternative of `anyOf` or `oneOf`, in an `if`, or in an item `contains` counts. The limits reached are those `is_valid` meets in its evaluation order, which short-circuits; it MUST end at the first, and `validate` MUST give the same verdict, so an alternative after the one that decides `anyOf` rejects nothing. An instance accepted MUST be one that is valid without limits; a valid one MAY be rejected. An outcome so rejected MUST hold an error of the limit's kind, with the locations where it was reached, also when its branch's other records are discarded; the budget of work's is at the root. The caller MAY raise `validate_options::max_depth`, `validate_options::max_content_depth`, `validate_options::work_budget` or `compile_options::regex_step_budget` and validate again; the page MUST say so, with the risk: a higher limit lets a hostile instance take as much more memory or time; a deeper content more stack; and that no option moves Boost's block cap.

#### Scenario: A limit in an alternative of oneOf
- **WHEN** `{"oneOf":[{"type":"array"},{"items":{"type":"integer"}}]}` validates `[1]` with `max_depth = 0`
- **THEN** it is invalid with a `depth_limit` error at `/0`, not valid through its first alternative

#### Scenario: A limit in a condition
- **WHEN** `{"if":{"items":{"type":"integer"}},"then":{"maxItems":0}}` validates `[1]` with `max_depth = 0`
- **THEN** it is invalid with a `depth_limit` error at `/0`

#### Scenario: A step budget inside negation
- **WHEN** `{"not":{"pattern":"a$"}}` validates a text of 40 `a` with `regex_step_budget = 20`
- **THEN** it is invalid with a `pattern_limit` error

#### Scenario: A valid instance is rejected
- **WHEN** `{"anyOf":[{"items":{"type":"integer"}},{"type":"array"}]}` validates `[1]` with `max_depth = 0`
- **THEN** it is invalid with a `depth_limit` error, and valid with `max_depth = 1`

#### Scenario: Decided before the limit
- **WHEN** `{"anyOf":[{"type":"array"},{"items":{"type":"integer"}}]}` validates `[1]` with `max_depth = 0`
- **THEN** `is_valid` and `validate` both accept it

### Requirement: A text that is not UTF-8
A string of an instance, or a member's name, may be any bytes: a program builds it, or a parser is told to let it through. A pattern MUST NOT be given one that is not well-formed UTF-8. Where a `pattern` or a `patternProperties` would search such a text, the instance SHALL be invalid, wherever in the schema that is and by the rules of "A limit reached rejects the instance", with an error of kind `invalid_utf8` at the keyword; no option accepts it. A text that no pattern asks for changes nothing. The bytes checked SHALL count as work. The page MUST say so.

#### Scenario: A sequence cut at the end of a string
- **WHEN** `{"pattern": "b$"}` validates a string of 63 `a` and the byte `0xF0`
- **THEN** it is invalid with an error of kind `invalid_utf8`, and no byte past the string's end is read

#### Scenario: Under negation
- **WHEN** `{"not": {"pattern": "b$"}}` validates the same string
- **THEN** `is_valid` returns false, and the outcome holds an error of kind `invalid_utf8` at `/not/pattern`

#### Scenario: A name that patterns read
- **WHEN** `{"patternProperties": {"b$": true}}` validates an object with a member of that name
- **THEN** it is invalid with an error of kind `invalid_utf8` at `/patternProperties`

#### Scenario: No pattern asks for it
- **WHEN** `{"maxLength": 64}` validates the same string
- **THEN** it is valid

### Requirement: The work of a validation is bounded
Every run of the plan SHALL count its steps and end at `validate_options::work_budget`, 0 meaning 10,000,000 and 64 more for each value of the instance; there is no value for a run without a budget. A step is an instruction run or a frame popped, and what takes longer or keeps memory MUST count more, in proportion: the bytes of a text compared, measured or checked, those of a member's name looked for, hashed or copied, the values an `enum`, a `const` or a `uniqueItems` hashes or compares, with the names it looks for and the items it keeps before it finds a difference, the marks an `unevaluated*` reads, the resources of a dynamic scope searched, the steps of a pattern's search, and each record with its locations. A search counts when it ends, so a run MAY pass its budget by one search, which has a budget of its own, and by the copy of the pattern compiled for it. A format's check SHALL be asked its steps first (`format_entry::work`), and the run end before one it has not the steps for. A user keyword SHALL be asked its steps in the same way when it says them (`basic_user_keyword::work`); without that its function counts one step, whatever it does, which the page MUST say. However many steps such a function answers, the run's count MUST NOT wrap, whatever the budget; one past 2^63 counts as 2^63.

At its budget a run SHALL end wherever it is. The instance is then invalid for `is_valid`. `validate` SHALL take `is_valid`'s verdict and drop what it had recorded: an invalid instance has one error, of kind `work_limit` at the root, whose detail is the budget, with what the instance's values add; a valid one has none, and is `errc::work_limit` when annotations were asked for. `validate` runs at most three times, each with the whole budget.

`compile_options::work_budget`, 0 meaning 10,000,000, SHALL bound in the same way the check of each document against its meta-schema, and, by a count of its own, the reading of the schema's patterns and their compiles, each with the steps its policy says. `boost_regex` MUST stop folding ranges when the steps left are spent, and a compile under a wrapper, or of a policy without an emitter, counts when it ends, so it MAY pass the budget by one pattern. A pattern ECMA-262 refuses is `errc::invalid_regex` though its steps are spent. Past either the compile MUST be `errc::work_limit`, with the schema's place and the meta-schema's URI, or the pattern's place and the pattern.

The page MUST give the time and the memory measured at the default budget on native, wasip2 and Emscripten, say how to choose another, and warn that on Emscripten a memory of a fixed size is too small for the default.

#### Scenario: Schemas applied twice at each step
- **WHEN** a schema of 61 definitions, the first of which asks for an array and each other of which applies the one before it twice in an `allOf`, checks `[1, 2, 3]` with the default options
- **THEN** `is_valid` answers `false`, and `validate` an outcome with one error of kind `work_limit` at the root, whose detail is 10,000,256: the default and what the four values add

#### Scenario: A large instance under the default
- **WHEN** a schema `{"items": {"type": "integer"}}` checks an array of a million integers with the default options
- **THEN** it is valid, since the budget grows with the instance

#### Scenario: Long names compared
- **WHEN** `{"uniqueItems": true}` checks nine objects, each of one member whose name has 20,000 bytes, with `work_budget` 2,000
- **THEN** the instance is invalid with one error of kind `work_limit`, and with the default budget it is valid

#### Scenario: A user keyword that says its steps
- **WHEN** a user keyword's `work` answers 3,000 for a string, and the string is validated with `work_budget` 2,000
- **THEN** the instance is invalid with one error of kind `work_limit`, and the keyword's `validate` is not called

#### Scenario: Annotations lost at the budget
- **WHEN** an instance is valid within the budget for `is_valid`, and `validate` with `collect::errors_and_annotations` needs more
- **THEN** `validate` fails with `errc::work_limit`, and never answers a valid outcome without its annotations

#### Scenario: A pattern that asks for every case folding
- **WHEN** a schema's pattern is a hundred times `[!-\u{10FFFF}]` inside `(?i:)`, compiled with `work_budget` 100,000, with `boost_regex` or under a wrapper
- **THEN** the compile fails with `errc::work_limit` at the pattern's place, and compiles when the hundred ranges are of one class, or without `i`

#### Scenario: A hostile meta-schema
- **WHEN** a schema names a custom meta-schema of 61 definitions, the first of which asks for an object and each other of which applies the one before it twice
- **THEN** the compile fails with `errc::work_limit`, `what` the meta-schema's URI

### Requirement: Optimizations change no verdict
In both lists an `enum` of nine values or more SHALL be a hash table consistent with JSON equality: the hash of a number is of the decimal it denotes, that of an object is the same in any order of its members, and a value found by its hash is still compared. Where exact numbers are compared ("Instance numbers compare exactly", or a meta-schema check), which the hash does not see, each value MUST be compared instead, and so MUST those of an `enum` whose hashes are too close for the table, as only values chosen for it are. The hash of an instance MUST stop once it weighs more than every value of the `enum`, so that a large instance costs no more than comparing it did.

The compiler's other optimizations (fused type checks, `required` fused with `properties`, cheap checks first, folded boolean subschemas, the members of an `allOf` taken in, inlined small `$ref` targets, one property loop for a schema and its base, a static `unevaluated*` filter) SHALL apply to the flag list alone, and leave the record list, which `validate` runs, as it was lowered. They MAY change which limits `is_valid` reaches, hence whether a valid instance is rejected at one, and which user keywords it asks before its verdict is known; never accept an invalid one. The suite is the oracle.

In the flag list, annotations and what every instance passes SHALL be left out: a `true` in an `allOf`, a `not` of `false`, and an `anyOf` that holds `true` unless an `unevaluated*` reads what its alternatives evaluate. The names of `required` that the node's `properties` lists too SHALL be counted by its loop, except in a node reached through `anyOf`, `oneOf`, `not`, `if` or `contains`, where failing is a way for the instance to be valid and the names are asked for first. The checks of a block SHALL run in the order of what they cost: `type`; `const` and `enum`; the bounds and `multipleOf`; the lengths, the counts, `required` and `dependentRequired`; then the rest, in the order they were lowered.

An `allOf` SHALL give place to the instructions of its members when they are at most 64 together, and a `$ref` to those of its target when they are at most eight; when they hold no `unevaluated*`, and enter no resource into the dynamic scope that the block does not. Each does so once, so a target may reach itself. An `unevaluated*` SHALL be left out after a loop that evaluates every member or item, and one that reads a single loop, with no other keyword that may evaluate, SHALL become the block this loop applies to what it lists no other for. Neither then leaves a mark. Every other reads marks. `validate`'s list MUST keep both as they are written, since a unit of a report and an error name the reference and the `unevaluated*`.

The property loops of one object that then meet in a block SHALL be made one, at most eight of them, which applies to each member what each loop did: to a name that several list, each one's schema; to one that some list, theirs and what the others apply to the members they do not list. Loops of which one has patterns are made one only when none applies anything to the members it does not list. This MUST NOT be done in a node reached through `anyOf`, `oneOf`, `not`, `if` or `contains`, where a loop that fails spares the others.

What the optimizations add to a plan, and the time they take, SHALL be linear in the plan as it was lowered, however many nodes refer to one schema: a list of more than 64 words that a block took in is neither copied nor read for it.

#### Scenario: The suite before and after
- **WHEN** `suite-optimized` compiles every dialect's cases with the optimizations and without
- **THEN** every verdict, every error and its order, and every annotation are the same

#### Scenario: A large enum
- **WHEN** `{"enum": [1, 2, 3, 4, 5, 6, 7, 8, 9]}` is compiled
- **THEN** both lists hold `assert_enum_hash`, `9.0` is valid, and `10` is invalid with one error of kind `enum`

#### Scenario: Boolean subschemas folded
- **WHEN** `{"allOf": [true, {"minimum": 1}]}` is compiled
- **THEN** the flag list's root block holds the guard and `assert_minimum` alone, and the record list's holds `all_of`

#### Scenario: A schema and its base
- **WHEN** `{"allOf": [{"$ref": "#/$defs/base"}], "properties": {"b": true}, "required": ["b"], "$defs": {"base": {"properties": {"a": {"type": "string"}}, "required": ["a"]}}}` is compiled
- **THEN** the flag list's root block holds one property loop, which counts `a` and `b`, and the record list's holds the `allOf` and its own loop

#### Scenario: Required names in an alternative
- **WHEN** `{"properties": {"k": true}, "required": ["k"]}` is compiled as a schema, and as the alternative of a `oneOf`
- **THEN** in the flag list the loop of `properties` counts `k` in the first, and `assert_required` comes before that loop in the second

#### Scenario: A user keyword beside true
- **WHEN** `{"anyOf": [{"even": true}, true]}`, whose user keyword answers an error for every number, validates `1`
- **THEN** `validate` fails with that error, and `is_valid` answers `true`

#### Scenario: A small target taken in
- **WHEN** `{"$defs": {"i": {"type": "integer"}}, "properties": {"a": {"$ref": "#/$defs/i"}}}` is compiled and validates `{"a": "x"}`
- **THEN** the flag list's block of `a` holds `assert_type` and no `jump`, and the error's keyword location is `/properties/a/$ref/type`

#### Scenario: A list that many nodes share
- **WHEN** 200 nodes, each with a `properties` of its own, refer to one schema that requires 200 names
- **THEN** the plan has fewer than three times the operands it was lowered to

#### Scenario: An unevaluated keyword of one loop
- **WHEN** `{"properties": {"a": true}, "unevaluatedProperties": false}` is compiled and validates `{"b": 1}`
- **THEN** the flag list holds one `loop_properties` with an additional block and no `loop_unevaluated_properties`, and `validate` reports `unevaluatedProperties`, naming `b`

#### Scenario: Two values of one hash
- **WHEN** an instance whose hash begins as that of a value of the `enum`, and which is not equal to it, is validated
- **THEN** it is invalid

### Requirement: explain
`basic_schema::explain(allocator)` SHALL return the plan `is_valid` runs as text, each block's header from its node's resource URI and pointer, each instruction on one line with its index, opcode name, operands in words and ` ; ` followed by its keyword's absolute location. `assert_const` SHALL print no operand; `assert_enum` and `assert_enum_hash` SHALL print the count; `assert_type_and_guard` SHALL print the types, the guard's when a value of them may be of another, and how many instructions it skips; and `loop_properties` SHALL print how many names it requires, when it does. A block that no other names any more SHALL be left out, the others keeping their numbers. Property names in `assert_required` and `loop_dependent_schemas`, the pattern of `assert_pattern`, and the pattern of each note of a dangerous pattern accepted (`dangerous regex <n> <pattern> ; <reasons>`) MUST be printed as JSON strings, so that each line holds one instruction or note and ` ; ` inside a name or a pattern never reads as the separator.

For a fused instruction, `explain` SHALL select the first keyword present in the corresponding row, independent of source member order.

| Instruction | Keywords in order of preference |
| --- | --- |
| `loop_properties` | `properties`, `patternProperties`, `additionalProperties` |
| `loop_items` | `prefixItems`, `items` |
| `loop_contains` | `contains` |
| `if_then_else` | `if` |

#### Scenario: Unambiguous names and a stable instruction location
- **WHEN** `{"additionalProperties":false,"properties":{},"required":["a,b",""]}` is explained with either ordering of its first two members
- **THEN** the location of `loop_properties` ends in `#/properties` and the required names read `"a,b",""`

#### Scenario: A pattern with a line break stays on one line
- **WHEN** `{"pattern": "a\nb"}`, whose pattern holds a line feed, is explained
- **THEN** the instruction reads `assert_pattern "a\nb"` followed by ` ; ` and the keyword's location, on one line

#### Scenario: Blocks in breadth-first order
- **WHEN** a schema with `properties` and an `allOf` of two members is explained
- **THEN** the root is block 0, then the children in the order the walk reaches them

### Requirement: Schema numbers are exact
Every `bound` SHALL be exact: an integer that fits stays `int64_t` or `uint64_t`, any other value is a `Number` from the lexeme when the schema came from `parse`, else from the double's shortest round-trip text. `multipleOf` MUST be greater than zero. A schema bound outside the range or exact precision of the selected type MUST fail with `errc::invalid_number`.

#### Scenario: The optional bignum minimum
- **WHEN** the default traits compile the bound from the 2020-12 suite's `optional/bignum.json` case "minimum integer comparison" from its JSON value
- **THEN** compilation returns `invalid_number` because the double's shortest round-trip text needs 17 digits. Traits using `decimal128_t` can represent that bound exactly

#### Scenario: A bound beyond decimal64_t
- **WHEN** `{"maximum": 1e400}` is compiled with the default traits
- **THEN** the compile fails with `invalid_number`

### Requirement: Instance numbers compare exactly
An instance `int64_t` or `uint64_t` SHALL be compared exactly. An instance double MUST be read once as the decimal its shortest round-trip text denotes (at most 17 digits, in a 128-bit coefficient) and compared exactly with the schema's number, never rounded to `Number`. Integer-to-decimal comparisons run on the decomposition.

An instance that `parse` returned SHALL be judged by the numbers of its text: of each number that its double does not hold, the exact one, in every assertion and in equality. The schema's constants MUST then be the exact ones too, when the schema was compiled from what `parse` returned, and are doubles for a `boost::json::value`. A number that the traits cannot represent, and that an assertion needs, MUST be `errc::invalid_number` from `validate` and `false` from `is_valid`; one that no assertion needs changes nothing. `received()` stays the document's value.

An infinity or a NaN in a `boost::json::value` says no number: Boost.JSON reads a number past every double as an infinity. An instance's MUST be `errc::invalid_number` from `validate`, and `false` from `is_valid`, where a bound, `multipleOf`, `type` with `integer` or a comparison with another number needs it, whatever applicator is around, so that `not` does not accept it; `where` MUST be its place, or that of the string whose content holds it. It is a `number` for `type`, and one that no assertion needs changes nothing. `validate` runs branches that `is_valid` does not, so it MAY answer the error where `is_valid` has a verdict without the number. A constant of the schema that is one equals no finite number. The check of a schema against its meta-schema MUST do the same.

The page MUST say what each way to read an instance gives: that `boost::json::parse`'s default does not always find the nearest double, with the share measured; that `parse(...)->value` holds the doubles that JavaScript's `JSON.parse` gives; and that `parse` itself keeps the text's numbers.

#### Scenario: Edges of the representations
- **WHEN** the double 2^64 checks `maximum: 18446744073709551615`, and `1.1` checks `exclusiveMinimum: 1.1`
- **THEN** both are invalid

#### Scenario: A number between two doubles
- **WHEN** `{"maximum": 9007199254740992}` checks `9007199254740992.5`, read by `parse`, and then the `value` of what `parse` returned
- **THEN** the first is invalid, and the second, whose double is 9007199254740992, is valid

#### Scenario: A number that the traits cannot hold
- **WHEN** `{"items": {"minimum": 0}}` checks `[1e400]`, read by `parse`, under the default traits
- **THEN** `validate` fails with `invalid_number`, `where` `/0` and `what` `minimum`, and `is_valid` answers `false`

#### Scenario: An infinity under not
- **WHEN** `{"items": {"not": {"minimum": 0}}}` checks `[1e400]`, read by `boost::json::parse`
- **THEN** `validate` fails with `invalid_number`, `where` `/0` and `what` `minimum`, and `is_valid` answers `false`

#### Scenario: An infinity whose number is not needed
- **WHEN** `{"type": "number"}` and `{"not": {"type": "string"}}` check `1e400`, read by `boost::json::parse`
- **THEN** both are valid

### Requirement: multipleOf without floating point
`multipleOf` SHALL be `x % y == 0` for two integers; otherwise, with `x = cx * 10^ex` and `y = cy * 10^ey`, it MUST be decided exactly by modular arithmetic in 128 bits (a mulmod by doubling past them for `decimal128_t`), never by `fmod`.

#### Scenario: Small multiples
- **WHEN** `0.0075` checks `multipleOf: 0.0001`, and `1e308` checks `multipleOf: 0.0001`
- **THEN** both are valid, without overflow

### Requirement: Equality and string length
`const`, `enum` and `uniqueItems` SHALL compare numbers by mathematical value across kinds (`1` equals `1.0`), objects ignoring member order, arrays in order, strings by bytes. String length MUST count code points, the bytes outside `0x80` to `0xBF`.

Past eight items `uniqueItems` SHALL compare only those whose hashes are equal, so that an array of different items costs its reading and a sort, and not every pair. The pair it names MUST be the one whose first index is the smallest, then whose second is, as if every pair had been compared in order.

#### Scenario: Twenty thousand different items
- **WHEN** `{"uniqueItems": true}` checks an array of 20,000 different objects with the default options
- **THEN** it is valid, within the budget of work

#### Scenario: A non-BMP character
- **WHEN** `{"maxLength": 1}` validates a string holding one emoji of four UTF-8 bytes
- **THEN** the instance is valid

### Requirement: The format set
`compile_options::formats` SHALL be a local, extensible span of `format_entry` (a name and a `noexcept` check over `std::string_view`, plus an optional `check_in` taking the validation's resource, called in place of `check` and free to throw what that resource throws, which ends the validation as storage that ran out, and an optional `noexcept` `work` giving the steps that the check of a string takes, without which it counts one and one more for each eight bytes); `default_formats()` MUST name webcpp::lexical's `is_*` functions for the 19 formats that drafts 4 to 2020-12 define, the same in every dialect, `regex` through `<webcpp/lexical/regex.hpp>`, with a `work` for `hostname`, `idn-hostname` and `regex`, whose checks take longer. The first entry of a name SHALL be the one used. The entries must outlive the compile, and their functions the schemas compiled with them.

#### Scenario: A user format
- **WHEN** a set holding `{"name": "even", ...}` is passed with `format_assertion`, and `{"format": "even"}` validates `"3"`
- **THEN** the instance is invalid with an error of kind `format`

#### Scenario: A long IRI
- **WHEN** `{"format": "iri"}` asserts on an IRI that is longer than 1,024 bytes once mapped to a URI, with an allocator given to the validation
- **THEN** the mapping's memory comes from that allocator, and none from the default resource

### Requirement: Format as annotation or assertion
A `format` SHALL assert when `format_payload::assertion` is set (by a meta-schema's vocabularies) or `format_assertion` is on, checking strings only and failing with kind `format`. It MUST annotate its name unless it failed, whether it asserts or not. A name the set does not hold is an annotation in both modes, under the `format-assertion` vocabulary too.

`format_assertion` is about the instances of the schema: the check of a schema by its meta-schema, a custom one included, MUST NOT assert a format because of it.

#### Scenario: An invalid date by default and on request
- **WHEN** `{"format": "date"}` validates `"2026-13-01"` with default options, then with `format_assertion`
- **THEN** it is valid the first time and invalid the second

#### Scenario: A format that passes
- **WHEN** `{"format": "date"}` validates `"2026-12-23"` with `format_assertion` and `collect::errors_and_annotations`
- **THEN** it is valid, and `annotations()` holds one annotation with keyword `format` and value `"date"`

#### Scenario: A format no set holds
- **WHEN** `{"format": "no-such-format"}` validates `"x"` with `format_assertion`
- **THEN** it is valid and annotated

### Requirement: Content keywords
`contentEncoding`, `contentMediaType` and `contentSchema` SHALL annotate from 2019-09 on (and draft 7's pair). With `content_assertion` they SHALL assert on strings, one after the other: `contentEncoding` `base64` MUST be decoded (RFC 4648, section 4: padded, without a space), `contentMediaType` `application/json` parsed with Boost.JSON into the validation's allocator, and `contentSchema`, beside such a `contentMediaType`, applied to the document. A media type SHALL be recognised as `application/json` in any case (ASCII) and with any parameters, `charset` too: its first `;`, the blanks before it and what follows it are not looked at. It annotates as it is written. `base64` SHALL be recognised in any case too (RFC 2045, section 6.1). With `content_assertion` a compile MUST refuse a schema it reaches whose `contentEncoding` is another, with `errc::unsupported_encoding`, `where` the keyword and `what` its name. Beside another media type only `contentEncoding` asserts. `content_assertion` MUST NOT reach the check of a schema by its meta-schema.

The first step that fails SHALL be an error of kind `content` at its keyword, `contentSchema`'s after those of its subschemas, and the next steps are not taken: a keyword that fails, or whose step is not taken, MUST NOT annotate, and one that passes does. A place inside the document is spelled after the string's own. An error's `received()` MUST live as long as the outcome. A document SHALL be freed once its schema was applied, or once the last error that points into it is discarded, and an outcome MUST keep no other.

A document is one level below its string for `max_depth`, and a reference cycle through an applied `contentSchema` consumes the string. A document nested past `validate_options::max_content_depth` SHALL be an error of kind `depth_limit` at `contentMediaType`, whose detail is that depth, to which "A limit reached rejects the instance" applies. The option is a `content_depth`, a type to which no number converts: 256 levels by default, as `js::parse` reads; built from a number, only from a constant of at most 256, more MUST NOT compile; and by `content_depth::unchecked`, which names the risk, from any. The page MUST say that a deeper text may end the program on a small stack, and how many levels were measured on WebAssembly.

#### Scenario: Asserted JSON content
- **WHEN** `{"contentMediaType": "application/json"}` validates `"{"` with `content_assertion`
- **THEN** the instance is invalid with an error of kind `content`

#### Scenario: JSON content with a parameter
- **WHEN** `{"contentMediaType": "Application/JSON; charset=utf-8"}` validates `"{"` with `content_assertion`
- **THEN** the instance is invalid with an error of kind `content`

#### Scenario: An encoding that is not read
- **WHEN** `{"contentEncoding": "gzip"}` is compiled with `content_assertion`
- **THEN** the compile fails with `unsupported_encoding` at `/contentEncoding`, `what` being `gzip`; without the option it compiles, and the keyword annotates

#### Scenario: Base64 in capitals
- **WHEN** `{"contentEncoding": "BASE64"}` validates `"!"` with `content_assertion`
- **THEN** the instance is invalid with an error of kind `content`

#### Scenario: Another type of JSON content
- **WHEN** `{"contentMediaType": "application/problem+json"}` validates `"{"` with `content_assertion`
- **THEN** it is valid and annotated

#### Scenario: A depth that no default stack holds
- **WHEN** a program writes `js::content_depth{257}`
- **THEN** it does not compile, and the compiler names `unchecked`; `js::content_depth::unchecked(300)` compiles, and content of 300 nested arrays is read and of 301 is a `depth_limit`

#### Scenario: An error inside a document
- **WHEN** `{"properties": {"p": {"contentMediaType": "application/json", "contentSchema": {"properties": {"a": {"type": "string"}}}}}}` validates `{"p": "{\"a\": 1}"}` with `content_assertion`
- **THEN** the outcome holds an error of kind `type` at `/p/a`, and one of kind `content` at `/p` whose keyword is `contentSchema`

#### Scenario: A valid document is not kept
- **WHEN** a string that holds 100 KB of JSON is valid against its `contentSchema`, and another is not
- **THEN** the outcome of the first holds none of the document, and that of the second holds it, `received()` pointing into it

#### Scenario: A document too deep to parse
- **WHEN** `{"not": {"contentMediaType": "application/json"}}` validates a string of 257 nested arrays with `content_assertion`
- **THEN** the instance is invalid with an error of kind `depth_limit`

### Requirement: User vocabularies
A program SHALL register vocabularies in `compile_options::vocabularies`: a URI, keywords (`name`, `check` at load, `validate`, an optional `noexcept` `work` giving the steps that `validate` takes for a call, `applies_to` types, `annotates`, optional `write`) and an activation, `always` or `when_declared` (only where the meta-schema lists its URI, with either value). A `$vocabulary` that requires the URI of a registered vocabulary is understood, whatever that one's activation. A user keyword MUST load as `keyword_kind::user` and compile to `call_user`, its value data, never a subschema.

`validate` SHALL be asked once for each value the plan applies the keyword to, and only for one of a type in `applies_to`, where a number with no fraction is an `integer`; a value of another type passes and is not annotated. With `annotates`, a value of those types that passes MUST be annotated with the keyword's value. What a dialect does with every keyword it SHALL do with these: one beside a `$ref` is ignored up to draft 7. A user keyword active in a custom meta-schema checks the schemas that use it.

The vocabularies and their keywords must outlive the call they are given to, and the `validate` and `work` of a keyword every schema compiled with it. A document names a user keyword by its place in the vocabularies of its load: compiling it with others, or with none, MUST be `errc::unknown_vocabulary` at the keyword, and a user keyword without a value `errc::invalid_ir`.

#### Scenario: A keyword of a user vocabulary
- **WHEN** a vocabulary declares `even` validating integers and `{"even": true}` validates `3`
- **THEN** the outcome holds an error of kind `user` at `/even`

#### Scenario: A vocabulary active where it is declared
- **WHEN** a vocabulary active `when_declared` has the keyword `even`, and `{"even": true}` is compiled once under a custom meta-schema that lists its URI and once without
- **THEN** `3` is invalid under the first schema and valid under the second, where `even` is an unknown keyword

#### Scenario: A document compiled without its vocabularies
- **WHEN** a document loaded with a user vocabulary is compiled with default options
- **THEN** the compile fails with `unknown_vocabulary`, `where` the keyword's location and `what` its name

### Requirement: User keyword failures and conflicts
A user keyword's `check` error SHALL refuse the load, as `errc::invalid_keyword_value` naming the keyword. Its `validate` error MUST make `validate()` fail with that error at the keyword's location and `is_valid` answer `false`; in the check of a schema by a custom meta-schema it MUST refuse the schema with that error, `where` starting with the meta-schema's URI.

A name that the dialect of a resource reads there, or that another user keyword active there has, SHALL be `errc::vocabulary_conflict`, `where` `options` and `what` the name, whether or not the schema has the keyword, and before the schema is checked against its meta-schema. A name the resource's dialect does not read, a vocabulary left out included, is free.

#### Scenario: A user keyword named type
- **WHEN** a vocabulary active always declares a keyword `type`
- **THEN** the load fails with `vocabulary_conflict`

#### Scenario: A user keyword that cannot decide
- **WHEN** `{"anyOf": [true, {"even": true}]}` is asked about a value for which `even` answers an error
- **THEN** `validate` fails with that error, `where` `/anyOf/1/even`, and `is_valid` answers `true`, which the first alternative decides

### Requirement: The emitter writes each dialect's forms
`js::emit(document, [root,] dialect, options)` SHALL write the target's forms: `$defs` or `definitions` (OpenAPI 3.0: `emitted::components`), `prefixItems` or array `items` with `additionalItems`, numeric or draft 4's boolean `exclusiveMaximum`, `$dynamicRef` or `$recursiveRef`, split dependents or `dependencies`, `const` or a one-value `enum`, boolean nodes or `{}`/`{"not": {}}`, `nullable` for OpenAPI 3.0. In draft 4 and OpenAPI 3.0 a boolean node SHALL be written as a boolean where the dialect reads one, in `additionalProperties` and draft 4's `additionalItems`.

OpenAPI 3.0 has no `$id`. The URI of a root that was read as OpenAPI 3.0, which only `compile_options::base_uri` can give it, SHALL be left out there without a refusal; the `$id` of a root of another dialect is unrepresentable.

#### Scenario: A boolean definition with a resource identifier
- **WHEN** a registered resource whose schema is `false` is emitted in a dialect with boolean schemas
- **THEN** its embedded definition keeps its `$id` and has `"allOf": [false]`, so the schema reloads without the registry and is equivalent

#### Scenario: An OpenAPI 3.0 schema loaded with a base URI
- **WHEN** an OpenAPI 3.0 schema is loaded with `base_uri` `https://a.example/pet` and emitted into OpenAPI 3.0
- **THEN** it is written without the URI, and nothing is refused or reported as dropped

#### Scenario: 2020-12 emitted as draft 7
- **WHEN** `{"prefixItems": [{}], "items": false}` is emitted as draft 7
- **THEN** the result is `{"items": [{}], "additionalItems": false}` with draft 7's `$schema`

#### Scenario: Empty property lists emitted to Draft 4
- **WHEN** a schema is emitted to Draft 4
- **THEN** empty `required` and property-dependency lists are omitted, and schema dependencies for their triggers are preserved

#### Scenario: An empty enum emitted to older drafts
- **WHEN** a schema with an empty `enum` is emitted to Draft 4, 6, or 7
- **THEN** the emitter appends an always-false clause to its `allOf`, preserving the locations of existing children

#### Scenario: Duplicate enum values emitted to an older draft
- **WHEN** a schema with repeated `enum` values is emitted to Draft 4, 6, or 7
- **THEN** the first occurrence of each value under JSON equality is emitted in order

#### Scenario: OpenAPI names used as JSON Schema annotations
- **WHEN** a 2020-12 schema with the unknown keywords `example`, `xml`, `discriminator` or `externalDocs` is emitted into the same dialect
- **THEN** the emitted document keeps each annotation's name and value and reloads to an equivalent IR

#### Scenario: An OpenAPI 3.0 array type
- **WHEN** a JSON Schema type set containing `array` is emitted to OpenAPI 3.0
- **THEN** every emitted `type` is a string, and every Schema Object declaring `"type": "array"` has `items`, using an empty schema where it has no item constraint

#### Scenario: Empty required and enum lists emitted to OpenAPI 3.0
- **WHEN** a schema with an empty `required` or `enum` list is emitted to OpenAPI 3.0
- **THEN** the emitter omits the empty `required` and writes the empty `enum` as a final always-false `allOf` clause

### Requirement: User keywords in an emitted schema
`emit` SHALL copy a user keyword, name and value, unless `emit_options::vocabularies` has a `write` for it. `write` is given the value, the target and the output's storage, and answers an object: its members MUST be written as they are in the keyword's place, after the node's other keywords, and none leaves the keyword out. An error, a value that is not an object, a member the node already has, or one named `x-webcpp-dropped` makes the keyword unrepresentable. Vocabularies that do not have the keyword where the document says MUST be refused as `errc::unknown_vocabulary`, under `unrepresentable::drop` too.

#### Scenario: A user keyword written as an official one
- **WHEN** `{"x-divisibleBy": 3}` is loaded and emitted with a vocabulary whose `write` answers `{"multipleOf": <the value>}`
- **THEN** the result is `{"multipleOf": 3}`

#### Scenario: A user keyword without a form
- **WHEN** a user keyword named `rule` that has no `write` is emitted to OpenAPI 3.0
- **THEN** the emission fails with `unrepresentable`, `what` `rule`

### Requirement: The storage of an emitted schema
`emit` SHALL write every value of its output in `emit_options::storage` when one is given, and otherwise in a trivially deallocating arena over the default memory resource, which the returned `emitted` owns and which outlives what was written before a refusal. Its working tables SHALL use `emit_options::scratch`, or the default memory resource, and be given back before it returns. Nothing MUST be allocated elsewhere. `emitted` SHALL be movable and not copyable, and MUST free its values before its arena.

#### Scenario: A deep constant in the default storage
- **WHEN** a schema whose `const` is nested 200,000 levels is emitted with the default options, once into a dialect that can express it and once into one that refuses another of its keywords
- **THEN** the output and the refusal are both destroyed without a stack overflow, and so is an output replaced by move assignment

#### Scenario: Many anchors
- **WHEN** a schema with 300 anchors is emitted under a replaced global `operator new`, with a storage and a scratch, and again with the default options and a counting default resource
- **THEN** the global count is zero both times and every block is given back

### Requirement: Unrepresentable features
What a target cannot express SHALL be `errc::unrepresentable` naming the node by default. Under `unrepresentable::drop` the keyword MUST be left out and its name added to the node's `"x-webcpp-dropped"` array. In drafts 4 to 7 a `$ref` SHALL be written in `allOf` when the node also has siblings that assert, an `$id` or an anchor, or definitions that hold one, since those dialects read nothing beside a `$ref`. OpenAPI 3.0 SHALL use that form for any emitted siblings, including annotations and drop reports.

OpenAPI 3.0 SHALL emit built-in keywords only when its Schema Object or Reference Object has a form for them. Raw unknown keywords and copied user ones MUST be specification extensions named with `x-`. Keywords recorded as ignored are omitted when emitting to OpenAPI 3.0.

An unknown keyword, or a copied user one, MUST NOT be written under a name the target reads as its own keyword by default, `definitions` and `dependencies` in 2019-09 and 2020-12 included. An `ignored` keyword SHALL be written only into its own dialect, and only where that ignores it again: MUST NOT be written beside a `$ref` that goes into an `allOf`, nor in place of the definitions the output holds.

A `format` that a vocabulary makes assert has no form in any dialect, since no official meta-schema asserts formats: written as an ordinary one, its reader would accept what the schema refuses.

A `contains` whose dialect and target differ on whether its matches are evaluated items has no form when the output holds an `unevaluatedItems`, nor does an anchor whose name the target does not allow. In 2019-09, neither a `$recursiveAnchor` nor a `$recursiveRef` that looks its target up has a form where the resource's root is not a resource's root in the output.

#### Scenario: Definitions that a reference hid
- **WHEN** draft 7's `{"$ref": "#/definitions/a", "definitions": {"a": {"type": "string"}}}` is emitted as draft 7
- **THEN** the result is `{"$ref": "#/definitions/__schema0", "definitions": {"__schema0": {"type": "string"}}}`, equivalent to it once loaded

#### Scenario: Items that contains evaluates
- **WHEN** 2020-12's `{"contains": {"type": "string"}, "unevaluatedItems": false}` is emitted as 2019-09
- **THEN** the emission fails with `unrepresentable`, `what` `contains`

New drop names SHALL follow any existing array of strings at the node. When a new drop report replaces a value of a different shape, it SHALL also list `x-webcpp-dropped` to record that loss. If there are no new drops, the existing value is written as an ordinary annotation.

#### Scenario: unevaluatedProperties to draft 7
- **WHEN** `{"unevaluatedProperties": false}` is emitted as draft 7 with the default options
- **THEN** the result is `unrepresentable`, naming the node

#### Scenario: A reference in a node with an identifier emitted to draft 7
- **WHEN** `{"$id": "http://y/b", "$ref": "#/$defs/c", "$defs": {"c": {}}}` is emitted as draft 7
- **THEN** the reference is in `allOf`, and `$id` and `definitions` stand beside it

#### Scenario: dependencies read with the compatibility keywords off
- **WHEN** `{"dependencies": {"a": ["b"]}}` is loaded as 2020-12 with `compatibility_keywords` off and emitted as 2020-12
- **THEN** the result is `unrepresentable`, since a reload with the default options would evaluate it

#### Scenario: A contains bound emitted to Draft 7
- **WHEN** `{"contains": {"type": "string"}, "minContains": 2}` is emitted as Draft 7
- **THEN** error mode refuses `minContains`, and drop mode lists it in `x-webcpp-dropped`

#### Scenario: A node already has a drop report
- **WHEN** `{"x-webcpp-dropped": ["previous"], "unevaluatedProperties": false}` is emitted as Draft 7 in drop mode
- **THEN** `x-webcpp-dropped` holds `["previous", "unevaluatedProperties"]`

#### Scenario: Pattern properties dropped from OpenAPI 3.0
- **WHEN** a schema combines nonempty `patternProperties` with a restrictive `additionalProperties` and is emitted to OpenAPI 3.0
- **THEN** error mode refuses the unsupported forms, and drop mode reports and omits both keywords because the additional property constraint would apply to more names on its own

### Requirement: Shared nodes, cycles and order in emitted schemas
A node reached more than once, or by a cycle, SHALL be written once under the target's definitions (its `defs` name, else `__schema<N>` in order of first reach) and referenced by `$ref`. Keys MUST follow the IR's order with `$schema`, `$id`, `$anchor`, `$dynamicAnchor` first, identical byte for byte for the same IR; the emitter is iterative. When the emitted root is not the root of its resource and an embedded resource refers back into that resource, the output SHALL declare the resource's URI, but in OpenAPI 3.0, whose references name a component.

For OpenAPI 3.0, references SHALL use paths in `#/components/schemas/`. A node that needs to be referenced MUST have a component location, including the node selected as the emitted root. Component names preserve legal definition names and use distinct generated names for definitions whose names OpenAPI 3.0 cannot use. A component read at `/components/schemas/<name>` of its document SHALL keep that name when it is legal and neither a definition of the root nor an earlier component has it. A whole OpenAPI document that a schema was read in MUST NOT be a component itself.

#### Scenario: Components of a whole OpenAPI document
- **WHEN** a schema that refers to `urn:api#/components/schemas/Pet`, in a whole document, is emitted to OpenAPI 3.0
- **THEN** `emitted::components` holds `Pet` and what it refers to under their names, and they read again as an equivalent IR

#### Scenario: A reference to the emitted OpenAPI 3.0 root
- **WHEN** a retained schema refers to the node selected as the emitted root
- **THEN** the root body is written once in `emitted::components`, and `emitted::schema` and the reference to the root both point to that component

#### Scenario: A subschema an embedded resource refers back to
- **WHEN** a subschema is emitted alone, and a resource it embeds refers to another schema of the subschema's resource
- **THEN** the output declares that resource's URI as its `$id` and reloads without the registry

#### Scenario: Two emits of one IR
- **WHEN** one document is emitted twice into the same dialect
- **THEN** the two serialized results are identical

### Requirement: The round trip
Every suite schema of every runner SHALL load, emit into its own dialect, reload without the registry it was compiled with to an equivalent IR, and give every test the same verdict, but for the refusals listed as known failures. An entry SHALL be recorded only for the exact kind, code, location and detail of a refusal, in a test, that a reason accounts for. What is emitted as OpenAPI 3.0 SHALL be reloaded with its components in a whole document, which the schema's references point into, as a program places them. Emitting every schema of a dialect's required tests into each other dialect MUST give the same verdicts where `emit` succeeds; an unrepresentable case is counted and reported, not failed.

#### Scenario: A dialect's suite round trip
- **WHEN** the round-trip runner of a dialect runs
- **THEN** every case not listed as a known failure reloads equivalent and every verdict is unchanged

#### Scenario: Between two dialects
- **WHEN** the schemas of draft 7's required tests are emitted into draft 4 and compiled again
- **THEN** each gives every instance the verdict it gave in draft 7, and those that draft 4 has no form for are counted

#### Scenario: A document lost by the emitter
- **WHEN** a schema that refers to a registered document is emitted without that document and compiled again by the round trip
- **THEN** the reload is refused and the run fails, though the first registry holds the document

### Requirement: Two allocators
The schema's allocator, given to `load` and `compile`, SHALL hold the IR, the plan, constants, the emitter's output and the walk's scratch for patterns, and the shared control block; the validation's, given to `validate` and `is_valid`, the frames, marks, dynamic scope, events, strings, messages and a search's state. Nothing MUST allocate outside them except what the next requirement states.

#### Scenario: Counting resources upstream
- **WHEN** a schema without patterns is parsed, compiled and validated with counting resources, a registry that holds its compiled meta-schema and a replaced global `operator new`
- **THEN** the global count is zero

### Requirement: Stated allocation exceptions
The allocations outside the two allocators SHALL be stated on the page: the user's resolver, hook, format and vocabulary functions; Boost.Locale in the optional header; the copies that a thread of `per_thread_copy` keeps, on the program's heap; and Boost.Regex's compiled program (up to 18 global allocations for a pattern of the meta-schemas, measured on the suite; one that is longer or that looks ahead may allocate more within the configured length and nesting limits), which the two patterns of the 2020-12 meta-schema cost each compile that checks its schema without a registry that holds it, or against a custom meta-schema that refers to it, and backtracking stack (at most `BOOST_REGEX_MAX_BLOCKS` blocks of 4 KiB per search, which ends at the step budget or at that cap, whichever comes first). The allocation test MUST measure them and the page MUST state both ceilings, never hide them.

#### Scenario: A pattern's compile
- **WHEN** the allocation test compiles `{"pattern": "^[a-z]+$"}`
- **THEN** it reports Boost.Regex's global allocations as the stated exception, and the emitter's output and the walk's scratch in the schema's resource

#### Scenario: Every dialect's suite
- **WHEN** the allocation test compiles every case of every dialect's suite with formats and content asserted, and validates its instances
- **THEN** no schema without a pattern allocates globally, and one with patterns stays within the stated ceilings

#### Scenario: A long subject
- **WHEN** `^(?:a|ab)*$` is searched in 100 KB of `a` that end in `!`
- **THEN** the instance is rejected, and the search takes at most `BOOST_REGEX_MAX_BLOCKS` global allocations

### Requirement: is_valid allocates nothing on the common path
`is_valid` SHALL allocate nothing when its work and that of the checks it calls fit in inline storage. Its inline storage SHALL hold 32 active frames including the root, 16 distinct active resources for dynamic scope, 16 evaluated marks, eight machine words of evaluated-set scratch, 32 pending pairs in an equality check and a 256-byte arena for a property name including overhead. The frame count includes applicators that do not descend into the instance. The VM and equality scratch MUST use the validation allocator when an inline buffer fills. The stated exceptions for regex and user callbacks still apply.

#### Scenario: Active frames at the inline boundary
- **WHEN** `is_valid` checks a scalar through 31 nested `anyOf` applicators and a counting resource, then repeats with one more applicator
- **THEN** both runs give the same verdict, the first allocates nothing and the second uses the validation allocator

#### Scenario: Small disjoint contains matches
- **WHEN** `is_valid` checks 40 alternating zeroes and ones against `{"contains": {"const": 1}, "unevaluatedItems": {"const": 0}}` with a counting resource
- **THEN** it accepts without allocating, and `validate` reports all 20 matched indices when collecting annotations

### Requirement: Boost.JSON storage through an adapter
Boost.JSON SHALL allocate through `detail::json_resource`, a header-only adapter from `std::pmr::memory_resource` to Boost.JSON's resource, held inside the compiled schema or the outcome and given as a non-owning `storage_ptr`; `boost::container::pmr`'s compiled globals MUST NOT be used. A non-pmr allocator type gets the same adapter.

#### Scenario: A non-polymorphic allocator
- **WHEN** a traits type names a custom allocator of `std::byte`
- **THEN** the library compiles and allocates through it, every block given back at its size and alignment

### Requirement: No recursion on input depth
No function of the library SHALL recurse on the depth of a JSON value, a schema, an IR or an output: the loader, compiler, VM, equality, hashing, copies, renderers, emitter, `equivalent` and `check` are iterative. A value MUST be copied only by `detail::deep_copy`, into a trivially deallocating arena, never by Boost.JSON's copy constructor.

#### Scenario: Equality of deep values
- **WHEN** two arrays nested 1,000,000 levels are compared by `const`
- **THEN** the comparison finishes without a stack overflow on every target

### Requirement: Targets
Every test and example SHALL declare native, wasip2, wasip3 and Emscripten, unless its Jamfile states why not (the threads test native only; the locale header native, wasip2 and wasip3; the fuzz lane Linux clang; the Bowtie lane Docker). On WASI the suite MUST reach a runner through `webcpp.data` (wasmtime's `--dir`); on Emscripten through `-sNODERAWFS=1`.

#### Scenario: The suite on wasip2
- **WHEN** `b2 toolset=clang-wasip2 testing.launcher=wasmtime libs/json_schema/test` runs
- **THEN** the suite runners read the suite and pass with their known-failure lists

### Requirement: Suite runners
One runner per dialect (`suite-draft2020-12`, `suite-draft2019-09`, `suite-draft7`, `suite-draft6`, `suite-draft4`, `suite-openapi3-0`) SHALL walk the pinned suite's required tests, optional groups and `optional/format/`, register the remotes, compile each case with its dialect as default and run `is_valid` and `validate`; `optional/format/` and `format-assertion.json` MUST run with `format_assertion` on, and draft 7's `optional/content.json` with `content_assertion`. A case that fails to load fails its tests, printing the diagnostic.

#### Scenario: OpenAPI 3.0's runner
- **WHEN** `suite-openapi3-0` runs
- **THEN** it runs the draft 4 cases using only Schema Object keywords, and no reference to another document, with `default_dialect = openapi3_0`, and the cases of `test/openapi/`, where a `refused` case gives the exact `where` of the violation its compile reports

### Requirement: Known failures never lie
The verdict and output runners for a dialect SHALL share `test/known_failures/<dialect>.json`. Its entries SHALL identify the `file`, `case` and `test`, give the `reason`, and specify the expected `failure`. A compile refusal matches only when its error code, location and detail match. The runner MUST fail on unlisted, changed, duplicate or stale failures. It SHALL record the list from a native run and MUST record a failure only when it matches an explicit rule for that reason. A wrong verdict has no rule in any dialect.

The output runner SHALL check all reports for every compiled case, including when the verdict differs from the suite's expectation. Disagreement among validation modes or a failure to produce or validate a report MUST fail the runner and MUST NOT be recordable.

#### Scenario: A changed failure
- **WHEN** a listed test fails with a different diagnostic
- **THEN** the runner reports an unexpected failure

#### Scenario: A verdict mismatch with bad output
- **WHEN** a compiled test's verdict differs from the suite's expectation and a report fails the output schema
- **THEN** the output runner reports the bad output as a failure that cannot be recorded

#### Scenario: A fixed bug
- **WHEN** a listed test starts to pass
- **THEN** the runner fails until the entry is removed

### Requirement: Unit and proof tests
The tests SHALL include `ir_test`, a `loader_<dialect>_test` per normalization row, `numbers_test` with its exact oracle, equality, UTF-8, pointer, URL and regex tests, `compile_errors_test` (every `errc` with its `where`), `explain_test`, output and message tests, `emitter_test`, `vocabulary_test`, the annotation and output suites, headers-alone builds and the include boundaries.

#### Scenario: Every refusal is tested
- **WHEN** `compile_errors_test` runs
- **THEN** each `errc` a load or compile can return is produced once with its expected `where`

### Requirement: Hostile input
Tests SHALL prove: an instance nested 100,000 levels gives `depth_limit` without stack overflow on every target; a schema nested 100,000 levels gives `schema_too_deep`; a chain of 100,000 in-place `$ref`s gives `schema_too_deep`, and compiles and validates with `max_schema_depth` raised to it; catastrophic patterns give `pattern_limit`; an in-place reference cycle gives `reference_cycle`; schemas that apply others twice at each step, slow patterns over many strings, `uniqueItems` over hashes made equal, and a user's meta-schema that is any of these end at the budget of work.

#### Scenario: The deep instance on Emscripten
- **WHEN** the hostile test runs on Emscripten
- **THEN** it passes with a `depth_limit` error

### Requirement: Fuzzing
`test/fuzz/loader_fuzz.cpp` (bytes to `parse` to `load`) and `validator_fuzz.cpp` (a schema and an instance from one input) SHALL run under libFuzzer with AddressSanitizer and UndefinedBehaviorSanitizer, corpus seeded from the suite, in an own lane `fuzz` on Linux clang, 1 to 2 minutes in CI. Each crash found MUST become a file under `test/fuzz/regressions/` replayed by an ordinary test on every target.

#### Scenario: A regression replayed
- **WHEN** a crash input is added to `test/fuzz/regressions/`
- **THEN** an ordinary test replays it on native, wasip2, wasip3 and Emscripten

### Requirement: Bowtie harness
`bowtie/bowtie_webcpp.cpp` SHALL speak IHOP v1 over standard input and output (`start`, `dialect`, `run` with its `registry` and either `output`, `stop`) for every draft of `js::validator`, and be a `webcpp.example` with an `.input` transcript and its `.expected` answers on every lane. An explicit target, no lane of the CI, MUST run Bowtie, at the version `bowtie/README.md` pins, against its container, with the pinned suite's cases, and fail unless the tests that fail are the known failures; a pull request to Bowtie needs the owner's go.

#### Scenario: The transcript
- **WHEN** the example runs with its `.input`
- **THEN** its output equals its `.expected`

### Requirement: Benchmark
`b2 libs/json_schema/benchmark//benchmark`, never part of `test`, SHALL run sourcemeta's jsonschema-benchmark against pinned Blaze and ajv, each in a Linux container and json_schema there with the compiler and the options Blaze is built with, and json_schema also natively and under wasmtime, on the owner's machine, writing `benchmark/results.json` (median timings per schema, machine, date, every version). The page's table and inline SVG chart MUST be generated from it, and CI fails when they differ from the committed file.

#### Scenario: A hand-edited result table
- **WHEN** `doc/benchmark.adoc` differs from what `report.py` writes from `results.json`
- **THEN** CI fails, naming the file

### Requirement: Documentation
Every public symbol SHALL have a Doc Comment, the MrDocs reference built strictly. `doc/json_schema.adoc` MUST hold its sections (introduction, dialects, compiling, validating, output and messages, formats and content, numbers, references, user vocabularies, emitting and OpenAPI 3.0, allocation and limits and errors, conformance, performance, testing, guarantees, reference), every listing a compiled example with its `.expected`.

#### Scenario: An example's output drifts
- **WHEN** an example's output no longer equals its `.expected`
- **THEN** `b2 libs/json_schema/example` fails

### Requirement: Conformance on the page
The conformance chapter SHALL give a table per dialect (required, optional and format tests, passed and known failures) computed by `doc/counts.py` from the pinned suite and the known-failure lists (passed is total minus listed, since the lists never lie), and every known failure with its reason; it MUST hold every deviation from the specification with its reason. The table SHALL link each dialect's specification, the schemas that only the emitter refuses SHALL stand apart from the tests that fail, and the chapter MUST list what json_schema does not support, with what happens and what to do instead.

#### Scenario: A new known failure
- **WHEN** an entry is added to a known-failure list
- **THEN** the page's counts and its list of reasons change with it, with no run at doc time

### Requirement: Guarantees stated
The page SHALL state numbered guarantees: a compiled schema is immutable and may be shared between threads; `is_valid` and `validate` agree; `is_valid` allocates nothing on the common path; no function recurses on its input's depth; the library touches no network, disk or clock; a runaway pattern is an error, never a hang or an abort; every validation, and every check of a schema, ends within its budget of work. Each MUST be proven by a named test.

#### Scenario: A guarantee without its test
- **WHEN** a guarantee is listed on the page
- **THEN** the testing chapter names the test that proves it

### Requirement: Changelog
Every change a user can see SHALL add its line in `doc/changelog.adoc` under "Unreleased", in the same commit, in Boost's release-notes form. Until first published, the entry MUST be the one line under "New Libraries": "json_schema: a header-only JSON Schema validator for C++20, every dialect from draft 4 to 2020-12 and OpenAPI 3.0, proven by the official test suite, from R."

#### Scenario: The superproject's release check
- **WHEN** `b2 check-release` runs with json_schema changed
- **THEN** it finds json_schema's line in its changelog

### Requirement: Sub-tracks end with a slice of the suite
The work SHALL proceed in sub-tracks E1 (2020-12 core, about 770 of 772 core tests and the optional `bignum`, `float-overflow`, `ecmascript-regex`, `non-bmp-regex`), E2 (2020-12 required 1301 of 1301 and the annotation suite), E3 (the output suite), E4 (the 2020-12 round trip) and E5 (every other dialect, optional and format groups), each MUST end green on every target from scratch.

#### Scenario: E1's end
- **WHEN** E1 is declared complete
- **THEN** its slice passes on native, wasip2, wasip3 and Emscripten from `b2 -a`, the lint is clean, and the contract is tagged `contract-1`

### Requirement: The snapshot follows the superproject's current rules
Before any further task, the library SHALL be brought up to the superproject's rules of 2026-10-12: `config.hpp` on `<webcpp/config.hpp>` and `WEBCPP_HAS_EXCEPTIONS`, `build.jam` with `/webcpp/config//config`, the configuration test built three times, `doc/changelog.adoc`, and the maintainer and commit identity of the superproject's `CODING-GUIDELINES.md`, chapter 2.

#### Scenario: Resuming from the snapshot
- **WHEN** the repository is recreated from the snapshot and group 0 of the tasks is done
- **THEN** every test of the snapshot passes on every target and the lint is clean, with the regex task redone
