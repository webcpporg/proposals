## Ordered folds over external trees

The generic interface belongs to `<webcpp/hash/trees/fold.hpp>`. This header
depends on hash configuration, hash errors, Boost.System and the standard
library. Protocol parsing and digest selection live in example and test code.

* `tree_child_lookup<Lookup, Position>` requires an equality-comparable
  movable position and an lvalue lookup accepting a const position and a
  zero-based child ordinal. It MUST return
  `boost::system::result<std::optional<Position>>` by value. Absence ends the
  ordered list. A missing required reference MUST return an error. Lookups
  MUST describe the same finite ordered tree throughout the call. A
  previously committed subtree MAY return no children and supply its cached
  value through the combiner. A present blank is still an addressable node.
  Example: a table of node handles returning optional children qualifies.
  Returning a plain integer or a borrowed reference does not qualify.
* `fold_frame<Position, Commitment, MaxArity = 2>` supplies one active
  position and space for up to MaxArity completed children. Neither value
  type requires a default constructor. A mutable contiguous sized range of
  these frames is the workspace. Use an array for a static bound or a span
  into caller storage. The workspace MUST be exclusive and disjoint from
  input, callbacks and published output. Its contents are scratch, reusable
  after success or failure.
* `fold_hashes(root_position, child_lookup, combine_node, node_output, work_space)`
  returns `boost::system::result<Commitment>`, with the commitment inferred
  from the frame type. The root is passed by value. Each callback is invoked
  as an lvalue. The combiner accepts a const position and a sized,
  random-access view yielding ordered const commitment references. Its
  returned result contains the node commitment. An empty view means that the
  combiner supplies a leaf, a virtual commitment or a cached node according
  to the position and its payload. A sink accepts a const position and a
  const commitment reference and returns `boost::system::result<void>`.
  The lookup, combiner and sink can capture external storage. References and
  child views expire at the end of the callback and MUST NOT escape.
* A node MUST reach the sink once, after all of its children in order.
  A success includes the root sink call. The first callback failure stops
  traversal and is returned unchanged. Earlier sink writes remain visible.
  Sink writes SHOULD target a candidate if publication must be atomic.
  Insufficient frames or fan-out exceeding the bound return
  `invalid_output_size`. A repeated ancestor detected on descent beyond
  the frame limit returns `invalid_parameters`. This single scan at the
  limit detects cycles with stable lookups, keeping valid traversals linear.
  Multiple appearances in disjoint paths cost one visit per occurrence.
* For height h measured in edges, reserve h + 1 frames. No recursion, heap
  allocation or global state is needed. An n-node tree with m edges incurs
  n + m lookup calls, n combines and n sink calls. Each visited node incurs
  constant work apart from callbacks and value operations, with total
  workspace O((h+1) MaxArity). Only used child slots need resetting.

## MLS reference contract

The adapter consumes public RFC 9420 ratchet trees and authenticated
commitments. Its input consists of already verified public node bytes.
Leaf signatures, credentials, secret generation and group state are the
responsibility of MLS. A reader for the fixture profile checks lengths,
tags, optional flags, node parity, increasing unmerged leaves and exact
consumption, keeping the final transmitted entry distinct from the last
logical node. The adapter hashes all logical positions, including blanks,
using hash::hasher and the selected SHA-2 suite. Resolution is a separate
ordered composition. A parent hash is computed with a filtered sibling
subtree and the parent's encryption key and parent hash. Candidate edits
apply the proposal to the prior state. The expected post-state is used only
for assertions. Unchanged subtrees are reused before comparing with a full
rebuild. Coverage includes RFC 9420 Table 2, all three working-group
corpora and the independent mls-rs tree hash cases. External vectors stay
in local upstream checkouts. Regular tests use fixed synthetic inputs and
independently supplied public answers.
