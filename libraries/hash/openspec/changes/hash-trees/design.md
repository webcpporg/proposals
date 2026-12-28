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

## Policy overload resolution

GEN-004, GEN-026, GEN-036 and GEN-038. Given an accepted policy with a
second overload that rejects writable children, every binary reduction
SHALL supply the same const lvalue position and children required by
binary_parent_hasher. This includes sparse heights and forest positions.
The leaf position is read-only. Given a policy that accepts an lvalue
position for unpaired, the caller SHALL lend a private copy and retain
its own cursor. When the policy changes the copy, later witnesses and
the computed root must still use the original geometry. This requires
constant space independent of depth and no copy of either child.

GEN-004, GEN-041 and MSM-003. The same rule applies to sparse levels.
A conforming bit or empty_at function can accept a size_t lvalue. Give
it an independent ordinal, even when the level is computed from a key
depth or denotes the empty leaf. If the callback increments its local
ordinal after reading it, lookup, replacement, deletion and compressed
proof processing SHALL still visit each required level exactly once.

## Audit integrity

GEN-050. The four versioned source inventories cover 771 rows at the
revisions in this draft. Removing a group, repeating a suite identifier,
blanking a test name or reporting success with an unknown target SHALL
fail the audit. Check the case counts and require evidence for applicable
rows and a reason for each excluded group. Validate every requirement
identifier against its scenario. Match named external targets to their
drivers and verify the test names against the checked-out source. The
report check can reject inconsistencies. Independent program runs remain
necessary to authenticate the recorded outcomes.

GEN-007 and GEN-020. A foreign workspace may own only a span and count.
Both compute_root overloads clear that workspace before reading, call
its append for each projected value and call root only on success.
For a two-slot workspace, a third leaf must fail without publishing a
partial root. The next call must work on the same storage.

## Architecture review

The twenty questions below refer to the interfaces in `webcpp::hash::trees`.
Examples are in `example/` and tests in `test/` of webcpporg/hash. A test
name identifies a source to inspect or run. Execution history is separate.
The guide in `doc/trees.adoc` describes the contracts and storage costs.

| # | Question | Answer and contract | Example | Test |
| --- | --- | --- | --- | --- |
| 1 | Root without a library container? | Yes. `fold_hashes` takes caller-owned frames in a standard array. `compute_root` accepts an external workspace with `clear`, `append` and `root`. Its usual workspace is a `basic_frontier`. | `trees_custom_topology.cpp` | `trees_fold_test.cpp` → `ordered_fold`, `trees_test.cpp` → `external_workspace` |
| 2 | External containers? | Yes. `compute_root` reads an input range. `basic_hash_tree` can borrow a span of slots, and `hash_tree_view` borrows them for reading. | `trees_stl_range.cpp`, `trees_materialized.cpp` | `trees_test.cpp` → `external_layout`, `properties` |
| 3 | External topology? | Yes. `tree_child_lookup` enumerates ordered children. `fold_hashes` accepts a combiner and a sink. Reserve one `fold_frame` per active level and bound the arity. | `trees_custom_topology.cpp` | `trees_fold_test.cpp` → `ordered_fold`, `bounded_fold` |
| 4 | Single-pass input? | Yes. `append_range` and both `compute_root` overloads project and append each element before advancing. | `trees_streaming.cpp` | `trees_test.cpp` → `stream`, `iterator_copies` |
| 5 | Heterogeneous sentinels? | Yes. `compute_root` accepts a distinct sentinel type. Stream views exercise a distinct end marker. `make_inclusion_proof` also accepts a bounded output cursor. | `trees_streaming.cpp` | `trees_test.cpp` → `stream`, `proof_output` |
| 6 | Standard projections? | Yes. `compute_root` uses `std::invoke` for member pointers and callables, including projections on proxy references. | `trees_projection.cpp` | `trees_test.cpp` → `projections` |
| 7 | Commitments with metadata? | Yes. `commitment_t` can carry a hash and a checked sum. The policy defines the preimage, and equality must include all authenticated fields. | `trees_mssmt.cpp` | `trees_mssmt_test.cpp` → `vectors`, `bounds` |
| 8 | Multiple roots? | Yes. `compute_roots` leaves peaks in the workspace. `basic_frontier::roots` visits occupied heights in descending order. After removals, `forest_snapshot` also records historical slots. | `trees_utreexo.cpp` | `trees_forest_test.cpp` → `prefixes`, `vacant_peak` |
| 9 | Non-integral positions? | Yes. `fold_hashes` uses the caller's position type. The dense binary layout uses its own `position`. | `trees_custom_topology.cpp` uses an enum | `trees_fold_test.cpp` → `ordered_fold` uses `address` |
| 10 | Position-dependent blanks? | Yes. The fold combiner sees the logical position even for a blank. The MLS adapter includes each leaf index in its preimage. | `trees_mls.cpp` | `trees_mls_test.cpp` → `blanks`, `proposal_case` |
| 11 | Height-dependent empties? | Yes. An ordered policy can derive padding from the unpaired parent's height and base layer. A `sparse_policy` supplies `empty_at(height)`. | `trees_bittorrent_v2.cpp`, `trees_mssmt.cpp` | `trees_profiles_test.cpp` → `torrent_padding`, `torrent_layer`. `trees_mssmt_test.cpp` → `canonical` |
| 12 | Recompute one path? | Yes. With clean siblings, `update_leaf` and `recompute_path` combine one parent per level. `recompute_dirty` shares ancestors across edits. An incomplete update hides the root. | `trees_incremental_update.cpp` | `trees_test.cpp` → `changed_paths`, `property_update` |
| 13 | Verify independently of storage? | Yes. `verify_inclusion` takes a trusted commitment, leaf commitment, index, extent, proof range and policy. The example clears the tree first. | `trees_inclusion_proof.cpp` | `trees_test.cpp` → `proofs`, `verification_errors` |
| 14 | No internal allocation? | Yes for fixed storage and non-allocating providers, commitments and callbacks. The caller budgets scratch, proof output and stack space. | `trees_no_allocation.cpp` | `trees_allocation_test.cpp` → `streaming`, `folding`, `cache_storage`, `forest_storage`, `dense_proofs` |
| 15 | Without exceptions? | Yes. Fallible calls such as `compute_root` return `boost::system::result`. The `hash-run` rule builds a second program with exception handling off. | `trees_errors.cpp` | `trees_test.cpp` → `policy_failures`, `verification_errors`. See `test/Jamfile`. |
| 16 | WASM32? | Yes for the recorded builds below. A 32-bit platform has narrower extents and smaller stack budgets. `storage_size` checks the extent. | `trees_wasm.cpp` | `trees_test.cpp` → `limits`, `invalid_geometry`, `deep_tree::maximum_depth` |
| 17 | Replace the digest backend? | Yes. `hash_pieces<Digest, Size, Backend>` defaults to `default_backend<Digest>`. The caller must enable and link the selected incremental engine. | `trees_quick_start.cpp` uses the default | `trees_backends_test.cpp` compares Hash2 and BearSSL for 256 SHA-256 inputs |
| 18 | Independent of webcpp::crypto? | Yes. The umbrella `webcpp/hash/trees.hpp` and its components include only hash headers directly within WebCPP. | `trees_wasm.cpp` | `interop/headers.py` → `collect`, `check_headers` |
| 19 | Independent of protocols? | Yes. The public headers export topology, policy contracts and algorithms. The protocol encodings live in examples and test adapters. | `trees_custom_topology.cpp` | `trees_test.cpp` → `stream` uses an arithmetic policy. `trees_fold_test.cpp` uses an external combiner. |
| 20 | Sixth consumer without changing existing algorithms? | Yes. A transparency log opts into `append_only_policy` and can use `make_consistency_proof`, `verify_consistency` and `verify_inclusion`. | `test/interop/profiles.cpp` supplies the executable log adapter | `trees_test.cpp` → `consistency`, `consistency_errors`. `interop/profiles.cpp` → `read_log` |

### Limits of the evidence

* The external_workspace test uses an array and span to accept two leaves,
  rejecting a third before finalization. The standalone example without a
  library container uses the fold path.
  Dense slots require a contiguous layout. Sparse keys, forest positions
  and external node handles use distinct interfaces.
* A frontier retains peaks only. Proof generation requires accessible
  siblings. Cache context identifiers must distinguish incompatible policy,
  shape and snapshot generations. The caller authenticates the trusted root.
* The focused run recorded in [STATUS.md](reference/STATUS.md) at hash 0205413 covered native
  GCC, WASIp2, WASIp3 and Emscripten on Node. Each had 12 header compilations,
  22 test runs and 19 example comparisons. The maximum-depth case
  exercises the default WebAssembly stack budget on this revision.
  Multiproof reduction reserves one optional commitment per bit of
  `size_t`. Consumers with large values must budget that stack space.

### Source inventory

Across `profile-sources.csv`, `mls-sources.csv`, `utr-sources.csv` and
`msm-sources.csv`, zero rows with a positive `applicable_cases` count lack
a recorded `pass`. The table counts source records. One record can cover
many vectors and two sources can exercise overlapping inputs.

| Profile | Records | Recorded pass | Recorded not_run | Applicable cases recorded |
| --- | ---: | ---: | ---: | ---: |
| Bitcoin | 13 | 3 | 10 | 17 |
| BitTorrent v2 | 21 | 12 | 9 | 20 |
| MLS | 20 | 6 | 14 | 128 |
| Utreexo | 5 | 5 | 0 | 78 |
| MS-SMT | 19 | 8 | 11 | 1,019 |
| Certificate Transparency | 693 | 196 | 497 | 196 |
| Total | 771 | 230 | 541 | 1,458 |

All 541 unexecuted records have zero applicable cases in this inventory.
The 489 compact subtree proofs in CT-S212 through CT-S700 require a
different range representation. The source comparisons BTC-S701 through
BTC-S710, BT2-S711 through BT2-S719 and CT-S720 through CT-S727 include
embedded upstream tests or incompatible pairing rules. Fourteen MLS
records overlap Working Group cases. Ten MS-SMT records duplicate the
Go data and MSM-S19 uses incompatible sum encoding and empty roots.
MLS-S19 separately contributes one case after excluding four duplicates.
The inventory does not establish coverage of every external implementation.

GEN-001 and GEN-050. The optional rendered check SHALL map the declaration
inventory to the anchors in the generated hash guide. An overload family
has one group anchor in addition to its individual declarations. A missing
overload, missing guide section, duplicate anchor or unresolved local target
must fail even if all the executable examples passed.
