## Context

The wrapper already computes unkeyed digests. Ordered parents are generally
neither associative nor commutative. Reduction order and the treatment of
missing children affect interoperability.

| Capability | Bitcoin | BEP 52 | MLS | Utreexo | MS-SMT |
|---|---|---|---|---|---|
| Parent input | ordered, twice | ordered | position payload | ordered | hashes and sums |
| Leaves | txids | short final block | indexed optional | supplied | keyed value and sum |
| Missing child | duplicate | pad by height | hash blank position | promote | pad by height |
| Root state | hash and mutation | optional per file | tree hash | multiple peaks | hash and sum |
| Witness | transaction branch | aligned ranges | internal paths | batch | presence or absence |
| Change | rebuild or path | piece | dirty ancestors | delete then append | replace path |

## Goals / Non-Goals

Use one config-first, header-only family, including hash/trees.hpp in hash.hpp.
Protocol encoding, authentication of roots, thread scheduling, I/O, key
management and allocation belong to callers. No backend, pin or ABI change.

## Decisions

### Vocabulary, concepts and associated types

Height zero denotes leaves. A position contains height and horizontal
offset. A virtual child has no stored value. An MLS blank has a real position.
A zero digest may be occupied. A missing slot has no commitment. A dirty one
needs a new value. A pruned subtree retains a trusted digest.

Use standard input_iterator, sentinel_for, ranges, identity and invoke,
never require contiguous input for streaming. binary_parent_hasher<P,Pos>
requires parent(Pos,left,right) returning result<C>. leaf_hasher<P,Pos,R>
requires leaf(Pos,R) with the same result. ordered_policy<P> adds
unpaired(parent_position,left) and empty_root() returning result<C>. These
operations cost one policy call. A binary combiner qualifies for forests
without knowing finalization, a pure digest function does not. A pointwise
leaf policy alone cannot reduce. C is commitment_t<P>, the policy's
commitment_type. Equality includes metadata. Copies of values need no
default constructor. node storage uses optional, iterators use standard
traits. The policy, position and storage need no shared base class.

### Public interface and contracts

* hash_pieces<Digest,Size,Backend>(byte_pieces) streams bytes into a fixed
  array. Pairing and domain separation belong to policy functions.
  GEN-046 and MLS-007 require one update per piece, including empty
  spans. The data pointer passed to the engine must be non-null even
  at length zero. Stream digests see no additional bytes. TupleHash
  preserves an empty element, and an empty list makes no update call.
* basic_frontier<C,Levels> owns one optional peak per bit. append(value,policy)
  stages a carry before publication. append_range retains successful prefixes.
  peak(height), roots(), root(policy), size(), capacity(), empty(), clear()
  inspect or reset. compute_root(first,last,policy,frontier,projection) and
  its range overload reuse the supplied workspace. compute_roots preserves the
  peaks. No iterator escapes. Peak discovery takes logarithmic time, each
  insertion amortized constant parent calls, each query logarithmic time.
* topology(leaves) represents a perfect binary envelope with breadth or
  in-order indexing. Traverse leaves, levels, nodes, children, subtree,
  internal nodes, preorder, inorder, postorder and paired path_steps.
  A path costs O(height), DFS visits each position once. Views borrow data.
* basic_hash_tree<C,Storage> owns its supplied array or borrows a span.
  hash_tree_view is read-only. size counts materialized slots. Lookup,
  replace, invalidate and recompute operate on positions. A dirty path hides
  the old root until recomputation succeeds. A bounded basic_hash_cache
  keys entries by caller identity (including shape, policy and generation).
  Different contexts never share hits. Commits require exclusive access.
  Dirty siblings share recomputation. diff and find_first_difference skip
  equal commitments under compatible contexts. Equality authenticates
  neither geometry nor payload independently. Validate shapes and hashes.
* basic_proof stores bounded positioned witnesses. proof_view and
  multiproof_view borrow. make_inclusion_proof emits real siblings in
  bottom-up order. verify_inclusion consumes the exact canonical sequence,
  deriving implicit children. make_multiproof and verify_multiproof use
  unique targets and canonical shared helpers. Merge and extract by
  position, reject conflicts. make_range_proof and verify_range_proof
  bind aligned power-of-two subtrees at a base level. make_consistency_proof
  and verify_consistency use prefix log semantics only for opt-in policies.
  A zero prefix uses the empty log root. Equal extents need identical roots.
  Proof generation from available nodes and verification cost O(height)
  for one target. A bounded unsorted target list can require quadratic work.
* The additional [fold](reference/mls-design.md), [forest](reference/utr-design.md)
  and [sparse](reference/msm-design.md) contracts define external positions,
  their concepts, workspace, storage and proof operations.

### Errors and costs

All fallible computations return nodiscard boost::system::result. A malformed
position, shape, conflicting proof or profile gives invalid_parameters.
An exhausted destination gives invalid_output_size. Arithmetic overflow gives
input_too_long. Backend errors pass through unchanged. A valid mismatch gives
false. The nine existing codes stay fixed. Buffers must be disjoint except
where explicitly documented. Failed scratch writes may remain. No caller
may publish such a buffer. No algorithm allocates. Callback and external
storage costs are additional. All sizes count elements unless stated otherwise.

### Alternatives, risks and migration

A universal proof encoding would lose profile information. A virtual tree
base would tie topology to storage. A hidden cache would couple independent
contexts. Existing code needs no migration. The principal risks are stale
caller identities, incorrect byte order and confusing an unavailable witness
with absence. Use tests with independent expected values and explicit errors.

## Verification

Run offline C++ cases with exceptions on and off, optional checksum-pinned
full corpora, differential and allocation tests, then B2 reports, sanitizers,
release throughput runs and documentation checks. Embed compiled examples.
Track unexecuted cases separately in reference/STATUS.md.

## Open Questions

The owner decides release scope, final public names and long-term corpus hosting.

### Additional contracts from review

GEN-010 forbids borrowing roots or slot ranges from temporary owners.
GEN-041 uses basic_hash_tree::prune(position) returning result<void>.
A clean subtree root remains usable as a commitment while its descendants
are discarded in O(subtree size). Reject a missing or dirty root before any
writes. To restore the branch the caller has to supply the missing values.
invalidate_subtree(position) marks its internal nodes and ancestors dirty,
preserving leaf commitments. It costs O(subtree size + height). GEN-022
requires widening validated indices before direction shifts. The aligned
range sender and receiver both require the complete padded extent (BT2-018).
GEN-046 compares segmented hashes on Hash2 and BearSSL under the same tag.

GEN-018 and GEN-048 require validate_hashes to stop on the first failed
read, including failure to retrieve the parent. A caller may use a
stateful external store that cannot service another request after an
error. This rule preserves the original error and bounds work after a
failed lookup.

For GEN-018 and GEN-048 a view may expose its root through a separate
index. Given clean slots and a readable advertised root, when the two
commitments disagree, validate_hashes SHALL return a successful false
result. This includes the single leaf case. If the slot at the root
coordinate is unavailable, validation SHALL propagate the read error.
During one traversal only one positional read of this slot is needed.
The independent root accessor is called after the parent checks.

## Cache and frontier lifetime review

GEN-010, GEN-021 and GEN-030. A cache lookup borrows a value only from
a live lvalue cache. The returned pointer SHALL address the stored
commitment itself, including for types with an overloaded address-of
operator. If construction in a new or existing slot throws, the cache
SHALL leave that slot free, with the count reflecting the remaining
entries. Callers needing to retain a previous entry across a throwing
move should stage that change separately.

GEN-026 and GEN-034. A frontier lends read-only children to the parent
operation. A failed carry MUST preserve the previous peaks and count.
An overload accepting mutable operands cannot change a stored peak.

GEN-043 and GEN-044. A left sibling extends both log roots. A right
sibling extends only the newer root. A shared reader checks whether
multiproofs and consistency proofs contain the requested witness before
advancing the iterator. Each verifier checks for trailing nodes.

## Full lane evidence (GEN-049 and GEN-050)

The official reporter judges every built target. A passing partial run can
still omit a planned target. For a full library run, verify_lane.py takes
a lane name, the matching dry-run log and the XML. Both B2 invocations
use the same build directory and flags except for dry run and XML output.
The verifier SHALL reject empty or repeated targets, a changed set of
output paths, a failed verdict, more than one build per target, or a
missing execution for a run or checked example. It SHALL check the failed
step of a negative test. A target declared but inactive in this toolset
has no verdict and is excluded. The check supplements the official
report, which remains mandatory. It reads only local evidence.

## Bounded snapshot reads and input limits

GEN-035 and GEN-048. Given two disjoint compatible snapshots with stable
accessors, when copying a delta, the algorithm SHALL read each visited
source position at most once. A changed leaf's value used for comparison
is also the value written to the candidate. For two different two-leaf
snapshots with both leaves changed this means three source reads, two
replacements and one parent combination. Equal roots require just one
source lookup. The first read or replacement error stops the traversal.
Earlier writes may leave the candidate dirty. Discard it and retry from
the original snapshot. A failed candidate must never be published.

GEN-013, GEN-017, GEN-020 and GEN-022. An invalid envelope has no rows
or traversable positions. Out-of-range positions yield no children,
descendants or path steps. A nonminimal envelope, an excessive logical
count or an undersized slot span makes a view invalid. Algorithms must
not index such storage. In a partial tree, invalidate and prune leave
virtual positions alone.

GEN-030 and GEN-031. Erasing or invalidating a missing context and
position pair leaves occupancy unchanged. Invalidating twice reserves
one slot. Refreshing the same pair restores a hit even at capacity.

GEN-022, GEN-039 and BT2-018. Reject empty or unrepresentable multiproof
extents and out-of-bounds targets before hashing. The range sender and
verifier SHALL reject a base above the root, a shift at the width of
size_t and an aligned interval extending past its row. These checks do
not require storage proportional to the claimed extent.

UTR-018 and UTR-019. A transition used to refresh a cached proof must
start at the trusted historical count and never decrement it. Reject a
candidate with a peak at an unset bit. An out-of-domain historical count
cannot participate in an update, even with an empty batch.

## Maximum-depth proof and stack budget

GEN-022, GEN-035 and GEN-038. Given a perfect binary envelope at the
largest representable power of two, one changed final leaf and a
512-byte commitment, an ordered walk SHALL inspect just the affected
path and its siblings. A canonical proof for this leaf contains one
witness per level. It must verify in the default WASIp2 debug build
with the supplied array, without reserving call frames for every node
on the path. A synthetic view supplies the other commitments on demand.

Use the existing depth-first cursor for dense recomputation, comparison
and witness generation. A pruned position advances past its descendants.
Visit only logical children and read clean values before propagating
errors. Comparison retains the one-read contract. The proof reducer
descends to a leaf or supplied witness. On ascent it retains a completed
left child only while reducing its right sibling. Store at most one
optional commitment per bit of size_t. The extra space is fixed by the
architecture and value type, even when the path is short. A very large
value type can still exceed a caller's stack budget. A consumer can use
small handles with an external store instead.

The same reduction order applies to an aligned range whose terminals
are at a higher base level, and to consistency subtrees whose rightmost
branch can be incomplete. Append-only policies promote that branch.
Ordinary policies must preserve the position of every unpaired parent.
Errors from a lookup or policy stop traversal before the next witness.
No proof format or hash preimage changes.

GEN-007 through GEN-009. Both streaming entry points consume one cursor
through a shared loop. The iterator overload advances its local copy
and borrows the sentinel by const reference for the duration of the
call. A projection is applied before increment, including on proxies.
