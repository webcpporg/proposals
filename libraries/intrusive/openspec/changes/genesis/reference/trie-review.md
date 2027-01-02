# Experimental trie review

The baseline at 82363346817d42a8edb1406c06faa4467acf4881 has four canonical tree
bindings. A separate `radix_index` already splits and collapses variable-length
MSB prefixes, borrows records and threads a free list through the slots. Preserve
that class and the seed 0x412 regression. Share its algorithm with the selected
binding. The linked sparse implementation, its proof consumers, the error domain
and the Boost option resolver remain the controls. A prefix index has no digest
requirement. A compressed commitment binding requires ordered reduction explicitly.

## Reproducing the input

The separate frozen storage study's validate.py and checkpoint_check.py passed.
The two supplied result files matched data/summary.csv and data/absence-cost.csv.
Recounting the Taproot Assets 3472f9e31d2b5d3c3007b8580582fa7a805c9075 fixture
(SHA-256 2590e686e2035e1ef29961711422a1a87385cf22d98d3d6fd1ca8d6d3f0732fb)
with its corpus/prefix_count.py reproduced prefix_counts.json. Its 10,000 keys
require 2,438,138 occupied LSB-first prefixes. Terminal collapse leaves 14,547
internal nodes and full path compression 9,999. The frozen study reports 148.81
MiB native, 130.21 MiB for 32-bit links, and 1.73 or 7.46 MiB with terminal
compression and zero or regular checkpoints. Historical GCC divergent misses
cost 81.6, 117406 and 1915 ns respectively for full, terminal and interval 16.
Those figures exclude mutable publication. Compare new results separately.

## Design boundaries

| Reuse candidate | Relevant contract and limit | Decision |
|---|---|---|
| [Boost.Intrusive](https://www.boost.org/doc/libs/1_93_0/doc/html/intrusive.html) 1.93, BSL-1.0 | Borrowed records, compile-time pack_options, key_of_value | Reuse the options and lifetime model. The ordered set hooks compare entire keys. |
| [Boost.Parser](https://github.com/boostorg/parser/tree/boost-1.93.0/include/boost/parser) 1.93, BSL-1.0 | Parser symbol tables perform prefix lookup. Internal storage and character semantics belong to the parser. | Keep public bit lengths, both orientations and bounded reservation. |
| [Boost.Graph CSR](https://www.boost.org/doc/libs/1_93_0/libs/graph/doc/compressed_sparse_row.html) 1.93, BSL-1.0 | Compact contiguous adjacency for immutable graphs, offsets per row | Useful layout comparison. Mutable splits would relocate links. |
| [Boost.DynamicBitset](https://www.boost.org/doc/libs/1_93_0/libs/dynamic_bitset/) 1.93, BSL-1.0 | Owned runtime words, count and search | Borrow words for immutable directories and constant evaluation. |
| [Crit-bit](https://cr.yp.to/critbit.html), Bernstein 2006 design | Binary splits require one discriminator per internal node and access to external keys | A copied prefix supports partial labels and stable lookup even when the payload lacks its key. Decision-only storage requires a separate key lifetime agreement. |
| [Judy](https://judy.sourceforge.net/) 1.0.5, LGPL | Adaptive allocated C node types indexed by machine words or byte strings | External fixed slots, no ABI or allocator dependency, portable to 32-bit targets. |

Use unsigned external links. The maximum value is absent. Exactly that many slots
are possible if object and byte bounds permit. Distinguish bit count from link width.
A terminal is a record at any prefix, a leaf has no child and a split can be a
terminal. Number of nodes is at most 2N-1 for N positive distinct terminals since
a nonterminal must have two children. Equality holds for fixed-width distinct keys
in this representation with no reserved root. Terminal ancestors can reduce it.
The empty tree uses zero slots. Only constant metadata lives in the handle.

Exact and longest match traverse O(b+1) bits, insertion copies at most two labels.
Preflight uses the same descent as publication. Prefix views borrow the binding,
visit zero before one and yield a terminal before its descendants. Independent
iterators revisit ancestors from the root to avoid allocating a path stack.
Budget O(b+1) per structural step. Changing the binding invalidates traversal,
while records remain caller owned. Callers keep the spans disjoint and stable.

## Contracts before implementation

Read capabilities in trees/concepts/key.hpp include pointer lookup (key_findable),
checked or pointer lookup (key_readable), prefix_searchable for descendants,
prefix_enumerable for stored ancestors and longest_prefix_searchable. Mutators
key_insertable and key_erasable support a record or checked frames. keyed keeps
its original framed semantics. The tree traits infer counts from leaf_count.
algorithm/prefix.hpp exposes find, longest_prefix, prefix_range, common_prefixes
and for_each_with_prefix for lvalues. compare_keys, common_prefix_length and
starts_with accept byte ranges or bounded bit labels. Return a checked
three-way integer, bit count or boolean. The default visits high bits first.
The last sparse_bits option may select a low-first reader. Projections use
Boost key_of_value on insertion. The compressed_layout binding uses radix_aos
or radix_soa and compressed_paths. Its alias is basic_radix_tree<T, Bytes, ...>.
radix_capacity checks 2N-1 and insertion_size predicts the next reservation.
nodes yields occupied prefixes, leaves and terminals yield borrowed records.
clear and destruction release links without destroying records.

For ancestor enumeration the consumer should pay for one descent even when
most keys are unrelated. Each forward iterator owns its query label and keeps
the next decision depth. A complete query consumes at most twice the compared
prefix bits plus one branch read per level. This avoids a full table scan.

The bit reader of a stateless binding must be nonthrowing to construct and
call through a const reference, for both lvalue and value depths. A temporary
binding cannot expose a borrowed range or iterator.

## Evidence contract

The experimental annex has its own 37 scenarios. A result belongs to one
scenario even when the same executable exercises it in six builds. The
pre-existing acceptance and migration ledgers retain their original IDs.
Run `python3 -B controls/tries.py` from the reference directory for an
offline audit. It must reject a missing or repeated scenario, a missing
unit, any failed or empty lane, a modified build input, absent measurement
controls or a browser binary that did not run. This checks the reports.
It cannot infer the meaning of an assertion from an executable's exit code.
Inspect the listed test and oracle together. A fresh run of the B2 clients
requires the commands in [validation](validation.md).

PFX-004 also requires writable, unqualified unsigned link types other
than bool. The constraint must reject a read-only index even in a
requires-expression, before constructing an index or clearing slots.

PFX-005 fixes the lookup customization point at the const member.
An unrelated free function found through a key or record namespace must
not change descendant traversal or the computation of a common prefix.

PFX-003, BKT-005 and SUC-001 distinguish references to records from
materialized values. The bit and byte dictionaries may retain immovable
records. Resolving a value-oriented commitment tree still requires a
move-constructible commitment.

Measure changed code separately from complete public headers. The baseline
is the `reference/source/include` tree at the commit above. Match line
sequences with difflib and no popularity heuristic. Include every inserted
or replaced line recognized by GCC, and each emitted instantiation with
a changed start line. Count arcs by header, line, instantiated symbol,
branch ordinal and source and destination block. A repeated translation
unit can add coverage but cannot increase these denominators twice.
The regression test requires an untouched line, a changed body line,
two records for the same specialization and one missed branch.

## Reading the new selector

The same option pack describes a family, its stored information, its
mutation rules, where to look for the next child and where the fields
live. Order is significant when the same option is supplied twice. Keep
independent options interchangeable. Each public alias below selects a
binding through those rules, except for the read-only view, which is itself
the result of the selection. The original `radix_index<T, Bytes>` remains
a class. It uses the same implementation as the configurable binding.

|Binding or alias|Decisions|Stored data and primary sequence|Runtime operations|
|---|---|---|---|
|`basic_radix_tree`|binary, MSB or LSB|Labels at splits and endpoints. Iteration counts borrowed records.|Exact, longest and prefix queries, split, erase, collapse|
|`basic_compressed_sparse_tree`|binary, ordered parents|Singleton edges or all unary edges compressed. Iteration counts physical endpoints.|Read, edit, prove, replay logical levels and stage a batch|
|`basic_burst_trie`|unsigned byte|Packed or direct children, linear or ordered suffix buckets. Iteration counts records.|Find, enumerate, split and reuse|
|`basic_hat_trie`|unsigned byte|The same structural contract with hashed suffixes. Iteration counts records.|Probe, repair clusters, split and redistribute|
|`basic_succinct_trie_view`|unsigned byte|Read-only breadth-first topology, terminal bits, IDs, optional directories and literal suffixes. Iteration counts records.|Validate columns, look up a key, search prefixes or recover a key by ID|
|`make_static_trie`|constant byte strings|An exact image with its own arrays, offsets and input ordinals.|Create a view from an lvalue, then read its tables|

A fixed maximum width does not make a runtime key constant. Only the
last row requires the compiler to execute construction. A prefix query
still depends on input bytes, unless the input and tables are both
constant expressions and the use permits constant evaluation.

## Increment ledger

|Stage|Test or initial observation|Implemented choice and review record|
|---|---|---|
|01|Baseline audit and independent prefix count|Frozen and mutable representations have different responsibilities. See the research table above.|
|02|PFX-001, missing key header|Separate the seven query and edit concepts. Framed `keyed` consumers retain their existing contract.|
|03|PFX-002, missing prefix operations|Use checked bit extents and byte reads. Never index an unvalidated partial label.|
|04|PFX-003, absent configurable binding|Use the existing tree option resolver and one binary index implementation.|
|05|PFX-004, invalid narrow and read-only indices|Check the maximum link, span sizes and split demand before publication.|
|06|PFX-005 and PFX-006, temporary and ancestor cost regressions|Use lvalue views, multipass iterators, seed 0x413, the original seed 0x412 and a six-word regression.|
|07|DIC-001 and PFX-007|Compare ordered maps, hashing and direct index operations. See [the corpus controls](bucket-results.md).|
|08|CMP-001 to CMP-003|Preserve all multi-key prefixes under terminal retention. See [the contract](compact-contracts.md).|
|09|CMP-004 and CMP-005|Lift every omitted decision, then compare leaf-first siblings using the existing independent verifiers.|
|10|CMP-006|Exercise all 256 divergence positions, edits and five checkpoint intervals.|
|11|CMP-007 to CMP-010|Check exact Patricia node counts, failure before publication and [MS-SMT commitments](compact-results.md).|
|12|BIT-001 to BIT-004|Compare bit scans with [rank directories and sampled select](succinct-validation.md).|
|13|BKT-001 to BKT-003|Test both child layouts and preflight a burst against each bounded column.|
|14|BKT-004 and BKT-005|Check a wrapping collision cluster, churn and [allocation counters](evidence/dictionary-green.txt).|
|15|SUC-001 to SUC-005|Bind, validate, search, enumerate and reverse a sorted or unsorted input dictionary.|
|16|SUC-006|Copy and query exact constant images. See [object inspection](evidence/succinct-codegen.md).|
|17|SUC-007 and SUC-008|Keep literal tails optional. See the [design and alternatives](succinct-research.md).|
|18|Independent models and fault injection|Check bounded indices, invalid columns, callbacks, overflow and commit points. See [unit coverage](evidence/gcov.csv).|
|19|PFX-008|Observe compile, run and example results separately. See the [replay commands](validation.md).|
|20|DIC-002 and CMP-010|Separate payload ownership, retained tables, build scratch and backend work. Report only measured workloads.|
|21|Guide and program integration|Use [checked snippets](evidence/snippets.csv) and [navigation results](evidence/guide-review.log).|

[Initial diagnostics](evidence/tries-red.log), [bucket controls](evidence/dictionary-red.txt)
and [succinct controls](evidence/succinct-red.log) record specific failed
checks. A missing definition starts the corresponding family. It does not
establish that each later assertion was independently observed to fail.
A single ancestor query previously made 1,788 reader calls on a dictionary
containing the empty prefix and all 256 bytes. The regression enforces
at most 24 calls. All eight decisions can now be checked during one descent.

## Prefix comparison experiment

Run `python3 -B controls/prefix_assembly.py "$WEB_CPP" "$BOOST_INCLUDE" "$OUT"`
with GNU objdump in `OBJDUMP`, GCC in `GXX` and a native Clang driver in
`CLANGXX`. The host was an Intel Xeon Platinum 8573C on Linux x86-64.
Flags include `-std=c++23 -O3 -DNDEBUG -fno-exceptions -fno-rtti`.
The probes include a direct reader and a configured reader with the same
binary direction. The timing driver validates all 257 significant common
prefix lengths, including equality. It runs one warm-up, rotates order,
varies the last byte and records 11 batches of 25,700 comparisons per
method. Median and nearest-rank P95 below are nanoseconds per comparison
within a batch. With 11 batches the P95 is the maximum. The test ran
concurrently with builds on a shared host. The long tails are material.

|32-byte MSB case|GCC 14 median / P95|Clang 24 median / P95|
|---|---|---|
|Bit loop|319.020 / 1569.804|295.480 / 1228.267|
|Direct byte loop|15.632 / 1105.667|8.888 / 166.441|
|Four words loaded by memcpy|3.348 / 15.859|2.046 / 7.619|
|Configured byte comparison|18.172 / 173.614|9.711 / 167.282|

Read [GCC batches](evidence/prefix/gcc-prefix.csv) and
[Clang batches](evidence/prefix/clang-prefix.csv) alongside the
[object summary](evidence/prefix/summary.csv). The fixed whole-word
probe is promising for contiguous 32-byte labels. It does not test all
external iterators, short tails or LSB ordering. The default comparator
retains the general byte path. The product header does not depend on
the availability of `std::byteswap` in the benchmark driver.

The [GCC](evidence/prefix/gcc.txt) and [Clang](evidence/prefix/clang.txt)
listings compare instructions side by side. Only compare a body digest
as an equality test when there are no unresolved relocations. Check
local helper sizes as well. The C17 comparison uses BearSSL and a
Bitcoin stream. The new authenticated path controls are C++ controls
because their backend is Boost.Hash2. A matching number of parent calls
does not imply that updates emit identical instruction sequences.

## Decisions still open

- Keep the established classes and defaults for existing users. Require
  explicit burst limits. A linear scan is sensitive to occupancy. Ordered
  buckets and hash buckets pay different search and split costs.
- Select 16-bit links only after validating the worst-case occupied
  slots, free-list sentinel and all separate columns. Link width alone
  does not predict row stride. See [the ABI observations](evidence/dictionary-layout.txt).
- Choose Patricia for a limited retained-node budget. Use full paths
  for frequent interior misses if capacity permits. Test K=16 first for
  mixed proof requests. A workload dominated by present keys may never
  recover the cost of maintaining its checkpoints.
- Keep static dictionaries relocatable and borrowed views non-owning.
  The optional suffix representation helps long unique tails and can
  cost more on short inputs. No serialized MARISA compatibility is claimed.
- Preserve the distinction between compiler selection and runtime work.
  A policy picks an implementation. It cannot decide a future key, branch,
  address or result of a fallible hash callback.

## Independent edge client

The fifty registered unit programs exercise the frozen public API. A separate
client characterizes remaining reachable error branches in that build. Its
results never replace the original unit measurements. The cases use existing
scenario IDs and do not increase the acceptance count.

|Scenario|Given|When|Then|
|---|---|---|---|
|PFX-002|A lazily generated byte sequence longer than SIZE_MAX/8, or an invalid partial label on the right|Compare with a valid label|Reject the extent before reading a byte and preserve the specific error|
|PFX-005|A single compressed edge and a prefix diverging before its end|Request both kinds of prefix enumeration|Neither direction reports a record|
|BKT-002|An empty binding and then a record at the empty string|Look up, erase and enumerate ancestors of the empty string|Empty reads are safe and the matching terminal appears exactly once|
|BKT-005|One slot more than fits in a narrow link|Bind a bucket arena|Expose zero usable slots|
|CMP-002|A narrow link or an overfull logical key space|Plan several terminal and checkpoint reservations|Check independent bounds including each overflow path|
|CMP-008|A dirty arena, mismatched shadow capacities or failed empty callback|Bind, edit, lift or start a batch|Carry through the error and preserve the last published root and size|
|SUC-004|Hand-encoded degree and terminal words|Change unused bits, directory extent, child count or terminal count|Reject each altered representation|
|SUC-008|A single tail-compressed key|Change an interior literal|Reject both equality and prefix membership|

[The client](controls/trie_edges.cpp) passed with GCC 14 and Clang 24 at
`-O2 -fno-exceptions` and with GCC ASan, UBSan and leak detection.
[The primary delta](evidence/tries-coverage.csv) covers 1,641/1,676
executable changed lines, 1,269/1,319 emitted function instances and
4,292/5,644 arcs. The [supplement](evidence/tries-edges.csv)
covers 1,671/1,676 lines, 1,365/1,445 instances and 4,523/6,280 arcs.
Its additional instantiations change the function and branch denominators.
An arc is an emitted compiler edge. The reports include dispatches, short
circuits and failure paths even when source semantics rule them out.

To reproduce, compile `controls/trie_edges.cpp` like a unit in the
[coverage procedure](validation.md), using a separate directory with GCC
`-O0 --coverage`. Run the client and gcov there. Add the unit gcov JSON
files to this second directory without replacing existing files. Pass
the combined directory to `controls/trie_coverage.py` with the original
baseline. Keep the primary directory unchanged.

The remaining five changed lines are the overflow exits in `succinct.hpp`.
The label cap prevents overflow of 2E+1 in the builder and in the external
binder. The builder also checks four scratch words per key and the sum
of input lengths. Reaching those limits on this 64-bit host would require
impractically large valid ranges or repeated huge strings. Passing a
fabricated span with no backing array would violate its preconditions.
The counts are retained as misses.
See the [wasm32 limits](succinct-limits.md) and the [Clang condition audit](trie-outcomes.md) for independent checks.

Additional characterization is available for [BranchV1](branch-v1.md),
[Wasm proof workloads](compact-wasm.md) and the
[paired dictionary replay](bucket-results.md#paired-replay-on-the-frozen-candidate).

## Cross-target measurement contract

For CMP-009 and CMP-010, given the complete GCC table, when Clang or
one of the three Wasm tools replays the corpus, then exactly 153 distinct
layout/operation pairs SHALL agree on the logical counters, parent calls
and checksums. Timing, object sizes, pointer width and memory budgets
can differ. A partial run, a duplicate observation, a modified checksum
and invalid timing MUST be rejected. Independent shape, footprint and
corpus checks remain in `compact_check.py` and `compact_wasm.py`.
DIC-002 also requires the two complete eleven-batch replays. These checks
supplement the source and B2 inventories.

## Callback category check

For CMP-008, given a height reader that accepts both mutable and temporary
heights and distinguishes them, when reading the empty root, then the
reader shall observe a temporary, as it does for the other height calls.
Check the compiler diagnostic about a redundant explicit cast against this
test before applying automated rewrites. The substitution experiment uses
a temporary include overlay. Keep the public header unmodified.

## WASI diagnostics regression

PFX-003 also covers the quality of a negative type test. Given two readers
with intentionally incompatible const or exception contracts, when the
option pack is probed, then each reader must demonstrably read a high bit
and still be rejected for its specific defect. Both invocations must be
constant expressions. In the first forced WASIp3 build Clang 23 diagnosed
the unused abbreviated member templates at the point of definition. A
negative requirement alone can reject the candidate before ever using that
member. Reproduce with the usual WASI test compiler and warnings as errors.

The pre-fix and corrected syntax checks ran with `-std=c++23 -O0 -fno-inline
-Wall -Wextra -Werror`, both `-fno-exceptions` and `-fwasm-exceptions`.
The [diagnostic replay](evidence/tries-wasi.log) uses `before` and `after`
for the two revisions of `source/test/radix_tree.cpp`. The correction
exercises both readers in static assertions, alongside the rejected
options, without suppressing the warning. The initial partial reports
are excluded from the acceptance evidence.

The [height probe](controls/trie_height.cpp) also ran on GCC 14 and
Clang 24 with `-O2 -fno-exceptions`. The [mutation log](evidence/trie-height.log)
records exit 0 for the original expression and 1 after replacing
`empty_at_(std::size_t{node_height})` with `empty_at_(node_height)` in
the overlay. Removing the explicit conversion changed overload selection.
The combined lint check flagged the original as redundant. A blanket
rewrite would break a valid callback.

The shipped binding uses the C++23 value expression `auto(node_height)`.
It preserves the temporary even when the local variable already has the
desired type. The [second replay](evidence/trie-height-copy.log) checks
the repaired expression with both compilers.

## Repeat measurements after lint

After diagnostics and formatting changes, DIC-002, CMP-010, BIT-004
and SUC-008 require a second, separately identified measurement of the
10,000-key dictionary, all 13 authenticated configurations and the native
and wasm32 bit tables. Given both collections, when an observation is
removed, duplicated or assigned a different logical extent or scratch
budget, the audit shall reject that collection. It shall accept variations
of the clock and executable sizes. For bit tables the comparison is within
the same target and compiler. Enforce 21 samples per operation, finite
positive median and throughput, and a finite P95 at least as large as
the median. The primary measurements remain available for comparison.

### Overlapping failures in the direct control

For CMP-010, given a full one-slot arena, a distinct key and an empty
commitment in the same request, both the direct replacement control
and the configured tree must reject capacity before touching the
commitment. Both must retain the previous root. The configured tree
already checks shape and resource availability before reduction. Run
the combined case in the untimed driver before collecting any samples.

### Byte extremes in bucket views

BKT-003 uses `dictionary` for text and embedded NUL, `branches` for
matching internal terminals and `differential` for all 256 symbols.
BKT-005 uses a 256-entry Boolean array for membership and an independent
allocation test for the two default bucket families. Extend both with
this characterization of the existing bindings. Given empty, one-byte
and multibyte keys consisting of 0 and 255, when all four physical
strategies answer exact, longest, common and predictive requests after
each insertion and erasure, every returned address and multiplicity
shall match a linear scan. The control uses fixed buffers and a record
without a default constructor. Include a longer missing query.

The additional [byte-view consumer](controls/bucket_extremes.cpp) applies
the four operations above to 16 states and nine queries per state.
Build it as the edge consumer, with `-O2 -fno-exceptions`. Its
[replay](evidence/bucket-extremes.log) is separate from the 50 B2 programs.

### WASI dictionary measurements

DIC-002 also exercises the seven built-in, mutable dictionary methods on
WASIp2 and WASIp3. Given the identical 10,000-key binary corpus used on
Node, when the non-allocating benchmark path runs on either WASI target,
then all 56 rows must have the same structural counts, membership oracle
and five-sample plan as the Node group. The fixture directory contains
only one generated file. The launcher receives that directory explicitly.
Results with a missing row, changed checksum or a mismatched physical
node count must fail the audit. Host-side file generation and component
startup are outside the benchmark clock. The control builds a single
wasm32 component per target and executes the existing benchmark.

### Paired probe evidence

Given the four entry points, each 21-round series has 16 repetitions per
round and a common checksum. The direct and generic results must match
before timing. Reject an incomplete series, a duplicate round, different
checksums or a reported CPU or elapsed median or P95 inconsistent with the
samples. Retain the direct and configured symbol sizes even if a wrapper
calls an out-of-line helper.

### Scheduling sensitivity

For DIC-002 and CMP-010, do the native timing distributions change after
the build jobs end? Keep the simultaneous-build results. Given the same
sources, compiler flags, corpus and validation policy, repeat the two
native comparisons without concurrent compilation by this experiment.
Check the same 98 dictionary rows, 153 authenticated rows, shapes,
checksums, samples and probe counts. Report individual CPU affinities.
Do not claim host isolation or mix samples from the two campaigns.

### Compiler evaluation budgets

SUC-006 asks how many keys can be evaluated under default compiler
limits. Given an ascending command table with 4, 16, 64, 128, 256 or
512 distinct ASCII labels, instantiate one exact image per translation
unit. Do not increase evaluation steps. Check the first and final
ordinals in constant expressions. Query every key and a missing key
through the resulting executable. An accepted object must have no
initializer section. A diagnostic that explicitly reports exceeding the
compiler's default evaluation allowance is a measured limit, distinct
from a successful build. Any other failure invalidates the measurement.
Record build duration, file sizes and read-only data. A repeated input
key in a four-command table must fail with the uniqueness diagnostic.

Both compilers accepted the 512-key case, so extend each sequence by
doubling through 16,384 keys. Stop at the first evaluation diagnostic
for that compiler. Keep the last successful case and the first rejected
case as observations, without interpolating an exact maximum.

[The compiler measurements](evidence/tries-final/static-budget.csv)
use [a dedicated consumer](controls/static_budget.cpp) and
[offline driver](controls/static_budget.py). With `GXX` and `CLANGXX` as
in the [BranchV1 instructions](branch-v1.md), run the following command
with GNU `size` on PATH.

```sh
python3 -B controls/static_budget.py --webcpp "$WEB" --boost "$BOOST" \
    --output "$OUT/static-budget.csv"
```

GCC 14 accepted 2,048 commands and reached its evaluation allowance
at 4,096. Clang 24 accepted 512 and reached its allowance at 1,024.
Each compiler also rejected the duplicate table as required. These
are observations for the uncompressed `COMMAND_0000` sequence and
the selected header and standard library versions. The table records
elapsed compilation time under load, object and executable file sizes,
the sum of read-only data sections and initializer section count in the
consumer object. Read-only sections include more than dictionary bytes.
The executable contains runtime support. An absent initializer section
in this object does not describe process startup in general. The query
still uses an argument passed to the running program.

[Two independent diagnostic replays](evidence/tries-final/static-limit.log)
confirmed a 1,048,576-step limit in Clang and a 33,554,432-operation
limit in GCC. These units are compiler-specific.

### Release compilation of invalid column inputs

PFX-004 also requires the negative test using columns of lengths 2, 2, 1
to compile at `-O3 -finline-functions -fPIC -DNDEBUG -fno-exceptions`
with GCC 14 and warnings as errors. The binding must return a shape
error without reading the free-list sentinel as an index or changing
the externally supplied pointers. The empty-slot insertion path always
requires one slot. A zero-slot insertion can only attach a terminal
record to an existing split. Keep these decisions evident in the
commit step and check all four combinations of full, empty, malformed
and previously split arenas in the radix programs.

The capacity check precedes publication in both revisions. In the failing
build, GCC considered an assignment to the sentinel free-list index
reachable after the zero-capacity test. Actual malformed bindings return
an error from `locate`. The [release probe](evidence/radix-release.log)
records the diagnostic. The commit step now handles the no-slot
reservation first. Such a reservation refers to an existing unoccupied
split. The allocating branches therefore always have positive demand.
No check, storage contract, warning or test was removed.
