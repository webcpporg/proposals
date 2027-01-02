# BranchV1 interoperability for authenticated binary tries

## Acceptance contract before running the control

These checks extend CMP-009 without changing the implementation. Existing
`source/test/compressed_sparse.cpp` already compares two known two-leaf
answers, checks an inclusion, absence, overflow and edits. The existing
external JSON proof run in `source/test/interop/sparse.cpp` exercises
BranchV0. This is characterization of the current public interfaces.
There is no deliberately failing implementation stage.

| ID | Given | When | Then |
| --- | --- | --- | --- |
| BV1-01 | The canonical empty leaf and the Go branch examples | Build 256 empty parents and combine the three special child pairs | All 257 empties agree with the independent chain. The nonempty children, nonzero amount on an empty digest, and paired empty roots all use the 80-byte V1 input |
| BV1-02 | The Go two-asset tree with distinct 100-unit leaves | Set each nonempty sibling amount to zero, preserving its digest | Each altered proof reconstructs its own independently predicted 100-unit root. The other altered root and the original 200-unit root both fail |
| BV1-03 | A reproducible set of synthetic proof paths with zero or nonzero leaves, empty runs and mixed siblings | Verify against independently accumulated V0 and V1 roots | Each version matches its own complete digest and amount, including wholly empty paths |
| BV1-04 | The first 128 distinct entries in the pinned insertion order | Insert the original payloads and sums, read every member and request absence proofs | Match independent roots, counts, all 256 logical siblings and compressed bytes. Reject V0 verification of the nonempty V1 anchors |
| BV1-05 | An occupied tree with more than one positive amount | Attempt to insert and replace with the maximum unsigned 64-bit sum | Both updates and both proof checks signal overflow. The root, count, addressed leaf and witness are unchanged |
| BV1-06 | The same tree | Replace 16 payloads and amounts, then erase every key | Match each transition against both independently computed anchors, verify the resulting proof and finish at the canonical empty root |
| BV1-07 | The same events and anchors | Use the original sparse binding and both compression modes with and without 16-level checkpoints | All five physical configurations give the same logical results on GCC and Clang |

The oracle uses Python's standard `hashlib.sha256` and an uncompressed map
of logical prefixes. It does not call the C++ implementation. The C++
consumer hashes original application bytes through the existing
`intrusive/examples/mssmt/tree.hpp` adapter. It must perform the edits,
construct proofs and check independent anchors. No comparator accepts a
backend error as a negative result.

## Reproduce offline

Use an existing checkout of
[Taproot Assets](https://github.com/lightninglabs/taproot-assets/tree/3472f9e31d2b5d3c3007b8580582fa7a805c9075/mssmt)
at `3472f9e31d2b5d3c3007b8580582fa7a805c9075`, under the project's MIT
license. The [driver](controls/branch_v1.py) validates the seven SHA-256
digests listed in the [run log](evidence/branch-v1.log) before it generates
any inputs. No external vectors or Go code are copied into the proposal.

From the reference directory, use a native GCC and Clang with Boost 1.93.
The variables `GXX` and `CLANGXX` accept compiler commands. Set `BOOST_INCLUDE`
to the parent of the Boost headers. The test uses WebCPP's no-exceptions
handler from `tools/throw_exception.cpp`.

```sh
python3 controls/branch_v1.py --taproot-assets "$TAPROOT_ASSETS" \
    --webcpp "$WEBCPP" --boost "$BOOST_INCLUDE" --output "$TMPDIR/branch-v1.log"
```

On the measured Linux x86-64 host, `GXX` was `g++`. The Clang command used
the project's emsdk LLVM driver as a native compiler with
`--target=x86_64-linux-gnu --sysroot=/ --gcc-toolchain=/usr --ld-path=/usr/bin/ld`.
The driver compiles and runs the [C++ checker](controls/branch_v1.cpp)
once per compiler, sequentially. Its executable and generated text stream
are temporary. Neither depends on a Go toolchain or a network connection.

## Mapping and oracle boundaries

* `node.go` and `tree.go` define the branch preimage and canonical empty
  lookup. The root consumes the low bit of the first address byte. Python
  keeps one dictionary per depth keyed by the low bits of the integer
  obtained from the address in little-endian order. Each mutation updates
  the affected prefixes. An extra pass reconstructs the same root using
  leaf-first sibling values and individual byte decisions.
* In `branch_v1_test.go`, Go's `EmptyTree[10]` corresponds to C++ height
  246 above the leaves. A child with this digest and a nonzero amount
  takes the ordinary V1 path. A pair of empty roots uses the same ordinary
  path because the Go empty lookup excludes the root. The checker passes
  this pair to the highest legal parent height to exercise its byte
  encoding. There is no 257th parent level in a 256-bit dictionary.
* Go recognizes matched canonical empty digests with both amounts zero
  through a height map. The example adapter checks the expected child
  height. A pair of matching nonroot empties deliberately misplaced at a
  different level can therefore be interpreted differently. These tests
  establish agreement for correctly positioned empties and the named
  branch cases. They make no equivalence claim for misplaced pairs.
* The two 100-unit leaves and the altered sibling amounts correspond to
  `TestBranchV1SiblingSums` in `branch_v1_tree_test.go`. The larger workload
  follows `TestBranchV1Trees` with fixed input and additional replacement,
  overflow and absence cases. The sixteen mixed paths use deterministic
  SHA-256 input strings and forced runs of empty siblings in place of the
  Go property generator. They exercise both versions of proof verification.
  No upstream Go test executable was run by this control.
* `proof.go` and `encoding.go` define root reconstruction and the wire
  fields. Python emits a big-endian two-byte explicit sibling count,
  ordered 32-byte digest and eight-byte big-endian amount pairs, then
  256 low-bit-first omission flags. The checker expands the packet,
  compares all 256 siblings with its own generated path and re-encodes it
  byte for byte. Failed verification and structural errors are distinct.
* The public `mssmt_tree_proofs.json` contains BranchV0 answers. Here the
  oracle takes only the addresses, leaf payloads and amounts from its first
  128 insertions plus the ten exclusion addresses. All BranchV1 anchors
  and packets are newly computed independent expectations. This is not a
  claim that upstream publishes V1 JSON answers or that the full 10,000
  leaves were replayed for V1.

## Observed results

The final checks passed with GCC 14.2.0 and Clang 24.0.0git on Linux
x86-64, C++23 with `-O2 -DNDEBUG -fno-exceptions -Wall -Wextra -Werror`.
Each checked the 257 empty commitments, 256 V1 combinations of equal
empty children, three special branch inputs and 16 mixed paths under
both versions. The five tree configurations replayed the same 690 events
per compiler. This is a single logical workload. The following counts
apply to each run.

| Events | Count | Check |
| --- | ---: | --- |
| Insert | 130 | Two specified leaves and 128 corpus leaves |
| Replace | 16 | Every eighth corpus leaf, with a binary payload and a distinct large amount |
| Delete | 130 | Both trees return to the same empty root and release all checkpoints |
| Read member | 144 | Original 128 and 16 updated addresses |
| Read absent | 266 | Ten fixture addresses and 256 single-bit changes of the first key |
| Overflow | 2 | New and existing key, including the matching proof operation |
| Alter sibling sums | 2 | Each modified proof resolves to its own anchor only |

The 276 successful edits passed transition verification. All 688 ordinary
events included a proof comparison and round trip. The 686 witnesses for
nonempty post-states also failed verification under V0 as expected. The
other two witnesses describe the empty tree shared by both versions.

| Snapshot | Expected and observed digest | Sum |
| --- | --- | ---: |
| 128 corpus leaves | `2d44e3d7e2f2b29af2ffc51fa76df65de5b07f750278ef5b8bd235f43521af59` | 250676968574 |
| After 16 replacements | `036968651a01975b49aee20ce8702e3029545faa1a98f029b0aa6be9d53664e5` | 1161981969448359369 |

The initial harness sized each arena for 128 addresses. The original
binding had 32,022 occupied positions and a 32,127-slot limit. The
overflow probe would need 32,266 positions for a 129th address. The
binding checks capacity before combining amounts, so the first GCC
run stopped at the overflow assertion. The final harness sizes all
arenas for 129 addresses, providing 32,376 original slots. Both arithmetic
overflow checks then exercised the intended branch. No library behavior
changed.
