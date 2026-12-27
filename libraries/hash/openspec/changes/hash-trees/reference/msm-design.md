# Keyed sparse paths

The candidate header is `<webcpp/hash/trees/sparse.hpp>`. Height counts
edges from a leaf. Depth counts edges from the root. Missing storage,
a materialized commitment with a zero digest and a canonical empty
commitment have different meanings.

## Contracts

* `sparse_policy<P>` requires `P::key_type`, `commitment_t<P>`, positive
  compile-time `P::depth` (size_t smaller than SIZE_MAX), deterministic
  `bit(key, depth_index) const noexcept -> bool`, and const operations
  `parent(height, left, right)` and `empty_at(height)` returning
  `boost::system::result<commitment_t<P>>`. Values are equality comparable
  and can be copied and assigned without throwing. A default constructor
  is unnecessary. The direction function gives one stable, unique path
  per logical key. Empty commitments are specific to their height.
  Combining two canonical empty children yields their canonical parent.
  Equality covers all authenticated fields. The sparse sum policy qualifies.
  A stream policy lacking key directions or empties does not qualify.
* `sparse_node<C>` is a reusable slot with an optional commitment and
  two child indices. `sparse_storage_size<P>(n)` returns a checked upper
  bound on slots needed by n leaves. The empty tree needs zero.
* `basic_sparse_tree<P>(policy, slots)` borrows caller storage exclusively,
  starts empty, keeps a policy snapshot and cannot be copied. Any storage
  referenced indirectly by the policy must remain unchanged and alive.
  `size()` counts occupied leaves, `node_count()` counts live slots and
  `capacity()` counts supplied slots. `root()` and `at(key)` return a
  commitment or policy error, using the correct empty value for absence.
  `replace(key, leaf_commitment, workspace)` inserts, replaces or erases
  according to the canonical empty leaf. It checks capacity and stages all
  affected commitments before changing links. Empty paths release their
  slots for reuse. The operation returns the new root or an error. Distinct
  stores may be mutated independently. Writers require exclusive access.
* `make_update_proof(tree, key, output)` gathers a full sibling path
  for the current slot, present or absent. `make_non_inclusion_proof`
  additionally requires absence. `verify_inclusion(root, key, leaf,
  siblings, policy)` authenticates an occupied slot,
  `verify_non_inclusion(root, key, siblings, policy)` authenticates an empty
  slot and `verify_update(old_root, new_root, key, old_leaf, new_leaf,
  siblings, policy)` checks both anchors using one common path. Siblings
  are in leaf-to-root order. Every verification consumes exactly depth
  entries and compares the complete commitment against an external root.
* `compress_proof(siblings, explicit_nodes, bitmap, policy)` emits the
  nonempty siblings in increasing height and returns their count. Bit j,
  low bit first, signals an omitted canonical empty sibling at height j.
  `expand_proof(explicit_nodes, bitmap, siblings, policy)` rejects missing
  or redundant nodes, unused high bits and explicit empties. The byte-level
  count, byte order and encoding of explicit nodes belong to the adapter.

## Resource and failure guarantees

Let d denote P::depth. Operations have no internal allocations and no
recursion. Root, size and capacity cost O(1) plus policy calls. Reads,
changes and proofs cost O(d) plus the cost of the invoked policy operations.
Replacement needs d commitments supplied as workspace. Expanded proofs
take d commitments, packed proofs at most d commitments and ceil(d/8)
bytes. Verification uses constant extra space. A populated tree stores
one slot per distinct occupied prefix including leaves and the root,
at most 1 + n*d. No index represents an absolute conceptual tree position.
The checked sizing function detects arithmetic overflow before multiplying.

Inputs, scratch and outputs occupy disjoint storage and outlive the call.
Scratch and proof buffers may contain partial output on error. No failed
update publishes a root or consumes slots. Return `invalid_parameters` for
malformed witnesses or incompatible claims, `invalid_output_size` for short
outputs or insufficient workspace or storage, `input_too_long` for arithmetic
overflow and the original code for every backend or policy failure.
A structurally valid mismatch returns false.
