# webcpp::json_schema: where the implementation stopped, and how to resume

Written 2026-10-12, when this proposal revived the library; rewritten 2026-12-09, updated
2026-12-25. `plan.md` is the plan, every task with its code; `../tasks.md` is the checklist;
`source/` is the library's tree at `65e0c9d`, 2026-12-19, with the review's fixes and the E3
and E4 work since, which are committed in this repository only. The
earlier snapshot (branch `e1` at `80c3b69`) and `source-wip/` (task E1.10 in progress) are in this repository's
history.

## Where it stopped

The library is a local repository, `libs/json_schema` of a superproject worktree on the branch
`lib/json_schema-e14`. Its branch `e1` has four commits: the import of the earlier snapshot,
group 0 (`config.hpp`, `build.jam`, the changelog), E1 (`751bea5`), which the signed tag
`contract-1` names, and the rule that a limit reached rejects the instance (`8fbc1bc`), which changes
no frozen file. A second local repository, the canonical one, has the same commits and the tag on
its `main`, and the worktrees of E2, E3 and E4 clone it on `e2`, `e3` and `e4`. E2's work, on `e2`: the URL policy (`8a72436`), the
bundled meta-schemas (`e311eab`), the references (`db32bba`), the dynamic ones (`31f4d35`), the bound
of a chain (`7685544`), the check against the meta-schemas (`d03aef8`), the custom ones (`a2e23c1`),
the compatibility keywords (`836d418`), the annotations (`03831fd`), the fixes of task 0.7
(`2e171c5`), `unevaluated*` (`a0de2a3`), the measured instance depth (`4784540`) and the page of
2020-12 whole (`65e0c9d`). The canonical `main` was fast-forwarded to `65e0c9d` on 2026-12-19, so E2
is merged; `e3` and `e4` have not taken it yet. Nothing was pushed or published.

| Task | State |
| --- | --- |
| E1.1 to E1.3, E1.5 to E1.9 | done (2026-10) |
| Group 0 | done; the maintainer of 0.5 is the one of every webcpp library (owner, 2026-12-27) |
| E1.4a to E1.4c | done: the policy, the Boost backend, the conformance and threads tests |
| E1.10 to E1.15 | done: compiler, machine, `validate`, output, suite runner, measured limits |
| E1.16 | done, the strict MrDocs build included since 2026-12-22 |
| E1.17 | done: the freeze review (below), the tag `contract-1`, the canonical repository, the E2 to E4 worktrees |
| E2.1 | done: the URL policy (`../design.md`, D6); no keyword uses it before E2.3 |
| E2.2 | done: the 19 meta-schemas as text in generated headers; nothing reads them before E2.3 |
| E2.3 | done: `$id`, anchors, the registry, the resolver and `$ref` (the plan's note says where the code differs) |
| E2.4 | done: `$dynamicRef`, the dynamic scope kept by the machine's frames, and in-place cycles refused (the plan's note says where the code differs) |
| E2.5 | done: each document checked against its meta-schema before it is read, the registry keeping the compiled one (the plan's note says where the code differs) |
| E2.6 | done: custom meta-schemas and `$vocabulary` (the plan's note says where the code differs, and what it leaves to E5) |
| E2.7 | done: `definitions`, `dependencies`, and unknown keywords by the option (the plan's note says where the code differs) |
| E2.8 | done: annotations, but for those of `unevaluated*` (the plan's note says where the code differs) |
| E2.9 | done: `unevaluatedProperties` and `unevaluatedItems`, by marks the loops leave in their scope (the plan's note says where the code differs) |
| E2.10 | done: `default_max_depth` measured, 512 and not the 1024 the specification expected (the plan's note gives the table) |
| E2.11 | done: the reasons cleaned, the page, the merge (the plan's note says what the merge did not run) |
| E3.1 | done: the `.pot` catalogue, printed from the message table and checked by a test (the plan's note says where the code differs) |
| E3.2 | done: `output/locale.hpp`, `locale_messages` over Boost.Locale, refused by name without exceptions (the plan's note says where the code differs) |
| E3.3 | done: every report of the suite valid against the official output schema; no renderer needed a change (the plan's note says where the code differs) |
| E3.4 | done: a golden per message kind, the example `json_schema_messages`, and the page's messages and translations (the plan's note says where the code differs) |
| E4.1 | done: `ir::equivalent`, an iterative walk with the emitter's rewrites forgiven, mutation-checked (the plan's note says where the code differs) |
| E4.2 | done: the emitter, 2020-12: shared nodes and cycles written once under `$defs`, other resources embedded, a fixed key order; mutation-checked (the plan's note says where the code differs) |
| E4.3 | done: every dialect's forms in the emitter, OpenAPI 3.0's components, both unrepresentable modes; mutation-checked (the plan's note says where the code differs) |
| E4.4 | done: every 2020-12 suite schema round-trips through the emitter (1,454 tests, three listed emission refusals), the page "The emitter" and its example; E4 complete (the plan's note says where the code differs) |
| E5.0a | done: 2019-09, draft 7 and draft 6 load, each by its own table and rules (the plan's note says where the code differs) |
| E5.0b | done: draft 4 and OpenAPI 3.0 load, `validator` holds the six dialects, each has its runner, and no verdict is wrong in any (the plan's note says where the code differs) |
| E5.1 | done: `$recursiveRef` at run time and in the emitter (the plan's note says where the code differs) |
| E5.2 | done: drafts 7 and 6, whose rules a test asks at run time; mutation-checked |
| E5.3 | done: draft 4, the same |
| E5.4 | done: a reference into a whole OpenAPI 3.0 document, loaded, checked and emitted under its names; the page's OpenAPI 3.0 half and two examples; mutation-checked (the plan's note says where the code differs) |
| E5.5 | done: the 19 formats through webcpp::lexical, as annotations or assertions; every format case of the suite passes in the six dialects; the page "Formats"; mutation-checked (the plan's note says where the code differs) |
| E5.6 | done: user vocabularies, checked at load, called by the plan, written by the emitter; a function that throws covered; the page "User vocabularies"; mutation-checked (the plan's note says where the code differs) |
| E5.7 | done: libFuzzer over the loader and the validation in six dialects, and the replay of its finds on every target; 36 million inputs found nothing (the plan's note says where the code differs) |
| E5.8 | done: the harness, its transcript on every target, and the run against Bowtie, pinned at 2026.11.4 by the owner on 2026-12-23, which passes (the plan's note says where the code differs) |
| E5.9 | done: content as assertions, base64 decoded, JSON parsed and `contentSchema` applied to it; every case of draft 7's `optional/content.json` passes; the section "Content" of the page "Formats"; mutation-checked (the plan's note says where the code differs) |
| E5.10 | done: no global allocation in any dialect's suite, with formats and content asserted, but Boost.Regex's, measured also on subjects of 100 KB (the plan's note says where the code differs) |
| E5.11 | done: every dialect's suite round-trips through the emitter, and between the dialects no verdict changes; the annotation suite in five dialects, the output tests in 2019-09 too (the plan's note says where the code differs) |
| E5.12 | done: a plan of two lists of blocks, `explain()`, and an `enum` of nine values or more as a hash table; mutation-checked (the plan's note says where the code differs) |
| E5.13 | done: `is_valid`'s blocks folded, fused and ordered cheapest first; mutation-checked (the plan's note says where the code differs) |
| E5.14 | done: a `$ref` to a small target and an `unevaluated*` that reads one loop cost `is_valid` nothing more than what they stand for; the page "The plan" and its example; 6 million random instances have the verdict they had without the optimizations; mutation-checked (the plan's note says where the code differs) |
| E5.15 | done: the benchmark's two programs, not measured (the plan's note says where the code differs) |
| E5.16 | done: the driver, the containers at their pins, and the owner's agreement of 2026-12-24 (the plan's note says where the code differs) |
| E5.17 | done: the page "Performance", its numbers written by `report.py` from the run of 2026-12-26 (the plan's note says where the code differs) |
| E5.18 | done: the page "Conformance": the counts of each dialect, every known failure and seven deviations (the plan's note says where the code differs) |
| E5.19 | done: every section of the page, "Dialects" of its own, four more examples, and the test that proves each guarantee (the plan's note says where the code differs) |
| E5.20 | done: the README, `AGENTS.md`, every lane from scratch, and what the superproject needs at publication (the plan's note says where the code differs) |
| E5.8b | done: 36,000 verdicts over generated schemas of six dialects, compared with Hyperjump's and Corvus's on every target; none of json_schema's is wrong (the plan's note says where the code differs) |
| E5.21 | done: a budget of work for every validation and compile, `uniqueItems` by hashes, instances judged by the numbers `js::parse` read, the exact place of a meta-schema's refusal, a `$ref` to a boolean refused in draft 4 and OpenAPI 3.0, a `base_uri` emitted into OpenAPI 3.0, and one property loop for a schema and its base; mutation-checked |
| P | not started |

## What was measured

On 2026-12-14, from scratch, each run with the 5 examples:

| Lane | Tests passed |
| --- | --- |
| native (Apple clang 21) | 110 |
| wasip2 | 108 |
| wasip3 | 108 |
| Emscripten (emsdk 7.0.3; CI pins 6.0.11) | 107 |
| gcc-15 (a container with 2 GiB, `-j1`) | all; `allocation` and `hostile`, on which the compiler ran out of memory, only with `debug-symbols=off` |

E2.1, on 2026-12-15, from scratch: native 114, wasip2 112, wasip3 112, Emscripten 111, the `oracle`
lane, and on GCC 15 the tests `url`, `allocation`, `uri` and `options`. `url_test` agrees with a
resolver written from RFC 3986's pseudocode on over 500,000 pairs, and 6 million random pairs ran
under ASan and UBSan without exceptions, every result a URI that resolves to itself.

E2.2, on 2026-12-16, from scratch: native 135, wasip2 133, wasip3 133, Emscripten 132, the `oracle`
lane, and on GCC 15 the test `meta_schemas`. Each of the 19 files is the same on json-schema.org and
on its version's branch of json-schema-spec.

E2.3, on 2026-12-16, from scratch: native 138, wasip2 136, wasip3 136, Emscripten 135, the `oracle`
lane, and on GCC 15 the tests `references`, `loader_draft2020_12`, `compile_errors`, `options`,
`compiler` and `suite-draft2020-12` (the last with GCC's garbage collector tightened, since it runs
out of the container's 2 GiB otherwise). `references` and the loader's test ran under ASan and UBSan.
The suite runner: 1313 passed, 1024 known failures, 0 unexpected, 0 stale. A chain of 200,000
references compiles in 0.35 s at -O2, and `is_valid` follows it on the heap.

E2.4, on 2026-12-16, from scratch: native 140, wasip2 138, wasip3 138, Emscripten 137, the `oracle`
lane, and on GCC 15 the tests `dynamic`, `compile_errors`, `compiler`, `hostile`, `references`,
`loader_draft2020_12`, `allocation` and `suite-draft2020-12`. The from-scratch run of `allocation`
failed at first and was built again alone: its count of patterns left out the meta-schema's. The suite
runner: 1362 passed, 975 known failures, 0 unexpected, 0 stale; none is left for a reference. 150,000
random schemas of three resources with `$ref` and `$dynamicRef` ran under ASan and UBSan: the
17,599 that compiled all ended, `is_valid` and `validate` giving one verdict.

E2.5 and the bound of a chain, on 2026-12-16, from scratch: native 143, wasip2 141, wasip3 141,
Emscripten 140, the `oracle` lane, and on GCC 15 the tests `meta_validation`, `compile_errors`,
`hostile`, `references`, `lifetime`, `allocation` and `suite-draft2020-12`. `loader_draft2020_12`
was not verified there: the compiler ran out of the container's 2 GiB, which it did not at E2.4. It
passes on the other lanes. The suite runner is as E2.4 left it. At -O2 a small schema compiles in
8.6 µs unchecked, in 200 µs checked and in 8 µs with a registry that holds the meta-schema. The
first runs on wasip2, wasip3 and Emscripten ran out of their 64 KiB of stack, the meta-schema being
compiled inside the schema's own compile; natively at -O0 that took 73,848 bytes of stack, and takes
55,800 now.

E2.6, on 2026-12-16, from scratch: native 145, wasip2 143, wasip3 143, Emscripten 142, the `oracle`
lane, and on GCC 15 the tests `meta_validation`, `custom_meta_schema`, `compile_errors`, `hostile`,
`references`, `allocation` and `suite-draft2020-12`; `loader_draft2020_12` is still not verified
there. The suite runner: 1367 passed, 970 known failures, 0 unexpected, 0 stale. With a registry, a
small schema compiles at -O2 in 11 µs against the official meta-schema and in 356 µs against a custom
one that extends it, which no registry keeps.

E2.7, on 2026-12-17, from scratch: native 146, wasip2 144, wasip3 144, Emscripten 143, the `oracle`
lane, and on GCC 15 the tests `compatibility`, `errors`, `meta_validation`, `custom_meta_schema`,
`compile_errors`, `hostile`, `references`, `allocation` and `suite-draft2020-12`;
`loader_draft2020_12` is still not verified there. `compatibility` ran under ASan and UBSan. The
suite runner: 1381 passed, 956 known failures, 0 unexpected, 0 stale.

E2.8, on 2026-12-17, from scratch: native 147, wasip2 145, wasip3 145, Emscripten 144, the `oracle`
lane, and on GCC 15 the tests `annotations`, `compiler`, `vm`, `sink`, `validate`, `output`,
`meta_validation`, `allocation`, `hostile` and `suite-draft2020-12`. `annotations` ran under ASan and
UBSan. The annotation suite: 44 assertions, all holding, and 18 cases skipped until `unevaluated*`.
The suite runner's known failures did not change.

E2.9, on 2026-12-19, from scratch: native 149, wasip2 147, wasip3 147, Emscripten 146, the `oracle`
lane, and on GCC 15 the tests `unevaluated`, `annotations`, `compiler`, `vm`, `sink`, `validate`,
`output`, `allocation`, `hostile` and `suite-draft2020-12`. `unevaluated` ran under ASan and UBSan.
The annotation suite: 84 assertions, all holding, none skipped. The suite runner: 1457 passed, 880
known failures, the 76 of `unevaluated*` gone, 0 unexpected.

E2.10, on 2026-12-19, from scratch: native 150, wasip2 148, wasip3 148, Emscripten 147, the `oracle`
lane, and on GCC 15 the tests `options`, `hostile`, `validate`, `meta_validation` and the probe
`meta-depth-probe`. The probe ran on wasip2, wasip3, Emscripten and natively.

E2.11, on 2026-12-19, from scratch: native 150, wasip2 148, wasip3 148, Emscripten 147, every lane
with its 8 examples and the line `suite draft2020-12: 1457 passed, 880 known failures, 0 unexpected,
0 stale`, the `oracle` lane, and on GCC 15 the examples and `suite-draft2020-12`. The known failures
are 878 of formats, one of other dialects and the permanent one; every required test passes.

E3.1, on 2026-12-19, on `source/` after the review's fixes: native 152, wasip2 150, wasip3 150,
Emscripten 150, each with `pot` and the suite's line unchanged, the `oracle`, `regex-oracle`,
`threads-tsan` and `threads-asan` lanes, and on GCC 15 `pot`, `messages` and `make_pot`. Each lane
has two tests more than `65e0c9d` rebuilt the same day (Emscripten 148 there, one more than E2.11
recorded): `pot`, and the header check of `compiler/scoped_cycles.hpp`.

E3.2, on 2026-12-19, incrementally on E3.1's builds: native 155, wasip2 153, wasip3 153, Emscripten
151, the new ones the header check of `output/locale.hpp` and `locale` on native, wasip2 and wasip3,
and `locale_without_exceptions` on all four; on GCC 15 `locale` and the header check
(`locale_without_exceptions` uses Clang's `-verify` and runs under Clang only).

E3.3, on 2026-12-20, incrementally: native 157, wasip2 155, wasip3 155, Emscripten 153, the new ones
`output_suite` and `suite-draft2020-12-output`, which prints the main runner's line, `1457 passed,
880 known failures, 0 unexpected, 0 stale`. On GCC 15 `output_suite` passes in the usual 1200 MB
container; `suite_draft2020_12_output.cpp` is killed compiling there and passes in a 1750 MB one,
the machine still at 2 GiB.

E3.4, on 2026-12-20, incrementally on E3.3's builds: the targets rebuilt passed on all four
lanes (native 42, wasip2 41, wasip3 41, Emscripten 39), `messages` and the new example
`json_schema_messages` among them; on GCC 15 `messages` passes and the example builds. doc-check
passes; the page was not built with MrDocs or Asciidoctor.

E4.1, on 2026-12-20, in the local test copy on proposals' source as of `db3c0a13`: the targets
rebuilt passed on native (155), wasip2 and wasip3 (158 each); on Emscripten `equivalent` ran out
of the fixed 16 MiB until its Jamfile line took `$(.deep)`, and passes after. On wasip2, wasip3
and Emscripten `suite_runner` does not build: `test/suite/runner_test.cpp`, of the commit
before this task, has six designated initializers that leave a field out, which those compilers
refuse with `-Werror` and Apple clang does not; this task did not touch it. On GCC 15 `equivalent`
passes only in a container of 1750 MB (at 1200 MB cc1plus swaps for over twenty minutes), and
`ir` and the header-alone target pass at the default. clang-tidy and clang-format (the wasi-sdk
ones the lint names) find nothing in the new files. The lint fails as the plan's note says;
doc-check was not run, no page changed.

E4.2, on 2026-12-20, in the local test copy on proposals' source as of `963702dd`: the targets
rebuilt passed on native (21), wasip2 and wasip3 (21 each) and Emscripten (20), `emitter` and the
three header-alone targets of the emitter among them. On wasip2, wasip3 and Emscripten
`suite_runner` still does not build, as for E4.1; this task did not touch it. On GCC 15 `emitter`
passes in a container of 1750 MB and the header-alone targets at the default. clang-tidy and
clang-format (the wasi-sdk ones the lint names) find nothing in the new files. The lint fails as
the plan's note says; doc-check was not run, no page changed.

E4.3, on 2026-12-20, in the local test copy on proposals' source as of `effe68d2`: the targets
rebuilt passed on native (22), wasip2 and wasip3 (22 each) and Emscripten (21), `emitter` and
the four header-alone targets of the emitter among them. On wasip2, wasip3 and Emscripten
`suite_runner` still does not build, as for E4.1 and E4.2; this task did not touch it. On GCC 15
`emitter` passes in a container of 1750 MB and the four header-alone targets at the default.
clang-tidy and clang-format (the wasi-sdk ones the lint names) find nothing in the new and
changed files. The lint fails as the plan's note says; doc-check was not run, no page changed.
`openspec validate` was not run: the CLI is not installed here.

E4.4, on 2026-12-20, in the local test copy on proposals' source as of `938b3293`: the targets
rebuilt passed on native (25); on wasip2, wasip3 and Emscripten the lanes were run twice, once
while the sources were still changing, so their counts are not given, and `emitter`,
`suite-draft2020-12-round-trip` and the output of the new example `json_schema_emit` (equal to
its `.expected`) were run again by themselves on each: they pass on all four. `suite_runner`
still does not build on the three wasm lanes, with the errors it had before this task (missing
designated initializers at lines 20 to 99 of `runner_test.cpp`). `suite-draft2020-12` has 1,457
tests passing; the round trip has 1,454 passing, 880 compile refusals and 3 emission refusals
listed. On GCC 15 `emitter` and three header-alone targets pass; the round trip's program is
killed while compiling in a container of 1,900 MB (the machine has 2 GiB) and was not run, nor
was the example, which has no GCC target here. clang-format and the wasi-sdk clang-tidy find
nothing in the lines this task adds. The lint fails as the plan's note says. doc-check passes;
the page was not built with MrDocs or Asciidoctor. `openspec validate` was not run: the CLI is
not installed here.

The E4 reference fixes rebuild `$dynamicRef` from its resolved target, place hidden targets in
their resource's definitions, choose unused names for embedded resources, and use the emitted
`allOf` indexes in pointers. On 2026-12-21, fresh builds of these fixes passed the emitter,
its three header-alone tests, the `json_schema_emit` example, and the 2020-12 round trip on native,
wasip2, wasip3 and Emscripten. Each round trip reported 1,454 passes, 883 known failures, zero
unexpected failures and zero stale entries. The native emitter test also passed with exceptions
disabled.

The E4 equivalence fixes follow singleton `allOf` children and compare bookended references
using the outermost dynamic bindings on each path. Generated definitions keep boolean literals,
and an embedded boolean resource carries its identifier alongside a singleton `allOf`. On
2026-12-21, the focused tests, emitter example and 2020-12 round trip passed on native, wasip2,
wasip3 and Emscripten. Each round trip had 1,454 passes, 883 known failures, zero unexpected
failures and zero stale entries. The full native build passed 167 tests and 10 examples, and the
focused tests also passed with exceptions disabled. GCC 15 passed the focused tests and example
with reduced-memory settings. The local 2 GiB VM killed its round-trip compilation.

The E4 OpenAPI 3.0 fixes write supported schema forms, complete array schemas, and preserve
reference siblings through `allOf`. A referenced root and definitions that need new names
get component addresses from the same plan as their references. On 2026-12-22, fresh
builds passed the emitter, equivalence, the four emitter header-alone tests, the
`json_schema_emit` example, and the 2020-12 round trip on native, wasip2, wasip3 and
Emscripten. Each round trip reported 1,454 passes, 883 known failures, zero unexpected
failures and zero stale entries. The emitter test also passed with exceptions disabled
and on GCC 15 with reduced-memory settings. An independent check validated 14 OpenAPI
documents, resolved 13 references, checked 66 instance verdicts and verified six refusals.

The E4 dialect emission fixes refuse `minContains` and `maxContains` in drafts 4 to 7,
preserve OpenAPI field names used as unknown JSON Schema annotations, and normalize
empty property lists and enums for older drafts. JSON Schema drop reports now retain
earlier names and record when they replace an incompatible value. On 2026-12-22, fresh
builds with these changes and the OpenAPI fixes passed the emitter and 2020-12 round
trip on native, wasip2, wasip3 and Emscripten. Each round trip reported 1,454 passes,
883 known failures, zero unexpected failures and zero stale entries. The native emitter
test also passed with exceptions disabled.

The E4 memory fixes give an `emitted` an arena of its own unless the options name a storage,
and sort the anchors without a buffer of the global `operator new`. The E4 test fixes compile
each emitted suite schema again without the first registry, record a known failure only for its
exact kind, location and test, and stop the emitter tests at a failed result. With an emitter
changed to embed no document, the round trip finds 44 failures; with the first registry it found
4. On 2026-12-22 the library's tests and examples passed on native, wasip2, wasip3 and
Emscripten, b2 rebuilding what each change reached. Each round trip reported 1,454 passes, 883
known failures (880 compile refusals and 3 emission refusals), zero unexpected failures and zero
stale entries, and `--record` prints the committed list.

The whole lint is clean on 2026-12-22 (`lint: clean`, clang-tidy over 163 translation units and
349 compile commands), with `libs/document/example`, which needs `cobalt`, taken out as before.

The strict documentation build passes on 2026-12-22 with MrDocs 2026.9.29 on macOS: `doc-check`,
the reference and `rendered-check`, and the page is written.

On GCC 15.3 (arm64), in a VM of 6 GiB on 2026-12-22, every test and example passes from scratch,
165 tests, with `debug-symbols=off` and GCC's garbage collector tightened. The round trip reports
the same counts as the other targets and `loader_draft2020_12` passes too. Compiled alone, each
peaks under 1.7 GiB; three compiles at once peak at 4.4 GiB.

Nothing is open for E4.

E2 review, on 2026-12-20: with the suite pinned at `5b0ee16`, the verdict and output runners
share one list. In standalone builds, each has 1,457 passes, 880 matching compile refusals
(878 for optional format assertion, one historic dialect and one decimal64_t bound), no
unexpected failures and no stale entries on native, wasip2, wasip3 and Emscripten. The
regression test rejects a changed code, location or detail, a malformed or duplicate entry,
a stale entry, disagreement with the verdict when collecting everything and a bad report
on a test with a verdict mismatch. The two native runners
produce identical lists in `--record` mode.

Rebuilt `test/measure/meta_depth_probe.cpp` from `source/` for `wasm32-wasip2` at `-O0`.
Running `wasmtime run meta-depth-probe.wasm <depth>` at 256, 512, 1,024 and 2,048 levels gave
valid outcomes, with peaks of 303,480, 522,664, 1,234,744 and 2,120,128 bytes, respectively, and
zero live bytes after each outcome. The probe applies the bundled 2020-12 meta-schema to nested
`{"properties": ...}` objects with `collect::errors` and a `max_depth` of `depth + 1`. It counts
the validation allocator only. The inputs, compiled schema, inline VM scratch space and global
regex allocations are outside that measurement. The default stays at 512.

At E1's end the 2020-12 suite runner had 1137 passed, 1200 known failures. The oracle,
`regex-oracle`, `threads-tsan` and `threads-asan` lanes passed. The lint was clean but for its
clang-tidy step, which could not run whole there (a library's example needs a submodule that
was not checked out); clang-tidy over json_schema's own translation units found nothing. The
strict MrDocs build and the superproject's whole `tools/` tests are left to CI.

On 2026-12-17 the whole lint (`lint: clean`, clang-tidy over 316 compile commands) and
`doc_comments.py` (0 faults over 91 public headers) ran over `source/` in a fresh worktree of the
superproject's `main`, with a `libs/document/example` that needs `cobalt` taken out of it. They
found `bugprone-signed-bitwise` in `detail/dialects/keyword_table.hpp`, which the E2 checks'
header filter did not reach, and two differences in `AGENTS.md`; both are fixed. Every public
header has a headers-alone test. The one other finding was lexical's `walk_test.cpp`, whose
split into a test of its own is in lexical's working tree.

E5 but E5.8b, on 2026-12-24, from scratch over `source/` as at `3562abe2`: native 217, wasip2 215,
wasip3 215, Emscripten 213, and GCC 15 214 with the 18 outputs of the examples; the lanes `oracle`,
`regex-oracle`, `threads-tsan` and `threads-asan`, and `fuzz` on Linux; and Bowtie, over the suite
of five dialects and its annotations, with no difference from the lists. The Mac was restarted
before the end, so wasip3 and Emscripten ran whole after it. The lint is clean but for its own
clang-tidy step, which needs a submodule that is not checked out here; clang-tidy over the
translation units of the last tasks found nothing. The strict MrDocs build was not run again.

E5.8b, on 2026-12-24, from scratch: native 218, wasip2 216, wasip3 216, Emscripten 214 and GCC 15
215, each one more than before, the test `differential`; the own lanes, with `differential` among
them, `fuzz` and Bowtie, clean. The lint and clang-tidy as above.

The strict MrDocs build, on 2026-12-25 with MrDocs 2026.11.10 on macOS, where the superproject
pins 2026.9.29: it refused 14 Doc Comments, which are corrected, and passes. Only comments changed
in the headers after the runs above.

E5.21, on 2026-12-25, from scratch: native 226, wasip2 224, wasip3 224, Emscripten 222 and GCC 15 223
with the 18 outputs of the examples; the own lanes, `fuzz` and Bowtie, clean. The lint is clean but
for its own clang-tidy step, as above; clang-tidy over the task's translation units and the strict
MrDocs build found nothing. The probe `test/measure/work_budget_probe.cpp` gave the page's table of
times and memory on native, wasip2 and Emscripten.

clang-tidy over the whole library, on 2026-12-26: the database of the superproject's own
`compile_commands.py`, limited to json_schema, with the flags of `lint.sh`: 116 files in 243
commands, every test, example, own lane and program of the benchmark, and an aggregate of every
public header, each with exceptions and, where it builds so, without. It found two missing trailing
commas in the example `json_schema_vocabulary`, which are corrected; the example prints the same on
native, wasip2, Emscripten and GCC 15. The two fuzz programs, which only Linux builds, and
`tools/make_pot.cpp`, which no lane builds, were analysed with a native command, and are clean. Left out, as the
lint leaves them out, are the three tests that must not compile. The lint's own step still waits
for a checkout with every submodule.

The benchmark, on 2026-12-26 over `6f433224` (`source/benchmark/results.json`, and the page
"Performance"): in containers of one image, over 34 schemas and as a geometric mean of Blaze's
times, json_schema validates in 7.4 times Blaze's, warm, and in 5.6 on the first pass, compiles a
schema in 0.22 and parses the instances in 0.54; ajv validates in 8.2 and 29, and compiles in 19.
Under wasmtime json_schema takes 1.9 times its native time. On 2026-12-24, before E5.21, json_schema
took 7.8 and 5.7 times Blaze's. It is the second run of the day. In the first, three of the five
native compilations of `openapi` were disturbed, up to 14 times the least, so the whole run was
discarded; its means agree with the second's (json_schema's warm time over Blaze's is 7.31 there and
7.33 here, over the 36 schemas that both take). No median of the second is more than 1.5 times its
least sample.

The first results of all, on 2026-12-24, were discarded for another reason: the driver ran Blaze
first after each change between the containers' virtual machine and the machine, on processors that
had not reached their speed, and so measured it 1.35 to 1.6 times slower. E5.21 was also measured
against the source before it, natively: `is_valid` takes 0.960 of its time over the 36 schemas, and
`validate` 1.003.

## The freeze review

Done on 2026-12-14 over the plan's 13 items, by a session that had not written the code. Every
item of the contract holds in the code and no frozen file changed. It found four faults in the
machine, each fixed with a test that failed first, and one test that checked too little:

- `not` accepted an instance its operand refused at the depth limit. `oneOf`, `if` and
  `maxContains` could do the same, and so could a pattern's step budget. After the tag, by the
  owner's decision, any limit reached rejects the instance, and the outcome holds its error
  (`../design.md`, D9).
- `contains` with `minContains: 0` passed in `is_valid` and failed in `validate` at the depth
  limit. Both give one verdict now.
- `received()` of a `propertyNames` error pointed into the machine, which was gone. The record
  keeps a copy of the name.
- `expected()` of a `false` schema's error dangled the same way. The compiled schema holds the
  value.
- `ir_test` pinned 9 of the 59 values of `keyword_kind`. It pins all of them.

A comparison over 24,000 generated schemas, at four depths and three step budgets, under ASan
and UBSan, found `is_valid` and `validate` always agreeing, no instance accepted under a low
limit that is invalid without it, and a limit's error in every valid one rejected.

## What is not in `source/`

These are not in `source/`:

- **The fuzz data**, `test/regex_conformance/fuzz/cases/fuzz.json` (2.6 MB) and
  `test/regex_conformance/fuzz/expected/fuzz.jsonl` (4.4 MB), left out of this repository for
  their size; both are generated. From `libs/json_schema`, `python3
  test/regex_conformance/fuzz.py ../lexical/tools/generate_patterns.py
  test/regex_conformance/fuzz/cases/fuzz.json test/regex_conformance/fuzz/cases/spike.json`
  writes the cases (two runs write the same bytes), and `node
  test/regex_conformance/oracle/v8.mjs test/regex_conformance/fuzz/cases
  test/regex_conformance/fuzz/expected` with Node 26.7.0 writes V8's answers. The spike's cases
  and the list of V8's deviations are in `source/`.
- **The differential test's cases**, `test/differential/cases/` (six files, 6 MB), left out for
  their size and generated: from `libs/json_schema`, `python3 test/differential/generate.py
  test/differential/cases/<dialect>.json` writes each, the same on every run. The references'
  verdicts, `test/differential/expected/`, and the list of divergences are in `source/`.
- **webcpp::lexical** with its change `strategies`, groups 2 and 3, a local and unpublished
  branch when this was written (last commit `c4ab698`).
- **The superproject's parts**, in the organization's change `boost-regex-target`, its
  `reference/superproject.diff`: the Jamroot alias `/webcpp//boost_regex`; the submodule `third_party/libs/ecma262-regex-test-data` at `e3041c1`
  with its target in `third_party/Jamfile`, its row in `CODING-GUIDELINES.md`, chapter 10, and
  its entry in `AGENTS.md`; the packages of the lanes `threads-tsan`, `threads-asan` and `fuzz` in
  `tools/ci/matrix.py`.
- **The superproject's rows for json_schema**, which name a submodule that is not there before
  publication, so they are written with it (task P):
  - `README.md`, the libraries' table: "| [json_schema](https://github.com/webcpporg/json_schema) |
    A header-only JSON Schema validator: drafts 4 to 2020-12 and OpenAPI 3.0 compiled once into a
    plan, errors and output formats, formats, references, vocabularies of a program's own, and an
    emitter into every dialect, proven by the official JSON-Schema-Test-Suite; a library of webcpp's
    own. | native, wasip2, wasip3, emscripten |";
  - `AGENTS.md`, chapter 1's table: "| json_schema | a JSON Schema validator, drafts 4 to 2020-12
    and OpenAPI 3.0, compiled once and shared by threads, with an emitter; depends on lexical,
    Boost.JSON, Boost.Regex and Boost.URL; webcpp's own | native, wasip2, wasip3, emscripten; its
    own lanes `oracle`, `regex-oracle`, `threads-tsan`, `threads-asan` and `fuzz` | a submodule at
    `libs/json_schema`; its errors are values, and it allocates only through what it is given |",
    and its name in the layout's list of `libs/<name>/`.

## How to resume

Prerequisites are the superproject's (its `AGENTS.md`, chapter 1, "Prerequisites" and
"Machine-local setup"): Boost 1.92 with its sources in `.local/boost-source`, b2 5.5.3, a C++20
compiler, Python 3.9 or newer, wasi-sdk 34, wasmtime 47, Emscripten 6.0.11 from emsdk, MrDocs
2026.9.29, Node 26.7.0 first on `PATH` for the `regex-oracle` lane, and a
`.local/user-config.jam` registering the toolsets.

1. A superproject worktree from `main`, with what "What is not in `source/`" lists, the submodules
   `third_party/libs/JSON-Schema-Test-Suite`, `libs/config`, `libs/document`, `libs/idna` and
   `libs/lexical`, and `.local` linked. The plan's `superproject_worktree` does this step.
2. The library's repository, one import commit under the implementer's own identity
   (`CODING-GUIDELINES.md`, chapter 2): copy `source/.` to `libs/json_schema`, `git init -b
   main` there, add every file by path and commit.
3. E2, each task as its section of `plan.md` says. Never put a library that is
   not a registered submodule into the superproject's own checkout.

### The commands

From the superproject worktree's root. The plan writes `$B2` for
`env -u CPATH -u CPLUS_INCLUDE_PATH -u C_INCLUDE_PATH b2 --user-config=.local/user-config.jam`.

| What | Command |
| --- | --- |
| one test, while working on it | `$B2 libs/json_schema/test//<name>` (`regex`, `compiler`, `ir`, ...) |
| native, from scratch | `$B2 -a libs/json_schema/test libs/json_schema/example` |
| native with gcc 15 | `$B2 -a toolset=gcc-15 libs/json_schema/test libs/json_schema/example` |
| wasip2 | `$B2 -a toolset=clang-wasip2 testing.launcher=wasmtime libs/json_schema/test libs/json_schema/example` |
| wasip3 | `$B2 -a toolset=clang-wasip3 testing.launcher=wasmtime libs/json_schema/test libs/json_schema/example` |
| Emscripten | `$B2 -a toolset=emscripten libs/json_schema/test libs/json_schema/example` (never a `testing.launcher`) |
| the numbers oracle's own lane | `$B2 -a libs/json_schema/test//oracle` |
| the five lanes at once | the plan's `lanes libs/json_schema/test` (each lane in its own `--build-dir`) |
| the documentation, from E1.16 on | `$B2 -a libs/json_schema/doc` |
| the lint | `tools/lint/lint.sh --clang-format .local/wasi-sdk/bin/clang-format --clang-tidy .local/wasi-sdk/bin/clang-tidy`, last line `lint: clean` |

Only a build from scratch (`-a`) counts as evidence. A test reading the suite gets it through
`<library>/webcpp/third_party//json-schema-test-suite`, which defines
`WEBCPP_TEST_JSON_SCHEMA_TEST_SUITE` and hands the directory to wasmtime.

## What to verify first

1. Copy `source/` from the proposals revision under test into the test worktree's
   `libs/json_schema` and check the staged copy against that revision. Generate the two fuzz
   files as "What is not in `source/`" says.
2. `b2 -a libs/json_schema/test libs/json_schema/example` ends with no failure, then the other
   lanes and the lint.

## For the reviewer

- **The step budget and the block cap: decided** (owner, 2026-12-15): the specification, the
  design (D5) and the organization's change `boost-regex-target` now say what the code does, a
  search ending at the budget or at Boost.Regex's block cap, whichever comes first. For a repeat of backtracking alternatives such as `^(?:a|ab)*$`, Boost.Regex reaches the cap first
  (about 100 bytes a code point, from about 64 KiB of text natively), whatever finite cap is
  chosen. The code: the emitter writes groups as non-capturing when a pattern has no
  backreference, which avoids it for capturing repeats; the backend states a heap ceiling only
  with exceptions, and without them its patterns are dangerous as `unbounded`.

## Where the code and the specification differ
- **Compile memory.** Boost.Regex takes about 330 global bytes per byte of pattern (about
  21 MiB at `max_length`), and up to 18 allocations for a pattern of the meta-schemas (it was 10 until
  E2.4, when the suite's schemas that refer to the 2020-12 meta-schema first compiled).
- **The feature table's gate** (95 %, at least 30 cases) is provisional.
- **The bignum suite.** One case of `optional/bignum` fails by design under `decimal64_t`; the
  plan's "passes whole" is corrected.
- **`what` of `unsupported_regex` and `dangerous_regex`** is the pattern followed by the reason
  in parentheses, since a diagnostic has no message field.

## Known issues

- **The plan is dated** where it names SRELL or webcpp::regex (E3.4, E5.8, E5.10, E5.20) and in
  E1.4, whose code is superseded by `source/`.
- **lexical, not json_schema:** its `is_regex` checks duplicate group names in quadratic time
  (`(?<a>x)|` 8192 times takes 1.9 s natively). Since E5.21 the budget of work counts it, in a
  compile and in the format `regex`.
- **Not carried:** the work ledgers and measurement programs of the sessions that built E1.
- **GCC 15** needs more than 2 GiB of memory; a local VM of 6 GiB builds every test, `-j3`.

## Decisions pending

Decided since the revival and written into `../design.md` D5: the pluggable regex backend and its
rules, `errc::unsupported_regex = 21` and `dangerous_regex = 22`, the allocation exception with
its ceilings (2026-11-29 to 2026-12-06); and, on 2026-12-16, that `max_schema_depth` bounds a chain of
schemas applied to one value, which a failing `validate` pays the square of. Still pending:

- The owner's go to revive json_schema, and where its canonical repository lives for good (it is
  a local directory beside the superproject's checkout, easy to move).
- An option that accepts a `$ref` to `true` or `false` in draft 4 and OpenAPI 3.0, as other libraries
  may. It is refused and documented (owner, 2026-12-25); the owner would like a way later.
- Unknown formats under 2020-12's `format-assertion`, which annotate for now (owner, 2026-12-23).
  The rest of PD20, and PD21 whole, are agreed (owner, 2026-12-23).
- The plan's "What the owner must decide" is decided: the licences of the meta-schemas and of the
  OpenAPI schema (2026-12-16, 2026-12-22), Bowtie's version (2026-12-23), the benchmark's missing
  licence and its pins (2026-12-24), and the pins of Hyperjump and Corvus (2026-12-25).
- Agreed by the owner on 2026-12-25, and no longer pending: the amendments A1 and A2, PD1's split of
  the messages between E1 and E3, and a limit of the work of a whole validation (E5.21).
- Agreed by the owner on 2026-12-27: PD24's rules (the default, what a step is, and what is left of
  an outcome at the limit), with a `work` for user keywords, as formats have.
