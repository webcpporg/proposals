# Canonical cover of a perfect binary tree

An existing in-order geometry gives a bounded route to each leaf. Use
`proof_context{perfect_tree(8), domain_id, generation}`, where the application
assigns a domain per tree, commitment scheme, policy version and external hash
context. Every receiver supplies this binding and the trusted root separately.
`proof_node<T>{position,value}` preserves association. `multiproof_view<T>`
borrows separate const spans of target leaves and auxiliary subtree roots.
There are no hook or value-trait conversions between these records and slots.
An eventual owner can house the same records and create the view on demand.

* MP-1 / GEN-038. Given a nonempty unordered list of in-order leaf positions,
  when make_multiproof reads a stable external snapshot, then each requested
  leaf SHALL occur exactly once with its original value. Emit the maximal
  disjoint subtrees containing no target as auxiliaries. Both partitions are
  ordered by increasing in-order position. Full coverage has no auxiliaries.
* MP-2 / GEN-039. Given canonical targets and siblings, verify_multiproof SHALL
  enforce geometry, position, order, uniqueness and complete consumption. The
  receiver checks the targeted statements it cares about. A different digest
  gives false, a malformed path or failed backend gives an error. Generation
  accepts an accessor(position) -> result<T>. Verification accepts an independent
  parent(position,left,right) -> result<T>. Neither needs a leaf hash operation.
* MP-3 / GEN-040. Given two witnesses for the same context and trusted root,
  merge_proofs SHALL validate both before emitting the union. extract_proof
  SHALL derive any nonempty subset of known targets, folding pruned branches
  into their commitments. A pruned target cannot be recovered from its parent.
  A domain, shape or generation mismatch SHALL be an error, even for equal roots.
* MP-4 / GEN-041. Given unordered or repeated records, normalize_proof SHALL
  sort each partition, collapse only identical duplicates and reject conflicts,
  overlap and unrelated evidence. Normalization is idempotent and verifies
  structure only. Clients separately verify the anchor.
* MP-5 / GEN-042. Given an old proof and a replacement per target in canonical
  order, verify_update SHALL check the prior and resulting anchors against
  the same auxiliaries. update_proof SHALL use a disjoint scratch union to
  refresh retained evidence against a different generation of the same domain
  and shape, including overlap between retained and replaced targets.

Keep all spans live and unchanged until the last borrow. Output and scratch MUST
be disjoint from one another and from source records. A failure leaves sources
unchanged and may leave an unusable output prefix. Output needs targets plus
auxiliaries. At most one record per logical leaf is needed. Update scratch can
use the same bound. Geometric descent strictly decreases the height at each
step, terminating after at most the bit width of size_t. Algorithm stack costs
O(height) records and there is no hidden allocation. For k targets and b boundary
subtrees the divide-and-conquer visits 2(k+b)-1 positions. Binary searches add
a logarithmic factor. Normalization uses in-place heap sort on output copies.
