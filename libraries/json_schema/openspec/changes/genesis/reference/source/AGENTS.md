# Working on json_schema

webcpp's rules apply here: read the superproject's
[AGENTS.md](../../AGENTS.md)
(<https://github.com/webcpporg/webcpp/blob/main/AGENTS.md>) first. This file
holds only what is specific to json_schema.

## What json_schema is

A library of webcpp's own, not a port: `meta/libraries.json` has
`"port-of": null`, and json_schema has no oracle and no twins. Its evidence is
the official JSON Schema Test Suite, and its page, with the Doc Comments of
its headers, is what a change is checked against.

## Cautions

- **The suite and its pin.** The JSON Schema Test Suite is the superproject's
  submodule `third_party/libs/JSON-Schema-Test-Suite`, pinned at a commit;
  moving the pin is a change of its own, with the known failures it moves. A
  test reaches it through `/webcpp/third_party//json-schema-test-suite`, which
  defines `WEBCPP_TEST_JSON_SCHEMA_TEST_SUITE`, its root, and gives it to a
  WASI test through wasmtime's `--dir`. The suite is MIT: it is test data read
  at run time, never copied into this repository, so no corpus, fixture or
  expected output here holds its text.
- **Known failures never lie.** A runner's known failures are
  `test/known_failures/<runner>.json`, each entry with its reason. The runner
  fails on a failing test that is not listed, on a listed test that passes and
  on a listed test it cannot find. A list is recorded from a native run, never
  edited by hand.
- **The meta-schemas are not webcpp's text.** The JSON files of `meta_schemas/`
  are the official ones, byte for byte, under the BSD 3-Clause License
  (`LICENSE-JSON-SCHEMA.txt`), the one exception to webcpp's rule that a
  library of its own has no `LICENSE-<ORIGIN>.txt`. `meta_schemas/generate.py`
  alone writes the headers of `detail/meta_schemas/`, from files whose SHA-256
  `meta_schemas/README.md` records, which also says how to change them.
- **The contract files.** The IR headers (`ir/ids.hpp`, `ir/number.hpp`,
  `ir/keyword.hpp`, `ir/node.hpp`, `ir/document.hpp`), the sink and its events
  (`detail/vm/event.hpp`, `detail/vm/sink.hpp`), the output record
  (`detail/output/record.hpp`), `output/error.hpp`, `output/outcome.hpp` and
  `output/message_hook.hpp` are the contract between the loader, the
  compiler, the VM, the emitter and the output. Once frozen, a change to one
  is proposed to the owner and applied in one change to every open branch.
  Appending a value to `keyword_kind`, `errc` or `error_kind` is not a change
  of the contract; reusing or reordering one is forbidden.
- **The errors are fixed.** `errc`'s values 1 to 20 never change and are
  never reused; a new error takes the next value. The category's name,
  `webcpp.json_schema`, and its identity, `0x6a736368656d6100`, never change
  either. `test/errors_test.cpp` pins them.
- **The regex backend is pluggable.** A pattern is read once by
  webcpp::lexical's ECMA-262 walk, which judges it valid and reports its
  features; a backend, a policy that models `regex_policy`, runs it. The
  default backend, `boost_regex`, runs on Boost.Regex: it is header-only, as
  webcpp ports Boost to the web, so it builds on every target with nothing to
  link. It names `/webcpp//boost_regex`, the superproject's one configuration
  of Boost.Regex, and never defines Boost.Regex's macros nor names
  `/boost//regex`. Its feature table, `detail/regex/boost_regex_table.hpp`, is
  measured by the conformance test (`test/regex_conformance/`), never edited by
  hand. Only the Boost backend's headers include `<boost/regex.hpp>`, and only
  the regex headers reach lexical's walk, never its `detail`;
  `meta/include-boundaries.json` keeps every other header from them, and the
  lint enforces it. Boost.Locale, Boost.URL and the formats are kept behind
  their own headers the same way.
- **Two allocators.** The schema's allocator holds everything a compiled
  schema owns; the validation's holds everything a validation makes. Nothing
  allocates outside them, a policy included: it allocates only through the
  allocator it is given. The one stated exception is Boost.Regex, whose
  compiled program and backtracking stack use the global `operator new`,
  within the ceilings the page states. Both are `std::pmr::polymorphic_allocator<std::byte>`
  by default; any other allocator gets an adapter
  (`detail/memory/resource.hpp`). `is_valid` allocates nothing on the common
  path: its stacks start inline (`detail/memory/inline_stack.hpp`).
- **Deep input.** json_schema never recurses on a JSON value: every walk over
  a schema, an instance, an IR or an output is iterative, on an explicit
  stack. A value is copied only by an iterative copy, never by Boost.JSON's
  copy constructor, and a value json_schema owns lives where its destruction
  does not recurse. Parsing bounds Boost.JSON's recursive parser with
  `parse_options::max_depth`, at a depth measured safe on every target, so
  text deeper than that is an error, a value.
- **No exceptions in a header.** The headers compile without exceptions,
  which the lint checks by compiling every public header, and every test, a
  second time without them. A header raises only through
  `boost::throw_exception`, and an API that throws sits behind
  `#ifndef WEBCPP_JSON_SCHEMA_NO_EXCEPTIONS`.
- **`config.hpp` comes first.** Every public header includes
  `<webcpp/json_schema/config.hpp>` first, which defines
  `WEBCPP_JSON_SCHEMA_NO_EXCEPTIONS` without exceptions or when a developer
  does.
- **Targets.** Every test declares native, wasip2, wasip3 and emscripten,
  unless its Jamfile says why not.
- **The benchmark's machine.** The benchmark is run on demand on the owner's
  machine, never in CI, whose machines are not stable enough to time. The
  owner commits its results; the page's table and chart are generated from
  them, never typed by hand.

## Recording the known failures

A runner's list, `test/known_failures/<runner>.json` (`<runner>` is
`draft2020-12`), is written by the runner itself, from a native run at the
superproject's root, then laid out:

```sh
b2 -a --build-dir=bin/record libs/json_schema/test//suite-draft2020-12
runner=$(find bin/record -path '*libs/json_schema/test*' -name suite-draft2020-12 \
    -type f -perm -u+x | sort | head -1)
"$runner" --record > /tmp/known-draft2020-12.json
python3 -m json.tool --indent 4 /tmp/known-draft2020-12.json \
    > libs/json_schema/test/known_failures/draft2020-12.json
```

The list never lies and is never edited by hand: the runner fails on a
failing test that is not listed, on a listed test that passes and on a listed
test it cannot find, and `--record` exits 1, after a `not recordable:` line
for each, when a failing test has no reason. That is a failure the current
task fixes in the loader, the compiler or the machine, before it records
again.

A failure's reason is decided in this order (`test/suite/runner.hpp`):

1. **The permanent table**, a known deviation that stays, keyed by dialect,
   file, case and test: today the suite's `optional/bignum.json` bound that
   `decimal64_t` cannot hold, which a schema refuses rather than rounds.
2. **The file**: `optional/format/` and `optional/format-assertion.json` are
   `E5: formats`, `optional/cross-draft.json` is `E5: other dialects`, and
   `optional/content.json` is `E5: content`.
3. **The case's schema**, walked without recursion: `unevaluatedProperties`
   or `unevaluatedItems` is `E2: unevaluated`; `$ref`, `$dynamicRef`,
   `$anchor`, `$dynamicAnchor` or a nested `$id` is `E2: references`; a
   `$schema` of no known dialect, or `$vocabulary`, is `E2: vocabularies`;
   `definitions` or `dependencies` is `E2: compatibility keywords`.
