# Work in progress: task E1.10, the compiler

These files are the uncommitted work of task E1.10 (`plan.md`, "Task E1.10: The compiler: the
plan, its lowering, and its text"), on top of the snapshot in `../source/` (branch `e1`, commit
`80c3b69`). They were first written on the library's branch `e1-compiler`. A second pass on
2026-11-30 continued them while task 1.4 was blocked; "How far it got" says what it did. Each
file is whole; copy the tree over a checkout of `../source/` to apply it.

## What each file holds

| File | State | What it holds |
| --- | --- | --- |
| `include/webcpp/json_schema/detail/compiler/opcode.hpp` | new, complete for E1 | `enum class opcode` with values 0 (`ret`) to 27 (`loop_contains`), each enumerator's Doc Comment saying how it reads `flags`, `small`, `a` and `b`; `opcode_name`, the names `explain` writes (`not` for `not_`) |
| `include/webcpp/json_schema/detail/compiler/plan.hpp` | new, complete for E1 | `no_block`, `no_location`, `flag_bit`; `instruction` (`op`, `flags`, `small`, `a`, `b`, `location`), `block` (`first`, `count`, `node`, `flags`), `keyword_location` (`keyword`, `node`); `plan<Traits>` with its tables `code`, `blocks`, `locations`, `operands`, `regexes` and `root_block`, every table a `std::vector` over the traits' allocator rebound (`std::pmr::vector` with the default traits) |
| `include/webcpp/json_schema/detail/compiler/compile.hpp` | new, complete for E1 | `plan_index(size, added, max_size)`, the one check of a table's size; `lowering<Traits>`: blocks reserved on first reach and lowered in that order, so the block table is the breadth-first queue (no recursion); one helper per row of the plan's lowering table (`lower_type`, `lower_constants`, `lower_bound`, `lower_count`, `lower_unique`, `lower_pattern`, `lower_required`, `lower_list`, `lower_subschemas`, `lower_conditional`, `lower_properties`, `lower_items`, `lower_contains`); fused keywords lowered once where the first stands; `type_guard` before each one-type keyword; each pattern compiled once per distinct text through the traits' regex policy (an ordered map, never a hash), a refusal returned as `errc::invalid_regex` with `where` the keyword's pointer (plus the member's name for `patternProperties`) and `what` the pattern; `compile_plan(document, allocator, options)` |
| `include/webcpp/json_schema/detail/compiler/explain.hpp` | new, complete for E1 | `explainer<Traits>` and `explain(document, plan, resource)`: a header line per block (`block <n> <resource URI>#<pointer>`), then a line per instruction (index, opcode name, operands in words, ` ; ` and the keyword's absolute location) |
| `test/compiler_test.cpp` | new | the plan's three cases as written (assertions guarded by type, blocks in breadth-first order, a bad pattern refused by place), then an `explain` golden for every row of the lowering table that those three leave unpinned |
| `test/compiler_throw_test.cpp` | new | `plan_index` at both limits, 2^32 - 1 and a vector's `max_size()`, each raising the same `std::length_error`; `compile_plan` checking each table against its own `max_size()`, with an allocator whose vectors of instructions hold four; built without exceptions, the program ends |
| `test/Jamfile` | the snapshot's, with six lines appended | `webcpp.headers-alone json_schema : ../include : json_schema/detail/compiler/*.hpp ;`, `webcpp.run compiler : compiler_test.cpp ;`, then a comment, `webcpp.run compiler_throw` (`<exception-handling>on`) and `webcpp.run-fail compiler_without_exceptions` (`<exception-handling>off`, `WEBCPP_TEST_JSON_SCHEMA_CALL=1`) |
| `meta/include-boundaries.json` | the snapshot's, with one object added | `detail/compiler/*.hpp` must not include `boost/locale`, `webcpp/regex`, `srell`, `boost/url`, `webcpp/lexical` |

## How far it got

### The first pass, 2026-10-12

Measured in a scratch copy of the superproject that still carried webcpp::regex (the
snapshot's dependency until task 1.4 is redone), from scratch (`b2 -a`): native (Apple clang
21), `b2 libs/json_schema/test` passed, 76 tests; wasip2 (wasi-sdk 34, wasmtime 47),
`test//compiler` passed.

### The second pass, 2026-11-30, while task 1.4 is blocked

The setup was a superproject worktree from `main` (`b6316ce`), with `libs/json_schema` assembled
from `../source/` with this tree copied over it, and a `user-config.jam` of that worktree's own
registering wasip2 (wasi-sdk 34). Since webcpp::regex was never published, the worktree replaced
`regex/webcpp_regex.hpp` with a **temporary stub** that satisfies `regex_policy` and refuses
unbalanced parentheses, dropped `/webcpp/regex//regex` from `build.jam`, and left `regex_test` out
of `test/Jamfile`. None of the three is in this tree, whose `test/Jamfile` keeps
`webcpp.run regex`. Group 0's `config.hpp`, `build.jam` and `config_all_off` changes were not
needed to build and were not made.

- **Goldens.** Every row this README listed as unpinned has an `explain` golden, written from
  the plan's lowering table before the program's output was read: `const`, `enum`,
  `multipleOf`, `minimum` and the exclusive bounds, item and property counts, `uniqueItems`
  (`true`, and `false` lowering to nothing), `dependentRequired`, `anyOf`, `oneOf`, `not`,
  `if`/`then`/`else` (all three; `if` and `else` with the blocks in source order; without
  `else`; `then` and `else` without `if` lowering to nothing), `patternProperties` and
  `additionalProperties` (with `properties`, and each alone), `propertyNames`,
  `dependentSchemas`, `prefixItems`/`items` (both, each alone), `contains` (the defaults, both
  bounds; `minContains` and `maxContains` without `contains` lowering to nothing). The
  accepted `pattern`'s words, a union of types and several `required` names are pinned too.
  One golden failed on the program: `dependentSchemas` (below). Every other golden was then
  seen failing against planted defects (renamed opcodes, joins with other separators,
  `uniqueItems: false` lowered, `then` and `minContains` lowered without their partner), each
  reverted.
- **The lint, on these files.** wasi-sdk 34's `clang-format` and `clang-tidy` (23.1.0) report
  nothing on the four headers and the two tests. clang-tidy ran with the lint's native flags
  (`--target` of the host, the macOS SDK, `-DBOOST_UNORDERED_DISABLE_NEON`), on each test, its
  twin without exceptions, and a translation unit of each header alone. The fixes: nested
  conditional operators replaced (`bound_opcode`, `if` chains), trailing commas as
  `readability-trailing-comma` wants them (the type names one per line, a comment naming each
  bit), a `const`, `child_of` no longer `noexcept` (`std::get` can throw), two Doc Comments
  that left `*/` alone on a line. Of this README's earlier points: designated initializers
  that skip members are not reported (every member of `instruction`, `block` and
  `keyword_location` has a default initializer, as the guidelines' chapter 9 wants), no
  function passes a cognitive complexity of 25, and the `NOLINT` on `opcode::not_` stays, as
  `ir/keyword.hpp`'s `not_` has it, its reason in the Doc Comment above.
- **A defect the new test found.** `lowering`'s constructor built its tables from the byte
  allocator by implicit conversion, which an allocator with an `explicit` converting
  constructor (allowed, and what the tests' `recording_allocator` has) refuses; each table is
  now built from the allocator rebound explicitly, as the IR does.
- **The runs, from scratch** (`b2 -a`, the whole test directory):
  - native (Apple clang 21): exit 0, 80 compiles, 77 `**passed**`, 3 `failed-as-expected`
    (`equal_without_exceptions`, `deep_copy_without_exceptions`,
    `compiler_without_exceptions`);
  - wasip2 (wasi-sdk 34, wasmtime 51): exit 0, the same 77 and 3.

  77 is the snapshot's 71, plus this task's 5, less `regex` (left out), plus `compiler_throw`
  and `compiler_without_exceptions`.
- **A review** by a fresh agent of the diff against the plan and the spec found no
  contradiction between a golden and the table; its coverage points and nits were applied, and
  the decisions are recorded below.

Differences from the plan's sketch, each deliberate and to keep:

- `compile_plan` takes the compile options as a third argument (default `compile_options()`),
  since it reads `regex_step_budget`; the plan's sketch passed only the allocator.
- The plan's tables are `std::vector` over the traits' allocator, not `std::pmr::vector`, so a
  traits type with another allocator works; with the default traits they are the same type.
- `loop_properties`'s name table is sorted by the names' bytes, so the VM can find a name by
  binary search; the pattern table keeps source order.
- `explain` writes `loop_dependent_schemas`'s operands as the table names them, (name, block)
  pairs: `loop_dependent_schemas b 1 a 2`. The first pass wrote only the blocks.
- A table past 2^32 - 1 entries (2^32 - 1 is `no_block` and `no_location`), or past the most its
  vector holds, raises `std::length_error` ("webcpp::json_schema: a plan is full") through
  `boost::throw_exception`, an end of the program without exceptions: the owner's decision of
  2026-11-30, which keeps `std::length_error` and asks that a 32-bit target such as wasm32
  raise the same one when it reaches its own most entries. `plan_index` takes the smaller of
  2^32 - 1 and the table's `max_size()`, and `compile_plan`'s Doc Comment states it.

## What is missing before E1.10's commit

1. **Task 1.4 first.** The boundary object above names `webcpp/regex` and `srell`; after the
   redo it names `boost/regex` instead, as every other object of the file does then. The
   compiler reaches the policy only through its concept, so the goldens should not change; the
   whole test directory runs again with the real policy and `regex_test`.
2. **The other lanes:** wasip3, Emscripten and gcc-15, from scratch (`lanes
   libs/json_schema/test`, `plan.md` "Global Constraints"). gcc-15 will be the first build of
   these files with GCC.
3. **The full lint** (`lint_clean`), which needs the wasip3 and emscripten toolsets registered:
   only the two rules above ran, on these files, natively.
4. **The commit**, as the plan's Step 5 writes it, with `test/compiler_throw_test.cpp` added to
   its file list, then E1.11.

## Owner decisions for E1.10

- Keep `assert_const` without operands. Only `assert_enum` prints a count.
- Use the keyword precedence in the lowering table for a fused instruction's
  displayed location. Update the compiler and its expected output for reversed
  member order, including `items` before `prefixItems`.
- Render each property name in `assert_required` and `loop_dependent_schemas`
  as a JSON string. Update their expected output and cover empty names, commas,
  spaces, quotes and backslashes.
