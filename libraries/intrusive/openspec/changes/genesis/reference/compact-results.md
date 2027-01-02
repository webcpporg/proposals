# Authenticated paths, experiments CMP-001 to CMP-010

For the subsequent run on the reviewed sources, see
[final measurements](final-measurements.md). The figures below describe
the earlier builds identified in this report. Their timing samples stay
separate from the final campaign.

Treat these bindings as experiments. The [contract](compact-contracts.md)
defines the caller's storage and failure obligations. The [guide](source/doc/compact.adoc)
explains why a successful lookup and producing a proof can cost very different amounts.

## Checks and scope

The initial compilation of `source/test/compressed_sparse.cpp` stopped at
the missing `compressed_sparse.hpp`. The interop and code-generation clients
independently required `compressed_sparse_tree.hpp`. A further sizing case
failed to find `compressed_storage_bytes` before that overload was added.
These were compile failures before implementation. The resulting unit ran
with GCC 14.2 with exceptions and Clang 24 without exceptions, and under
GCC AddressSanitizer, UndefinedBehaviorSanitizer and leak detection.

|Requirement|Evidence in `source/test/compressed_sparse.cpp` and controls|
|---|---|
|CMP-001|`accepts`, `fits`, canonical type and range assertions|
|CMP-002|`limits`, `binding_limits`, `index_limits`, `projected` and `lifetimes`|
|CMP-003, CMP-005, CMP-007|`layouts` visits all 256 subsets of eight keys in Gray order for both modes and both representations. `compare_all` checks every key and sibling path against the fully retained tree.|
|CMP-004, CMP-006|`divergence` tests all 256 fork decisions with terminal K16 and Patricia K4, K8, K16, K32, K64. `compact_codegen.cpp` also compares direct and generic lifting to all depths 0 through 257.|
|CMP-008|`rollback` and `binding_limits`. `controls/compact_memory.cpp` checks ordinary scalar and array new/delete, including failing edits and batches. Its control observes one allocation and release, then zero each during the exercise with exceptions on and off under GCC. It does not intercept arbitrary C allocation functions.|
|CMP-009|`mssmt` checks independent two-key V0 and V1 roots, membership, absence, mismatched values, overflow, replacement and deletion. [Corpus replay](evidence/compact-interop.log) with GCC exercises V0.|
|CMP-010|[GCC](evidence/compact-gcc.csv), [Clang](evidence/compact-clang.csv) and [separate checks](evidence/compact-checked.log)|

`controls/compact_interop.py` substitutes only the client types and arena
declarations in the existing sparse interoperability program. The same eight
records run in terminal and Patricia mode, with and without K16. The pinned
inputs in `source/test/interop/sparse.py` include Taproot Assets, BIP and
Ruby cases. There are 1,000 Taproot membership proofs, ten absence proofs
and one further membership proof from Ruby. Repeating across layouts adds
no vectors. The 10,000-key BranchV0 corpus at lightninglabs/taproot-assets
revision `3472f9e31d2b5d3c3007b8580582fa7a805c9075` has SHA-256
`2590e686e2035e1ef29961711422a1a87385cf22d98d3d6fd1ca8d6d3f0732fb`.
The required root is `17f6a1ee3352364f9b95be365277b797cecc8b3b1f4dca1882851ccc563347a2`
with sum 21,467,536,808,295. V1 uses its separate two-key test.

## Mutable arena measurements

Both compilers targeted Linux x86-64, Intel Xeon Platinum 8573C, Boost 1.93.
The shared environment allowed four CPU equivalents with concurrent compilation.
Record the wall times as observations on a busy host. The large variance
even between runs of the same logical verification precludes a compiler
ranking. The exact operation counts are the more stable comparison.

All 13 configurations check every input commitment, trusted hash and sum,
and each of the 1,010 decoded proofs, including every sibling. The independent
checker counts prefixes by height and simulates splits using sorted integer
keys with reversed bit order. It checks complete row sets, sample counts,
node and checkpoint populations, checksums across variants, and the exact
number of parent operations including extra work during insert and reuse.

Seven absence queries diverge inside a singleton path. The remaining three
find vacant branches. The last two columns below are median microseconds per
query for **generating the complete 256-element proof** in the first group.
The parent column is the exact number of combinations across the seven
distinct proofs, excluding verification. In all layouts the membership
proofs, the three other absence paths and plain lookups need zero additional
parent hashes. Logical verification still requires 256 combinations per proof.

|Layout|Nodes|Checkpoints|Live MiB|Reserved MiB|Parents for seven|GCC µs|Clang µs|
|---|---:|---:|---:|---:|---:|---:|---:|
|aos_native|2438138|0|148.81|149.32|0|2.243|0.355|
|terminal16|24547|0|3.37|3.37|1685|585.527|116.609|
|patricia16|19999|0|2.75|2.75|1685|581.708|108.432|
|aos32|2438138|0|130.21|130.65|0|2.151|0.352|
|terminal_soa32|24547|0|3.56|3.56|1685|561.219|845.375|
|patricia_soa32|19999|0|2.90|2.90|1685|1171.051|1262.179|
|soa32|2438138|0|130.21|130.65|0|2.018|0.634|
|terminal16_k16|24547|147291|12.36|12.53|53|10.859|8.698|
|patricia16_k16|19999|147615|11.76|11.90|53|10.707|9.314|
|patricia16_k4|19999|597586|39.22|41.20|13|4.331|1.365|
|patricia16_k64|19999|30000|4.58|4.58|341|59.798|26.664|
|patricia16_k8|19999|297612|20.91|21.67|29|6.996|2.255|
|patricia16_k32|19999|70000|7.02|7.02|117|10.599|7.986|

The previously supplied frozen study passed all 74 manifest hashes, prefix
counts and archived summary and checkpoint checks. Its specialized terminal
record omitted management state needed for this mutable binding. Here the
16-bit compressed slot occupies 144 bytes, including two 48-byte optional
fields and a 48-byte descriptor. A checkpoint occupies 64 bytes. Full AoS
with native links uses 64 bytes per node. The 32-bit complete arena uses 56,
whether stored together or in columns. The benchmark gives the compressed
node arena exactly the independently counted number of positions and gives
the checkpoint pool its conservative bound. Slot strides include compiler
padding. Live bytes exclude vacant slots. The reported arena numbers exclude
the binding, the 257 writer frames (14,392 bytes for compressed 16-bit
rows and 16,448 bytes for compressed 32-bit columns), keys, payloads,
queries, the zero chain and proof output. The batch experiment adds one
equal-sized shadow arena and copies the successful shadow. The
compressed frame holds a 48-byte optional, two links and four flags.
Its eight-byte alignment gives a 56-byte frame for 16-bit links and a
64-byte frame for 32-bit links. Both native compilers reported these sizes
and slot strides of 144 and 152 bytes respectively. The harness allocates
reference data and backing vectors outside the timed loops.
These are arena budgets, unrelated to process RSS or reserved WebAssembly
memory. Two columns and a larger index vary together for compressed SoA32,
so that pair cannot isolate layout cost.

Keep checkpoints opt-in. Plain lookup needs no reconstruction. A tight
record budget favors Patricia. For recurring interior absence proofs start
comparisons with K16 and K32 and count the actual divergences. K16 saves
1,632 parent calls per sweep here, while consuming about 9 MiB of extra
storage in Patricia. Dense checkpoint placement also writes and reads more
auxiliary records during edits. The ten missing keys in this corpus are
insufficient to choose a universal interval.

The time columns in the CSV use nanoseconds per operation including checked
results. Each query group rotates its starting offset. GCC and Clang traverse
the layout list in opposite orders. Each operation has one warm-up and 21
timed samples except construction, which has one warm-up and three timed
rebuilds. A zero p95 denotes unavailable for construction. `parent_calls`
is the total across all timed samples. `construct_per_key` includes the
ordered insertions and final root read, with leaf hashes prepared up front.
`batch_two` deletes and reinserts the same key. `reuse` times reinsertion
into retired slots. The benchmark binaries preceded the final style and
sizing-helper cleanup. Both use the same mutable algorithm. The native
executables occupied 332,792 bytes (GCC) and 415,696 bytes (Clang).
The initial native study has no hardware miss counters, isolated CPU
timing for the corpus or direct allocator instrumentation. Separate
[WebAssembly runs](compact-wasm.md) exercise the same logical workload.

## Direct and generic probes

[GNU listing](evidence/compact-codegen-gcc.md) and
[Clang listing](evidence/compact-codegen-clang.md) show the wrapper entries
side by side. See the [GCC](evidence/compact-codegen-gcc.csv) and
[Clang](evidence/compact-codegen-clang.csv) summaries for emitted helpers.
The corresponding [GCC samples](evidence/compact-samples-gcc.csv) and
[Clang samples](evidence/compact-samples-clang.csv) use IDs 0 through 3 in
the following order. CPU medians are microseconds per call from the native
driver with one warm-up, 21 rotated samples and 16 repetitions per sample.

|Operation|GCC wrapper bytes|Clang wrapper bytes|GCC CPU µs|Clang CPU µs|
|---|---:|---:|---:|---:|
|Direct lift|175|149|240.500|234.000|
|Trait lift|1707|213|250.563|244.750|
|Direct singleton replacement|643|738|223.875|229.375|
|Generic singleton replacement|4948|110|227.500|234.625|

These are direct C++ controls using the same MS-SMT adapter and Boost.Hash2
SHA-256 backend throughout. This backend exposes a C++ interface. The
`extern "C"` declarations make the four probe symbols easy to find. Each
successful full lift or same-key replacement performs 256 ordered parent
operations using the same empty table, sum checks, backend cleanup and
post-success publication. Empty input commitments and a second distinct key
in a full one-slot arena are also compared for error and state preservation.
The direct update specializes a known singleton. The generic path must
still handle other shapes, stage the edit and manage slots.

The wrappers alone do not measure total code size. GCC inlines the generic
lift while calling a separate 1,548-byte manual implementation from the
direct entry. Clang emits both bodies separately, with 634 bytes for manual
and 635 for lift. Clang's 110-byte generic replacement still calls `edit`
with reduction and publication helpers. Its indirect calls include error
category dispatch on failure paths, visible for invalid depths in both
loops. Topology, retention and storage choice introduce no virtual
dispatcher. Runtime validation, link access, scratch writes and backend
calls remain. No binary equality or zero-overhead claim follows from these
results. `memory_rhs` and `memory_lhs` count bracketed Intel operands
(excluding `lea` as a read), not hardware traffic. Stack usage is per symbol,
excluding callees. The measured driver is a separate build with a trailing
`main`, allowing different inlining decisions.

## Reproduction

Use Bash from this reference directory. Set `WEB` to the superproject,
`BOOST` to the directory containing `boost/version.hpp`, `CORPORA` to the
offline input directory used by `source/test/interop/sparse.py`, `CLANG`
to the Clang executable and `OUT` to an external work directory. Use GNU
objdump and nm on PATH. Here GCC was Debian 14.2.0-19 and Clang was
24.0.0git revision `f718ebe873411a562ef6e5c27da36d75b7aaec98`.

```sh
set -eu
mkdir -p "$OUT"
fixture="$CORPORA/taproot-assets/mssmt/testdata/mssmt_tree_proofs.json"
flags=(-std=c++23 -Wall -Wextra -Werror -Isource/include -Isource/example
       -I"$WEB/libs/config/include" -I"$WEB/libs/hash/include"
       -I"$WEB/libs/secure/include" -isystem "$BOOST")
clang=("$CLANG" --target=x86_64-linux-gnu --sysroot=/ --gcc-toolchain=/usr --ld-path=/usr/bin/ld)
python3 controls/compact_interop.py "$CORPORA" g++ "${flags[@]}" -O3 -DNDEBUG
python3 controls/compact_fixture.py "$fixture" > "$OUT/corpus"
for label in gcc clang
do
    cc=(g++)
    order=()
    if [ "$label" = clang ]
    then
        cc=("${clang[@]}")
        order=(--reverse)
    fi
    "${cc[@]}" "${flags[@]}" -O3 -DNDEBUG -fno-exceptions source/bench/compact.cpp \
        "$WEB/tools/throw_exception.cpp" -o "$OUT/bench-$label"
    "$OUT/bench-$label"
    "$OUT/bench-$label" --measure "${order[@]}" < "$OUT/corpus" > "$OUT/compact-$label.csv"
    python3 controls/compact_codegen.py "$label" "$OUT" "${cc[@]}" "${flags[@]}"
done
python3 controls/compact_check.py "$fixture" "$OUT"/compact-{gcc,clang}.csv
g++ "${flags[@]}" -O2 controls/compact_memory.cpp -o "$OUT/memory"
"$OUT/memory"
g++ "${flags[@]}" -O2 -fno-exceptions controls/compact_memory.cpp \
    "$WEB/tools/throw_exception.cpp" -o "$OUT/memory-noexcept"
"$OUT/memory-noexcept"
g++ "${flags[@]}" -O1 -fno-omit-frame-pointer -fsanitize=address,undefined -no-pie \
    source/test/compressed_sparse.cpp -o "$OUT/sanitized"
ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 "$OUT/sanitized"
```

The probe script emits complete disassembly, compiler stack reports and raw
samples into `OUT`. It uses `-O3 -DNDEBUG -fno-lto` with exceptions enabled.

The first direct replacement control checked a candidate commitment
before capacity. The generic implementation checked capacity first.
Both tests above covered the two errors independently. A later combined
case (empty candidate and distinct key) exposed different error codes.
The [revised control](controls/compact_codegen.cpp) checks capacity first.
The earlier data describe the two independent cases only. The revised
driver also checks the combined case before collecting measurements.
