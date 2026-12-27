# Forest contracts

This draft covers UTR-001 through UTR-020 in trees/forest.hpp. It supplements
single-root multiproofs. No protocol types enter the library.

## Vocabulary and boundaries

* `forest_position { std::size_t height, std::uint64_t offset }` addresses a
  complete aligned subtree. Its leaf interval starts at offset times two to
  the height, with that same power as width. The offset counts from the left
  of the whole forest. Positions sort lexicographically, lowest row first.
* `forest_node<C> { forest_position location, std::optional<C> value }`
  associates a target, proof sibling or change with its exact row and column.
  Disengagement specifies deletion. An engaged all-zero digest stays present.
* `forest_snapshot<C> { std::uint64_t leaves, std::array<std::optional<C>,63> peaks }`
  indexes peaks by height. Set bits in leaves select the root slots, read high
  to low including empty roots. Slots at unset bits must be empty. The counter
  records historical additions and stays below 2^63 for interoperable coordinates.
* `forest_workspace<C>` groups mutable spans of forest nodes for pending, removed
  and added nodes and a mutable span of forest positions for destroyed empty roots.
* `forest_update<C>` owns the candidate snapshot (next) and the previous leaf
  count. It borrows the filled prefixes of removed, added and destroyed.
  Changes expire on workspace reuse. Only a successful return publishes next.
* The policy exposes commitment_type C, and parent(forest_position, C const&,
  C const&) returning boost::system::result<C>. The immutable C values must
  copy and compare for equality. The policy must be position-independent
  under promotion. It sees exactly two present children, in order. Empty
  siblings promote the survivor. No custom concept beyond binary_parent_hasher
  is needed. The adapter uses SHA-512/256 for parents and SHA-256 of one
  byte only for the fixture's leaves. Ordered insertions also use basic_frontier.

## Operations

All operations return nodiscard boost::system::result. Read-only sequences
are spans of const elements. Workspace and output spans must be disjoint from
the immutable inputs and each other. A failure leaves scratch and outputs
unspecified. Only the returned prefixes are meaningful. A structural error
is invalid_parameters, a short buffer invalid_output_size, an unrepresentable
count input_too_long. Backend and lookup errors propagate unchanged. No
function allocates or retains an input iterator.

* `make_forest_proof(leaves, targets, lookup, pending, output)` returns the
  count of canonical siblings written. Targets must be present, unique and
  disjoint. Lookup receives each required forest_position exactly once and
  returns result<C>. A decoder may attach positions to an unpositioned stream
  this way, checking exact consumption externally.
* `verify_forest_proof(snapshot, targets, proof, pending, policy)` returns
  bool. Invalid geometry, redundant, missing or misordered siblings are
  errors. Every targeted peak must match its own trusted slot, otherwise
  false. A valid proof of zero targets has no helpers.
* `update_forest(snapshot, targets, proof, additions, workspace, policy)`
  verifies all targets at their old positions before deletion. Mismatch
  refuses the transition. It preserves every untouched peak, promotes
  survivors, then carries prehashed additions. It returns forest_update<C>.
  The removal trace lists target and recalculated positions in the old layout.
  The addition trace lists nodes created or consumed, including resulting
  roots in the new layout. Empty roots consumed by carries are listed apart.
* `update_forest_proof(previous, targets, proof, changes, remembers,
  pending, next_targets, next_proof, policy)` verifies the prior proof, drops
  deleted members, promotes survivors, includes selected addition indices
  and writes a sorted target list and canonical siblings. It verifies the
  result against changes.next before returning both counts. The caller
  supplies changes from a trusted successful update, with live backing storage.

## Bounds and ordering

Let t be the number of targets, h the height ceiling (at most 63), a the
number of added leaves. Pending needs t slots, and a proof at most t*h
nodes. Each reduction uses a bounded minimum heap of pending positions.
This costs O(t*(h+1)*log(t+2)) comparisons, with at most t*h hashes,
processing siblings together. Verification consumes exactly the given proof.
For update, removed needs at most t*(h+1) entries, added at most 2*a+126
(one per addition and nonempty carry, plus old peaks), destroyed at most
63. Sort additions by position for deterministic output. Provision proof
refresh for k=t+count(remembers) targets, k*h siblings, k pending nodes.
Use checked arithmetic to size these buffers on the host. Refresh can
scan the supplied witnesses and changes for each new helper. With r removal
records, p old siblings and q new siblings, readdressing candidates can
cost O(q (p + r) (r + 63)) in the worst case. This implementation targets
small retained sets without an auxiliary position index. All borrowed storage
and policy state belong to the caller. No shared mutable state is introduced.

The sizing API `forest_requirements(target_count, addition_count)` returns
`result<forest_limits>` with the conservative pending, proof, removed, added
and destroyed counts above, reporting input_too_long on size_t overflow.
`update_forest_proof` returns `result<forest_proof_size>` with targets and
siblings counts. Both public count types use size_t.
