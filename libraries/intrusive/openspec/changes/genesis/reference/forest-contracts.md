# External forest witness operations

The pinned baseline webcpporg/hash 020541374a5d4e434c80e26a64277cc207949837
passed its 47 Rust, 29 Python (28 shared) and 512 deterministic differential
cases on GCC 14.2. Reuse the checksum-pinned Python fixture stream only.
The new consumer must independently derive every coordinate, digest and
retained proof. There is no binary encoding contract.

| Source | Decision | Consumer |
| --- | --- | --- |
| Boost.Intrusive 1.93 bstree_algorithms | A structural routine takes a node source, with no key comparison, hook or rotation. Perfect peak geometry determines the links. | make_forest_proof |
| Boost.Intrusive 1.93 set | No set interface. The immutable stump is a public snapshot, witness ranges are spans, transaction cells use external indices. | update_forest |
| utreexo/utreexo a4a905f65434cd610c9ed8c48e59ce9f55ba06a0 stump.go, utils.go, prove.go | Verify before deleting. Promote a sole child. Preserve historical counts and descending peak order. | verify_forest_proof, update_forest |
| mit-dci/rustreexo b73cbac1f425f0e849faa279982ef4f5ec9f3754 src/stump, src/proof, src/util | Encode row and offset at the local row ceiling for JSON or at row 63 for proof APIs. Capture old deletion positions, final addition positions and absorbed empty peaks. | test/interop/forest.cpp |
| utreexo/pytreexo dda2e12a58023b829c22af34c06776adb1c452f6 | Independent additional promoted-position case. | test/interop/forest.py |

A position is a row above leaves and an offset within that row. Accept
historical counts below 2^63. An occupied target must lie in a real peak.
Proof inputs can be unsorted. Order each target with its value and require
exactly the row-major auxiliary sequence. Reject duplicate or overlapping
claims. Only an authenticated mismatch returns false. Structural and provider
errors propagate. Verification requires no persistent node database.
A generator reads missing siblings from the supplied source.

A transaction authenticates deletion and retained witnesses independently,
joins the disclosed positions, erases marked targets, contracts unary paths,
then appends. Retained leaves and remembered additions must have a fresh
verifiable witness after promotion. The returned candidate borrows its
transcript from the caller's cells. No failed plan mutates the trusted state.
Input spans and output buffers must be stable, exclusive where mutable and
disjoint. Use O(k log k) time for k disclosed and inserted nodes, plus
commitment operations and bounded per-height bookkeeping. Internal state
is bounded by the number of count bits. Only caller scratch grows with k.

Given two independent paths, when they share an ancestor, then emit each
required sibling once. Given an invalid removal, when adding to the same
batch, then no replacement is accepted. Given a previously retained proof,
when a sibling disappears, then the surviving target can occupy a higher
row. The same commitment may move without rehashing.

## Append-only postorder materialization and persistent paths

The Grin MMR overview at
https://docs.grin.mw/wiki/chain-state/merkle-mountain-range/
(SHA-256 07bae66031000a5830e016de3f3459a965f9c531cc036b629bf2a59defedb4f7)
uses postorder positions and high-to-low peaks. It also specifies rules
for hashing positions and bagging peaks. Those are consumer choices.
Compare carry geometry to the authenticated forest without conflating
postorder with row-major labels. Like indexed Boost.Intrusive algorithms,
our adapters borrow caller positions and use the natural access operations,
without inventing object hooks or introducing an implicit allocation.

* mmr<T> binds a disjoint, initially empty span of optional commitments.
  Its destructor clears the materialized prefix. No copying or moving.
  Append one ready leaf and combine(position,left,right), giving the parent
  its zero-based postorder position. Failures leave the committed prefix
  unchanged. Iteration exposes a read-only physical prefix and peak records.
  Position conversion requires an explicit base and checked extent.
  Given seven leaves, when the eighth arrives, then three carries reduce
  three peaks to one and total materialized positions rise from 11 to 15.
  Given two nodes in different peaks, when asking for an ancestor, then
  return explicit absence. Position queries take bounded logarithmic time.
* snapshot_pool<T> borrows empty client records. Each snapshot is a root
  descriptor containing identity, generation and slot. Descriptors are valid
  only during that binding. Nodes are immutable once installed. Leaves and
  joins use single slots, balanced children of equal height and at most 63
  edges per path. Replacing a leaf stages a new path in a separate client
  buffer and publishes only after all fallible operations have succeeded.
  Given two roots sharing a branch, when comparing them, then skip equal
  identities and deliver changed leaf indices and values. Replaying the
  emitted delta on the original produces the target commitment.
  Given a retained root set, when collecting other slots, then preserve
  precisely the union of reachable nodes and reject stale handles on reuse.
  Marking reuses the slots' own links. No topology, commitment, index or
  lifetime mechanism depends on a protocol or on a dynamic allocator.
