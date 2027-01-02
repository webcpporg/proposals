# Individual tests of public traits

[The test program](source/test/individual_traits.cpp) checks the contracts
below. The inventory counts each explicit or constrained partial specialization
once, including those with several supported choices of storage or order.
The seven primary templates in [operations.hpp](source/include/webcpp/intrusive/trees/operations.hpp)
are declarations. Invalid combinations must remain incomplete. The direct
tests cover all 45 specializations, with six restricted to type checks because
their only functions are private.

## Expected results

* Resolve each tree model to its expected types and capabilities. Check the
  seven operation aliases separately, including aliases for which there is
  no implementation. Check the option pack and the frontier access rules.
* Use fixed small examples with distinct children. Read the actual caller
  records after mutation. Check error codes and the state after failure,
  including rollback of a staged postorder append.
* Distinguish empty slots, dirty nodes, absent edges, end positions and valid
  zero values. Respect preconditions on valid keys, retained history, bitmap
  indices, free hash slots and tree shape.
* For primitives restricted to friends, check specialization selection at
  compile time and exercise the transaction through the owning tree. Keep
  access control intact.

## Descriptive traits and options

In `individual_traits.cpp`, `descriptions::describe` checks nine associated types
and seven operation aliases against explicit expected types. Each call compares
all nine capability flags with a fixed expectation. The calls cover every
model behind [tree_traits](source/include/webcpp/intrusive/trees/traits.hpp).

| Model | Direct instantiations in `descriptions` | Distinguishing checks |
|---|---|---|
| Frontier | `basic_incremental_tree<unsigned>`, `stream` | External callbacks and stored rules, default count and eight-bit count, root availability |
| Dense | `basic_dense_tree<unsigned>`, `heap`, `dense_tree<unsigned>` | Inorder rows, heap columns, runtime order, fixed extent and updates |
| History | `basic_mmr<unsigned>` | Postorder numbering, 64-bit count, append and retained nodes |
| Sparse | `linked` | Linked columns, keyed edits and parent type |
| Compressed sparse | `compact<terminal, rows>`, `compact<periodic, columns>` | Two retention modes and two checkpoint policies |
| Radix | `basic_radix_tree<unsigned, 1>` | Direct key operations, retained nodes and no framed edits |
| Bucket | `basic_burst_trie<unsigned, 2>`, `direct` | Bitmap and dense byte layout, linear and hashed arenas, split thresholds |
| Succinct | `basic_succinct_trie_view<unsigned>` | Immutable LOUDS lookup and traversal |

The `options` assertions check the nested `pack` of `frontier_traits`, its
`reduction` alias, the `external_reduction` marker and the five common and
five sparse options. [tree_test.cpp](source/test/tree_test.cpp) also checks
`make_tree::traits_type` after option resolution and rejects incompatible
options. `frontier_access` in the new test calls both the identity primary
template and the `basic_frontier` specialization on mutable and const
lvalues, checks `frontier_value_t` and `frontier_count_t`, and observes a
publication through both references. The separate `database` specialization
in [algorithm_frontier.cpp](source/test/algorithm_frontier.cpp) is supplied
by that test.

## Operational traits

Names below identify functions or namespaces with compile-time assertions
in `individual_traits.cpp`, unless a different file is given. The existing
[levels](source/test/support/level_operations.hpp) and
[dense](source/test/support/dense_operations.hpp) tests are included by
[tree_test.cpp](source/test/tree_test.cpp). The rows below count the
specializations in the public headers. A row for a partial specialization
lists each supported family of arguments exercised.

| Family | Specialization | Direct check |
|---|---|---|
| `topology_traits` | `binary_topology` | `topology::binary` checks carries, plus `tree_test.cpp` case `selection` at the count limit |
| `topology_traits` | `binary_trie` | `topology::decisions` checks two depths of one path |
| `topology_traits` | `byte_trie` | `topology::bytes` checks an embedded zero and byte 255 |
| `layout_traits` | `level_layout` | `level_materialization` and levels `level_order` check slot and counter limits |
| `layout_traits` | `postorder_layout` | Levels `post_order` checks leaf and peak indices |
| `layout_traits` | `inorder_layout` | `dense_layout::inorder` checks both directions and bounds |
| `layout_traits` | `heap_layout` | `dense_layout::heap` and dense `mapping` check both directions and bounds |
| `layout_traits` | `linked_layout` | `descriptions::complete`, private child access |
| `layout_traits` | `lifted_layout` | `lifted_materialization::layout` checks endpoint depth |
| `layout_traits` | `compressed_layout` | `radix_edges::layout` checks identity of both child references |
| `layout_traits` | `bitmap_layout` | `bucket_layout::bitmap` checks rank across words and an insertion point |
| `layout_traits` | `dense_byte_layout` | `bucket_layout::direct` checks the first and last cell of a row |
| `layout_traits` | `louds_layout` | `louds::layout` checks child ranges, an empty range and two parents |
| `storage_traits` | `span<optional<T>>` | `optional_slots` checks replacement, lookup, bounds and partial clearing |
| `storage_traits` | `dense_aos<T>` | Dense `check` and `check_edit` check capacity and slot writes, `dense_materialization` reads the backing records |
| `storage_traits` | `dense_soa<T>` | Dense `check` and `check_edit` check capacity and writes, `dense_storage` checks unequal lengths |
| `storage_traits` | Sparse arena | `sparse_storage` checks `absent` for rows and columns, `tree_test.cpp` case `replay_key` adds a caller arena |
| `storage_traits` | Compressed sparse arena | `sparse_storage` checks `absent` for rows and columns with different index widths |
| `storage_traits` | `radix_aos` | `radix_storage` checks all three references against one row |
| `storage_traits` | `radix_soa` | `radix_storage` checks all three references against separate columns |
| `storage_traits` | `bucket_arena` | `linear_and_ordered_storage` checks different insertion positions, `hash_storage` checks a collision and a hit |
| `storage_traits` | `succinct_storage` | `louds::storage` maps terminal ranks back to reordered record IDs |
| `materialization_traits` | `subtree_roots, level_layout` | `level_materialization` checks peak count and retirement of only the lower levels |
| `materialization_traits` | `all_nodes, postorder_layout` | Levels `recorded` checks the size at 13 leaves and `prefixes::check_positions` checks successive prefixes |
| `materialization_traits` | `all_nodes, Order` | `dense_materialization` checks stale and missing slots, clean publication and partial clear |
| `materialization_traits` | `occupied_paths, linked_layout` | `descriptions::complete`, private journal publication |
| `materialization_traits` | `Order, lifted_layout` | `lifted_materialization` checks terminal and Patricia retention, periodic and disabled checkpoints |
| `materialization_traits` | `compressed_paths, compressed_layout` | `radix_edges::retained` distinguishes a leaf from either single child |
| `growth_traits` | `append_only, level_layout` | `level_growth` checks direct carry, second-parent failure, retry, full capacity and counter overflow |
| `growth_traits` | `append_only, postorder_layout` | `postorder_growth` checks direct insertion, second-parent rollback, retry and full capacity |
| `growth_traits` | `fixed_extent, Order` | `dense_growth` checks the rejected ordinal, both writes and the affected ancestor |
| `growth_traits` | `keyed_growth, linked_layout` | `descriptions::complete`, private free-list acquisition |
| `growth_traits` | `keyed_growth, lifted_layout` | `descriptions::complete`, private free-list acquisition |
| `growth_traits` | `keyed_growth, compressed_layout` | `radix_edges::growth` distinguishes one and two required slots |
| `traversal_traits` | `subtree_roots, level_layout` | `level_traversal` checks first, next and previous, including gaps and end |
| `traversal_traits` | `all_nodes, postorder_layout` | `postorder_traversal` checks projected values, peak positions and reference identity |
| `traversal_traits` | `all_nodes, Order` | `dense_traversal` checks size, containment and row order with padding |
| `traversal_traits` | `occupied_paths, linked_layout` | `descriptions::complete`, private liveness query |
| `traversal_traits` | `Order, lifted_layout` | `descriptions::complete` for terminal and Patricia modes, private liveness query |
| `traversal_traits` | `compressed_paths, compressed_layout` | `radix_edges::walk` checks both directions and fallback to the only child |
| `reduction_traits` | `level_layout` | `level_reduction` checks empty, unpaired and ordered closure, parent failure and unchanged peaks |
| `reduction_traits` | `postorder_layout` | `postorder_reduction` checks index, both missing-child errors and parent failure |
| `reduction_traits` | Dense `Order` | `dense_reduction` checks missing nodes, callback failure, successful retry and clean skip |
| `reduction_traits` | `linked_layout` | `linked_reduction` checks order, height and callback failure |
| `reduction_traits` | `lifted_layout` | `lifted_reduction` checks a two-step lift and both callback failures, `divergence` in [compressed_sparse.cpp](source/test/compressed_sparse.cpp) checks invalid depths and identity |

The dense cases instantiate `inorder_layout`, `heap_layout` and `void` for
runtime order. The seven negative `descriptions::complete` assertions check
one unsupported argument list per primary template. A type alias alone can
name an incomplete specialization.

## Access and integration boundaries

The six private operations in the table require access to links, journals
or the free list of an exclusively bound arena. The two sparse storage
traits likewise expose only `absent` publicly. The following tests cover
the private behavior through the owner.

* [sparse_test.cpp](source/test/sparse_test.cpp) uses `limits` for competing
  bindings, capacity, cleanup and reuse. Its `exhaustive` checks roots and
  live node and leaf counts after edits. In `tree_test.cpp`, `replay_key`
  and `check_reuse` cover child orientation, rollback and slot reuse.
* [compressed_sparse.cpp](source/test/compressed_sparse.cpp) uses
  `binding_limits` for ownership and cache restrictions, `layouts` and
  `exhaustive` for row and column edits, `compare_all` for node and leaf
  projections and `check_reuse` for recycling.

The assertion for Boost.System's `is_error_code_enum<error>` complements
the conversions in [error_test.cpp](source/test/error_test.cpp).
`hook_traits` checks `value_traits` and `node_traits` for base and member
hooks, including physical root links. [linked_test.cpp](source/test/linked_test.cpp)
case `traits` covers the caller-defined stateful conversions. `graph_traits`
checks the Boost.Graph descriptors, direction categories and null vertices
of the linked graph and both binary graph views. Boost supplies the generic
hook and graph traits. Only the public contracts used by these bindings
belong to this inventory.

## Verification

The standalone test passed on native x86-64 with GCC 14.2 and Clang
24.0.0git in C++23 mode (`-Wall -Wextra -Werror`). Both compilers ran it
with exceptions enabled and disabled against the headers saved before the
review, then with exceptions disabled against the revised headers. The
no-exception builds linked WebCpp's `tools/throw_exception.cpp`.
The specialization count measures coverage of the declared contracts.
It makes no claim about the percentage of branches executed.
