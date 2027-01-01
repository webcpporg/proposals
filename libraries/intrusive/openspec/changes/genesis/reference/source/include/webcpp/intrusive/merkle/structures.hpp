// Copyright (c) 2026 WebCpp.org
//
// Distributed under the Boost Software License, Version 1.0. (See
// accompanying file LICENSE_1_0.txt or copy at
// https://www.boost.org/LICENSE_1_0.txt)

/** Structural Merkle types with caller-provided commitments and storage. */
#ifndef WEBCPP_INTRUSIVE_MERKLE_STRUCTURES_HPP
#define WEBCPP_INTRUSIVE_MERKLE_STRUCTURES_HPP

#include <webcpp/intrusive/config.hpp>

#include <webcpp/intrusive/algorithm/multiproof.hpp>
#include <webcpp/intrusive/dense.hpp>
#include <webcpp/intrusive/mmr.hpp>
#include <webcpp/intrusive/sparse.hpp>

#include <span>

namespace webcpp::intrusive::merkle {

/**
    Binds a materialized binary tree to a caller-owned table.

    Choose this representation to inspect individual nodes or update a leaf
    while retaining unaffected commitments. Use `dense_storage_size` to count
    the required `dense_slot<T>` records, then call `bind` with the real
    leaf count and the table. The binding checks the extent before it clears
    the usable prefix. Extra slots are untouched.

    For three leaves the enclosing perfect tree has four leaf positions and
    seven physical records. Supply positions zero through two with
    `update_leaf` and position three with `set_padding`. The construction
    determines the padding value. Call `recompute_dirty` with the parent
    operation before using the root. A failed recomputation retains completed
    children for a retry.

    The selected layout changes physical record order without changing
    logical positions. Keep the table stable while any binding or view uses
    it. Choose a domain identifier that distinguishes incompatible rules.

    @tparam T Complete commitment stored at each materialized position.
    @note Binding visits the usable table once. A single leaf change
    invalidates at most its ancestor path. Recomputing a batch combines
    each dirty ancestor at most once on success.
*/
template <class T>
using tree = dense_tree<T>;

/**
    Borrows the current contents of a materialized tree for inspection.

    Obtain this handle from `tree<T>::view()` to give a reader access to
    positions and commitments without permission to change them. Its copy
    of the geometry and layout can outlive the original binding. The backing
    records must remain alive and stable. Updates are visible through the
    view, so synchronize reads with writes to the same table.

    Use `contains` to ask whether a position covers a real input. Use `find`
    to request a current commitment. An in-bounds position can be missing
    or dirty even when it belongs to the logical tree. Reacquire any borrowed
    value after a change.

    @tparam T Commitment exposed by each clean, initialized record.
    @note Creating or copying the view takes constant time and copies no
    commitments. A snapshot that must survive edits needs separate storage.
*/
template <class T>
using tree_view = dense_view<T>;

/**
    Stores every node created by an append-only Merkle mountain range.

    Use this representation when a consumer needs the internal commitments
    as well as the current peaks. Supply an exclusive span of disengaged
    optionals and keep it stable until destruction. Each append writes a
    leaf followed by the parents it creates in postorder. The parent callback
    receives the zero-based postorder position of that parent.

    After five leaves the sequence contains eight nodes. The two peaks
    cover the first four leaves and the last leaf. Use `nodes()` for
    postorder traversal and `peaks()` for the remaining roots in descending
    height order. Neither view combines those roots into a single commitment.

    Capacity and parent errors leave the old prefix intact. A successful
    edit invalidates borrowed views. Clearing or destroying the binding
    destroys its active values. For proof-driven deletion use the separate
    `forest_stump` and `update_forest` operations.

    @tparam T Commitment held at each postorder position.
    @note For `n` leaves the table stores `2*n - popcount(n)` nodes.
    Appending costs logarithmic time in the worst case and an amortized
    constant number of carries.
*/
template <class T>
using forest = mmr<T>;

/**
    Binds a sparse binary commitment tree to an exclusive external arena.

    Use this form when keys select paths in a space too large to materialize.
    Only occupied leaves and their prefixes consume slots. Keys with a common
    prefix share those branch positions. `size()` counts all live positions
    and `leaf_count()` counts only occupied keys.

    Select `sparse_empty` to supply the empty commitment at each height and
    `sparse_parent` to combine ordered children at the specified parent
    height. The default path has 256 decisions, starting at the low bit of
    the first key byte. Use `sparse_depth`, `sparse_bits` or `sparse_storage`
    to choose another depth, bit order or physical representation.

    Keep the arena stable and exclusively bound. Check `status()` before use.
    Provide `workspace_size` disjoint frames for each edit. Updates stage the
    candidate path before publishing it, so a reported error leaves the tree
    unchanged. Reacquire node and leaf views after an edit. Use `erase` to
    remove a key instead of inserting the canonical empty leaf.

    @tparam T Commitment including any metadata that affects comparison.
    @tparam Options Named sparse options including the empty and parent operations.
    @note Search and update follow one path of bounded depth. The cost of
    supplying empty commitments and combining parents is additional.
*/
template <class T, class... Options>
using sparse_tree = webcpp::intrusive::sparse_tree<T, Options...>;

/**
    Borrows the sibling commitments of one authentication path.

    Pass the written prefix of the output from `make_inclusion_proof`.
    The first sibling is adjacent to the leaf. Successive entries correspond
    to increasing heights. In the duplicate-last construction the sequence
    includes a copy of the running value at every synthetic sibling. A single
    leaf has an empty proof.

    The span carries neither a position nor a trust anchor. To verify, supply
    `verify_inclusion` with the trusted root, leaf commitment, leaf index,
    real leaf count and matching parent operation. Keep the backing elements
    live and unchanged until the verifier returns.

    @tparam T Complete sibling commitment at each height.
    @note Constructing the view takes constant time. It neither copies nor
    validates the path.
*/
template <class T>
using proof_view = std::span<T const>;

/**
    Borrows a shared proof for several leaves in one perfect binary tree.

    The view stores a copy of the proof context and borrows two spans of
    positioned commitments. Targets describe the leaf statements in increasing
    in-order position. Siblings cover the maximal subtrees outside those
    targets. Two adjacent target leaves can share a parent without listing
    each other as auxiliary siblings.

    Keep both spans live and unchanged while the view is in use. Supply
    `verify_multiproof` with a root and a context obtained independently of
    the proof. The context identifies the shape, commitment domain and
    snapshot generation. Constructing the view alone authenticates none of
    those values.

    @tparam T Commitment associated with each target and auxiliary position.
    @note Copying the view takes constant time. Its `size()` includes both
    target and sibling records.
*/
template <class T>
using multiproof_view = webcpp::intrusive::multiproof_view<T>;

}  // namespace webcpp::intrusive::merkle

#endif
