# Dictionary controls and tradeoffs

For the subsequent run on the reviewed sources, see
[final measurements](final-measurements.md). The figures below describe
the earlier builds identified in this report. Their timing samples stay
separate from the final campaign.

DIC-001 and DIC-002 exercise record lookups on shared Linux x86-64 CPUs.
BKT-001 through BKT-005 exercise the external arenas, split protocol, sizing,
iteration, hash probing and record lifetime. See [bucket-contract.md](bucket-contract.md)
for their contracts and [bucket-research.md](bucket-research.md) for the host,
sources, build flags, validation and allocation boundaries.

The [archive check](evidence/dictionary-check.txt) validated 17 CSV files,
3,162 experiment rows and 17,730 timed batches. These totals count method,
corpus, operation and compiler combinations, including early baselines.
They are separate from unit tests and acceptance scenarios.

## Reproduce the comparisons

Use a scratch output directory. Prepare the three optional external trees and
MARISA archive described in the research note. Run this in Bash under the
reference directory for each compiler. The Python driver passes CXX directly
to a subprocess after splitting its options. Use the target and sysroot
appropriate for the installed compiler. These runs used GCC 14.2.0 or Clang
24.0.0git targeting x86_64-linux-gnu against the system libstdc++.

```sh
export CXX=g++
name=gcc
base=(python3 controls/dictionary_bench.py --webcpp "$WEBCPP" --boost "$BOOST_INCLUDE")
run_group() {
    local group=$1
    shift
    "${base[@]}" --output "$OUT/dictionary-$group-$name.csv" "$@"
}
run_group radix --external "$EXTERNAL"
run_group extra --external "$EXTERNAL" --extra
run_group sizes --external "$EXTERNAL" --sizes 1 10 100 1000 10000 50000 100000
run_group large --external "$EXTERNAL" --sizes 1000000 --repeats 3 \
    --methods radix_index radix_aos radix_soa map unordered vector tessil
run_group thresholds --sweep
run_group trie --external "$EXTERNAL" --extra --succinct \
    --methods burst128 ordered128 hat128 dense128
python3 controls/dictionary_check.py "$OUT"/dictionary-*-"$name".csv
python3 controls/bucket_assembly.py "$WEBCPP" "$BOOST_INCLUDE" --clang "$CLANG"
```

The last command expects a Clang executable capable of targeting the system GNU
toolchain. It compiles the direct and selected implementations together, runs
a correctness check, and invokes GNU objdump. The two controls use equivalent
C++ string views, the same records, a valid depth and, for the hash lookup,
the same non-cryptographic standard hash. To verify all archived timing files
including the initial legacy baseline, run `python3 controls/dictionary_check.py`
with no file arguments.

The independent partition pass used to size the external arenas is outside
the timer. It uses the entire static corpus. The resulting capacity can differ
from a service provisioned without advance knowledge of its keys. Bucket
construction includes allocating the caller's vectors, clearing the binding,
inserting records and redistributing full buckets. The radix control excludes
encoding the query keys. The LOUDS control includes sizing, workspace, sorting
and table creation. An application can release the temporary builder workspace
after building. The reported retained bytes include it. The sorted vector and
the three ordered/unordered associative controls index string views. Tessil and
MARISA construct their own key representations.

The Python 3.12.14 generator consumes a deterministic random stream in the requested order.
Grouping sizes differently can change the corpus. Compare only matching SHA-256
values. For the installed Boost headers, each of the 16,142 sorted paths includes
`boost/`. Thus the 642,555 path bytes correspond to 545,703 bytes without that
six-byte prefix. The checked binary representation hashes to
`62aa8aab441d72c48b419ce7829c769dde12a0143cb52dc2ac72aa31a5d72f5f`.
The optional textual sample uses 10,000 lines selected after sorting and deduplication
of libart's `tests/words.txt`. The source file SHA-256 is
`69d1a74371b98676d3312727115b13fefaf57d561561b6ee347d13b1eea0d0c9`.
The corpus files remain outside the reference candidate.
The IPv4 and IPv6 workloads query network addresses by exact byte string.
The examples separately exercise bit-prefix routing.

## What the measurements show

For 10,000 binary keys of 16 bytes, the shared digest in the `extra` and `trie`
datasets is `66f028189328e80c6b7ec0746d7e36ab48b9783532b279881d62577b7902ab65`.
Each trial must recover the input's original ID on a hit and fail on a disjoint
miss. Lookup times are medians in ns per key. The multiple runs on contended
CPUs have substantial spread. A small numerical difference cannot establish
superiority. Each CSV contains every raw batch and its sample count.

| Method | Requested bytes at build completion | GCC hit | Clang hit |
| --- | ---: | ---: | ---: |
| std::map | 560,000 | 281.923 | 217.034 |
| std::unordered_map | 482,184 | 48.168 | 25.847 |
| Sorted vector | 240,000 | 276.683 | 160.289 |
| Boost flat_map | 373,272 | 261.490 | 173.003 |
| GNU PBDS | 2,399,616 | 49.483 | 34.997 |
| Native radix_index | 1,119,944 | 506.314 | 217.493 |
| Radix AoS32 | 959,952 | 458.484 | 230.129 |
| Radix SoA32 | 959,952 | 457.796 | 225.850 |
| Tessil | 113,592 partial | 43.823 | 34.407 |
| MARISA | 283,540 | 1,476.820 | 993.297 |
| Packed linear, L = 128 | 807,992 | 1,012.649 | 143.538 |
| Packed ordered, L = 128 | 807,992 | 123.516 | 127.631 |
| Packed hash, L = 128 | 1,597,496 | 78.823 | 44.339 |
| Direct hash, L = 128 | 1,859,640 | 41.960 | 34.129 |
| LOUDS | 661,687 | 16,346.451 | 10,749.691 |
| LOUDS with tails | 637,775 | 1,587.028 | 748.291 |

The fixed-width labels give exactly 2N−1 occupied radix slots. The 10,000 sampled
words consume 19,756 slots from a budget of 19,999 because an internal terminal
can share a position with a branch. The full prefix is stored in each radix
slot. For the short binary workload, its aligned key is 32 bytes. Moving from
two native links to two 32-bit IDs saves eight bytes per slot regardless of
AoS or SoA. With a million keys the observed reservations are 111,999,944
and 95,999,952 bytes. A wider key bound of 128 instead charges 136 bytes for
each prefix. The optional controls never infer equality of AoS and SoA search
costs from their equal LP64 allocations.

The [layout probe](controls/dictionary_layout.cpp) checks the alignment
of each field and prints offsets and element sizes in bytes. Rebuild it
with the split-control command below, substituting `dictionary_layout.cpp`.
The resulting [LP64 inventory](evidence/dictionary-layout.txt) was identical
in GCC and Clang. For a radix key bounded at 17 bytes, seven padding bytes
precede its significant-bit count. Reducing a 32-bit link to 16 bits saves
four bytes per pair of links in separate columns. In the row layout, four
new padding bytes keep the pointer aligned. Compact IDs cap the number of
nodes in the arena as well. Inspect both capacity and ABI before choosing.

| Index width | Bucket node | Radix AoS, 17 | Radix SoA, 17 | Radix AoS, 128 | Radix SoA, 128 |
| --- | ---: | ---: | ---: | ---: | ---: |
| 16 | 48 | 48 | 44 | 152 | 148 |
| 32 | 56 | 48 | 48 | 152 | 152 |
| 64 | 64 | 56 | 56 | 160 | 160 |

Each bucket node occupies 56 bytes in this LP64 experiment. Each entry
occupies 24 bytes including the view and record pointer. The 32-bit link
table reserves N−1 IDs when packed and 256N when direct. For L entries per
bucket and N nodes, reserve NL entry slots for linear or ordered buckets,
or 2NL for open addressing. All three add L scratch entries. The verifier
checks the resulting byte count against the allocation counter for every
bucket row.

With L = 128 and 257 physical nodes, binary keys occupy 10,000 of 32,896
linear slots. A packed hash arena allocates 65,792 slots plus scratch.
The direct layout adds 262,144 bytes in child IDs. On the same binary corpus,
changing L has discontinuous effects. At 32 the packed hash layout needs 8,334
nodes and 13,301,828 bytes. At 64 this falls to 257 nodes and 806,456 bytes.
At 4,096 it still needs 257 nodes, now reserving 50,641,976 bytes. At 16,384
the entire dictionary fits one bucket, so the run never exercises a split.
This makes a single universal limit hard to justify. Choose the threshold
explicitly. Use packed child IDs when the memory budget is tight, and measure
direct addressing when shifts and row adjustment cost more than the extra RAM.

Long shared prefixes stress the uncompressed byte topology. Prepending 64
common bytes and using eight-byte suffixes still requires only 257 nodes
plus 64 unary nodes at L = 128 for this corpus. Packed hash storage rises
from 1,597,496 to 1,994,552 bytes. Those extra branch steps contribute to
every positive query. For an immutable table the relative benefit of tail
compression depends on the corpus. In the binary case the LOUDS builder
reduces 149,528 nodes to 10,954 and the measured requested bytes fall from
661,687 to 637,775. In the installed header corpus, 209,902 nodes become
46,097 but requested bytes increase from 1,013,021 to 1,019,317. Store tail
offsets selectively. Reducing the number of logical decisions need not repay
a table of full-size offsets.

Neither the rank of a compiler nor a universal lookup winner follows from these
results. The early GCC threshold sweep preceded deduplication of a suffix probe
on insertion. Compare its structural counts across layouts. The legacy files
preserve the original index before integration. Other results were obtained at
their respective increments, before final comment, formatting and trait
constraint edits. The assembly evidence was regenerated after those edits.
These are native data. Browser performance, WASM memory and cache miss counts
require separate measurements.

## What survived compilation

[evidence/dictionary-bucket-assembly.txt](evidence/dictionary-bucket-assembly.txt)
places instructions side by side. The count covers each public test symbol and
any tail jump to its outlined lookup. It is a static instruction count, including
branches to cold code but excluding separate cold symbols. MOV counts cover
only explicit memory operands of move instructions. They exclude comparisons,
pushes, pops and memory accessed inside callees. Each cell is direct / selected.

| Compiler and lookup | Instructions | Branches | Calls | Pushes | MOV loads | MOV stores |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| GCC linear | 52 / 52 | 9 / 9 | 1 / 1 | 6 / 6 | 3 / 3 | 1 / 1 |
| GCC hash | 69 / 69 | 12 / 12 | 2 / 2 | 6 / 6 | 3 / 3 | 1 / 1 |
| Clang linear | 65 / 76 | 10 / 13 | 3 / 3 | 7 / 7 | 2 / 4 | 0 / 1 |
| Clang hash | 87 / 88 | 11 / 12 | 4 / 4 | 7 / 7 | 2 / 2 | 0 / 0 |

All direct and selected bodies contain zero indirect calls in the disassembly.
GCC calls `memcmp` and the hash case additionally calls `std::_Hash_bytes`.
Clang uses `bcmp` and has two cold range-error calls corresponding to
`string_view::substr` bounds checks. Valid inputs cannot take these paths.
GCC pushes six registers and reserves another 24 stack bytes. Clang pushes
seven eight-byte values. The selected Clang linear lookup spills the incoming
key pointer to `[rsp]`. Its hash counterpart tail-jumps to the selected
`locate` specialization. The GCC hash loop reverses the operands of one
register comparison before an equality branch.

Order selection and trait resolution leave no runtime menu of bucket strategies.
Each lookup still loads keys, checks bounds and compares suffixes. Hash buckets
also compute the suffix hash, take a remainder and resolve collisions. Equal GCC
counts alone do not prove byte-for-byte identity. Clang retains additional control
flow, including an outlined call path. No conclusion here covers the cost of
walking the rest of the tree.

## Separate a burst from ordinary insertion

The split control reserves just enough space for D + 66 physical nodes. Key
i consists of D zero bytes and a final byte `(17 * i) % 65`. Each configuration
first runs the entire sequence once without recording. It then repeats 31
times while rotating the eight combinations of order, addressing and prefix
length. Times include paired timer reads. Each split observation covers the
one insertion that redistributes 64 old entries and inserts the 65th. Each
erase and reuse observation covers 33 changes. The find loop includes 65
address checks. The direct layout uses suffix hashing. Choosing D = 64 forces
64 additional unary branches in a single transaction.

Compile from the reference directory with either of the same native drivers.
Pass any system target and sysroot options separately. Output the measured
rows to scratch and check both files before interpreting their results.

```sh
"$CXX" -std=c++23 -O3 -DNDEBUG -Wall -Wextra -Werror \
    -Isource/include -I"$WEBCPP/libs/config/include" -isystem "$BOOST_INCLUDE" \
    controls/dictionary_split.cpp -o "$OUT/split-$name"
"$OUT/split-$name" > "$OUT/dictionary-split-$name.csv"
python3 controls/dictionary_split.py "$OUT/dictionary-split-$name.csv"
```

Each retained record is validated after the split, after deleting every other
record, and after reinserting in reverse order. Restoring 65 leaf buckets with
no unreserved node IDs exercises the free list. Each row reports the full
capacity in bytes and the live nodes after erasure, including the branch path.

Median nanoseconds for the overflowing insertion alone follow. Parenthesized
values are the nearest-rank p95.

| Storage | GCC, D = 0 | GCC, D = 64 | Clang, D = 0 | Clang, D = 64 |
| --- | ---: | ---: | ---: | ---: |
| Packed linear | 7,198 (9,208) | 15,391 (17,480) | 5,455 (8,282) | 12,842 (16,659) |
| Packed ordered | 2,084 (2,659) | 4,858 (6,440) | 2,200 (2,677) | 5,125 (7,425) |
| Packed hash | 8,451 (11,128) | 17,108 (55,950) | 7,636 (8,671) | 15,491 (18,343) |
| Direct hash | 2,872 (3,474) | 5,763 (8,317) | 3,161 (3,818) | 5,716 (6,302) |

With D = 0, GCC's packed hash bucket takes a median 64 ns for insertion
at occupancy 63, then 8,451 ns to burst on the next insertion. Returning
one record to a freed slot averages 110.636 ns per operation at the median.
The direct hash control reserves 275,568 bytes for this case, versus 208,244
bytes packed. It reduces reuse time to 26.364 ns. Ordered redistribution has
a particular advantage in this workload. The previous entries are already
sorted, so their packed child IDs can usually be appended without shifting
older rows. A permutation with repeated leading symbols could behave differently.

## Run the same dictionary under Node

The Emscripten probe compiles `source/bench/dictionary.cpp` unchanged, with
the project throw handlers for an exception-disabled consumer. The no-argument
run checks 11 implementations, including the four bucket and three radix
configurations. This is a Node harness. Its file adapter opens the synthetic
corpus in the benchmark driver, outside the library. The compiler sets a
fixed 32 MiB linear memory size, which includes the runtime, stack and heap.
This value cannot be attributed to the index.

```sh
node_control=(python3 -B controls/dictionary_node.py --webcpp "$WEBCPP"
              --boost "$BOOST_INCLUDE" --driver "$EMXX" --node "$NODE"
              --module "$OUT/probe.js")
"${node_control[@]}"
"${node_control[@]}" --output "$OUT/dictionary-node-emscripten.csv"
python3 -B controls/dictionary_check.py "$OUT/dictionary-node-emscripten.csv"
```

The Emscripten 6.0.11 build with `-O3 -DNDEBUG -fno-exceptions` produced
a 230,232-byte module and 69,754 bytes of supporting JavaScript. Node
24.19.0 passed the initial smoke sequence. Its WASM and JavaScript files
remain in scratch. Native ordinary-allocation counters are disabled in
this build. The zero-valued allocation fields carry no memory claim.

On the same binary digest as the native 10,000-record group the
[Emscripten run](evidence/dictionary-node-emscripten.csv) checked 56 operation
rows. Each method ran in a separate Node process per repetition with an
unmeasured validation pass before each sample. The loop timing excludes
startup and file loading. Dynamic compilation within the loop and contention
may still affect these figures. Use this small run to check portability.
Medians and nearest-rank p95 in ns per query follow.

| Method | Hit median | Hit p95 | Miss median | Miss p95 |
| --- | ---: | ---: | ---: | ---: |
| Native-width radix | 1,646.316 | 3,046.983 | 3,620.490 | 5,465.813 |
| Radix AoS32 | 1,433.557 | 6,430.926 | 2,295.597 | 3,546.809 |
| Radix SoA32 | 2,008.632 | 3,961.956 | 1,497.902 | 3,151.581 |
| Packed linear | 137.409 | 1,030.491 | 96.924 | 120.291 |
| Packed ordered | 171.629 | 961.453 | 140.321 | 2,948.220 |
| Packed hash | 81.170 | 891.798 | 71.190 | 88.410 |
| Direct hash | 73.839 | 96.738 | 56.021 | 74.912 |

## Evidence boundaries

The measurements record intermediate experiments throughout development.
They are useful for comparing alternatives against identical input corpora.
They are not a certification benchmark of one release binary.

| Files under `evidence` | Source and scope |
| --- | --- |
| `dictionary-legacy-*` | Initial radix implementation, before introduction of the two new selectable stores |
| `dictionary-radix-*`, `dictionary-extra-*`, `dictionary-sizes-*`, `dictionary-large-*` | Integrated radix layouts before the final review of option constraints, const usage and views |
| `dictionary-thresholds-*` | First bucket implementations. The GCC sweep predates insertion probe deduplication. Both predate final documentation and selector review |
| `dictionary-trie-clang.csv` | Incremental comparison after insertion probe deduplication, before final formatting and constrained storage trait selection |
| `dictionary-trie-gcc.csv` | Later GCC build after review of the byte trie and constrained storage trait. These timing samples have a different compilation point and host load from the Clang trie run |
| `dictionary-node-emscripten.csv`, `dictionary-node.txt` | Emscripten control after the bucket storage review, with no optional native packages |
| `dictionary-split-*` | Separate controls after the bucket specialization review and before the empty `bucketed_paths` tag moved to the common operations header |
| `dictionary-layout.txt`, `dictionary-bucket-assembly.txt` | Separate controls after the empty tag moved to the common operations header |
| `dictionary-green.txt` | Incremental checks and fresh GCC ASan, UBSan and leak-detection runs of the two pre-lint bucket tests. The last lines identify their source hashes |
| `dictionary-red.txt` | Initial missing implementations, regression failures in slot selection and temporary borrowing, and an unimplemented measurement driver |

The following sizes are the complete unstripped native control executables.
Compile and link wall time includes scheduling on the shared host. Each driver
contains many methods and the counter hook, so its size cannot be attributed
to any one specialization. The threshold executable instantiates all ten
limits at once. The two large-input compiles used the same method selection
as their corresponding size series.

| Group | GCC bytes | GCC seconds | Clang bytes | Clang seconds |
| --- | ---: | ---: | ---: | ---: |
| Extra | 372,088 | 10.48 | 365,912 | 13.07 |
| Sizes | 376,184 | 16.08 | 365,912 | 25.24 |
| Large | 376,184 | 29.26 | 365,912 | 33.49 |
| Thresholds | 553,440 | 130.79 | 762,232 | 38.21 |
| Trie | 461,480 | 59.31 | 476,048 | 81.91 |

Compiler version, command-line flags and raw batch observations accompany
the controls. The native timing runs include subprocess scheduling effects
during the measured intervals. The three whole-process repetitions used for
one million keys and the five used for other dictionary groups make p95
the largest observation. The split controls use 31 observations. CPU cache
events, resident set size and browser timing were outside this experiment.
The native size series uses 1, 10, 100, 1,000, 10,000, 50,000 and 100,000
binary keys. The separate large group has one million. Above 16,142 keys
the driver omits flat_map to bound element shifting during repeated insertion.
At one million it also omits PBDS and MARISA to limit the pointer-table footprint
and static construction cost. The large group measures the three radix layouts,
std::map, std::unordered_map, a sorted vector and Tessil. Bucket threshold trials
use 10,000 binary keys. The extended layouts and external reference controls
use the eight corpora with 10,000 records each, except the full Boost inventory.

Each implementation is charged only for operations it supplies. The vector is
sorted in bulk and queried read-only. MARISA reports its longest prefix through
common-prefix search. Mutating controls include erase and reinsert as one timed
pair. Bulk build times include insertion. Standalone replacement and standalone
erase timings for the other structures remain unmeasured. Longest, common and
predictive search have different result cardinalities, so compare each operation
only with the same operation on another layout.

## Paired replay on the frozen candidate

After the separate development experiments, build all sixteen methods together.
Use each compiler in the reproduction procedure above with the same external
packages and corpus. From `reference`, after defining `run_group`, run

```sh
run_group locked --external "$EXTERNAL" --succinct --repeats 11 --sizes 10000 \
    --methods map unordered flat_map vector radix_index radix_aos radix_soa \
    pbds tessil marisa burst128 ordered128 hat128 dense128
python3 -B controls/dictionary_check.py "$OUT"/dictionary-locked-*.csv
```

The [GCC](evidence/dictionary-locked-gcc.csv) and
[Clang](evidence/dictionary-locked-clang.csv) replays are additional to the
17-file archive. The [replay audit](evidence/locked-check.log) checks 98 rows
per compiler, 11 samples per row and the full input digest. The check for the
original five-sample groups remains in place. The two executables measured
461,480 and 476,240 bytes. Compile and link took 60.40 and 41.77 wall seconds
respectively on a shared builder. Other compilation jobs ran concurrently.
Use the spread of the raw observations to assess scheduling noise. With eleven
samples the reported nearest-rank P95 is the maximum sample.

|Binary, 10,000 records|GCC ns/hit median / P95|Clang ns/hit median / P95|
|---|---:|---:|
|burst128|561.527 / 801.247|124.597 / 1173.218|
|dense128|56.919 / 461.781|33.312 / 52.338|
|flat_map|632.033 / 3014.667|617.115 / 992.897|
|hat128|72.771 / 479.715|87.245 / 865.277|
|louds|9505.799 / 19108.227|9741.512 / 14906.357|
|louds_tail|602.393 / 2393.687|624.579 / 2680.597|
|map|604.865 / 1095.734|683.940 / 2473.819|
|marisa|2970.688 / 5903.369|3364.622 / 5595.115|
|ordered128|143.060 / 521.480|152.515 / 4032.985|
|pbds|53.897 / 2864.201|53.538 / 462.168|
|radix_aos|822.134 / 2698.430|643.324 / 2287.400|
|radix_index|803.708 / 2825.543|650.529 / 2364.665|
|radix_soa|819.931 / 2334.235|749.158 / 1256.360|
|tessil|443.817 / 2446.700|43.708 / 454.675|
|unordered|34.138 / 450.706|35.110 / 845.391|
|vector|580.818 / 1029.380|206.939 / 632.582|
