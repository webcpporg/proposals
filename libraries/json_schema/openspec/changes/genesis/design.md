## Context

webcpp::json_schema is a header-only C++20 JSON Schema validator of webcpp's own (not a port).
Its design was approved by the owner section by section on 2026-10-08 and 2026-10-09
(`reference/design-source.md`, decisions D1 to D12 and sections S1 to S12), turned into a
specification approved on 2026-10-09 (`reference/spec.md`), and into a plan of 58 tasks in
five sub-tracks E1 to E5 (`reference/plan.md`). Tasks E1.1 to E1.9 were implemented, E1.10 was
written and left uncommitted, and on 2026-10-12 the owner shelved the library together with
SRELL and webcpp::regex. This document is the approved design in OpenSpec's form, with the one
decision that changed since: regular expressions run on a pluggable backend, Boost.Regex by
default, over webcpp::lexical's ECMA-262 parse walk (D5).

Constraints every decision below works within, from the superproject's rulebook (its
`AGENTS.md`):

- header-only C++20, namespace `webcpp::json_schema`, headers under `<webcpp/json_schema/...>`,
  internals in `detail`, macros `WEBCPP_JSON_SCHEMA_*`;
- targets native (clang, gcc, MSVC through CI), wasip2, wasip3 and Emscripten, every test on
  each unless its Jamfile says why not;
- errors as values; exceptions optional through `WEBCPP_JSON_SCHEMA_NO_EXCEPTIONS`, raised only
  through `boost::throw_exception`; the library compiles and works without them;
- no global or static mutable state, no clock, file, network, thread, environment or entropy
  in a library header;
- allocation through allocators the program gives (pmr by default), as little as the job
  allows;
- Boost and std before custom code; third-party code only as a pinned submodule by the owner's
  decision;
- BSL-1.0, "Copyright (c) 2026 WebCpp.org" on every source file; English; no em dash.

## Goals / Non-Goals

**Goals:**

- The complete JSON Schema specification for drafts 4, 6, 7, 2019-09 and 2020-12, and OpenAPI
  3.0's Schema Object, for load and emit; v1 as one more policy type when it is published.
- Every vocabulary of 2019-09 and 2020-12, the fixed keyword sets of drafts 4 to 7,
  `$vocabulary`, cross-draft references, annotations and `unevaluated*`.
- The four output formats of 2020-12 section 12, a message hook, default English messages and
  an optional Boost.Locale header with a generated `.pot` catalogue.
- Formats as annotations by default and assertions on request, through webcpp::lexical;
  content assertion on request; exact numbers; an emitter; user vocabularies.
- Proof by the official JSON-Schema-Test-Suite on every target, with known-failure lists that
  never lie; Bowtie's harness; a benchmark against Blaze and ajv.
- A compiled schema immutable and shareable between threads; `is_valid` and `validate` that
  never disagree; no recursion on input depth anywhere.

**Non-Goals:**

- Draft 3.
- Build-time compilation (code generation, `constexpr` schemas): the IR and the plan are what
  such a step would consume later.
- Any network, disk or clock access: an unknown URI goes to the user's resolver.
- Applying `default` values or changing an instance in any way.
- v1's `list` and `hierarchical` output, until v1 is published.
- Joining Bowtie's public report, which needs the owner's go.

## Decisions

### D1. A library of webcpp's own, aiming at the whole specification

json_schema is written for webcpp, not ported, and aims at the complete specification, proven by
the official suite; webcpp::zod starts only after it and reuses its IR, loader, emitter, formats
and validator.

- **Why:** no existing C++ validator meets webcpp's rules together: complete dialect coverage,
  WebAssembly targets, no exceptions, caller-given allocators and a permissive licence.
- **Alternatives:** port Blaze (AGPL, so not even its code may be copied, D7); adopt one of the
  other C++ validators the research compared (incomplete dialects, exceptions or global state,
  no allocator control); write zod first (it needs exactly this engine underneath).

### D2. Every dialect is a policy type; the developer picks the set

`basic_validator<Traits, Dialects...>` takes the dialects a program carries as empty tag types
(`draft2020_12`, `draft2019_09`, `draft7`, `draft6`, `draft4`, `openapi3_0`); each tag's
keyword tables and normalization live in `detail::dialect_machinery<D>`. `js::validator` carries
all six, `js::validator_for<D...>` a chosen set. A future dialect is one more tag, one more
machinery and its line of `detail::has_machinery`.

- **Why:** a program that needs one dialect does not carry the others' tables; adding v1 later
  touches no existing dialect. The concept reads `has_machinery`, stated beside the tags, so its
  answer cannot depend on include order ([temp.expl.spec]/7).
- **Alternatives:** a runtime enum only (every program carries every dialect); one dialect only
  (fails D1).

### D3. Each resource's `$schema` picks its dialect

A resource's `$schema` selects its dialect; a dialect outside the validator's set refuses the
load, naming it (`errc::unknown_dialect`). A resource without `$schema` takes the enclosing
resource's, else `compile_options::default_dialect`, else the first dialect of the list. Each
official URI is accepted with and without its empty fragment; any other spelling is refused by
name. OpenAPI 3.0 is chosen only by `default_dialect` or by standing first, since its Schema
Object carries no `$schema`.

- **Why:** cross-draft references are part of the suite; a silent fallback would validate with
  the wrong rules.
- **Alternatives:** one dialect per document (fails `optional/cross-draft`); guessing the dialect
  from keywords (ambiguous).

### D4. Output: the specification's formats, a message hook, no global state

Errors and annotations render as the four output formats of 2020-12 section 12 (`flag`, `basic`,
`detailed`, `verbose`) as `boost::json` values. Messages are built lazily, never by `is_valid`,
from one table of English templates with named parameters; a hook in the validate options (a
`function_ref` writing into a `basic_string` of the traits' allocator) replaces them. An
optional header, `output/locale.hpp`, provides a ready hook over Boost.Locale (`translate` with
the kind as context, `format`, domain `webcpp_json_schema`), refused by name under
`WEBCPP_JSON_SCHEMA_NO_EXCEPTIONS`; the `.pot` catalogue is printed by a C++ program from the
same table and checked by the build, never written by hand.

- **Why:** the official formats are what other implementations and Bowtie compare; a hook keeps
  localisation out of the core and out of global state; Boost.Locale is compiled and throws, so
  only one optional header needs it and json_schema stays header-only.
- **Alternatives:** formatted strings only (not comparable); a global message registry (global
  state); gettext directly (not portable to WASI).

### D5. Regular expressions: a pluggable backend, Boost.Regex 1.92 by default

This decision supersedes design decisions 5 and 11 and section 3's regex engine (SRELL, later
webcpp::regex), and its first rewrite over webcpp::lexical's Boost.Regex translator. It records
the owner's decisions of 2026-11-29 to 2026-12-06. `pattern` and `patternProperties` are
compiled once, at schema compile, by the traits' regex policy, a backend any regex library can
implement; the default, `boost_regex` in `regex/boost_regex.hpp`, runs Boost.Regex 1.92,
header-only and unmodified.

- **What lexical gives every backend** (its change `strategies`, D3 and D4; option B): one
  ECMA-262 parser, `lexical::ecma262::walk`, which reports each construct of a valid pattern to
  a visitor; a feature report (48 numbered features, where engines were seen to differ); and
  ECMA-262's character classes over its Unicode tables, without locale. lexical depends on no
  regex library; json_schema never copies its reader and never includes its `detail`.
- **Verdicts, in order:** lexical's walk runs first for every pattern, whatever the backend, so
  an invalid pattern is `errc::invalid_regex` (14) on every backend, before any backend sees it.
  A valid pattern the backend cannot run as ECMA-262 does, or past the regex limits, is
  `errc::unsupported_regex` (21). A runnable pattern the backend is not proven safe for is
  "dangerous" and `errc::dangerous_regex` (22), unless the user accepted its reason.
- **Dangerous, with three reasons**, each accepted separately in `compile_options`
  (`accept_dangerous_regex`) and each listed by `explain` and the report:
  - `unverified`, per pattern: the pattern uses a feature the backend's committed table marks
    wrong or not measured;
  - `unbounded`, per backend: it does not prove all three limits below;
  - `unsynchronised`, per backend: its thread strategy is not proven.

  What the options accept is accepted for the patterns of the bundled meta-schemas too, or a
  backend with either of the last two could compile no schema while `validate_schema` is on (found
  in review, 2026-12-28).
- **What a backend states and proves:**
  - three limits, each in its engine's own unit, each enforced inside the engine and ending as
    `match_result::limit` without exceptions: time (steps), heap (a ceiling) and native stack
    (a depth);
  - its thread strategy, one of shared, per-call scratch, per-thread copy, pool or serialised
    (json_schema provides the copy, pool and mutex wrappers; a copy is made by compiling the
    text again), proven by the threads test under ThreadSanitizer and AddressSanitizer;
  - its engine's global state;
  - its feature table: each of lexical's features verified, wrong, not measured or refused,
    produced by the conformance test and committed; a backend that takes its properties from
    its own Unicode tables keys its property features to that Unicode version.
- **The limits of a pattern:** `compile_options::regex_limits` (`max_length`, `max_nesting`)
  are passed to lexical's walk; a nesting above lexical's ceiling of 64 is clamped, and the user
  is told: the message of a pattern that reaches the ceiling says it was clamped, and `explain`
  notes once that the requested nesting was clamped to 64. That walk alone judges them: a policy's
  `compile` is not told the options' limits, so it never applies the default ones: a wrapper,
  which compiles the text again, would refuse what the options allow.
- **The step budget:** always passed; `compile_options::regex_step_budget` in steps per search,
  0 meaning 10,000,000 plus 64 per byte of the text; there is no unlimited budget. A spent
  budget is `match_result::limit`, an error of kind `pattern_limit`, never an abort or a hang.
- **The Boost backend** (json_schema's for good, not lexical's):
  - its emitter is a visitor of lexical's walk, writing Boost's Perl syntax over code points
    with ECMA-262's semantics (the feasibility prototype's `translate()` split: the reading is
    lexical's, the writing json_schema's); it refuses, as `unsupported_regex`, what Boost runs
    differently: an unbounded lookbehind that is not leading, lookbehind alternatives of
    different widths inside a group, a backreference into a quantified group or inside a
    lookbehind, and, as the prototype did, duplicate group names;
  - one walk per pattern feeds both the emitter and lexical's `feature_report`, through
    json_schema's own adaptor of two visitors;
  - `ecma262_traits`, Boost's `char32_t` traits class, built on lexical's class queries, never
    reads the locale (`imbue` and `getloc` do nothing);
  - compile with `perl`, `no_mod_m`, `no_mod_s` (and `icase` as the modifiers ask); search over
    the UTF-8 text through a decoding iterator that spends the step budget;
  - its limits: steps; a heap ceiling of `BOOST_REGEX_MAX_BLOCKS` times 4 KiB per search, a
    search ending at the budget or at the cap, whichever comes first (measured together on every
    target, wasm32 included; see below), and per compile a ceiling bounded by lexical's length and
    nesting; the stack of Boost's non-recursive matcher; with exceptions, `error_stack` caught
    and answered `limit`, and `bad_alloc` let through (PD23);
  - the cap may come before the budget (owner, 2026-12-15): a repeat of alternatives that may
    backtrack, `^(?:a|ab)*$`, keeps about 100 bytes a code point and spends few steps, fewer
    than the budget grows by, so a long text reaches any finite cap first. With exceptions that
    is a `limit`; without them it ends the program, so the backend states no heap ceiling there
    and its patterns are dangerous, reason `unbounded`. Rejected: a larger cap, which only moves
    the length of the text and takes more memory for it; a budget that counts Boost's saved
    states, which needs a modified Boost.Regex;
  - its thread strategy is shared, on three conditions: the traits never read the locale (a
    test changes the global locale while searching), the block cache is synchronised or off,
    and the threads test passes under both sanitizers;
  - Boost.Regex's configuration (`BOOST_REGEX_MAX_BLOCKS`, the cache) is the superproject's,
    one target every user names, `/webcpp//boost_regex` (the organization's change
    `boost-regex-target`), never json_schema's own macros.
- **Allocation, stated as an exception, with a ceiling:** Boost.Regex allocates its compiled
  program (up to 18 global allocations for a pattern of the meta-schemas,
  measured on the suite, more for one that is longer or looks ahead) and its backtracking stack (4 KiB blocks)
  through the global `operator new`, up to the ceilings above; no `operator new` replacement
  (only a program may replace it). The emitter's output and `match_results` go through the given
  allocators. Without patterns the VM scratch uses only the validation allocator and stays
  allocation-free when it fits inline. The page and the allocation test state the regex ceilings.
- **The conformance test**, reusable by any backend's author: it runs every regex-dependent
  test of the JSON-Schema-Test-Suite (all of them, never sampled), the corpus tagged by lexical's
  features (the suite, a V8 fuzz with V8's answers committed, the spike's section 2.6 cases),
  and reports, per draft, required and required plus optional, per target, the fail % as
  (failed + errors) / (total - skipped), wrong answers and refusals apart. A backend fails it
  over 10% of refusals; any wrong answer marks the feature wrong, so dangerous. The default
  backend is gated in json_schema's CI at 100% but a committed list of `unsupported_regex`
  refusals, and its report and feature table are committed and on the page. Nothing of it runs
  in the user's program, which only reads the committed table.
- **Why:** Boost.Regex through the prototype passed 881 of 881 regex-dependent tests of the
  suite on all five lanes, gave zero wrong answers against V8 on 87,028 fuzz queries (every
  difference an `unsupported` refusal or a V8 deviation), and matches V8 on all 20,130 fuzzed
  patterns for `format: regex`. A pluggable backend lets a program choose another engine with
  its correctness and safety measured, not assumed.
- **Alternatives:** SRELL (abandoned by the owner; its 2026.06 counted-repeat regression gives
  wrong answers on a common path such as `(?:ab){1,2}` on `"ab"`); webcpp::regex (abandoned);
  raw Boost.Regex (18.7% of the regex tests fail, and a runaway search aborts without
  exceptions); `std::regex` (bytes, not code points, no `u` mode, libstdc++'s overflows the stack:
  GCC bug 86164); a fork of Boost.Regex (11,413 header lines carried, for allocation and
  lookbehind); an engine of webcpp's own (the research rule: vendor an existing library before
  writing one); the translator in lexical (rejected 2026-12-06: lexical stays free of every regex
  library); a temporary copy of the prototype's translator in json_schema until lexical's walk
  exists (rejected 2026-12-06: a second parser; the Boost backend waits for lexical).
- **Trade-offs:** searches are 2x to 400x slower than SRELL's on large instances (compiles are
  faster); the allocation exception above; a pattern is walked twice by lexical (its validation,
  then its events), once per pattern at compile.

### D6. URLs: Boost.URL, extended, never reimplemented

Base URIs, `$id` and `$ref` resolve and normalize (RFC 3986 sections 5.2 and 6.2.2) through the
URL policy, `boost_url<Capacity = 4096>` by default, writing into a fixed buffer, a URI longer
than the capacity being `errc::invalid_uri`. The URL formats (`uri`, `uri-reference`, `iri`,
`iri-reference`, `uri-template`) belong to webcpp::lexical, which extends Boost.URL with its
public grammar library. The default URL policy links `/webcpp//boost_url`, Boost.URL's compiled
part built by webcpp from Boost's sources for every target (replacing the specification's
`/boost//url`, owner's decision of 2026-10-09); json_schema itself stays header-only and the
policy stays a template parameter.

- **Why:** Boost.URL passes every `uri` test and exposes the grammar to extend; no other usable
  library exists for IRI or RFC 6570.
- **Alternatives:** a URI parser of webcpp's own (reimplementation); ada-url (not header-only,
  global state).

**The policy joins the base and the reference itself** (task 2.1, 2026-12-15). Boost.URL parses
both. The policy follows RFC 3986 sections 5.2.2 to 5.2.4 when joining them. In a test of
2.8 million pairs of a base and a reference, Boost 1.92's `boost::urls::resolve` had three
problems.

- merges the path of a reference that has the base's scheme (`urn:x` against `urn:a/b/c` gives
  `urn:a/b/x`), which the RFC allows only to parsers that are not strict, and which would give
  two schemas one URI or a `$ref` the wrong one;
- keeps a `..` that leads a path (`http://h/../g`), so one resource has two texts. Boost.URL does
  so on purpose, after RFC 3986's erratum 4547, which is held for a later revision; the policy
  follows the RFC's text, as browsers do;
- fails an assertion for a base such as `x:%7e` and a reference with an authority, so a schema's
  text alone would end a program built with assertions. Boost.URL's `develop` has mended this
  since 2026-10-16 (its issue 1008).

A string is held to RFC 3986 by `detail/uri/rfc3986.hpp` first, since Boost.URL also reads `[` in
a query, a second `#` and a zone identifier. **Alternative:** mending what `resolve` gives; the
assertion fails inside it, and a merged path cannot be told from a right one.

The policy normalizes the joined URI in the output buffer. Boost.URL's `normalize()` also decodes
escapes for reserved characters that the component allows, which can give distinct schemas the
same URI. The policy decodes only unreserved octets, including encoded dots before dot-segment
removal. The loader retains the supplied retrieval path for merging and uses its normalized URI
for lookup, so a trailing `/..` in a retrieval URI cannot change which directory a relative
reference is merged into.

### D7. Blaze's ideas only

Blaze is AGPL: its design (a compiled instruction list, static `unevaluated*` analysis, fused
checks) informs this one; no code is copied or linked. It is only run, as a benchmark opponent.

### D8. Benchmark and compliance references

The benchmark is sourcemeta's jsonschema-benchmark (37 schemas) against pinned Blaze and ajv, run
on demand on the owner's machine (never in CI). The three run in Linux containers, json_schema built
there by Blaze's compiler with Blaze's options, and json_schema also natively and under wasmtime
(owner, 2026-12-24). `b2` writes `benchmark/results.json`, and the page's tables and chart are
generated from it, never typed. The benchmark has no licence, so it is downloaded when it is run and
nothing of it is copied; only webcpp's results are published (owner, 2026-12-24).
Bowtie is the compliance reference: a harness speaking IHOP over standard input and output.

### D9. One engine, compiled at runtime

Loading compiles a schema once into a flat instruction list (a mini bytecode with operands as
indices into constant tables, each instruction keeping its keyword location), run by a small
interpreter on an explicit stack. There is no separate tree-walking interpreter: the official
suite is the oracle from the first slice. Two modes share the engine through a template sink:
`flag_sink` (records nothing, short-circuits) for `is_valid`, `collecting_sink` for
`validate`.

- **Why:** one engine cannot drift from another; a flat plan of indices is relocatable,
  copyable and later serializable; no input depth reaches the C++ stack.
- **Alternatives:** a tree-walking interpreter (recursion on depth, slower, a second engine to
  keep in agreement); ajv's code generation (needs a runtime compiler, which C++ and WebAssembly
  do not have); build-time compilation (out of scope; the plan is what it would consume).

**A limit reached rejects the instance** (owner, 2026-12-14). Past the instance depth or a
pattern's step budget the machine does not know the answer. Counting the branch as failed let an
invalid instance pass where a failure helps: `not`, `oneOf`, `if`, `maxContains`.

- **The rule:** `is_valid` ends at the first limit it reaches, the instance invalid. `validate`,
  which evaluates every branch, takes `is_valid`'s verdict when it met a limit, and its outcome
  holds the limit's error.
- **What it costs:** a valid instance may be rejected, and which ones may depend on the order of
  evaluation. An accepted one is always valid. The caller who needs the others and knows the risk
  raises the limit.
- **Alternative:** a third verdict, undecided, through every applicator. It rejects less, and
  needs a rule for each keyword, present and future; not worth it for instances at a limit.

**The work of a validation has a limit too** (owner, 2026-12-25). A schema of 3 KB can ask for
2^60 checks of one number, and neither the depth nor a pattern's budget sees it. So the machine
counts its steps, one counter for a whole run, and ends at `work_budget` (PD24).

### D10. `format` follows each dialect, with an option to assert

`format` is an annotation in drafts 4 to 2020-12 by default (and an assertion in v1); an option
`format_assertion` forces assertion in any dialect, with the format set passed in the options;
2020-12's `format-assertion` vocabulary, and 2019-09's `format` one listed `true`, assert in
their resources. The suite runs both ways: required tests with the default, `optional/format/`
with assertion on.

### D11. Architecture: one pipeline, one traits type

`boost::json -> load -> IR -> compile -> plan -> validate -> events -> output`, and
`IR -> emit(dialect)`. Components: `ir` (public), `dialects` (public tags, machinery in
`detail`), `loader`, `registry`, `compiler` and `vm` (detail), `validator`, `output`, `formats`
(the extensible set), `emitter`, `numbers`. Policies are grouped in one `traits` type
(`number_type`, `allocator_type`, `regex_policy`, `url_policy`); `load`, `compile`, `validate`,
`emit` and `to_json` return `result<T>`, `boost::system::result<T, diagnostic>`, whose
`diagnostic` holds a code and two 256-byte `static_string`s, `where` and `what`, so a refusal
under an exhausted allocator still names its place.

- **Alternatives:** separate template parameters per policy (unwieldy signatures);
  `std::error_code` alone (no place named); exceptions on the main path (fails webcpp's rule).

### D12. The public API

`js::validator`, `js::validator_for<D...>`, `js::basic_validator<Traits, D...>`, stateless and
`final`; `compile(doc, compile_options, allocator)` with designated-initializer options
(`registry`, `resolver`, `base_uri`, `default_dialect`, `format_assertion`, `formats`,
`content_assertion`, `regex_step_budget`, `regex_limits`, `accept_dangerous_regex`, `unknown`,
`compatibility_keywords`,
`validate_schema`, `vocabularies`, `max_schema_depth`); `compile` also takes a
`basic_parsed_json` (exact numbers) and a built IR (zod's path, `check()` first). The compiled
`basic_schema` is a shared handle on an immutable, self-contained schema, safe to share between
threads. `is_valid(instance, options, allocator)` returns `bool`; `validate` returns an
`outcome` with `valid()`, `errors()`, `annotations()`, `message(error)` and `to_json(format,
storage)`. `schema->ir()` and `js::emit(ir, dialect, options)` expose the IR. A throwing
`compile_or_throw` exists only with exceptions.

### D13. Numbers are exact

`Number` is `traits::number_type`, `boost::decimal::decimal64_t` by default, `decimal128_t` for
bignums, any type modelling the `number` concept through `number_traits`; no floating point.
Schema integers stay `int64_t` or `uint64_t`; other schema numbers are read from the lexeme by
`js::parse` (a `boost::json::basic_parser` handler recording the exact value of every number
whose double does not reproduce its text). An instance integer is compared exactly; an instance
double is read once as the exact decimal its shortest round-trip text denotes and compared
exactly, never rounded to `Number` (amendment A1). `multipleOf` is exact on coefficients and
exponents by modular arithmetic in 128 bits, never `fmod`.

A double cannot say which number the text had, so an instance may also be given as `js::parse`
returned it, and is then judged by the numbers of its text (amendment A1, agreed by the owner on
2026-12-25; PD25).

- **Why:** required suite tests fail otherwise: rounding to `decimal64_t` accepts 2^64 under
  `maximum: 18446744073709551615`; a double's binary value makes `1.1` exceed
  `exclusiveMinimum: 1.1` and `0.0075` no multiple of `0.0001`; Boost.Decimal's `fmod` fails a
  required test.
- **Alternatives:** `double` everywhere (fails the suite); "converted once to `Number`" (the
  specification's first wording, amended).

### D14. Vocabularies as building blocks; the loader normalizes every draft

Vocabularies (core, applicator, unevaluated, validation, meta-data, format-annotation,
format-assertion, content; drafts 4 to 7 as fixed keyword sets) are building blocks in `detail`.
The loader normalizes every draft into one dialect-neutral IR: draft 4's boolean
`exclusiveMaximum`, `dependencies`, array `items` with `additionalItems`, `$ref` siblings
ignored up to draft 7, `$recursiveRef` as a dynamic reference, `definitions` as `defs`. Each
resource carries its own dialect. `$vocabulary`: an unknown required vocabulary fails the load,
an unknown optional one is ignored, a known one left out turns its keywords `unknown`,
`format-assertion` turns assertion on. Unknown keywords annotate in 2019-09 and 2020-12, are
inert in drafts 4 to 7, and are refused in OpenAPI 3.0 and v1 (except `x-`), with an option
`unknown_keywords` (dialect default, annotate, ignore, reject). A public extension point lets a
user register a vocabulary (its URI, keywords with a `check`, a `validate`, the types it
applies to, whether it annotates, an optional `write` for the emitter, and an activation
`always` or `when_declared`), compiled to `call_user`; zod's refinements use it. PD21 has the rest of the rules.

- **Why:** the compiler, the emitter and zod read one IR; no consumer reads the source dialect
  for semantics, so every difference is an explicit field ([ir-3]).
- **Alternatives:** one IR per dialect (every consumer multiplied); a separate validator per
  draft (cross-draft references impossible).

### D15. References and the registry

Every resource has a base URI (the root's from `compile_options::base_uri`, else
`urn:webcpp:root`; each `$id` opens a resource). Nodes are reachable by JSON Pointer, plain
anchors (and drafts 6/7's `"$id": "#name"`) and dynamic anchors. `$ref` is resolved at compile
into a direct jump; `$dynamicRef` is a runtime lookup in the dynamic scope only where it is
bookended, else a plain jump. A reachable cycle of in-place references that consumes no instance
is refused at compile (`errc::reference_cycle`). The first check shares candidate lists by
anchor name. If it finds a possible cycle or long chain, the compiler discovers reachable pairs
of a node and its outermost bindings from the root. A child instance carries those bindings but
starts a new in-place chain. Discovery has a separate budget because one node can appear with
many combinations of bindings. The compiler treats conditional calls as possible without
solving their instance predicates. Lookup order: the document's resources, the
user's `registry`, the bundled official meta-schemas (parsed only when referenced), the user's
synchronous `resolver`; the library never touches network or disk; what was used is copied into
the IR. `compile` validates each resource against its meta-schema by default
(`validate_schema`), and a given registry caches the compiled meta-schemas. The verdict and
diagnostic use the same exact parsed numbers, including numeric operands from resources the
meta-schema references. A numeric assertion that needs an unrepresentable value stops the
check with `invalid_number`. This leaves vocabulary selection and the cache lifetime unchanged.
The suite's `remotes/` are registered under `http://localhost:1234/`.

### D16. The compiled plan and the VM

Blocks (one per compiled node, numbered breadth-first), instructions (`op`, `flags`, `small`,
`a`, `b`, `location`), and tables (operands, locations, compiled patterns, constants), in the
schema's allocator, indices only. The VM runs on an explicit stack of frames in the validation's
allocator with an inline buffer first; an applicator pushes a child frame. `unevaluated*`:
static analysis finds the contributors; only their loops mark what they evaluate, and a failing
branch takes its marks back; a schema without `unevaluated*` pays nothing. The plan has two
lists of its blocks over one pool of instructions (PD10), one for `validate` and one for
`is_valid`. In both a large `enum` is a hash table. The other optimizations (fused type checks,
`required` with `properties`, cheap checks first, folded boolean subschemas, inlined small
`$ref` targets, the property loops of a schema and its base made one, an `unevaluated*` that reads
one loop as that loop's own rest) rewrite the blocks of `is_valid`'s list alone, so they never
change a recorded error. `schema->explain()`
prints that list with each instruction's schema location.

### D17. Output types and the frozen contract

`js::error` holds `kind` (`error_kind`, one per assertion of every draft, values 1 to 43 fixed),
`keyword`, `instance_location`, `keyword_location` (with `$ref` segments),
`absolute_keyword_location`, `expected` (the keyword's value) and `received` (a reference into
the instance, which must outlive the outcome), and per-kind `details`. At the end of E1 the IR
headers, the sink and its events, the output record, `output/error.hpp`, `output/outcome.hpp`
and `output/message_hook.hpp` freeze (tag `contract-1`): a later change is proposed and applied
to every open branch at once; appending a `keyword_kind`, `errc` or `error_kind` value is not a
change; reusing or reordering one is forbidden.

The verbose evaluation-order repair adds one count per recorded annotation under
`collect::everything`. It stores how many errors preceded that annotation, so a
renderer can order events that share a unit position. Replay clears the counts
with the rest of the record. The existing position accessors keep their meaning.
Integrate the added count and its renderer together across open branches.

The output hierarchy repair adds passing keyword results to the verbose record.
The renderer groups subschema results by the applicator in their evaluation path.
A group appears at its first recorded result and preserves the order of its own
results, including when fused loops interleave different applicators. Detailed
output collapses a group with a single failing child. Keep the record and
renderer changes together when integrating the open branches.

- **Why:** E2, E3 and E4 then run in parallel against a stable interface.

### D18. Formats through webcpp::lexical and webcpp::idna

Format validators live outside json_schema: webcpp::idna (IDNA2008 and UTS 46) and
webcpp::lexical (`is_date_time`, `is_email`, `is_hostname`, `is_idn_hostname`, `is_ipv4`,
`is_ipv6`, `is_uri`, `is_iri`, `is_uri_template`, `is_json_pointer`, `is_regex`, and the rest,
`string_view` in, `bool` out). json_schema's format set is local and extensible
(`compile_options::formats`, a span of `format_entry`); `default_formats()` names lexical's
functions, calling the allocating ones through their resource overload (amendment A2,
`format_entry::check_in`). An unknown format is an annotation; PD20 has the rest of the
rules. Content (`contentEncoding`, `contentMediaType`, `contentSchema`) annotates from
2019-09 on; `content_assertion` decodes `base64`, parses `application/json`, in any case and with
any parameters, and applies `contentSchema`. PD22 has the rest of the rules.

- **Cost:** a program that uses the default set carries lexical's and idna's code, about
  350 KB natively and 490 KB on wasm32-wasip2, optimized. One whose every load and compile
  names another set leaves it out.

### D19. The emitter

`js::emit(ir, dialect, options)` writes each dialect's forms (`$defs` or `definitions`,
`prefixItems` or array `items` with `additionalItems`, draft 4's boolean `exclusiveMaximum`,
`$dynamicRef` or `$recursiveRef`, `dependencies` or the split pair, OpenAPI 3.0's `nullable`),
extracts nodes reached more than once into definitions (named by their `defs` name, else
`__schema<N>`), turns cycles into `$ref`, keeps a deterministic key order, writes a `$ref` with
evaluated siblings as `allOf` in drafts 4 to 7 (PD4), and treats what the target cannot express
as `errc::unrepresentable` (default) or drops it into `"x-webcpp-dropped"`. OpenAPI 3.0's
shared nodes come back in `emitted::components`. The output lives in the storage the options name,
else in an arena `emitted` owns, so that a deep output, or a refused one, dies without recursion
(D20). Proven by a round trip of every dialect's whole suite:
load, emit, reload, equivalent IR (`ir::equivalent`) and identical verdicts; and, between the
dialects, by the verdicts of the required tests, which stay the same.

### D20. Deep input, allocation and exceptions

- **No recursion on input depth** anywhere: loader, compiler, VM, equality, hashing, copies,
  renderers, emitter, `equivalent`, `check`. Values are copied only by an iterative
  `detail::deep_copy` into a trivially deallocating arena; `js::parse` bounds Boost.JSON's
  recursive parser with `max_depth`, clamped to a depth measured safe on every target.
- **Two allocators:** the schema's (IR, plan, constants, the emitter's output and the walk's
  scratch for patterns, the shared control block) and the validation's (frames, marks, dynamic scope, collected
  events, strings, messages, a search's `match_results`). pmr by default; Boost.JSON allocates
  through a header-only adapter, never through `boost::container::pmr`'s compiled globals.
  Exceptions, stated on the page: the user's resolver, hook, format and vocabulary functions,
  Boost.Locale, and Boost.Regex's compiled programs and backtracking stack (D5).
- **Exceptions:** `config.hpp` includes `<webcpp/config.hpp>` first and defines
  `WEBCPP_JSON_SCHEMA_NO_EXCEPTIONS` when `WEBCPP_HAS_EXCEPTIONS` is not defined, or when the
  developer defines it; `compile_or_throw` and the locale header sit behind it.

### D21. Tests, the suite and known failures

The suite is the superproject's submodule `third_party/libs/JSON-Schema-Test-Suite` at `5b0ee16`,
read at run time (never copied: MIT test data). One runner per dialect on every target
compiles each case with the dialect as default, registers the remotes, runs `is_valid` and
`validate` on every test and requires them to agree. Known failures are
`test/known_failures/<dialect>.json`, shared by the verdict and output runners. Each entry
pins the expected failure, and recording from a native run requires a matching rule for the
reason. A changed diagnostic, a stale entry, disagreement between validation modes or a bad
report fails the run. The output runner checks reports even when the verdict differs from the
suite's expectation. Also: unit tests per module, the annotation and output suites, the emitter round trip, an
allocation-counting test, both exception modes, a 100,000-level hostile instance, libFuzzer
targets (Linux clang lane), the Bowtie harness, the verdicts compared with two other
implementations (PD18), and the benchmark.

### D22. Sub-tracks and their order

E1 (skeleton, numbers, regex, IR, the 2020-12 loader without references, the compiler and VM for
the core keywords, `is_valid`, `validate`, messages, the four renderers, the suite runner,
limits, the first page; ends with the freeze), then E2 (references, meta-schemas, annotations,
`unevaluated*`), E3 (the `.pot`, the locale header, the output proofs) and E4 (the emitter and
`ir::equivalent`) in parallel, then E5 (every other dialect, formats, user vocabularies, content,
fuzzing, Bowtie, optimizations, the benchmark, conformance and the rest of the page). Each ends
with a slice of the suite passing on every target.

### D23. Choices the plan made for the owner (binding unless the owner reverses one)

- **PD1:** the English messages and the four renderers are E1's (the outcome freezes there); E3
  does the catalogue, the locale header and the proofs.
- **PD2:** an unknown keyword's IR kind carries its meaning: `unknown` (annotates) in 2019-09 and
  2020-12, `ignored` (inert) in drafts 4 to 7, refused in OpenAPI 3.0.
  `reject` leaves an `x-` name as the dialect has it.
- **PD3:** `ir::equivalent` is modulo the emitter's rewrites, the empty `items` that it supplies
  for an array of OpenAPI 3.0 among them (E5.11).
- **PD4:** a `$ref` with evaluated siblings is emitted as `allOf` in drafts 4 to 7 and OpenAPI. In
  drafts 4 to 7 so is one beside an id or an anchor, or definitions that hold one (2026-12-22):
  those dialects read none of them there.
- **PD5:** `error_kind::schema` (41) is reserved; no keyword raises it.
- **PD7:** draft 4's `integer`: an integral double at most -2^63 or at least 2^64, what an integer
  literal past 64 bits is read as, counts as an integer (`1e60`, the one stated deviation).
  - Of a number that `js::parse` kept, the text decides: it keeps whether a fraction or an exponent
    was written, so `18446744073709551616.5` is none (found in review, 2026-12-27; it was one, in
    an instance and in a count). `1e60` stays one there too, since its double says the same number
    and it is not kept.
- **PD8:** `time` admits leap seconds in `default_formats()`.
- **PD9:** the Bowtie lane is local until the CI installs Docker and Bowtie.
- **PD10:** two plans: `validate` runs a record plan, `is_valid` a flag plan with every
  optimization. They are two lists of blocks over one pool, so a block that none changes costs
  its entry in the second.
- **PD11:** the benchmark chart is an inline SVG in `doc/benchmark.adoc`.
- **PD12:** `output/message_hook.hpp` holds the hook's alias alone, to freeze it.
- **PD13:** `collect` lives in `output/error.hpp`.
- **PD14:** `validator` was `validator_for<draft2020_12>` until every dialect had its machinery; it
  holds the six since 2026-12-22.
- **PD15:** references are defined after resolution, so the frozen document is never mutated.
- **PD16:** with `validate_schema`, the meta-schema check runs before the walk; `load()` never
  checks.
- **PD17:** the URL policy links `/webcpp//boost_url`.
- **PD18:** json_schema's verdicts are compared with Hyperjump's and Corvus's over generated
  schemas (E5.8b; Corvus and the pins agreed by the owner, 2026-12-25). The test's list,
  `test/differential/divergent.json`, holds only what a reference answers wrong: a mistake of
  json_schema's fails the test until it is corrected. Nothing of either package is in the
  repository, which npm installs in the own lane `differential`.
- **PD19:** a reference into a whole OpenAPI 3.0 document, `#/components/schemas/Pet`, names the
  Schema Object there (owner, 2026-12-23). Only the schemas that references reach are read and
  checked, not the document around them. The document is one resource, whose root node has no
  keyword and which no reference may name, so the IR's contract did not change.
- **PD20:** how a `format` asserts (E5.5; agreed by the owner, 2026-12-23).
  - A `format` that asserts and passes also annotates, as 2019-09 (validation, 7.2.1) and
    2020-12 (7.2.2) ask; one that fails does not.
  - 2019-09's `format` vocabulary listed `true` asserts, as its section 7.2.2 asks.
  - `format_assertion` does not reach the check of a schema by its meta-schema.
  - The first entry of a name in a set is the one used, so a program puts its own first.
  - `check_in` may throw what its resource throws, so it is not `noexcept`.
  - `default_formats()` is not a constant expression, as `function_ref` has no `constexpr`
    constructor in Boost 1.92; options that name another set still are.
  - `load` ignores `format_assertion` and `formats`, which a compile alone reads.
  - The emitter refuses a `format` that a vocabulary makes assert, or drops it on request.
- **PD21:** user vocabularies (E5.6; agreed by the owner, 2026-12-23).
  - The IR holds a user keyword by its place in the options' vocabularies, and no pointer, so
    what compiles or emits a document is given the vocabularies of its load. The compiler refuses
    others, or none, as `unknown_vocabulary`; the emitter refuses others, and with none copies.
    So `emit_options` is now the alias of a template on the traits.
  - `write` answers an object, whose members replace the keyword; `{}` leaves it out. An error of
    its own is not passed on: the keyword is unrepresentable.
  - A keyword that annotates does it from its own instruction, so that `validate` is asked once
    for each value, and only on a value of its types.
  - `integer` in `applies_to` is by value, `9.0` too, in every dialect, draft 4 included.
  - A conflict of names is the program's mistake: it is looked for in each dialect the schema
    uses, whatever the schema holds, and told before the check by the meta-schema.
  - An error of `validate` ends the validation also in a branch that would not count, and
    `is_valid` may accept before it reaches that keyword, so the two may differ there. E5.14's
    optimizations are in `is_valid` alone. The guide says what `is_valid` leaves out for speed,
    and that tests and CI call `validate`.
  - A vocabulary of the options is known to every `$vocabulary`, and active in one that lists it
    as `false`, as an official one is.
  - User keywords active in a custom meta-schema assert when it checks a schema.
- **PD22:** content that asserts (E5.9; the owner has judged only what is marked so).
  - The three keywords are one instruction, `assert_content`, whose steps each fail at their own
    keyword. One that fails, and those after it, do not annotate, as in PD20.
  - A compile refuses an encoding other than `base64`, `errc::unsupported_encoding`, for nothing
    here knows what the string holds (owner, 2026-12-23; it turned the three off before). Without
    `content_assertion` any encoding annotates. The name has no case (RFC 2045, 6.1).
  - A media type is `application/json` in any case and whatever its parameters (owner,
    2026-12-23), as `Application/JSON; charset=utf-8`: names have no case (RFC 2045, 5.1), and
    JSON's type defines no parameter, so that a `charset` has no effect (RFC 8259, 11). They are
    not read, not even for their syntax. `application/problem+json` and the other types that
    build on JSON are not recognised.
  - A place inside the document is spelled after the string's, `/payload/a`. That pointer finds
    nothing in the instance, and `received()` has the value.
  - The outcome keeps a document only while an error points into it (owner, 2026-12-23), where
    the plan had them all freed as their frames return. Copying what the errors point to was
    measured and rejected: a wrong item 250 levels deep in 100 KB of JSON copies 29 MB. The
    documents are beside the outcome's state, whose frozen header does not change.
  - JSON nested past 256 levels is a limit reached, `depth_limit`, and not a wrong content, so that
    `not` cannot make it valid. `validate_options::max_content_depth` sets another depth, of a type
    of its own, `js::content_depth` (owner, 2026-12-23): a constant past 256 does not compile, and
    `content_depth::unchecked` takes any. On WebAssembly the parser's recursion ends the program at
    397 levels of a debug build's 64 KiB of stack, so that a plain number would hide the risk.
  - base64 whose padding leaves bits that are not zero is accepted (RFC 4648, 3.5).
  - `content_assertion` does not reach the check of a schema by its meta-schema, as PD20's.
- **PD23:** storage that runs out in a validation, in a build with exceptions (owner,
  2026-12-23).
  - `validate` answers an error, `errc::not_enough_memory`, which names no place, and `is_valid`
    `false`, as at a limit. An allocator can only say it by throwing, so that a build without
    exceptions ends.
  - A `bad_alloc` of a user's function is the same error: nothing tells whose memory it was, and
    the guide says that it is not known.
  - A search that runs out of memory was a `pattern_limit`, which blamed the pattern and could
    leave an outcome; it is this error now.
  - `load`, `compile`, `emit`, `message` and `to_json` still throw.
- **PD24:** the budget of work (owner, 2026-12-25: everything is limited, so that hostile input can
  be handled; the values and the rules below are the implementation's, from what was measured, and
  agreed by the owner, 2026-12-27).
  - The default is 10,000,000 steps and 64 for each value of the instance. A step takes 2 to 90 ns,
    but for a name looked for in a large object, 80 to 220 ns natively, by what the caches hold.
    Of five hostile cases the worst takes `is_valid` 0.09 s natively, 0.16 on wasip2 and 0.18 on
    Emscripten, and `validate` 0.52, 0.67 and 0.52 s and 269 MB; one of 100,000 members compared
    takes `is_valid` 2.2, 0.7 and 0.6 s. Over 36 real schemas and 28,996 of their
    instances `is_valid` never took more than 134,000 steps, but for a document of 1.3 million
    values, 6.2 million; `validate` passed the default for one, whose alternatives nest.
  - The instance is weighed only when a run has spent the 10,000,000, so that a small one pays
    nothing for it.
  - The budget is each run's, and `validate` makes at most three. One budget for the three would
    make a verdict depend on what was collected.
  - A run out of work drops its record: a part of the errors would read as all of them. The outcome
    has the one error `work_limit`, at the root. A valid instance whose annotations are lost is an
    error, `errc::work_limit`, never an outcome without them.
  - A pattern's search counts when it ends, since Boost.Regex cannot be asked to share a counter,
    so a run may pass its budget by one search. A policy that does not say its steps counts one of
    its steps for each byte. A copy of a pattern that `pool` or `per_thread_copy` compiles for a
    search counts with it (`R::compile` with `taken`, optional). It was left out (found in review,
    2026-12-28): 200 strings under nine patterns of 60,000 bytes took `is_valid` 5.2 s. So near
    the budget the verdict may depend on the copies a thread holds. A user keyword says its steps before it runs
    (`basic_user_keyword::work`, optional; owner, 2026-12-27), and counts one without that,
    whatever it does.
  - A format's check says its steps before it runs (`format_entry::work`, optional), and counts by
    its text's length without that: `regex` and the two of IDNA take longer. What a function of the
    program's says is cut to 2^62 steps, so that no answer wraps the count and lifts the budget.
  - A compile has two budgets of the same size: its check against a meta-schema, and the reading of
    its patterns, where names in a pattern are looked for in quadratic time.
  - The compiles of the patterns count with their reading. They were left out (found in review,
    2026-12-28): a wide range under `i` looks up ten thousand case foldings, and a schema of 240 KB
    took 6.9 s to compile. A class now folds the union of its ranges, once, and what the emitter
    folds and writes counts, with a table that Boost makes for each alternative and each repeat,
    up to 3.6 us under `i`.
  - The names of members count as texts do, wherever they are looked for, hashed or copied, and a
    comparison or a hash counts what it reads as it reads it, so one that ends at its first
    difference has counted all it did before. Names were left out (found in review, 2026-12-27):
    nine objects with names of 100,000 bytes took `is_valid` 12 s at the default, and take 0.04 s.
  - There is no value for "no limit", as for a pattern's budget.
  - `uniqueItems` compares only the items whose hashes are equal, past eight items; it compared
    every pair, 10 s for 20,000 objects, and takes 2 ms. Hashes made equal on purpose cost every
    pair again, which the budget bounds. An `enum` whose values were chosen to collide is compared
    one by one, not looked up.
  - What it costs: `is_valid` takes 1 to 3% longer, `validate` nothing that could be measured.
  - **To review by the owner:** a text that is not UTF-8 (2026-12-27). A pattern searched it and read
    past its end. It now rejects the instance as a limit does, `error_kind::invalid_utf8` 45, also
    under `not`, where a keyword that only failed would accept it. Every search checks first, so
    that no policy is given such a text; only a string or a name that a pattern asks for is
    checked. Each 8 bytes count a step, as a format's do.
- **PD25:** an instance read by `js::parse` (amendment A1; owner, 2026-12-25).
  - `is_valid` and `validate` take the `basic_parsed_json` itself, by a constrained template, so
    that a value written in braces is still a `boost::json::value`.
  - A number that an assertion needs and the traits cannot hold is `errc::invalid_number`, as in a
    schema; `is_valid` answers `false`. One that no assertion needs is nobody's business.
  - So is an infinity or a NaN of a `boost::json::value` (owner, 2026-12-27; found in review), which
    is what Boost.JSON makes of `1e400`: every numeric assertion failed on it, and so `not` accepted
    it. Both ways to read it now say the same with the default traits. A constant that is one
    equals no finite number, and is refused nowhere.
  - `is_valid` may have a verdict where `validate` answers the error, since it does not run every
    branch: `{"anyOf": [true, {"minimum": 0}]}` needs no number. It never accepts for a number that
    it needed.
  - The exact constants of a schema count only for an instance read that way. For a
    `boost::json::value` they stay doubles, so that a number equals the constant of the same text.
  - The page has what was measured, over 300,000 random numbers of each form: Boost.JSON's default
    parse misses the nearest double for none of up to 15 digits, 16% of those with 16 or 17 digits
    and 25% of those with large exponents. `js::parse(text)->value` gave the doubles of
    JavaScript's `JSON.parse` for each of a million.
- **PD26:** four smaller decisions (owner, 2026-12-25).
  - A `$ref` to `true` or `false` is refused in draft 4 and OpenAPI 3.0 whatever the order the
    schema is read in; it was accepted when a keyword had read that boolean first. Other libraries
    may accept it. **To come back to:** the owner would like an option that accepts it.
  - The place of a meta-schema's refusal is the first error of the alternative that failed deepest
    in the schema. It was the first alternative's, which often names the keyword and not the fault.
  - An OpenAPI 3.0 schema loaded with a `base_uri` is emitted into OpenAPI 3.0 without it. It was
    unrepresentable. The IR does not say that a URI came from the options, so a root of another
    dialect is still refused there.
  - The property loops of a schema and the ones it extends are made one for `is_valid`, but in the
    alternatives of an applicator, where it was measured to gain nothing. Over the 36 schemas no
    verdict changed, six take from 58% to 9% less time, and with the budget's cost `is_valid` takes
    4% less on average.

## Risks / Trade-offs

- [lexical's walk and class queries do not exist yet] -> task 1.4b (the Boost backend) waits for
  lexical's change `strategies`, groups 2 and 3, and for the organization's change
  `boost-regex-target`; tasks 1.4a (the policy, the errors, the options) and the rest of E1 do
  not. Until 1.4b the snapshot builds only where webcpp::regex still exists (STATUS.md).
- [Boost.Regex allocates outside the given allocators] -> stated as an exception on the page and
  measured by the allocation test; schemas without patterns keep the full guarantee.
- [Boost's block cap] -> the superproject's `/webcpp//boost_regex` fixes it at 1,024 blocks;
  a search may reach it before the step budget, a `limit` with exceptions, and the backend is
  `unbounded` without them (D5).
- [Search speed] -> 2x to 400x slower than SRELL on megabyte instances; the benchmark measures
  it; a faster policy can be added later without changing the concept.
- [Compiled Boost libraries in CI] -> Boost.URL and Boost.Locale are built from Boost's sources
  by the superproject (`/webcpp//boost_url`, `/webcpp//boost_locale`); lexical meets it first.
- [The sink as a second frozen contract] -> a gap found late costs E2 and E3 both; the E1 review
  checks it before the freeze.
- [E2 is the largest track] -> dynamic scope, `unevaluated*`, meta-schema compile cost; the
  registry cache mitigates the last.
- [Licences of bundled text] -> the official meta-schemas are "BSD 3-clause or AFL-3.0": they
  are committed under the BSD 3-Clause License with its notice, `LICENSE-JSON-SCHEMA.txt` (owner,
  2026-12-16), an exception to the rule that a library of webcpp's own has no
  `LICENSE-<ORIGIN>.txt`; the page says that a binary holding the text owes the notice. The
  OpenAPI 3.0 schema is committed the same way under Apache-2.0, with `LICENSE-OPENAPI.txt`
  (owner, 2026-12-22); its repository has no NOTICE file to carry. jsonschema-benchmark has no
  licence; owner decision below.
- [Exactness inside constants] -> bounded by the `boost::json::value`'s precision; a user needing
  more parses with `js::parse` and a larger `Number` (covers bounds, not constants).
- [IDN formats tied to a Unicode version] -> no residue: every format case of the pinned
  suite passes (E5.5). A later suite or Unicode version may bring one, which becomes known
  failures.
- [v1 may change before publication] -> nothing ships for it until then.
- [Boost.JSON's recursive destruction and parser depth] -> the hostile test and the page say how
  to build and free a deep instance (a monotonic resource; `parse_options::max_depth`).

## Migration Plan

There is nothing to migrate: no program depends on json_schema. To resume the implementation
(details in `reference/STATUS.md`):

1. Recreate the library's repository from `reference/source/` (one import commit), add it to a
   superproject worktree at `libs/json_schema`, and apply `reference/source-wip/`.
2. Do group 0 of `tasks.md`: the snapshot follows the superproject's current rules.
3. Do task 1.4a; commit E1.10 after its lanes and lint are green; task 1.4b when lexical's
   groups 2 and 3 and `/webcpp//boost_regex` exist, then 1.4c.
4. Continue with task 1.11 and the plan, in its order.

Rollback: the change is a proposal; withdrawing it archives
`libraries/json_schema/openspec/changes/genesis/` with that status.

## Open Questions

- The owner's go to revive the library, and where its canonical local repository lives now.
- Whether an option accepts a `$ref` to a boolean in draft 4 and OpenAPI 3.0 (PD26), which the owner
  wants looked at later.
- Whether a schema under 2020-12's `format-assertion` vocabulary is to be refused for
  a format the set does not hold: that dialect asks for a failure (validation, 7.2.3), and
  this specification annotates, which the owner kept for now on 2026-12-23.
