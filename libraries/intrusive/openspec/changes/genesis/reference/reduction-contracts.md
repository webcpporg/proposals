# Implicit geometry and reduction contracts

GEO uses perfect_tree(leaf_count), an immutable in-order geometry. It accepts
powers of two up to the high bit of size_t. Invalid extents produce an invalid
empty shape. root() is the one-past position when invalid. Child, parent,
sibling and leaf conversions return optional indices. path_steps() yields
pairs of parent and sibling from the starting node up. The view captures the
geometry by value. LCA is unique. Each navigation except path, LCA and
distance costs constant work. Paths take at most the word width.

FLD uses fold_hashes(root, lookup, start, add, finish, emit, frames).
Lookup takes a handle and a zero-based ordinal, returns result<optional<H>>
and distinguishes end from error. Start produces result<S>. Add consumes
one completed child in the parent S. Finish takes a handle and S&& and
produces result<C>. Emit observes a completed C by const reference.
Both add and emit return result<void>. An error stops further calls.
Use span<fold_frame<H,S>> of at least one plus maximum depth. Frames are
exclusive scratch reset on return. Children of shared vertices are expanded
per occurrence. The caller bounds the finite ordered input. A failed sink may
already have observed a prefix of the postorder. Cycle detection compares
active handles and takes O(depth) comparisons per edge. No result object
or state must be default constructible. Inputs are not sorted.

## MLS reference profile

The parser in test/interop is an independent fixture slicer. It checks V
and optional fields, preserves the untagged public node bodies and transmits
the public proposal separately. The C++ client constructs the preimages,
applies the proposal and compares only at the end. The fold composes the
TreeHashInput of RFC 9420 sections 7.8 and 7.9. ParentHashInput instead
takes the key, upper hash and original sibling hash as three V fields.
This is a public-tree example only. No session keys or signature checks.
