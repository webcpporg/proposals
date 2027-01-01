# Structural names for Merkle clients

## MRK-006. Capability and lifetime contract

The structural header `webcpp/intrusive/merkle/structures.hpp` shall expose
aliases in `webcpp::intrusive::merkle`. Each alias shall have exactly the type
and lifetime of the facility it names. Choosing one must require only Intrusive,
Config, Boost and the standard library. A caller supplies commitments and the
corresponding composition rules. Algorithms remain in `webcpp::intrusive`.

| Public spelling | Canonical type | Observable contract |
| --- | --- | --- |
| `tree<T>` | `dense_tree<T>` | A mutable handle to indexed slots bound by the caller. |
| `tree_view<T>` | `dense_view<T>` | A read-only window on the same slots. Successful edits and pending recomputation are visible. |
| `forest<T>` | `mmr<T>` | An append-only materialized forest in postorder. Peaks remain separate and borrow commitments from the external table. |
| `sparse_tree<T, Options...>` | `intrusive::sparse_tree<T, Options...>` | An exclusive binding to a fixed-depth trie. The caller chooses parent and empty operations explicitly. |
| `proof_view<T>` | `std::span<T const>` | A bottom-up sequence of sibling commitments with an externally supplied anchor and path coordinates. |
| `multiproof_view<T>` | `intrusive::multiproof_view<T>` | An immutable projection of positioned claims and siblings with a context to compare against independent expectations. |

Given an external arena, selecting a structural name shall preserve the
canonical type, range properties, capacity errors and release semantics.
A view must expose only read access. A caller cannot edit through a dense
view, copy a materialized forest or borrow its peaks from a temporary.
A sparse configuration with no parent or empty operation must fail substitution.

## Choosing a representation

An append of the fifth leaf to four complete leaves illustrates the distinction.
A frontier retains two commitments, for the first four leaves and the fifth.
A materialized append-only forest retains eight commitments, including those
two peaks, in postorder. A dense tree of five real leaves has eleven logical
positions in a table of fifteen. Its caller decides what the remaining physical
positions mean. A keyed trie instead allocates prefixes reached by the actual
keys. Matching commitment types do not make these representations or their
proof rules interchangeable.

The naming decisions below keep the implementation in one place. Each alias
has the canonical type's overloads, layout and associated namespace. Import
free algorithms from their own headers. The aliases create no forwarding
calls or conversion objects. Type identity by itself gives no timing or
assembly result for operations on different representations.

| Name considered | Decision and reason |
| --- | --- |
| `frontier`, `binary_frontier` | Use `merkle::frontier<Rules, Options...>` for the configured incremental container. Its occupied levels specify the binary reduction. A second spelling would expose the same invariant. |
| `tree`, `tree_view` | Use the indexed materialization and its live read handle. A client selects the physical layout at binding and supplies a domain for comparisons. |
| `forest`, `forest_view` | Use the append-only Merkle mountain range for the materialized forest. Request `peaks()` for roots or `nodes()` for the postorder log. Neither projection exposes all the operations of an independent forest view. Reserve that name for a type with a specified position and lifetime contract. |
| `sparse_tree`, `sum_sparse_tree` | Pass the named options through to the existing trie. A commitment with a sum needs a checked addition rule, empty values, comparison of all fields and a specific encoding. A plain synonym could imply those rules without enforcing them. The sum example in `source/example/intrusive/examples/mssmt/tree.hpp` supplies an explicit construction. |
| `proof`, `proof_view` | The caller stores a path in a buffer and publishes its written prefix via the read-only span. The span carries neither a leaf coordinate nor an authenticated root. A future owner must bind the correct extent to its storage. |
| `multiproof`, `multiproof_view` | Borrow separate target and sibling partitions with a context. A single array would omit the partition point and context. Keep the mutable output buffer separate from the immutable proof. |
| Root and commitment wrappers | Use the construction's value type, including metadata where required. A lookup may return a pointer, a computed root may return a result and a forest exposes several peaks. No extra root container is needed. |

An MMR is a particular append-only forest. For deletions, `forest_stump<T>`
holds the historical leaf count and ordered optional roots. `update_forest`
uses supplied witnesses and transaction cells. A stump cannot answer arbitrary
historical node queries. A general Utreexo pollard needs additional retained
nodes and position maintenance. Neither the MMR alias nor the stump supplies
that data structure.

## Family review

The following tables share the same family names. The first column of each
row identifies the concrete interface or role under review. Read across the
three tables to find its representation, algorithm boundary and reuse path.
See [the existing specialization survey](specialization.csv) for the wider
set of candidate applications.

### State, representation and invariants

| Family | Fundamental state and physical representation | Invariant and observable count |
| --- | --- | --- |
| Dense | External span of `dense_slot<T>`, extent, layout and domain. Each slot has an optional value and a dirty flag. | Use in-order position numbers for both heap and in-order layouts. Capacity includes padding. Size counts positions covering real leaves, including pending work. An unavailable or dirty root cannot be read. |
| Sparse | A root index, free list, high-water mark, counts, borrowed AoS or SoA arena and path rules. | Only live prefixes consume occupied slots. Size includes branches. Leaf count counts occupied keys. Reserve the maximum index for absence. Publish changes only after checking capacity and completing the candidate path. |
| Linked | Root pointer, count and Boost.Intrusive value traits. Parent and two ordered child links live in each stable record. | A detached hook has null links. A linked root refers to itself as physical parent. Each hook has one association. The count measures linked records, including a singleton. |
| Radix | A Patricia index over caller-owned `radix_slot<T, Bytes>` records. Each holds a prefix, two slot indices and an optional pointer to a terminal record. | Compare significant bits MSB first. Preserve leading zero bits. A terminal can have descendants. Size counts records, node_count includes split points and capacity counts available physical slots in the entire table. |
| Materialized forest | Postorder span of optional commitments, append count and used prefix in `mmr<T>`. | At n leaves the materialized count is 2n minus popcount(n). Occupied heights follow set bits in descending order. Failed appends release the staged tail. |
| Forest snapshot | A `forest_stump<T>` stores a historical count and a fixed array of optional peaks. Witnesses and transition cells borrow separate spans. | Exactly popcount(count) slots participate. Deletions preserve the count and may leave a vacant peak. A surviving child can move to its parent's address. The historical count stays below 2^63. |
| Cache | An external direct-address table of `cache_entry<T>` with an optional commitment, stamp and dirty flag. | A hit requires occupation, a matching tree, version, topology, extent, generation and context, and a clean entry. Size includes occupied dirty and stale slots. |
| Path proofs | The client owns sibling storage. A read-only span gives the published portion. The verifier receives the anchor and path coordinates separately. | Use the extent and ordering of the chosen construction. Duplicate-last paths include explicit duplicates. Sparse paths have exactly one sibling per level. Discard partial output on failure. |
| Multiproofs | A context and two borrowed const spans of positioned values. Each value stays associated with its original position. | Canonical targets are ordered, nonempty and distinct. The auxiliary records cover exactly the missing boundary. Size counts both partitions. Verify against a separately supplied domain, generation, shape and root. |
| Persistent snapshots | A `snapshot_pool<T>` owns the binding to external immutable live nodes. IDs carry pool identity, slot index and generation. Slots can share children. | Live IDs belong to one pool. Replacing a leaf publishes a new path and preserves earlier roots. Collection retains the union reachable from explicitly retained roots. Reclamation invalidates old IDs even on reuse. |
| Views | A dense read handle captures the span and shape. A geometric view derives indices arithmetically. Filtered projections may borrow their source object. | Keep storage stable. A dense view observes changes. An immutable snapshot needs independent state. A geometric path pairs each ancestor and its sibling before filtering. |
| Cursors | A `depth_first_cursor<Handle>` keeps traversal state, version, pending ordinal and a borrowed stack of `walk_frame<Handle>` entries. | One cursor controls the frames. Resume must identify the same snapshot, parent and ordinal. Terminal steps perform no further work. A pause may retain active handles. |
| Boost.Graph | A `linked_graph` binds stable vertices and edges with separate outgoing and incoming list hooks. A `binary_graph_view` derives outgoing edges from a live tree. | An edge belongs to both incidence lists of one graph. Parallel edges and loops are valid in the linked model. Size counts edges. The binary model exposes only parent-to-child incidence. |

### Customization and algorithm boundaries

A member controls a binding when an operation depends on ownership, a staging
area or the ability to publish to that binding. A free algorithm works from the
smallest available contract. A callback suffices when there is only one
operation. Adding a traits bundle in that case would impose a type on clients
that can already supply a function.

| Family | Customization boundary | Free algorithms and reusable operations | Keep on the binding or record |
| --- | --- | --- | --- |
| Dense | A parent receives an in-order position and ordered children. A comparison source supplies extent, domain and const lookup. | `dense_storage_size`, `diff` on heterogeneous readers, position-based proof generation and `fold_hashes` through a child reader. | `bind`, physical index translation, `update_leaf`, `set_padding`, `recompute_dirty`, `validate_hashes` and live views. Keep publication and the dirty path together. |
| Sparse | Options choose the arena, bit access, key projection, empty commitment by height and ordered combination. | `sparse_storage_size`, `verify_sparse_inclusion`, `verify_sparse_absence`, `verify_sparse_update`, `compress_sparse_proof` and `expand_sparse_proof` accept path data independently. | `status`, lookup, `prove`, `insert_or_assign`, `erase`, `clear` and inspection operate on the bound arena. Slot recycling and staged publication remain local. |
| Linked | Boost ValueTraits converts records to hooks and back. NodeTraits reads and changes links. | Boost node operations, `as_graph`, generic incidence traversal and ordered folding via child lookup. | Link, unlink a subtree, reset hooks, inspect neighbors, build a walk and find an iterator. Association checks must track the same root and count. |
| Radix | Key width fixes storage. Prefix comparison and MSB order are intrinsic to this implementation. | Standard key projections can supply prefixes externally. No second key encoding or independent traversal contract currently justifies exposing the split routine. | Exact and longest-prefix lookup, insert, erase, collapse and clear use the same free list. Keep record lifetime with the client. |
| Materialized forest | The parent receives the zero-based postorder number and two commitments. | `mmr_encode`, `mmr_decode` and `mmr_ancestor` need only the extent, numbering convention where applicable and coordinates. | `append`, `clear`, `nodes` and `peaks` depend on a live prefix and rollback of the staged tail. |
| Forest snapshot | Parent combines two surviving children. Positioned lookup supplies missing siblings. Range append accepts a projection. | `forest_encode`, `forest_decode`, `forest_workspace`, `append_forest`, `append_forest_range`, `make_forest_proof`, `verify_forest_proof` and `update_forest`. | Keep `roots()` and equality on the snapshot. A transaction's returned cells remain tied to its scratch buffer. |
| Cache | The application maps keys to physical slots and chooses a complete stamp. | Callers decide which path to invalidate using topology APIs such as `path_steps`. The cache has no parent or sibling lookup contract. | `state`, `find`, insert, replacement, invalidation, erase, clear and counts use the borrowed table. |
| Path proofs | Ordered parent, level reader, key-bit reader or interval reader, according to the scheme. | Ordered inclusion, range and consistency generation and verification. Sparse verification uses its own key and empty rules. | The span supplies size, iteration and slicing. A mutable buffer stays with the generator. No implicit verification on construction. |
| Multiproofs | Positioned reader and ordered parent keyed by in-order node position. | `make_multiproof`, `validate_multiproof`, `verify_multiproof`, `normalize_proof`, `merge_proofs`, `extract_proof`, `verify_update` and `update_proof`. | The record exposes context, partitions and size. Independent trust data is supplied per operation. |
| Persistent snapshots | A fallible parent combines children. A sink receives each changed ordinal and both values. | Read-only traversal can use a pool ID and `children` through an ordinal reader. Pointer identity cannot substitute for the pool's generation checks. | `leaf`, `join`, `replace`, `at`, `children`, identity-aware `diff` and `collect` validate IDs against this pool. |
| Views | `commitment_view` constrains lookup. Projection, predicate and output selection stay with the caller. | `diff`, standard range algorithms and filtered path steps. | Keep shape, domain, coordinate translation and borrowed projections next to the represented extent. |
| Cursors | `child_lookup` selects ordinal access. A visitor chooses progression, pruning or termination. | Use `fold_hashes` when synchronous ordered postorder reduction is sufficient. Suspension requires additional state. | `step`, `resume`, `cancel` and pending-state queries protect the same active stack. |
| Boost.Graph | Boost graph traits, descriptors, ADL incidence, caller property maps and observers. | `as_graph`, `for_each_out_edge`, `visit_graph` and compatible Boost.Graph algorithms. Bounded traversal chooses identity or occurrence semantics. | Binding, connecting, disconnecting, clearing and resetting control hook lifetime. Keep ADL incidence operations with each graph model. |

### Public vocabulary and reuse

The future-owner column records a design boundary only. This review introduces
no owner type, allocator layer or dependency on WebCPP.Container. An owning
implementation must arrange stable addresses before binding, release borrowed
handles before relocation and define its own copy, move and invalidation rules.

| Family | Public types and iteration | Compile-time choices and useful names | Future owner can reuse |
| --- | --- | --- | --- |
| Dense | `value_type`, `dense_slot<T>`, `layout` and `perfect_tree`. Leaves and levels are random-access position projections. Filtered nodes are bidirectional. | Choose T and the callable types at compilation. Select layout and extent when binding. Use `merkle::tree` and `merkle::tree_view`. | Allocate exactly `dense_storage_size` slots and bind the same index. Stable views and proof readers can be shared. |
| Sparse | `value_type`, `key_type`, `index_type`, `storage_type`, `frame_type`, `depth` and `workspace_size`. Filtered bidirectional traversal returns const references in physical order. | Resolve depth, index through storage, AoS or SoA, bit access, empty, parent and extraction options. Use `merkle::sparse_tree`. | Hold arena arrays and the scratch path separately. Reuse the binding and standalone proof algorithms. Growing an occupied arena needs an explicit migration strategy. |
| Linked | `value_type`, `value_traits`, `node_traits`, `size_type`, `difference_type`, pointer and reference pairs, `iterator` and `const_iterator`. Forward multipass walks. | Resolve safe base or member hooks, custom value traits and unsigned count with `make_linked_tree`. Keep `linked_tree` independent of Merkle rules. | Keep each payload immobile while linked. Reuse hooks, traversal and association checks. Unlink before destroying an owned value. |
| Radix | `key_type`, `radix_key<Bytes>` and `radix_slot<T, Bytes>`. Lookups yield borrowed const pointers. No public enumeration order. | Compile in value type and maximum bytes. Use `radix_index`. A Merkle Patricia construction would also require authenticated encoding and reference rules. | Keep terminal values stable and store the split slots. Reuse exact match, longest prefix and slot recycling. |
| Materialized forest | `value_type`, `mmr_peak<T>`, `forest_position` and `mmr_base`. Nodes are random-access const references. Peaks are bidirectional records borrowing values. | Compile in T and the parent callable. Numbering base is a conversion argument. Use `merkle::forest`. | Own optional slots and bind a stable prefix. Reuse tail rollback, numbering and read projections. |
| Forest snapshot | `forest_claim<T>`, `forest_witness<T>`, `forest_cell<T>`, `forest_change<T>` and `forest_stump<T>`. Root slots are a contiguous span including vacancies. | T, parent, reader and projection are template choices. Retain the explicit stump name. | Persist the candidate snapshot and copy needed transaction cells before reusing scratch. Historical storage supplies the node reader. |
| Cache | `value_type`, `cache_entry<T>`, `cache_stamp` and `cache_state`. Indexed access only. A raw table scan includes stale entries. | Compile in T. Domain stamps are runtime data. Keep `hash_cache` for clients outside the Merkle family too. | Provide the table, slot mapping and eviction policy. Reuse stamp validation and optional lifetime management. |
| Path proofs | `merkle::proof_view<T>` exposes the standard span types and contiguous read-only iteration. `range_request` and `log_interval` carry separate coordinates. | Compile in T, reader, parent and static buffer extents where applicable. The published length can vary. | Allocate the required buffer, retain the successful extent and export a view on demand. Store scheme-specific metadata separately. |
| Multiproofs | `proof_context`, `proof_node<T>` and `merkle::multiproof_view<T>`. Both partitions are contiguous. Their roles differ, so the aggregate has no flat iterator. | Compile in T, reader, parent and available static extents. Check domain and generation at runtime. | Store the records, split point and context. Reconstruct spans after any relocation. Keep output and scratch disjoint. |
| Persistent snapshots | `snapshot_slot<T>` and the pool's opaque `id_type`. Explicit child and value access avoids an ambiguous traversal over shared nodes. | Compile in T, parent and sink. Keep `snapshot_pool` separate from a live dense view. | Keep the pool address fixed and track retained roots. Reuse path publication, identity checks and collection. |
| Views | `path_step`, `perfect_tree`, `value_type` on dense readers and standard range traits. Pure arithmetic projections support random access. Filtering can reduce this to bidirectional. | Compile in source, projection and predicate types. Only an actual dense read handle receives the `tree_view` alias. | Return fresh projections over stable data. Specify observer invalidation separately from owner lifetime. |
| Cursors | `walk_frame<Handle>`, `walk_state`, `walk_control`. A resumable state machine has no iterator category. | Compile in handle, lookup and visitor. Quota and snapshot vary per operation. Retain `depth_first_cursor`. | Store frames separately from payloads. Preserve pending identities across suspension and rebuild the cursor after a version change. |
| Boost.Graph | Vertex and edge descriptors, size and degree types, vertex and incidence iterators and graph tags. The binary adapter exposes forward outgoing edges. The linked model supports incoming and outgoing incidence and vertex enumeration. | Graph, vertex, map and observer types resolve statically. Use `as_graph` for a live tree and `linked_graph` for independent incidence. | Keep vertex and edge objects stable. Reuse ADL and Boost property maps with separate algorithm workspaces. |

### Review evidence

[The structural client](source/test/merkle_structures.cpp) checks MRK-006 by
type identity, substitution failure, category and constness assertions. It uses
a caller-owned dense heap, a live view, an exact path and a shared boundary,
then invalidates a leaf. A separate append-only forest checks postorder, both
peaks and release of its slots. The sparse client rejects a capacity overrun,
verifies an independently expected root and removes its leaf. These small
order-sensitive arithmetic examples test structure without a hash backend.

Before implementation, GCC 14 rejected the missing structural header. The
second control omitted that include and reached the missing Merkle namespace
using only the existing canonical headers. The final client passed native
GCC 14.2 and Clang 24.0.0git for x86-64 Linux with exceptions enabled and
disabled, C++23 and warnings as errors. The GCC AddressSanitizer and
UndefinedBehaviorSanitizer run passed. Both WASIp2 and WASIp3 passed
syntax checks without exceptions. The targeted WASIp2 clang-tidy checks
for the new client and alias header passed with both exception settings.
Compilation and static analysis are distinct from WebAssembly execution.

See [the frontier contract](frontier-contracts.md), [dense storage and cache](dense-contracts.md),
[forest and snapshot contracts](forest-contracts.md), [sparse representations](sparse-design.csv),
[ordered links and graph models](linked-contract.md), [canonical multiproofs](multiproof-contracts.md)
and [the algorithm review](algorithms.md) for the underlying contracts.

## What belongs in the structural library

Keep the access and ordering contract here. Place any interpretation that
depends on a specific protocol in the consuming code. For example, two users
of a binary frontier can agree on every carry while choosing different rules
for the last child. The [transaction example](source/example/intrusive/examples/bitcoin/bitcoin_frontier.cpp)
and [file example](source/example/intrusive/examples/composition/merkle_profiles.cpp) make those choices at
the call site. They share structural storage and algorithms.
