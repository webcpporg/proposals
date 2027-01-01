# Ordered commitments, draft for reference review

The borrowed model is `frontier<tx_commitment> peaks{slots}` with client-owned
`std::array<std::optional<tx_commitment>, 16>`. The customization
`frontier<tx_commitment, boost::intrusive::size_type<std::uint16_t>>`
uses a narrow leaf counter. For a future owner the client would provide values
and parents, with no span to bind. These contracts cover only Intrusive.

[Independent reduction contracts](algorithms.md) apply to borrowed and
foreign tables. The borrowed slot conditions below specialize those rules.
The public compute_root algorithm now includes only the append and root
families and their supporting concepts.

## What the consumer chooses

Inclusion here uses a duplicate at each odd width. A caller with zero
padding must first supply the complete padded shape and authenticated
extent, or choose an algorithm for that shape. Sharing the parent callback
alone does not make two path formats interchangeable. Range verification
also requires the same base layer and aligned request used by the source.

The proof writers assign into live output elements. Verification assigns
each new parent to a working value. These operations require assignment
from a moved commitment even if a frontier reduction can construct the same
type directly in a disengaged slot. The caller supplies non-overlapping
proof and scratch storage. Discard an incomplete prefix on error.

## Contracts before implementation

* SEQ-1 (GEN-005, 007–011, 019–023, 026, 028–029). Given exclusive live optional
  slots, when binding a frontier the slots SHALL start disengaged. The client
  keeps them alive and unmodified. No copy or move may create two counts for
  the same slots. Slot h contains the root of 2^h consecutive inputs iff bit h
  of leaf_count is set. size counts roots, capacity counts usable levels, not
  leaves. roots() SHALL give a bidirectional const view in descending height
  (left to right) with no temporary frontier. Mutations invalidate views.
  clear destroys only the commitments occupying those slots.
* SEQ-2 (BTC-001–011, BT2-001–015, TOP-APP-003). Given append(frontier, value,
  parent), append_range(frontier, [first,last), parent, projection) and its
  range overload, when binary carries occur the algorithm SHALL compute a
  complete replacement before committing changes. Parent takes the child height
  and two const values and returns result<T>. Commitment moves on publication
  MUST be nonthrowing. A failed append leaves previous values intact. Bulk
  failure retains successful prefix, as does compute_root(inputs, scratch,
  parent, unpaired, empty, projection) after clearing scratch. Stream projection
  is invoked once per input. root on const state takes independent parent,
  unpaired(height, right), empty() returning result<T>. No sorting, reassociation
  or implicit rehash. The algorithm SHALL close a gap on the right before pairing
  with the next occupied slot. O(log n) slots, O(1) amortized carry work,
  O(log n) finalization, exclusive of callbacks.
* SEQ-3 (GEN-036–037, BTC-012–020, BST-009). Given index, extent, node lookup
  (height, index) returning result<T> and an output span, make_inclusion_proof
  SHALL emit bottom-up siblings including an explicit duplicate at odd widths.
  verify_inclusion(anchor, committed_leaf, index, extent, path, parent)
  requires neither leaf encoder nor tail. It checks duplicates, derives direction
  from index and consumes exactly bit_width(extent-1) hashes. Verification SHALL
  return a structural error for invalid layout, a propagated error for backend
  failure and false for an ordinary mismatch. Caller authenticates extent.
* SEQ-4 (BT2-016–020). Given range_request {base, index, length, proof_layers}
  and perfect-tree height, when generating or checking a response,
  make_range_proof and verify_range_proof SHALL validate alignment, correlation
  and available layers. An aligned power-of-two length >= 2 covers the first
  log2(length)-1 proof layers. A response includes requested hashes followed
  by uncovered uncles. A shorter proof requires its own trusted subtree anchor,
  identified by the request. Limit 512 is a recommendation, not a hard cap.
  Calls cost O(length + height) and bounded stack. Context binds the pieces root.
* SEQ-5 (GEN-043–045). Given authenticated sizes and roots, make_consistency_proof
  uses range MTH(offset,count) returning result<T> and verify_consistency uses
  parent(left,right) returning result<T> for the RFC 9162 prefix split. A zero
  prefix requires empty evidence and a caller-authenticated empty root. Equal
  extents require empty evidence and equal anchors. Reverse order and surplus
  evidence SHALL be errors. O(log n) reads or hashes plus O(size_t bits) scratch.

All spans are borrowed. Output and reads MUST be disjoint and lookup must see a
stable snapshot. Capacity errors precede output writes. A later callback error
can leave an output prefix, which the caller SHALL discard. The algorithms do
not own dynamic storage. Counter arithmetic and shifts are checked before use.
Concurrency requires separate storage or external synchronization.

* SEQ-6 (GEN-036, GEN-043). An aligned interval [first,last) is a prefix
  of the subtree rooted at first on its smallest enclosing power-of-two grid.
  Given log_interval instead of an old count, consistency functions SHALL also
  accept a nonzero aligned origin. A singleton gives an ordered log inclusion
  witness. Reject unaligned, reversed or out-of-bounds intervals. As with
  prefixes, empty input is vacuous for a caller-authenticated empty root.
  The profile adapter SHALL reject a zero prefix for transparency-dev and
  SHALL check the canonical empty digest on empty subtree proofs.
