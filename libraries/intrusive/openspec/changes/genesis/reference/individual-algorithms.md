# Individual tests of public free operations

[The test program](source/test/individual_algorithms.cpp) gives each
declaration a named case with its own inputs and expected result. The
[family inventory](evidence/algorithm-inventory.csv) lists 52 names and
66 declarations across 15 headers. These totals include the eight names
in `prefix.hpp` from [the design notes](algorithms.md). The client and
program columns identify direct callers checked on four debug and two
release configurations in both exception modes. Use the links below
for the exact overload cases. A source reference alone cannot distinguish
between overloads with the same spelling.

## Test contract

* Give each frontier enough levels for three leaves. A fourth leaf fails
  without changing the accepted prefix. Exercise explicit callbacks,
  stored rules and postorder history with distinct iterator and range
  calls. Assign and compute must reset the destination.
* For ordered checks, use the parent ten times the left value plus the
  right value. Leaves 1, 2, 3, 4 have parents 12 and 34 and root 154.
  Duplicating the final leaf of 1, 2, 3 gives root 153. Treat supplied
  proof records as independent inputs to verification. Check exact output
  positions and values on generation. Check errors separately from a
  successful negative verdict.
* Exercise view comparison, graph traversal and child reduction with
  observable order, capacity limits or a rejecting callback. Check
  prefix searches for both matches and misses, including the order
  of returned records and the visitor's returned state.
* Check the public sizing, conversion and adapter functions outside the
  family directory too. Check the wide counter overload on a target with
  narrower addresses. Test the compile-time trie at constant evaluation.
  Keep all backing storage alive and disjoint during each operation.

## Prior coverage and scope

The earlier suite already checks compound scenarios. In
`algorithm_frontier.cpp`, `transactionality` and `projected` use external
frontiers. In `frontier_container.cpp`, `projected_ranges` covers bound
rules. In `tree_test.cpp`, `mountains` calls the history member function,
and the free call in `external` appends to a frontier. Neither of the two
free history overloads had a direct call in the earlier unit sources.

The existing `test_accessors` and `test_sparse` in `algorithm_proofs.cpp`,
`prefixes` and `subtrees` in `consistency.cpp`, `compare_views` and
`incidence` in `algorithm_views.cpp` and `dictionary` in `radix_tree.cpp`
continue to cover longer scenarios. The cases below isolate operations.
Each constructs its own mutable storage. Immutable examples and pure
callbacks can be shared. Verification cases use literal expected roots
and proof records. No case consumes another test's output.

## Algorithm headers

The following 66 rows correspond to the public declarations under
`include/webcpp/intrusive/algorithm/`. Explicit rules are passed by the
caller. Bound rules come from the destination. The variadic `assign_range`
has one declaration and four tested ways to supply its arguments.

| Header | Operation | Input or overload | Direct case |
| --- | --- | --- | --- |
| `append.hpp` | `append` | Explicit rules | [`test_append_external`](source/test/individual_algorithms.cpp#L91) |
| `append.hpp` | `append` | Bound rules | [`test_append_bound`](source/test/individual_algorithms.cpp#L104) |
| `append.hpp` | `append_range` | Explicit rules, iterator and sentinel | [`test_append_range_external_iterators`](source/test/individual_algorithms.cpp#L113) |
| `append.hpp` | `append_range` | Explicit rules, range | [`test_append_range_external_range`](source/test/individual_algorithms.cpp#L123) |
| `append.hpp` | `append_range` | Bound rules, iterator and sentinel | [`test_append_range_bound_iterators`](source/test/individual_algorithms.cpp#L132) |
| `append.hpp` | `append_range` | Bound rules, range | [`test_append_range_bound_range`](source/test/individual_algorithms.cpp#L143) |
| `append.hpp` | `append_range` | MMR history, iterator and sentinel | [`test_append_range_history_iterators`](source/test/individual_algorithms.cpp#L156) |
| `append.hpp` | `append_range` | MMR history, range | [`test_append_range_history_range`](source/test/individual_algorithms.cpp#L165) |
| `assign_range.hpp` | `assign_range` | Both rules and both input forms | [`test_assign_range`](source/test/individual_algorithms.cpp#L174) |
| `compute_root.hpp` | `compute_root` | Explicit rules, iterator and sentinel | [`test_compute_root_external_iterators`](source/test/individual_algorithms.cpp#L193) |
| `compute_root.hpp` | `compute_root` | Explicit rules, range | [`test_compute_root_external_range`](source/test/individual_algorithms.cpp#L204) |
| `compute_root.hpp` | `compute_root` | Bound rules, iterator and sentinel | [`test_compute_root_bound_iterators`](source/test/individual_algorithms.cpp#L213) |
| `compute_root.hpp` | `compute_root` | Bound rules, range | [`test_compute_root_bound_range`](source/test/individual_algorithms.cpp#L222) |
| `consistency.hpp` | `consistency_size` | Interval | [`test_consistency_size_interval`](source/test/individual_algorithms.cpp#L532) |
| `consistency.hpp` | `consistency_size` | Prefix size | [`test_consistency_size_prefix`](source/test/individual_algorithms.cpp#L537) |
| `consistency.hpp` | `make_consistency_proof` | Interval | [`test_make_consistency_proof_interval`](source/test/individual_algorithms.cpp#L542) |
| `consistency.hpp` | `make_consistency_proof` | Prefix size | [`test_make_consistency_proof_prefix`](source/test/individual_algorithms.cpp#L551) |
| `consistency.hpp` | `verify_consistency` | Interval | [`test_verify_consistency_interval`](source/test/individual_algorithms.cpp#L560) |
| `consistency.hpp` | `verify_consistency` | Prefix size | [`test_verify_consistency_prefix`](source/test/individual_algorithms.cpp#L567) |
| `diff.hpp` | `diff` | Independent pair views | [`test_diff`](source/test/individual_algorithms.cpp#L263) |
| `fold_hashes.hpp` | `fold_hashes` | Single declaration | [`test_fold_hashes`](source/test/individual_algorithms.cpp#L278) |
| `for_each_out_edge.hpp` | `for_each_out_edge` | Single declaration | [`test_for_each_out_edge`](source/test/individual_algorithms.cpp#L305) |
| `forest.hpp` | `forest_decode` | Single declaration | [`test_forest_decode`](source/test/individual_algorithms.cpp#L356) |
| `forest.hpp` | `forest_encode` | Single declaration | [`test_forest_encode`](source/test/individual_algorithms.cpp#L361) |
| `forest.hpp` | `forest_workspace` | Single declaration | [`test_forest_workspace`](source/test/individual_algorithms.cpp#L366) |
| `forest.hpp` | `append_forest` | Single declaration | [`test_append_forest`](source/test/individual_algorithms.cpp#L371) |
| `forest.hpp` | `append_forest_range` | Iterator and sentinel | [`test_append_forest_range_iterators`](source/test/individual_algorithms.cpp#L379) |
| `forest.hpp` | `append_forest_range` | Range | [`test_append_forest_range_range`](source/test/individual_algorithms.cpp#L389) |
| `forest.hpp` | `verify_forest_proof` | Single declaration | [`test_verify_forest_proof`](source/test/individual_algorithms.cpp#L399) |
| `forest.hpp` | `make_forest_proof` | Single declaration | [`test_make_forest_proof`](source/test/individual_algorithms.cpp#L410) |
| `forest.hpp` | `update_forest` | Single declaration | [`test_update_forest`](source/test/individual_algorithms.cpp#L423) |
| `mmr.hpp` | `mmr_encode` | Single declaration | [`test_mmr_encode`](source/test/individual_algorithms.cpp#L438) |
| `mmr.hpp` | `mmr_decode` | Single declaration | [`test_mmr_decode`](source/test/individual_algorithms.cpp#L444) |
| `mmr.hpp` | `mmr_ancestor` | Single declaration | [`test_mmr_ancestor`](source/test/individual_algorithms.cpp#L449) |
| `multiproof.hpp` | `multiproof_capacity` | Single declaration | [`test_multiproof_capacity`](source/test/individual_algorithms.cpp#L604) |
| `multiproof.hpp` | `make_multiproof` | Single declaration | [`test_make_multiproof`](source/test/individual_algorithms.cpp#L609) |
| `multiproof.hpp` | `validate_multiproof` | Single declaration | [`test_validate_multiproof`](source/test/individual_algorithms.cpp#L622) |
| `multiproof.hpp` | `verify_multiproof` | Single declaration | [`test_verify_multiproof`](source/test/individual_algorithms.cpp#L627) |
| `multiproof.hpp` | `normalize_proof` | Single declaration | [`test_normalize_proof`](source/test/individual_algorithms.cpp#L633) |
| `multiproof.hpp` | `merge_proofs` | Single declaration | [`test_merge_proofs`](source/test/individual_algorithms.cpp#L642) |
| `multiproof.hpp` | `extract_proof` | Single declaration | [`test_extract_proof`](source/test/individual_algorithms.cpp#L652) |
| `multiproof.hpp` | `verify_update` | Single declaration | [`test_verify_update`](source/test/individual_algorithms.cpp#L663) |
| `multiproof.hpp` | `update_proof` | Single declaration | [`test_update_proof`](source/test/individual_algorithms.cpp#L670) |
| `prefix.hpp` | `common_prefix_length` | Single declaration | [`test_common_prefix_length`](source/test/individual_algorithms.cpp#L753) |
| `prefix.hpp` | `starts_with` | Single declaration | [`test_starts_with`](source/test/individual_algorithms.cpp#L759) |
| `prefix.hpp` | `compare_keys` | Single declaration | [`test_compare_keys`](source/test/individual_algorithms.cpp#L765) |
| `prefix.hpp` | `find` | Single declaration | [`test_find`](source/test/individual_algorithms.cpp#L772) |
| `prefix.hpp` | `longest_prefix` | Single declaration | [`test_longest_prefix`](source/test/individual_algorithms.cpp#L779) |
| `prefix.hpp` | `common_prefixes` | Single declaration | [`test_common_prefixes`](source/test/individual_algorithms.cpp#L786) |
| `prefix.hpp` | `prefix_range` | Single declaration | [`test_prefix_range`](source/test/individual_algorithms.cpp#L793) |
| `prefix.hpp` | `for_each_with_prefix` | Single declaration | [`test_for_each_with_prefix`](source/test/individual_algorithms.cpp#L800) |
| `root.hpp` | `root` | Explicit rules | [`test_root_external`](source/test/individual_algorithms.cpp#L230) |
| `root.hpp` | `root` | Bound rules | [`test_root_bound`](source/test/individual_algorithms.cpp#L240) |
| `sequence.hpp` | `inclusion_size` | Single declaration | [`test_inclusion_size`](source/test/individual_algorithms.cpp#L472) |
| `sequence.hpp` | `make_inclusion_proof` | Single declaration | [`test_make_inclusion_proof`](source/test/individual_algorithms.cpp#L479) |
| `sequence.hpp` | `verify_inclusion` | Single declaration | [`test_verify_inclusion`](source/test/individual_algorithms.cpp#L487) |
| `sequence.hpp` | `range_proof_size` | Single declaration | [`test_range_proof_size`](source/test/individual_algorithms.cpp#L496) |
| `sequence.hpp` | `make_range_proof` | Single declaration | [`test_make_range_proof`](source/test/individual_algorithms.cpp#L501) |
| `sequence.hpp` | `verify_range_proof` | Single declaration | [`test_verify_range_proof`](source/test/individual_algorithms.cpp#L510) |
| `sparse.hpp` | `sparse_storage_size` | Single declaration | [`test_sparse_storage_size`](source/test/individual_algorithms.cpp#L691) |
| `sparse.hpp` | `verify_sparse_inclusion` | Single declaration | [`test_verify_sparse_inclusion`](source/test/individual_algorithms.cpp#L696) |
| `sparse.hpp` | `verify_sparse_absence` | Single declaration | [`test_verify_sparse_absence`](source/test/individual_algorithms.cpp#L706) |
| `sparse.hpp` | `verify_sparse_update` | Single declaration | [`test_verify_sparse_update`](source/test/individual_algorithms.cpp#L713) |
| `sparse.hpp` | `compress_sparse_proof` | Single declaration | [`test_compress_sparse_proof`](source/test/individual_algorithms.cpp#L723) |
| `sparse.hpp` | `expand_sparse_proof` | Single declaration | [`test_expand_sparse_proof`](source/test/individual_algorithms.cpp#L736) |
| `visit_graph.hpp` | `visit_graph` | Single declaration | [`test_visit_graph`](source/test/individual_algorithms.cpp#L320) |

## Other public functions

These 16 call sites cover the remaining named namespace functions under
`include/webcpp/intrusive/`. The dense overload uses an explicit value
type to distinguish it from the generic two-view algorithm. The two
`required_levels` declarations are distinguished by their count types.
On wasm32, the wider call measures a 64-bit count with bit 40 set. Native
64-bit builds check that the constrained overload rejects the same-width
`std::uint64_t`. The static trie is built and queried at compile time.

| Header | Operation | Input or overload | Direct case |
| --- | --- | --- | --- |
| `compressed_sparse.hpp` | `compressed_storage_size` | Depth 3 | [`test_compressed_storage_size`](source/test/individual_algorithms.cpp#L858) |
| `compressed_sparse.hpp` | `compressed_checkpoint_size` | Depth 8, interval 2 | [`test_compressed_checkpoint_size`](source/test/individual_algorithms.cpp#L863) |
| `compressed_sparse.hpp` | `compressed_storage_bytes` | Row storage | [`test_compressed_storage_bytes`](source/test/individual_algorithms.cpp#L870) |
| `dense.hpp` | `dense_storage_size` | Rounded capacity | [`test_dense_storage_size`](source/test/individual_algorithms.cpp#L831) |
| `dense.hpp` | `diff` | Explicit `diff<unsigned>` | [`test_diff_dense`](source/test/individual_algorithms.cpp#L836) |
| `error.hpp` | `category` | Identity and name | [`test_category`](source/test/individual_algorithms.cpp#L909) |
| `error.hpp` | `make_error_code` | Value, category and text | [`test_make_error_code`](source/test/individual_algorithms.cpp#L914) |
| `frontier_traits.hpp` | `required_levels` | `std::size_t` | [`test_required_levels`](source/test/individual_algorithms.cpp#L812) |
| `frontier_traits.hpp` | `required_levels` | Wider unsigned count | [`test_required_levels_wide`](source/test/individual_algorithms.cpp#L821) |
| `graph.hpp` | `as_graph` | Perfect tree | [`test_as_graph_perfect`](source/test/individual_algorithms.cpp#L924) |
| `graph.hpp` | `as_graph` | Linked tree | [`test_as_graph_linked`](source/test/individual_algorithms.cpp#L938) |
| `radix.hpp` | `make_radix_key` | Embedded zero byte | [`test_make_radix_key`](source/test/individual_algorithms.cpp#L878) |
| `radix.hpp` | `radix_capacity` | 8-bit index | [`test_radix_capacity`](source/test/individual_algorithms.cpp#L884) |
| `succinct.hpp` | `succinct_workspace_size` | Word count | [`test_succinct_workspace_size`](source/test/individual_algorithms.cpp#L889) |
| `succinct.hpp` | `succinct_requirements` | Three labels | [`test_succinct_requirements`](source/test/individual_algorithms.cpp#L894) |
| `succinct.hpp` | `make_static_trie` | Constant evaluation | [`test_make_static_trie`](source/test/individual_algorithms.cpp#L902) |

## Graph customization functions and exclusions

The linked graph exposes nine named hidden friends by argument-dependent
lookup. [`test_linked_graph_adl`](source/test/individual_algorithms.cpp#L958)
directly calls `vertices`, `num_vertices`, `out_edges`, `in_edges`,
`out_degree`, `in_degree`, `degree`, `source` and `target` on one edge
between two live vertices. The two `as_graph` cases each call the binary
view's four hidden friends `out_edges`, `out_degree`, `source` and
`target`. These thirteen definitions are accounted for separately.

The two deleted `as_graph` overloads reject temporary trees. Both adapter
cases assert that rejection at compile time. Members, static trait methods,
operators, concepts and functions in `detail` fall outside the named
public free algorithm inventory. This mapping counts declarations and
does not measure branch coverage or every possible template instantiation.

## Characterization and verification

The initial run compiled the new test against the headers saved before
the review changes. All five configurations passed. The same source was
tested again against the revised headers. Each cell below represents a
separate compile, link and execution with zero test failures.

| Toolchain | Target | Exceptions | Before review | Revised |
| --- | --- | --- | --- | --- |
| GCC 14.2 | x86-64 Linux | Enabled | Pass | Pass |
| GCC 14.2 | x86-64 Linux | Disabled | Pass | Pass |
| Clang 24.0.0git | x86-64 Linux | Enabled | Pass | Pass |
| Clang 24.0.0git | x86-64 Linux | Disabled | Pass | Pass |
| WASI SDK Clang 23.1 | wasm32-wasip2, Wasmtime 50.0.1 | Disabled | Pass | Pass |

The standalone checks used C++23, `-O0 -Wall -Wextra -Werror` and included
`tools/throw_exception.cpp` from WebCpp for `-fno-exceptions`. The new test
passed the WebCpp format check and clang-tidy on the WASI target. The
initial result establishes existing behavior. These extra cases close a
test gap and do not demonstrate a defect in the earlier implementation.

## Offline inventory review

Run the following command from this directory with Python 3.10 or later.

```sh
python3 controls/individual_review.py --self-test
```

[The checker](controls/individual_review.py) reads the public declarations,
the first three fields of the inventory, both test registrations, the
direct cases, the links above and the [trait map](individual-traits.md).
It compares 52 family names, 66 declarations and 16 additional functions
against 83 named cases, including the separate graph check. It also
checks seven trait families, 45 operational specializations, six private
cases and eight tree models. The self-test rejected 18 changes made to
copies of the inputs in memory. These include an extra overload, a
missing call from `main`, a missing graph lifetime assertion, a wrong
specialization and a missing check for a private operation.

The checker recognizes the declaration layout and naming conventions of
these files. Namespace functions begin in the first column. Local aliases
allow a concrete arena type to select a constrained specialization. The
checker compares those spellings and the shape of the calls. The compiler
resolves templates and overloads. The executable checks the results.
