# SUC-005 supplemental wasm32 boundary checks

This control characterizes the existing, unchanged implementation. The
[contract](succinct-contracts.md) requires checked arithmetic and preserves
output on failure. The following cases are specified before running the
control. There is no artificial failing implementation.

## Input and independent expectations

The fixture owns 196,606 bytes. At offsets 2i and 2i+1 it stores the high
and low bytes of i for i in [0, 65536). The rest of the buffer contains
zeros. Key i borrows 65,536 bytes starting at 2i. Every window fits and
the first two bytes make the keys distinct in unsigned lexicographic
order. Shared input bytes are read only. No output aliases the input.

- **SUC-005-L1.** Given 65,536 such keys and the exact 262,144 scratch
  entries, when sizing or building with literal tails on wasm32, then the
  sum of key lengths is 2^32. Both operations must return the library's
  overflow error. A deliberately short destination must remain unchanged.
- **SUC-005-L2.** Given the same keys with one byte removed from the last
  window, when sizing with literal tails, then 2^32 - 1 input bytes fit
  exactly. The first two levels consume 256 + 65,536 labels and two
  bytes per key. The tail length must be 4,294,836,223 bytes. Check exact
  word and offset counts as well. Building into the same short destination
  must now fail for insufficient capacity. No giant tail column is needed.
- **SUC-005-L3.** Given the exact-maximum input from L2, when sizing without
  tails, then the uncompressed edge count would be 256 + 65,536 +
  4,294,836,223. The traversal must stop before counting an edge that
  would make the topology length 2E + 1 equal to the reserved all-ones
  sentinel. This is a separate long-running check on a real key set.
- **SUC-005-L4.** Given a real array with 2,147,483,647 byte objects on a
  wasm32 runtime with sufficient address space, when binding that many
  labels, then the same reserved topology length must be rejected as
  overflow. This optional external allocation is independent of L1–L3.
- **SUC-005-L5.** Given only a record count, when computing workspace
  requirements immediately below and above the 4N arithmetic boundary,
  then the last valid count must succeed and the next count must fail.
  This tests the numeric interface without constructing a huge span.

The tests will also check scratch sentinels. No procedure creates a span
over nonexistent storage. These are functional checks on other targets,
separate from native line and branch instrumentation.

## Reproduction

Install the WebCPP versions of the two SDKs and make Node and Wasmtime
available on `PATH`. From the reference directory, use the same Boost
installation and WebCPP launchers as the [other wasm32 runs](succinct-wasm.md).

```sh
python3 controls/succinct_limits.py --webcpp "$WEBCPP" --boost "$BOOST_INCLUDE" \
    --targets emscripten wasip2 wasip3 --plain
```

Omit `--plain` to run only L1, L2 and L5. L4 has its own `--labels` switch
and a large address space requirement. Each launch must exit successfully
and print exactly the expected sequence of case identifiers. The
[control](controls/succinct_limits.cpp) checks result categories as well
as values without relying on assertions enabled only in debug builds.

## Why the native coverage report is separate

The line numbers refer to the tested version of
[succinct.hpp](source/include/webcpp/intrusive/succinct.hpp).

| Line | Condition | What is needed |
| --- | --- | --- |
| 224, 263 | Edge limit and propagation to the sizing caller | L3 traverses 2,147,483,646 edges before the next insertion would consume the reserved bit length. On a 64-bit machine the comparable walk requires over 9 quintillion edges. |
| 291 | More than `SIZE_MAX / 4` input descriptors | Even on wasm32 this needs at least 2^30 string views. At eight bytes each the input array alone needs eight GiB of contiguous space in a four-GiB address space. L5 checks the numeric limit independently. |
| 300 | Sum of string lengths exceeds `SIZE_MAX` | L1 uses overlapping windows to cross the limit without allocating four GiB. L2 stays one byte below that sum. |
| 837 | Label span reaches `SIZE_MAX / 2` | L4 needs a real contiguous allocation of almost two GiB before runtime overhead on wasm32. On x86-64 the label array alone would require almost eight EiB. |

No source lines or branches are excluded from the native counters. A
successful wasm32 check exercises the same contract at that width. It
cannot be counted as a newly instrumented native line.

## Execution on the frozen candidate

The [captured runs](evidence/succinct-limits.log) include SHA-256 values,
tool versions, flags, module sizes and verified markers. The separate
L4 run used the following command after the other runs ended.

```sh
python3 controls/succinct_limits.py --webcpp "$WEBCPP" --boost "$BOOST_INCLUDE" \
    --targets emscripten --labels
```

| wasm32 runtime | L1, L2, L5 | L3 | L4 |
| --- | --- | --- | --- |
| Emscripten on Node 24.22.3 | Pass | Pass, 67.472 s | Pass |
| WASIp2 on Wasmtime 50.0.1 | Pass | Pass, 66.034 s | Not run |
| WASIp3 on Wasmtime 50.0.1 | Pass | Pass, 66.619 s | Not run |

Five distinct checks produced 13 passing case executions. The long walk
times include process startup and shared-host contention. They are
reproduction guidance only. L4 ran once on Node with growth allowed up to
three GiB. The client used an explicit uninitialized byte array and wrote
only the two end guards. The full label extent returned overflow. Removing
one label passed the extent guard and exposed the missing topology as
invalid state. The limit on linear memory is separate from resident memory.
The large allocation was intentionally omitted on both WASI targets.

On this header revision L1 exercises the failure at line 300. After L2
establishes that the input sum fits, the only overflow in the plain walk
is the edge cap at lines 224 and 263. L4 checks the independent bind cap at
line 837. These observations follow from results at the public boundaries.
No instrumented wasm32 line counts are claimed. The defensive condition
at line 291 still has no valid full-span invocation on these targets.
