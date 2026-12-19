# MSVC fixes

Local evidence for the fixes of the first MSVC lane of the Wire mission,
on branch `wire/m-bencode` on top of `9fd6ce9`. Nothing is pushed. Paths
in the environment files start at `$WIRE`, the local mission workspace.
MSVC itself has not run this revision: the rerun on the Windows lanes is
pending. What this record says about MSVC comes from that first lane's
logs or from reasoning about the two compilers, never from a run of this
revision.

## The lane

The lane built the proposals tree of `15916e6` with Boost 1.93.0 for x64
in debug: `/W4 /WX /std:c++23preview /MDd /EHs`, so `_ITERATOR_DEBUG_LEVEL`
is 2, no `/utf-8`, so sources are read as code page 1252, and a second
pass with exceptions off, which adds `_HAS_EXCEPTIONS=0`. Bencode passed
30 of 62 tests and none of the nine examples with MSVC 14.3 (Visual Studio
2022 17.14, cl 19.44), and 45 of 62 tests and four examples with MSVC 14.5
(Visual Studio 2026, cl 19.52). Three warnings in headers that almost every
program includes explain most of it; the rest were test counts and one
library defect.

## Findings and fixes

Line numbers of the lane are those of `15916e6`.

| Finding | MSVC | Where | Cause | Fix | Commit |
|---|---|---|---|---|---|
| A1 | 14.3 | `detail/reader.hpp:613`, C4127 | `consume()` tested the template constant `Index` in a plain if | `inside_one_string()`, false for the index reader through `if constexpr`; `consume()` calls `payload()` through `string_fragment()`, never inlined, in an `if constexpr` branch | `6a7fd65`, `e20f986` |
| A2 | 14.3 | `detail/reader.hpp:361`, C4127 | `payload()` tested `Structural && key_` | `if (key_)` with an `if constexpr (Structural)` branch | `6a7fd65` |
| A3 | 14.3, 14.5 | `detail/integer_projection.hpp:50`, C4018 | an unsigned value compared with the signed maximum of `std::int64_t` | the bound is `std::uint64_t{INT64_MAX}` | `8a0a647` |
| A7 | 14.3, 14.5 | `test/wire_mapping.cpp:163`, C4459 reported in `wire/project.hpp:113` | the Wire core's local `seen` hid the test's global `seen` | the test's global is `tally` | `4930f6f` |
| C1 | 14.5, both modes | `encoder.hpp:204` | a workspace encoder built a `std::pmr::vector` over the null memory resource; MSVC's checked iterators make the constructor allocate a proxy, so the constructor threw `std::bad_alloc` and `test/output.cpp` and the `dht` example ended with status 3 | the vector is an optional built on the first key that needs owned storage | `83e82cf`, `65baa48` |
| C2 | 14.5 | `test/pmr.cpp:67`, `test/views.cpp:243` to `267` and `348` to `358` | exact counts included the proxies of the index vector and of every move of a document | [`test/bookkeeping.hpp`](../../source/test/bookkeeping.hpp) measures the proxy once, as the tests of Codecs, Document and Trystero do, and the meters leave it out | `14a668e` |

The other patterns of the lane were searched in the whole library:

- C4702 (code after an `if constexpr` branch that returns): every
  `if constexpr` chain was checked. `finish_bytes()` returned from its
  structural branch and went on with the strict path, which MSVC reports
  as unreachable code in the structural instantiation, as the lane did for
  the same pattern in other libraries. The lane never reached code
  generation for that instantiation, because A3 stopped every program that
  uses `basic_parser` first. The strict path is now the else branch
  (`6a7fd65`). The other chains have no code after a returning branch.
- C1 in the index: `build_index` constructed the index's
  `std::pmr::vector` outside the reader's handling of `std::bad_alloc`, so
  a resource that cannot supply the proxy made `parse_view` and
  `inspect_view` throw instead of returning `allocation_failure`. The lane
  ended `test/pmr.cpp` (a one-byte arena) and `test/views.cpp` (the null
  resource) with status 3 with exceptions on. `index_builder::build` now
  constructs the vector and reports that failure as `allocation_failure`
  at offset 0 in the index stage (`6ea8571`). Caller slots still construct
  no vector.
- C1 in the serializer: its encoder built the key vector over the default
  resource, so constructing a `serializer` asked the default resource for a
  proxy. With the lazy vector it asks nothing before its first nonempty key.
- C2 in `test/borrowing.cpp`: its meter prints the index's requests without
  asserting them. It leaves the proxy out too, so that it prints the same
  numbers everywhere.
- D: `test/allocation.cpp` replaces the global operator new and measures
  only value view operations, which request nothing of any resource. Its
  new fixed storage checks also count a default resource, because under
  `/MDd` `new_delete_resource()` lives in the runtime DLL and does not
  call the replaced operator new.
- No instance of C4333 (no shift on a one-byte template type), C5030 (no
  `[[gnu::...]]` attribute), C4996 (no `getenv`), B (`test/allocation.cpp`
  already uses `_aligned_malloc` and `_aligned_free` on Windows) or E (every
  source is ASCII and no `u8` literal exists). The front end of the lane
  compiles every program completely and reported no other C4456 or C4459
  in Bencode; the names this revision adds were checked against the locals
  of the Bencode, Wire, Codecs, Config and Secure headers.

## Guarantees pinned by new tests

- [`test/output.cpp`](../../source/test/output.cpp) `fixed_storage()`
  writes nested objects through an `encoder_workspace`, reports
  `workspace_exhausted` for a key that does not fit and constructs a
  `serializer`, with a counting default resource that must see no request,
  proxies included. `lazy_keys()` writes a keyless document through an
  encoder over the null memory resource, checks that a nonempty key then
  gives `allocation_failure` when exceptions are on, and counts exactly one
  block for the first nonempty key of a growable encoder.
- [`test/pmr.cpp`](../../source/test/pmr.cpp) `fixed_storage()` builds,
  moves and reads documents over caller slots and frames with a counting
  default resource that must see no request.
- [`test/allocation.cpp`](../../source/test/allocation.cpp)
  `fixed_storage()` checks the same fixed paths against the replaced
  global operator new and a counting default resource.

On the old code with MSVC the encoder checks fail: the workspace encoder
throws from its constructor, and the serializer and the growable encoder
ask for a proxy when they are built. The fixed index paths built no
vector before either; the checks keep them so. Elsewhere every check
passes on the old code too, because no other standard library allocates
when a container is built.

## Reasoning about MSVC

- 14.3 reports C4127 for a plain if whose condition contains a template
  constant; 14.5 did not. No plain if in the library tests a template
  constant now (searched for every non-type template parameter).
- A parameter read only in a discarded `if constexpr` branch, as the input
  of `inside_one_string()` in the index reader, draws no C4100:
  `open_item()`'s `type` had that shape at `15916e6` in every event reader
  and neither version reported C4100 anywhere.
- With exceptions off, `WEBCPP_BENCODE_NO_EXCEPTIONS` removes the new try
  blocks, and a failing resource ends the program as any allocation does.
- The proxy is two pointers, 16 bytes at an alignment of 8 on x64. No
  block of the library has that size and alignment: index records come in
  multiples of 12, 20 or 40 bytes and saved keys have an alignment of 1.
- Remaining limit: a growable index or an engaged key vector still asks
  its resource for a proxy each time it moves, inside a noexcept move
  constructor. An arena exhausted exactly then ends the program in an MSVC
  debug build; release builds and other standard libraries never request
  it. The guide now says so for the index.
- The diagnostic of an index resource that cannot even supply the proxy
  has offset 0 and consumed 0. Elsewhere the same resource fails at the
  first record: Apple Clang reports offset 0 with consumed 1 for an
  integer or container root and 2 for `3:abc`, before and after these
  changes.

## Lanes

[lanes.csv](lanes.csv) lists the B2 lanes run on the tree of `e20f986`:
debug builds of the Bencode tests and examples in both exception modes,
with Config and Secure from their lint branches (`a0a2954`, `2bb3cb1`) and
the Wire headers of `9fd6ce9`. Every lane passes every applicable
registration. A seventh run built the native lane with GCC 14 and
`_GLIBCXX_DEBUG`, whose safe iterators check invalidation as MSVC's
checked iterators do; it passes too. The same six lanes also passed on
`83e82cf`. Outside B2, Apple Clang with AddressSanitizer,
UndefinedBehaviorSanitizer and libc++'s debug hardening built 23 of the 24
runtime test programs of the same tree in both modes, all but the
allocation probe, which replaces the operator new that AddressSanitizer
intercepts, and all of them passed. B2 built the manual on a git checkout
of the same tree: the documentation check, the strict MrDocs reference,
the Asciidoctor conversion and the rendered check passed.

The lint ran as in the [lint qualification](../lint/README.md), with the
Config and Secure lint branches in the lint root: clang-tidy of wasi-sdk
34 over 68 translation units with every command, clang-format, the
pattern rules of `lint.sh`, `tools/lint/rules.py` and Pyright 1.1.414. It
reports no finding.

## Release comparison

`compare.sh` built the benchmark of three trees with Apple Clang 21.0.0,
`-std=c++23 -O3 -DNDEBUG`, section garbage collection, Boost 1.93.0, the
same inputs and the same Wire headers, verified every build, and ran the
timing program of each tree once per round in rotating order, one process
at a time. base2 is a second build of the base, so its ratios show the
noise of the host, an Apple M5 Max shared with a virtual machine and other
builds.

| Comparison | Trees | Rounds | One-minute load |
|---|---|---:|---|
| [1](comparison-1.md) | base `9fd6ce9`, final `65baa48`, base2 `9fd6ce9` | 31 | 19.45 to 120.47 |
| [2](comparison-2.md) | base `9fd6ce9`, final `e20f986`, base2 `9fd6ce9` | 31 | 14.63 to 16.11 |
| [3](comparison-3.md) | base `9fd6ce9`, final `e20f986`, base2 `9fd6ce9` | 31 | 15.65 to 32.92 |

At `65baa48`, `parser_for_64` on the binary input, 4,096 fragments of 64
bytes, took 12 percent longer than the base (ratio 1.121, base2 1.019).
Three other comparisons, not archived here, showed 1.088 at `83e82cf`,
1.122 at `65baa48` and 1.066 at `65baa48` with 64-byte function and loop
alignment, with base2 at most 1.031. The if constexpr branches had let Apple Clang inline
`payload()` into `consume()`, which then no longer inlined into its
callers. `e20f986` reaches it through `string_fragment()`, never inlined.
In comparisons 2 and 3 that row is 1.019 and 1.004 (base2 1.001 and
1.003). Every row of comparison 2 is within noise by `compare.py`'s rule,
and so is every row of comparison 3 but one faster: the fixed index,
`view_fixed`, is 13 to 16 percent faster on the small and binary inputs
in all three comparisons. The other overall ratios of the final tree lie
between 0.937 and 1.164, those of base2 between 0.877 and 1.030. The
extremes are a row of about 70 nanoseconds, measured four calls to a
batch with a clock tick of 42 nanoseconds, so its median moves in steps
of about 10 nanoseconds (binary `view` was 1.000 in comparison 2 and
1.164 in comparison 3, and base2 0.877 and 1.000), and `serializer_64` on the
binary input, 1.048 and 1.044, which was 0.996 at `65baa48`, before a
change that touches only the reader, so it follows code placement rather
than the encoder. Heap calls and peak bytes are identical in every row of
every comparison.

The release programs of base and final have 333 functions in common, and
[305 are identical](disassembly.txt) instruction for instruction, field
offsets and immediates included; [disasm.py](disasm.py) normalizes only
what depends on where the linker placed code and data. All 65 reader
functions are identical, and `string_fragment()` has the instructions of
the base's `payload()`. The 28 that differ are the encoder's key storage (`grow()`,
`retain()` and the destructor) and the encoder and serializer functions
whose member offsets moved with it, the callers that inline them
(`serialize`, the Codecs encoder and the Wire output traversal), the
index builder's `build()`, `build_index` and one `parse_view`, and
benchmark drivers whose inlining followed those changes.
