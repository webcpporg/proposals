# Choosing a tree at compile time

Public names live in `webcpp::intrusive`. Include `tree.hpp` for the complete family.
`basic_tree<T, Options...>` names `make_tree<T, Options...>::type`.
`traits_type` on the selector exposes the effective configuration. Applying
independent options in either order yields the same type. The last setting
of one dimension wins. Check compatibility only after defaults and explicit
overrides. An invalid request has no nested `type`.

| Alias | Topology | Materialization | Growth | Node layout | Record adapter | Primary sequence |
|---|---|---|---|---|---|---|
| basic_incremental_tree | binary_topology | subtree_roots | append_only | level_layout | span of optional values | Const commitments, highest completed level first |
| basic_dense_tree | binary_topology | all_nodes | fixed_extent | inorder_layout or heap_layout | dense_aos or dense_soa | Logical positions in order, excluding padding-only nodes |
| basic_mmr | binary_topology | all_nodes | append_only | postorder_layout | span of optional values | Const commitments in creation order |
| basic_sparse_tree | binary_trie | occupied_paths | keyed_growth | linked_layout | sparse_aos, sparse_soa or compatible external arena | Const commitments in live physical slots |

The default is the reduced stream. Setting `materialization<all_nodes>` selects
the fixed extent unless append growth is requested. A binary trie infers
occupied paths. An alias fixes its family. A reduced stream accepts a
`reduction<Rules>` and Boost unsigned `size_type`. With no bound rules the
parent and closing operations are explicit. A dense tree takes its parent at
refresh time. An MMR takes a postorder parent on append. A trie takes
`sparse_empty` and `sparse_parent`, plus optional depth, bits, store and
key extraction. Invalid pairings cannot silently discard a callback.
The canonical trait set exposes type choices, never a runtime discriminator.

| Contract in trees | Minimum observation or operation |
|---|---|
| readable | Const leaf count, logical size, capacity and emptiness |
| traversable | Readable with multipass const iteration and consistent declared element and reference types |
| materialized | Readable with independent node and leaf ranges |
| appendable | A level table with transactional publication or a checked append with an explicit parent |
| updatable | A checked positional leaf assignment |
| keyed | A checked key lookup and removal using the tree's scratch type |
| single_root | A single-root read without extra arguments |

An iterator never borrows a temporary view adaptor. Keep the binding and
its exclusive storage live. Reacquire iterators after a successful mutation.
The primary distance equals `size()`. For thirteen inputs this gives three
peaks, 27 dense positions or 23 historical positions. Sparse iteration
scans up to the high-water mark. Dense and sparse traversal is bidirectional.
Postorder traversal has random access. No family copies an input table.
For fixed dense storage `clear` discards cached values but preserves positions.
Failure to combine a carry leaves the old state intact. A range stops at its
first failed item. A failed dense refresh leaves unfinished ancestors dirty.
See [the guide](source/doc/trees.adoc) for construction and lifetime examples.

## Selection and constraints

Header names below are relative to `webcpp/intrusive/`. The general
`basic_tree.hpp` selector includes the four configuration headers.
`incremental_tree.hpp`, `dense_tree.hpp`, `mmr_tree.hpp` and
`sparse_tree.hpp` each register their own binding. Independent options
are classified in `trees/traits.hpp` before any family is chosen.
This lets a client probe an option with one header, then include another
header and use the same option there. A failed probe must not specialize
an option differently from a later include.

A stored commitment must be a complete unqualified object movable into an
optional slot. A reduced stream additionally needs nonthrowing publication.
A rule object must be constructible by the binding. A declared `leaf_type`
requires a matching checked conversion. When no such type is declared,
overload resolution on the call determines whether input conversion is
available. A trie stores its callbacks by value and borrows its arena.

| Option or trait | Primary effect | Methods to use |
|---|---|---|
| topology_type | Interpret a position as an ordinal or a sequence of key decisions | `update_leaf` for a fixed ordinal or `at` for a complete key |
| materialization_type | Select which commitments survive | `roots` for completed peaks, `nodes` and `leaves` when both kinds are retained |
| growth_type | Select a permitted mutation | `append`, `append_range`, `update_leaf`, or keyed `insert_or_assign` and `erase` |
| layout_type | Choose level, in-order, heap, postorder or linked addressing | `index_of` and `position_of` for dense positions |
| store_type | Fix the record format independent of addressing | `capacity` in records, or the usable slots in a level table |
| reduction_type | Identify bound rules or a keyed parent, with void for explicit callbacks | `root` when supported, `traits` on the level binding |
| count_type | Express the extent independent of iterator distance | `leaf_count` |
| value_type | Identify the primary element | Match range and iterator value types, including dense positions |
| stored_type | Identify the payload | Read a commitment or record through lookup or a typed edit |

The traits above describe one resolved binding. A trait is never a second
implementation of its methods. The `trees` concepts test expressions on
that binding. Use the smaller headers `trees/concepts/traversal.hpp` and
`trees/concepts/mutation.hpp` when only one group is needed. Free algorithms
select their most specific access contracts. For example, an external level
table publishes a carry and a postorder writer owns its append transaction.
Both use the same one-pass projection loop.

A primary MMR iterator keeps a reference to the binding's transform view.
The underlying iterator is itself read-only so exposing the standard
`base()` operation cannot reset an engaged optional. An earlier experiment
with a transform iterator returned an indexing proxy inconsistent with its
reference type. The compile-time random-access check guards this case.

## Reproduce the matrix

The [unit program](source/test/tree_test.cpp) uses independent expression
probes for the four rows. The [separate consumer](controls/tree_matrix.cpp)
reads the corresponding trait constants. It also exercises a heterogeneous
sentinel with postorder storage, a rejected physical order and a capacity
failure after a successful prefix. The [offline check](controls/tree_matrix.py)
compares twenty claims in the guide to the checked C++ source and the
[recorded output](evidence/tree-matrix.log). The input fingerprint covers
the matrix sources, the chapter and every installed header.

Run the following from the Genesis reference directory. The second command
creates a new receipt in a scratch directory and exercises both programs
with and without exceptions under GCC AddressSanitizer, leak detection
and UndefinedBehaviorSanitizer.

```sh
python3 -B controls/tree_matrix.py
python3 -B controls/tree_matrix.py --replay "$project" "$boost_include" "$scratch/matrix"
```

For the independent Bitcoin experiment see [the C17 comparison](tree-comparison.md).

## Constant-time range entry and size

For a dense extent `n > 0` set `x = n - 1`. The count of logical positions
is `n + x + (bit_width(x) - popcount(x))`. This follows by summing the
shifted copies of `x` for the occupied rows and adding one per row. Each
intermediate is bounded by the checked enclosing shape. TRE-005 compares
this formula to explicit enumeration for every extent from 1 through 128.

A sparse binding reserves slot zero for the root at the start of the
nonthrowing publication step, after it has checked the whole first path.
The last removal resets the free list and high-water mark when the last
records have been released. Earlier holes do not affect range entry.
TRE-007 observes slot accesses through an external arena, checks at most
one read for `begin()` after each deletion and repeats the fill and drain.
A complete scan still has the cost of the high-water mark.

## Operational traits

`node_layout<L>` sets address calculation and `storage<S>` sets the record
adapter. Before packing options, the selector treats the legacy settings
`storage<level_storage>`, `storage<indexed_storage>`, `storage<heap_storage>`
and `storage<postorder_storage>` as layout settings. Thus an old order
marker cannot erase a requested column adapter. A different adapter can
override it only in the adapter dimension. The last effective setting in
each dimension wins. The four modern layout names are aliases of their
respective original markers. The keyed alternative is `linked_layout`.

Inspect `layout_type` and `store_type` on `tree_traits<Tree>`. Keep the
legacy `storage_type` for source compatibility. A binary binding reports
the old order marker there, while a keyed binding reports its arena.
For generic options and validation use `make_tree` or the four family
aliases. The lower-level `make_sparse_tree` pack is for specialized sparse
options only. It can accept unrelated option types without consuming them.

`trees/operations.hpp` declares static operation families. Each matching
binding supplies their definitions. `trees/slots.hpp` is the shared
specialization for `std::span<std::optional<T>>`. The operational types
carry no runtime state. A binding holds the live counters, references,
optional configuration objects and application callbacks. The following
aliases are on the descriptor. Mutation primitives that require an
exclusive transaction can be private.

| Alias | Specialization key | Responsibility |
|---|---|---|
| topology_operations | topology | Carry count, or the caller's root-first key decisions |
| layout_operations | layout | Level bounds, dense offsets, postorder numbering or explicit child links |
| storage_operations | adapter | Value lifetime, flags, capacity and arena ownership checks |
| materialization_operations | retention, layout | Retire superseded peaks, maintain history, publish clean records or commit an edit journal |
| growth_operations | growth, layout | Complete one append by carry or staged suffix, assign an ordinal or recycle a slot |
| traversal_operations | retention, layout | Peak cursors, dense positions, projected history or live prefix scans |
| reduction_operations | layout | Close a prefix, refresh affected parents or combine ordered commitments at the required position |

Use the [worked chapter](source/doc/trees.adoc) for the mapping from these
operations to public members and the difference between type resolution and
runtime work. The split does not make a trait a universal customization
point. The selector accepts the listed layouts and adapters. The sparse
arena and concept-based free algorithms also admit independent models.

For TRE-012 the [dense cases](source/test/support/dense_operations.hpp)
compare address round trips, the logical sequence, sentinel slots and
dirty-path behavior. For TRE-013 the [prefix cases](source/test/support/level_operations.hpp)
compare levels and history after every append through fifteen, fail each of
three carries, then test both full buffers. Projected histories must yield
stable references. TRE-014 uses the noncommutative parent `3 * left + right`
to detect an edge reversal. The [assembly study](layout-assembly.md) checks
the actual code emitted for the four families.

## Which failure paths did the tests reach?

Start with the [full GCC counters](evidence/gcov.csv), obtained from the
42 unit programs in no-exception mode. A second [line table](evidence/changed-coverage.csv)
concerns only executable lines inserted or replaced in the installed
headers. It uses Python's `SequenceMatcher` on full lines in each header
with `autojunk=False`. Moved statements can count as insertions. A line
counts once even when different template instantiations execute it.
A blank column indicates that this client emitted no counter for the line.
A zero indicates a counter which was never reached.

The unit programs visited 352 of 358 lines in that table. The independent
[consumer](controls/tree_matrix.cpp) reaches five additional rejection
paths. It supplies a position outside a dense shape, assigns an invalid
ordinal, refreshes a dirty leaf without children, supplies mismatched
sparse columns and attempts to bind a record with a live value. In the
last case it checks the original value and the ability to bind after
the caller releases that value.

Together the two inputs reached 357 of 358 changed lines. The remaining
line is the overflow return in `growth_traits<append_only, postorder_layout>`.
Reaching the limit requires a valid retained prefix for at least
`2^63 - 1` leaves. The leaves alone, each in an optional slot, exceed
the addressable memory of these targets. Calling the trait with a fake
count and an empty span would violate its prefix precondition. This
line stays in the denominator. No conclusion about full branch coverage
follows from the changed-line count.

To repeat after the normal coverage build, run from the reference
directory with a new `matrix_build` folder. Use the previous header
archive from [the assembly study](layout-assembly.md) and the directory
of uncompressed program outputs and compressed gcov JSON files from the
unit run. Keep the same source tree and working directory for the build
and analysis.

```sh
mkdir "$matrix_build"
g++ -std=c++23 -fno-exceptions -Wall -Wextra -Werror -O0 --coverage \
    -Isource/include -I"$project/libs/config/include" -isystem "$boost_include" \
    controls/tree_matrix.cpp "$project/tools/throw_exception.cpp" -o "$matrix_build/matrix"
"$matrix_build/matrix"
(cd "$matrix_build" && gcov -j -b -c matrix-tree_matrix.gcno)
python3 -B controls/changed_coverage.py "$old_include" "$gcov_directory" \
    "$matrix_build/matrix-tree_matrix.gcov.json.gz" > "$matrix_build/changed.csv"
diff -u evidence/changed-coverage.csv "$matrix_build/changed.csv"
```
