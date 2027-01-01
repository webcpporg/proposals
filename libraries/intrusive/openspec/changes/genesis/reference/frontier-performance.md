# What an external frontier costs

The [Bitcoin example](source/example/intrusive/examples/bitcoin/bitcoin_frontier.cpp) binds a reduction to
the application's slot array. It gives three names to one C++ type. The bare
binding accepts any compatible rules. The options select the count and rules.
The [example alias](source/example/intrusive/examples/bitcoin/frontier.hpp) supplies both.
[Compile-time checks](controls/frontier_probe.cpp) require the types to agree.
The driver exposes `source/example` only while compiling the example clients.
The structural include probes omit it. Intrusive installs none of these
example headers. This experiment asks whether those names leave a trace
in a release binary and how the reduction, caller and provider affect the
result.

## Which tree the alias selects

The Bitcoin example selects [`basic_incremental_tree`](source/include/webcpp/intrusive/incremental_tree.hpp)
with a bound `reduction`. The compiler resolves the binary topology,
append-only growth, retention of completed subtree roots and one external
slot per height. The selected type is `basic_frontier` itself. No extra
object holds those options. At run time the number of leaves still
determines which slots are occupied and which pairs to hash. For example,
after thirteen leaves, three roots cover eight, four and one identifiers.

The [compile-time checks](controls/frontier_probe.cpp)
require this type to match both ways of naming the frontier directly. A
mismatch must stop the build before timing starts. The three measured
clients retain their original names so that a reader can compare
successive runs. The two additional header probes measure the compile
and link cost of including `basic_tree.hpp` and `incremental_tree.hpp`
separately. Every probe uses the same level-count expression.

The [compiler dependency comparison](evidence/frontier-client-dependencies.log)
records 70 local input sets for the measurement, audit and layout programs.
The incremental tree uses the same span of optional slots as the postorder
forest. A binary carry is common to both. Choosing a level layout makes
one slot addressable per height. When a carry succeeds, the reduced
materialization retires lower peaks. The postorder layout would retain
the leaf and every parent completed by that insertion. The tree comparison
below keeps the layout and input stream fixed.

## What reached the machine code

On this Linux x86-64 build, each compiler emitted identical instructions for
the three spellings across all eight entry points. Each standalone executable
and each measurement shared object's `.text` section also matched the other
two within the same compiler. This is evidence for the chosen specialization.
A new rules object, backend, compiler or target can give a different result.

The [small executable](controls/frontier_client.cpp) prints the independently
checked five-leaf root. The measured shared objects expose three fixed harness
functions and retain all operations. Section garbage collection removes unused
code from the executable. The following sizes are the executable's `.text` in
bytes. See the [clients](evidence/frontier-clients.csv) for stripped file sizes,
compile CPU time and both code fingerprints. See the
[rebuild comparison](evidence/frontier-rebuild.csv) for a second build.
Direct [byte comparisons](evidence/frontier-bytecheck.log) checked the 40
extracted code sections with `cmp`.

| Model | GCC bytes | Clang bytes |
| --- | ---: | ---: |
| `canonical` | 29,596 | 20,955 |
| `options` | 29,596 | 20,955 |
| `alias` | 29,596 | 20,955 |
| `member` | 29,692 | 20,955 |
| `append` | 28,913 | 20,939 |
| `static` | 29,502 | 21,035 |
| `observed` | 30,031 | 20,699 |
| `direct` | 37,710 | 15,675 |
| `bear` | 21,106 | 13,362 |
| `bear_direct` | 19,698 | 8,178 |

For `member` relative to `alias`, GCC changed the code fingerprints
and Clang matched both code fingerprints. The direct Boost.Hash2 variant retained
8,114 more executable bytes on GCC and 5,280 fewer on Clang than `alias`.
The `bear` client retained 1,408 more bytes on GCC and 5,184 more on Clang than `bear_direct`.
These differences apply to total retained code in this small executable.
They cannot be assigned to one operation, nor do they establish relative
running time.

The [disassembly counts](evidence/frontier-code.csv) describe only the
instructions inside the named entry point. The [GCC listing](evidence/frontier-gcc.log)
and [Clang listing](evidence/frontier-clang.log) include callers and jump
destinations. Two instructions printed on the same line have the same ordinal
in separate bodies. They need not have the same meaning. The columns below
count static instructions, conditional jumps and explicit call sites in
`probe_reduce`. A call in a loop can run many times. Inlining can increase
the count while removing a call. The compiler's own-frame estimate excludes
transitive stack use and can include the slots.

| Model | GCC counts | Clang counts |
| --- | ---: | ---: |
| `alias` | 76 / 6 / 3 | 82 / 4 / 2 |
| `member` | 65 / 3 / 3 | 82 / 4 / 2 |
| `append` | 235 / 23 / 4 | 80 / 4 / 2 |
| `observed` | 84 / 6 / 3 | 65 / 2 / 2 |
| `direct` | 70 / 6 / 3 | 63 / 2 / 2 |
| `bear` | 76 / 6 / 3 | 82 / 4 / 2 |
| `bear_direct` | 70 / 6 / 3 | 63 / 2 / 2 |

The effect of inlining is visible even for the two-child operation.
On GCC `probe_pair` contains 99 instructions in the example alias and
1,365 with the direct Boost.Hash2 provider. Clang emitted 36 and 33.
The short entries call separately emitted code. The independent call
audit below checks the actual provider work.

The [header probes](evidence/frontier-headers.csv) include one structural
header, evaluate `required_levels(argc)` and run the result. Each compiler
produced one common executable code fingerprint across its seven probes.
Median compile-and-link CPU times include tool startup. A warmup and three
recorded builds in alternating order describe this host only.

| Header under `webcpp/` | GCC ms | Clang ms |
| --- | ---: | ---: |
| `intrusive.hpp` | 3,640.4 | 4,162.1 |
| `intrusive/algorithm.hpp` | 3,138.0 | 3,183.3 |
| `intrusive/algorithm/compute_root.hpp` | 2,204.0 | 2,282.0 |
| `intrusive/basic_tree.hpp` | 2,603.3 | 2,808.2 |
| `intrusive/frontier.hpp` | 2,108.4 | 2,431.8 |
| `intrusive/frontier_traits.hpp` | 1,867.3 | 2,206.6 |
| `intrusive/incremental_tree.hpp` | 2,435.2 | 2,437.9 |

## What the benchmark executes

The inputs are precomputed 32-byte identifiers, encoded little endian
starting at one. The [example rules](source/example/intrusive/examples/bitcoin/merkle.hpp)
combine siblings in order with two rounds of SHA-256 and distinguish
artificial duplicates from equal real siblings. The reduction and the
caller-owned slots always come from the same Intrusive headers.

| Model | Client choice |
| --- | --- |
| `canonical` | Explicit `basic_frontier` with example rules and a native-size count |
| `options` | `frontier` with separate options for rules and count |
| `alias` | `webcpp::intrusive::examples::bitcoin::bitcoin_frontier` and the free `compute_root` |
| `member` | `assign_range` followed by the member `root` |
| `append` | Member `append_range` on a fresh binding followed by `root` |
| `static` | Stateless functions implementing the same example rules |
| `observed` | Stateful Boost.Hash2 provider with an external counter |
| `direct` | Direct Boost.Hash2 calls with a matching result copy and cleanup |
| `bear` | Example provider selecting the WebCPP.Hash BearSSL backend |
| `bear_direct` | BearSSL C API with the same canary check, result convention and cleanup |

The direct providers isolate the cost of calling a particular backend within
the same reduction. Both controls still contain the C++ frontier and client
rules. Compare `alias` to `direct` and `bear` to `bear_direct` to isolate
the provider choice. The [separate C17 comparison](tree-comparison.md)
implements insertion and finalization entirely in C and compares that
program with the C++ tree.

## Working memory and retained state

With a native 64-bit count and 20 addressable levels, a commitment uses
33 bytes and an optional slot uses 34. The caller reserves 680 bytes for
the slots. The ordinary binding occupies 24 more bytes, making 704 bytes
for the live reduction state at one million leaves. The instrumented
binding also stores a pointer to three counters. The
[layout matrix](evidence/frontier-layout.csv) identifies the iterator,
standalone rules type, backend engine and streaming hasher separately.

At one million leaves the input corpus alone occupies 32,000,000 bytes.
The benchmark owns it. A streaming client can release each input once
accepted. Object sizes neither predict peak process memory nor describe
the memory reserved by a WebAssembly runtime. The separate level controls
measure layout and checked sizing on [native](evidence/levels-native.csv),
[WASIp2](evidence/levels-wasip2.csv), [WASIp3](evidence/levels-wasip3.csv)
and [Emscripten](evidence/levels-emscripten.csv).

## Provider calls, cleanup and allocation

The [untimed audit](controls/frontier_audit.cpp) uses the WebCPP.Hash
allocation counter and WebCPP.Secure wipe recorder. Positive controls
check a C allocation and a C++ allocation. Each run prepares the input
before counting, checks every erased byte and checks lengths for the first
16 wipes. The observer and linker wrappers stay outside the timed binaries.

The [100 audits](evidence/frontier-audit.csv) cover 1, 2, 5, 65,537 and
1,000,000 transactions with each compiler and client. At one million leaves,
1,000,007 real or duplicated pairs require 2,000,014 SHA-256 invocations.
The stateful provider observed 3,000,021 fields totaling 96,000,672 bytes.
The two BearSSL variants used linker wrappers to check the sequence
`init, update, update, out, init, update, out` for every pair, both 32-byte
children and the first digest as the second input. The C header maps the
SHA-256 update to `br_sha224_update`. Empty observation fields in the CSV
indicate clients without counters.

At that size the checks recorded 6,000,042 wipes with Boost.Hash2 and
4,000,028 with BearSSL. Each hash wipes the initial and active contexts.
Boost.Hash2 also clears the native digest object after copying its bytes.
The audit found no failed wipe or internal allocation during the successful
reductions tested. The test cannot count every compiler-generated temporary
or guarantee anything about unrelated callbacks.

A separate [fault-injection program](controls/frontier_errors.cpp) exercises
initialization, update and finalization failures with and without exceptions.
After a failed carry the first identifier and its iterator remain valid.
A retry performs two initializations, three updates and two finalizations.
The [gcov report](evidence/frontier-faults-gcov.csv) covers structural
headers reached by this program alone. It excludes the example and backend headers. See
[the control log](evidence/frontier-errors.log) and [validation instructions](validation.md).

## Elapsed time and CPU time

The [raw samples](evidence/frontier-samples.csv) and
[summary](evidence/frontier-summary.csv) cover 16 workloads per client
and compiler, for 6,440 timed batches. A warmup precedes each workload.
Each batch measures a fixed number of repetitions, then compares the
result, mutation bit, traversal checksum and any instrumented call counts.
The order rotates and reverses between trials. Within a compiler the clients
share the same input buffer. Both compilers are exercised in alternating order.

At one million leaves each batch contains a single full reduction. The
table shows the median wall and process CPU times in milliseconds for seven
batches. The raw CSV gives each timing. The nearest-rank p95 for seven
observations equals the maximum. All smaller workloads have 21 observations.

| Model | GCC wall | GCC CPU | Clang wall | Clang CPU |
| --- | ---: | ---: | ---: | ---: |
| `canonical` | 1,687.40 | 764.81 | 1,815.45 | 761.40 |
| `options` | 1,437.39 | 775.02 | 1,578.71 | 729.78 |
| `alias` | 1,606.16 | 768.28 | 1,793.63 | 734.36 |
| `member` | 1,747.68 | 768.09 | 1,818.45 | 748.87 |
| `append` | 1,495.67 | 771.08 | 1,805.61 | 741.80 |
| `static` | 1,436.82 | 761.87 | 1,798.94 | 735.19 |
| `observed` | 1,287.92 | 779.69 | 1,791.99 | 736.45 |
| `direct` | 1,258.95 | 756.26 | 1,709.22 | 712.12 |
| `bear` | 1,488.03 | 782.34 | 1,879.13 | 782.92 |
| `bear_direct` | 1,869.42 | 773.89 | 1,813.34 | 762.21 |

Even clients with identical code returned different elapsed times. For
example, the three Clang spellings of the same type ranged from 729.78
to 761.40 ms of median CPU time. Treat such differences as run variation.
In particular, these observations cannot establish a fixed percentage cost
for a backend wrapper.

The timings below report median process CPU nanoseconds per operation for
the example alias. A leaf wraps an identifier and initializes the flag.
A pair folds two identifiers. Fill leaves the prefix ready for more input.
Finish works on a retained prefix. The timed loop excludes the additional
root check after a fill.

| Operation | Leaves | GCC CPU ns | Clang CPU ns |
| --- | ---: | ---: | ---: |
| `leaf` | 1 | 1.17 | 1.37 |
| `pair` | 2 | 716.92 | 686.97 |
| `fill` | 5 | 2,172.96 | 2,109.34 |
| `finish` | 5 | 2,151.09 | 2,065.61 |
| `reduce` | 5 | 4,371.77 | 4,341.95 |
| `walk` | 13 | 5.05 | 7.88 |
| `reverse` | 13 | 3.29 | 4.26 |
| `roots` | 13 | 5.03 | 7.80 |
| `reduce` | 65,537 | 49,790,000.00 | 47,926,000.00 |

A traversal visits `popcount(leaf_count)` live peaks. To measure the effect
of occupancy, a [separate experiment](controls/frontier_iteration.py)
disables only the consecutive-level fast path in a private copy of the
iterator. The [scan samples](evidence/frontier-adjacent.csv) cover two
variants, two compilers and seven counts. Each reported number is the
median CPU time per forward scan in nanoseconds over 21 batches.

| Leaves | Peaks | GCC mask | GCC adjacent | Clang mask | Clang adjacent |
| --- | ---: | ---: | ---: | ---: | ---: |
| 1 | 1 | 1.44 | 2.29 | 4.66 | 3.96 |
| 13 | 3 | 7.23 | 5.02 | 11.77 | 7.80 |
| 31 | 5 | 13.41 | 5.41 | 18.58 | 6.96 |
| 4,095 | 12 | 35.06 | 9.52 | 43.34 | 12.07 |
| 4,097 | 2 | 4.12 | 4.22 | 8.12 | 7.08 |
| 65,535 | 16 | 47.21 | 12.73 | 57.50 | 14.89 |
| 65,537 | 2 | 4.01 | 4.22 | 8.13 | 7.01 |

For 65,535 leaves every one of 16 levels is occupied. The mask-only
and adjacent-level checks took 47.21 and 12.73 ns on GCC,
and 57.50 and 14.89 ns on Clang, respectively. For 65,537 leaves
just two levels are occupied. GCC measured 4.01 and 4.22 ns in that case.
This control isolates one iterator decision. It does not predict hashing
throughput.

## Reproduce the results

The host was Linux x86-64 on an Intel Xeon Platinum 8573C. GCC 14.2 and
Clang 24 (revision `f718ebe873411a562ef6e5c27da36d75b7aaec98`) used
libstdc++, Boost 1.93 and GNU ld 2.44. The [build driver](controls/frontier_build.py)
uses `-std=c++23 -O3 -DNDEBUG -fPIC`, hidden symbols, function and data
sections, linker garbage collection and no link-time optimization. The
[loop harness](controls/frontier_loops.cpp) occupies a separate translation
unit. Only `measure`, `dimensions` and `make_corpus` are dynamically visible.
The timing process was bound to logical CPU 4 in a guest with a four-CPU
quota. Other builds ran concurrently in the same guest. Wall time includes
descheduling and throttling. CPU time still reflects frequency and cache
contention. Repeat on a quiet machine before attributing a small timing
difference to a source-level abstraction.

The [Python oracle](controls/frontier_measure.py) independently reduces
whole rows with `hashlib`. Preflight includes an empty input, one leaf and
an explicit repeated final identifier. The five-leaf expected digest is
`2740649f88688e32e5e55053398a26bdb9900d6c4f82f5015f80c0775d20e9e7`.
At a million leaves the expected raw root is
`a7ca97d23b1ce3f7afb0db470553ad8ac0f48de32709178a0ff2064d209e7853`.
Neither oracle execution nor input generation enters the timer.

Run `python3 -B controls/frontier_verify.py` from `reference/` to check the
recorded matrices offline, including input hashes, aliases, the independent
oracle, audit totals, image identities and sample order. This check cannot
reconstruct a binary from its digest. To run fresh measurements, prepare a
new work directory. Set `webcpp` to the superproject, `boost_include` to
the Boost headers, `clang_cpp` to the Clang C++ driver and `bearssl` to the
GCC 14 static release archive produced by
`b2 toolset=gcc variant=release link=static third_party//bearssl`. Both
compilers link the same archive with the f8a2f3d/getentropy canary.
Choose another logical CPU if required by the host. For this run the WebCPP.Hash
checkout was based on `020541374a5d4e434c80e26a64277cc207949837` with
local changes. WebCPP.Secure used `08ac734f2a635d87355cd22e499b7fe269ede9b6`
and WebCPP.Config used `e2b883a686cb6f7af9d741075fbcc0d4b6b8e456`.
Compare [dependency fingerprints](evidence/frontier-dependencies.log) and
[local inputs](evidence/frontier-inputs.log) before comparing timings.

```bash
mkdir -p "$work" "$out"
flags=(-std=c++23 -O2 -Wall -Wextra -Werror -Isource/include
       -Isource/example
       -I"$webcpp/libs/hash/include" -I"$webcpp/libs/config/include"
       -I"$webcpp/libs/secure/include" -isystem "$boost_include")
g++ "${flags[@]}" controls/measure_levels.cpp -o "$work/levels"
"$work/levels" > "$out/levels-native.csv"
inputs=("$webcpp" "$boost_include" "$clang_cpp" "$bearssl")
python3 -B controls/frontier_verify.py --inputs > "$out/frontier-inputs.log"
python3 -B controls/frontier_build.py "$work" "${inputs[@]}"
taskset -c 4 python3 -B controls/frontier_measure.py "$work"
python3 -B controls/frontier_assembly.py "$work" "$out"
python3 -B controls/frontier_build.py "$work" "${inputs[@]}" --mode audit
python3 -B controls/frontier_build.py "$work" "${inputs[@]}" --mode headers
python3 -B controls/frontier_report.py "$work" "$out"
taskset -c 4 python3 -B controls/frontier_iteration.py "$work" "${inputs[@]}"
cp "$work/iteration/samples.csv" "$out/frontier-adjacent.csv"
python3 -B controls/frontier_build.py "$work/rebuild" "${inputs[@]}"
python3 -B controls/frontier_identity.py "$work/rebuild" "$out/frontier-clients.csv" \
    "$out/frontier-rebuild.csv"
for image in "$work"/*-*.exe "$work"/*-*.so
do
    objcopy -O binary --only-section=.text "$image" "$work/first"
    objcopy -O binary --only-section=.text "$work/rebuild/${image##*/}" "$work/second"
    cmp "$work/first" "$work/second" || exit 1
done
```

To inspect the code behind an entry point, run `frontier_assembly.py`
with `--all`, then follow the matching numeric targets using
`objdump -d -C -Mintel` on the selected shared object.

## Before and after selecting operational traits

The [previous client sizes](evidence/frontier-previous/pre-operations-clients.csv)
and [entry measurements](evidence/frontier-previous/pre-operations-code.csv)
describe the same ten clients before splitting their layout and storage operations.
The [input fingerprints](evidence/frontier-previous/pre-operations-inputs.log)
identify that earlier source. Across versions, 0 of 40 linked `.text` sections
and 90 of 160 measured entries have the same byte fingerprint.
The table isolates the Bitcoin `alias` client. Read each numeric cell
from the earlier version to the current one.

| Compiler | Entry | Instructions | Conditional jumps | Calls | Identical bytes |
| --- | --- | ---: | ---: | ---: | --- |
| GCC | `reduce` | 76 to 76 | 6 to 6 | 3 to 3 | no |
| GCC | `fill` | 37 to 37 | 4 to 4 | 1 to 1 | no |
| GCC | `finish` | 30 to 30 | 1 to 1 | 2 to 2 | no |
| GCC | `leaf` | 7 to 7 | 0 to 0 | 0 to 0 | yes |
| GCC | `pair` | 99 to 99 | 4 to 4 | 3 to 3 | yes |
| GCC | `walk` | 35 to 35 | 4 to 4 | 0 to 0 | yes |
| GCC | `reverse` | 36 to 36 | 3 to 3 | 0 to 0 | yes |
| GCC | `roots` | 35 to 35 | 4 to 4 | 0 to 0 | yes |
| Clang | `reduce` | 82 to 82 | 4 to 4 | 2 to 2 | no |
| Clang | `fill` | 52 to 52 | 5 to 5 | 1 to 1 | yes |
| Clang | `finish` | 26 to 26 | 1 to 1 | 1 to 1 | no |
| Clang | `leaf` | 7 to 7 | 0 to 0 | 0 to 0 | yes |
| Clang | `pair` | 36 to 36 | 1 to 1 | 1 to 1 | no |
| Clang | `walk` | 34 to 34 | 4 to 4 | 0 to 0 | yes |
| Clang | `reverse` | 34 to 31 | 2 to 2 | 0 to 0 | no |
| Clang | `roots` | 34 to 34 | 4 to 4 | 0 to 0 | yes |

The standalone `alias` client's `.text` went from 29,500 to
29,596 bytes under GCC and from 20,971 to 20,955
under Clang. These totals include the provider, error handling and harness.
A different target address alone can change the bytes of a relative call.
Matching instruction counts do not establish matching machine code, and
the work of an out-of-line callee is outside an entry's counts.

The [side-by-side executable disassembly](evidence/frontier-callees.log)
follows `probe_reduce` into the two helpers selected by each compiler.
It uses the standalone executable, which can place a body at a different
address from the shared object above. Both files' `.text` hashes were
checked against the corresponding client manifest for each compiler.

| Compiler | Helper | Bytes | Instructions | Conditional jumps | Calls |
| --- | --- | ---: | ---: | ---: | ---: |
| GCC | `ingest` | 1,512 to 1,576 | 289 to 295 | 22 to 23 | 2 to 2 |
| GCC | `final_root` | 1,614 to 1,644 | 296 to 299 | 22 to 23 | 4 to 4 |
| Clang | `carry_leaf` | 687 to 667 | 165 to 160 | 12 to 12 | 4 to 3 |
| Clang | `final_root` | 1,039 to 1,039 | 217 to 217 | 17 to 17 | 4 to 4 |

For example, in the new GCC `ingest`, the height count at `0x8dd8`
selects either the general capacity check or the full-width case.
Both paths check for counter overflow. The old body checks overflow
before separating those cases. Counting both static jumps as two
overflow checks per append would overstate the work on one execution.
Use `nm -S --size-sort` to locate a symbol. Use GNU objdump with
`-d -Mintel --no-show-raw-insn` on `gcc-alias.exe` or `clang-alias.exe` to inspect
the instructions. Explicit calls exclude jumps and count each static
site once. Shared symbols at the same address refer to one body.
The linker also aligns bodies, so summing symbol sizes need not give
the length of the code section.

Compare the [earlier GCC listing](evidence/frontier-previous/pre-operations-gcc.log)
to the [current GCC listing](evidence/frontier-gcc.log). Inside `probe_reduce`,
GCC rearranged the stack addresses passed to the final fold. Both versions
have the same instruction count and use a reported 848-byte frame. In
the [earlier Clang listing](evidence/frontier-previous/pre-operations-clang.log),
`probe_reverse` builds its candidate mask with a left shift and an `or`.
The [current Clang listing](evidence/frontier-clang.log) uses a right shift
and a complement. Both locate the next peak with `tzcnt`. Neither version
calls a trait function from that loop. Individual machine instructions do
not specify a portable implementation of a C++ shift or bit operation.

The [previous timings](evidence/frontier-previous/pre-operations-samples.csv)
and [summary](evidence/frontier-previous/pre-operations-summary.csv)
came from a separate run. The shared host had different contention, so
a timing difference between revisions cannot isolate a trait's cost.
The [earlier option study](evidence/frontier-previous/pre-tree-samples.csv)
and [prior constraint study](evidence/frontier-previous/prior-constraints-samples.csv)
remain available with their [option inputs](evidence/frontier-previous/pre-tree-inputs.log),
[constraint inputs](evidence/frontier-previous/prior-constraints-inputs.log)
and [dependency records](evidence/frontier-previous/prior-constraints-client-dependencies.log).
Those studies compared configuration spellings and constraint order. The
current comparison also changes the implementation behind those spellings.

The [initial](evidence/frontier-previous/initial-samples.csv) and
[configured](evidence/frontier-previous/configured-samples.csv) series
retain the raw timing rows for these ten client choices in two earlier
reviews. The same directory holds their layout and code measurements.
The original order columns include gaps because the
matrices have been restricted to these clients. Their compiler inputs
differ from this build. Only the current run contributes to COST-001.
