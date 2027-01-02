# Authenticated paths on WebAssembly

For the subsequent run on the reviewed sources, see
[final measurements](final-measurements.md). The figures below describe
the earlier builds identified in this report. Their timing samples stay
separate from the final campaign.

The same pre-lint `source/bench/compact.cpp` was used on all three targets. Its untimed
mode constructs the same two key-value commitments under all 13 configurations,
using the MS-SMT example adapter with Boost.Hash2 SHA-256. Each build checks
the trusted BranchV0 digest
`0b37c4a105f9d928c87dfbe9f1329b4e7d41746fe956dfdb33cedce26348dd42`
and sum 8. Smoke does not exercise the 10,000-key data or measure throughput.

The [native report](compact-results.md) explains the larger corpus, memory
accounting and sampling method. All targets here are 32-bit, C++23,
`-O3 -DNDEBUG -fno-exceptions`, with Boost 1.93 and an explicit 1 MiB stack.
Emscripten permits memory growth and uses the WebCPP Node wrapper. WASI
uses the corresponding WebCPP Wasmtime launcher. The host was Linux x86-64
on an Intel Xeon Platinum 8573C with four CPU equivalents shared with parallel
builds. Wall times include scheduling delays.

## Reproduce

Use Bash from the reference directory with the SDKs installed by WebCPP.
Set `WEB` to the superproject root, `BOOST` to the Boost include directory,
`FIXTURE` to the pinned `mssmt_tree_proofs.json` and `OUT` to an external
working directory. Put Node and Wasmtime on PATH. Compile each target
separately. The Node measurement budget starts after smoke.

```sh
set -eu
args=(--webcpp "$WEB" --boost "$BOOST" --output "$OUT")
status=0
python3 controls/compact_wasm.py "${args[@]}" --target node --fixture "$FIXTURE" \
    --budget 300 || status=$?
case "$status" in
    0) echo "Full Node run completed" ;;
    124) echo "Incomplete Node measurement" ;;
    *) exit "$status" ;;
esac
python3 controls/compact_wasm.py "${args[@]}" --target node --fixture "$FIXTURE" \
    --budget 1500 --reverse
python3 controls/compact_wasm.py "${args[@]}" --target wasip2
python3 controls/compact_wasm.py "${args[@]}" --target wasip3
python3 controls/compact_wasm.py --sizes "$OUT"/compact-{node,wasip2,wasip3}.wasm
```

A budget of zero requests smoke only. For a full run set `--budget` high
enough on the chosen target. All 153 rows must be present to report a
complete measurement. The original invocations used the same flags,
a checked corpus prepared by `controls/compact_fixture.py`, and the
external `timeout` command for Node. The Python driver bundles these
steps and provides the same timeout status. It also inspects existing
measurements independently of compilation.

The logs give the target status captured immediately after the timed
command, before shell cleanup. On this host an outer shell wrapper also
reported 1 for an independent `set -e` followed by an explicit successful
exit. The driver uses the subprocess status directly. The full data check
ran in a separate successful process.

## Smoke, binaries and memory

The [smoke log](evidence/compact-wasm-smoke.csv) gives compiler revisions,
runtime versions and checked repeat invocation times. All three executables
returned success for the two-key control. These are three replays of one
known answer. Compilation and linking times use whole elapsed seconds. The
smoke times include launching the process, with runtime caches potentially
warm. No claim about cold start or individual operations follows from them.

|Target|Compiler / runtime|Build s|Wasm bytes|Code payload|Debug payload|Initial pages|Maximum pages|
|---|---|---:|---:|---:|---:|---:|---:|
|Node|Emscripten 6.0.11 / Node 24.22.3|65|368,852|350,351|0|273|32,768|
|WASIp2|WASI SDK Clang 23.1 / Wasmtime 50.0.1|81|4,218,717|586,780|3,431,270|17|unspecified|
|WASIp3|WASI SDK Clang 23.1 / Wasmtime 50.0.1|85|4,321,407|604,019|3,513,829|17|unspecified|

The [module inspection](evidence/compact-wasm-binaries.log) includes binary
hashes. An [independent rebuild](evidence/compact-wasm-rebuild.log) with
the same compiler reproduced both the Node module and the JavaScript
harness byte for byte and passed the 13 two-key checks.
Payload counts sum the core modules' code sections and custom
sections beginning with `.debug_` separately, excluding their section headers.
The unstripped WASI components include SDK debug data. Node needs a further
57,143 bytes of JavaScript glue. The source SHA-256 was
`a347f77d4b3eb18340b43a3e4022d03d4586297d61d92722eebe96eb621c3ff6`.

Each declared page is 65,536 bytes. The page counts describe the module's
linear memory declaration. The maximum is a growth limit. These figures
do not give the memory used by a trie, the highest number of live pages,
or host process memory. The CSV gives the directly measured layout and
workspace byte counts. Host RSS and runtime page peaks were not measured.

## Initial Node measurement with a five-minute limit

The [initial output](evidence/compact-wasm-node-partial.csv) contains
**46 of 153 rows**. The forward run timed out with status 124 after four
complete layouts, ending at `aos32` construction. The
[check log](evidence/compact-wasm-node-partial.log) confirms only those observations. To inspect this timed-out prefix explicitly,
run the following command. Omitting `--partial` rejects incomplete output.

```sh
python3 controls/compact_wasm.py --check evidence/compact-wasm-node-partial.csv \
    --fixture "$FIXTURE" --partial
```

This run used the checksum-verified Taproot Assets V0 fixture. For each
configuration reaching `verify_absence`, the benchmark has already
checked the trusted digest and sum, the 10,000 inserted keys and each
of the 1,000 membership and ten absence proofs. It checks all siblings
before measuring each group. The native control independently counts
prefix populations and the combinations needed for each insertion,
removal, proof and update. The WebAssembly checker verifies that control
first, then compares observed rows in order, including parent counts,
node populations, sample counts, query counts and output checksums.

|Arena|Live bytes|Lookup hit µs|Membership proof µs|Interior miss proof µs|Vacant branch proof µs|
|---|---:|---:|---:|---:|---:|
|Complete, native indices|136,535,728|10.460|13.052|0.976|1.066|
|Terminal, 16-bit|3,534,768|9.966|12.088|1,286.479|1.275|
|Patricia, 16-bit|2,879,856|7.664|16.485|1,298.511|1.375|

The three representative rows above give median time per query across
21 timed groups. All three arenas needed 14,392 bytes of writer frames
in this ABI. Full storage uses 32-bit native
links here. The compact bindings both used 1,685 parent calls per sweep of
seven interior absence proofs, compared with zero on the full table. The
three vacant branches needed zero in all three. Thus the difference in
proof generation cannot be inferred from lookup alone. Reconstructing
the skipped siblings dominates some requests. Exact counts matter more
than the rankings on this busy host. The native report compares
checkpoint intervals. The initial WASI runs used smoke mode. Full runs follow below.

The second Node invocation reuses this same binary, visits the layouts
in reverse order, and has a separate 1,500-second budget. Its first 58
seconds overlap the earlier run. The forward and reverse reports are
kept separate. Reproduction commands rebuild before each run and
execute sequentially, so scheduling and run times will differ.

## Full Node measurement in reverse order

The [complete run](evidence/compact-wasm-node.csv) returned success after
approximately 666 seconds. Its [independent check](evidence/compact-wasm-node.log)
confirmed all 153 rows from the 13 configurations. All layouts used the same
10,000 keys and the same 1,010 expected proofs. The full run alone supports
the following table. No timings from the timed-out probe were substituted.

```sh
python3 controls/compact_wasm.py --check evidence/compact-wasm-node.csv \
    --fixture "$FIXTURE" --reverse
```

Each row reports the median elapsed microseconds per operation. Construction
is time per inserted key from precomputed commitments. The interior proof
column covers seven queries, with the parent count per sweep of all seven.
The CSV retains p95 for operations with 21 samples. Its zero p95 entries
for three-sample construction mean insufficient samples.

|Layout|Live MiB|Reserved MiB|Build µs/key|Lookup hit µs|Hit proof µs|Interior proof µs|Parents|Replace µs|
|---|---:|---:|---:|---:|---:|---:|---:|---:|
|aos_native|130.21|130.65|706.286|6.434|7.027|1.106|0|263.575|
|terminal16|3.37|3.37|1616.479|5.859|12.059|567.876|1685|286.410|
|patricia16|2.75|2.75|1307.782|2.715|6.214|467.849|1685|267.278|
|aos32|130.21|130.65|718.625|5.917|13.600|1.094|0|254.974|
|terminal_soa32|3.37|3.37|1270.042|1.703|2.381|555.249|1685|306.682|
|patricia_soa32|2.75|2.75|1220.123|2.008|5.455|556.020|1685|244.705|
|soa32|130.21|130.65|820.466|1.272|7.803|0.908|0|261.338|
|terminal16_k16|11.24|11.38|744.666|2.094|6.112|9.445|53|291.491|
|patricia16_k16|10.63|10.76|711.799|2.191|6.245|10.183|53|281.324|
|patricia16_k4|34.66|36.39|748.275|1.916|2.215|3.196|13|254.992|
|patricia16_k64|4.35|4.35|811.282|2.531|4.075|123.866|341|284.729|
|patricia16_k8|18.64|19.30|804.205|2.057|6.293|5.803|29|263.351|
|patricia16_k32|6.48|6.48|1320.585|5.909|10.046|19.496|117|262.805|

The checker recalculates storage for this WASM32 ABI. A sum plus engagement
flag occupies 48 bytes. A checkpoint adds two 32-bit fields for 56 bytes.
A complete node takes 56 bytes and these compact configurations each take
144 bytes per slot across their arrays. The 257 writer frames occupy
14,392 bytes in complete storage and compressed 16-bit layouts.
They occupy 16,448 bytes in compressed 32-bit layouts, where
two links and four flags bring the eight-byte-aligned frame to 64 bytes.
The compact bindings reserve the known number of physical endpoints
and the conservative checkpoint bound.
The full bindings reserve the sum over levels of the smaller of 10,000
and that level's possible positions. Include an additional equally sized
arena when budgeting the atomic two-edit batch. None of the arena columns
includes caller-owned keys, the empty table, proof output or the runtime.

For the seven interior absence proofs, K16 cuts Patricia's 1,685 parent
operations to 53. This saves repeated reconstruction and requires 147,615
additional checkpoints. A verifier consuming a supplied 256-sibling proof
still reconstructs all 256 steps. Because parallel work varied during these
measurements, use the repeatable parent counts and memory budgets to choose
candidates and retime them on the target deployment before choosing a default.

## Complete WASI replay

Using the two previously checked binaries, each launcher subsequently ran
all 13 layouts on the same full fixture. The [WASIp2 log](evidence/compact-wasm-wasip2.log)
and [WASIp3 log](evidence/compact-wasm-wasip3.log) record elapsed wall time
of 472 and 453 seconds, the component fingerprints and exact comparisons
with the independent corpus and the GCC operation table. The two instances
shared the host with each other and with the build. The difference between
them is not an estimate of the speed of one WASI version relative to the other.

```sh
export WEBCPP_WASIP2_TEST_TIMEOUT=3600 WEBCPP_WASIP3_TEST_TIMEOUT=3600
python3 -B controls/compact_fixture.py "$FIXTURE" > "$OUT/data"
"$WEB/tools/boost/asio-wasip2/run.sh" "$OUT/compact-wasip2.wasm" \
    --measure < "$OUT/data" > "$OUT/p2.csv"
"$WEB/tools/boost/asio-wasip3/run.sh" "$OUT/compact-wasip3.wasm" \
    --measure --reverse < "$OUT/data" > "$OUT/p3.csv"
python3 -B controls/compact_wasm.py --check "$OUT/p2.csv" --fixture "$FIXTURE"
python3 -B controls/compact_wasm.py --check "$OUT/p3.csv" --fixture "$FIXTURE" --reverse
```

|Runtime|Full rows|Patricia16 µs|Patricia16 K16 µs|Live MiB, none / K16|
|---|---:|---:|---:|---:|
|[Node](evidence/compact-wasm-node.csv)|153|467.849|10.183|2.75 / 10.63|
|[WASIp2](evidence/compact-wasm-wasip2.csv)|153|698.251|11.964|2.75 / 10.63|
|[WASIp3](evidence/compact-wasm-wasip3.csv)|153|286.590|10.475|2.75 / 10.63|

The time columns are median microseconds per interior absence proof.
The work for seven divergent paths fell from 1,685 to 53 parents on each
target. Each measurement row uses 21 batches, except construction with
three. The zero P95 in construction rows denotes an unavailable percentile.
Counters for the same logical operation must agree across all five runs,
including GCC and Clang. The offline audit checks them in `controls/tries.py`.
