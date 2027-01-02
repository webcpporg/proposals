# Contracts for immutable dictionaries and bit navigation

These additions are experimental within the existing Genesis candidate. They
are independent of protocols, hash algorithms and the owning container project.
`BIT-001` through `BIT-004` govern word tables. `SUC-001` through `SUC-008`
govern immutable byte dictionaries.

## Bits

`bit_vector_view` borrows a span of 64-bit unsigned words and a bit count.
Bit `i` is `(words[i / 64] >> (i % 64)) & 1`. The logical length must be
smaller than `npos` and no larger than the available storage. Unused high
bits and words do not participate. Membership outside the vector returns
false. Invalid or unavailable positions, ranks and selects return `npos`.
Rank counts matching bits strictly before a boundary in `[0, size()]`.
Select takes a zero-based occurrence. Next-set starts strictly after its
argument. Empty vectors have zero valid occurrences and one valid boundary.

For W words, indexing costs O(W) word operations with fixed word width.
The caller supplies W counts of preceding one bits and optionally one bit
position per 256 occurrences of either value, starting at occurrence zero.
All arrays must be disjoint. Capacity errors leave the arrays untouched.
Rank drops from O(W) to O(1). Select drops from O(W) to O(log W) with a
bounded 64-bit local search. Samples can answer aligned requests directly
and bound the word search otherwise. An occurrence gap has no fixed bound
in words. The small bitmap used for child dispatch can omit all directories.

## Byte tree

`basic_succinct_trie_view<T>` matches `byte_trie`, `compact_nodes`,
`immutable_growth`, `louds_layout` and `succinct_storage` only. No reducer
is needed. Topology supplies unsigned symbols, layout computes breadth-first
child and parent addresses, and the view borrows constant tables and records.
Lookup capability does not imply removal capability. No callbacks select an
implementation. Empty keys, embedded zeros and bytes above 127 are legal.
Duplicate byte sequences conflict. No encoding conversion occurs.

Each of V nodes contributes one bit for each child followed by a zero. The
order is breadth first without a super-root. The root is node zero even for
an empty dictionary. There are V zeros, V-1 ones and V-1 edge labels. If
node v starts at bit b (zero for the root, otherwise one past zero v-1),
its first child is `1 + b - v` and its degree is `select0(v) - b`.
A nonroot node v has incoming label v-1 and parent `select1(v-1) - (v-1)`.
Labels are strictly increasing among siblings. One terminal bit per node
identifies record-bearing positions. A terminal v uses the original input
ordinal at `ids[terminals.rank1(v)]`. Ordinals form a permutation of [0,N).
Structural leaves must be terminals except for the empty root. Terminals can
also have children. The optional tail variant emits the unconsumed suffix
of each singleton key interval into a byte array and stores N+1 offsets in
terminal order. Only a structural leaf can have a nonempty tail. No query
may accept a partial tail as a complete key.

## Build, validate and read

`succinct_workspace_size` checks the 4N size_t entries used by both
`succinct_requirements` and `build`. Sorted keys skip sorting. Unsorted keys
use a heap of N ordinals, O(N log N) key comparisons and no record moves.
The remaining 3N entries form an iterative queue of disjoint nonempty key
intervals with depths. At most N groups can be live. Except for sorting,
sizing and emission each cost O(N + total key bytes). The builder checks
arithmetic, input and capacity before publishing. External columns and
workspace must be disjoint from each other, input bytes and records. Scratch
can change on failure. Exact lengths in `succinct_sizes` exclude optional
directories. A nonempty rank column requests one count per corresponding
word. Nonempty tail offsets request suffix storage.

`bind` validates exact read-only extents, degree queue balance at every
node, label order, terminal IDs and counts, leaves, tail boundaries and
directories in O(V + N) time with N scratch words. It consumes typed native
arrays. Alignment, object lifetimes, byte order and transport framing are
the caller's responsibility. The library supplies no portable disk format.
Records, readable columns and queries for lazy common-prefix enumeration
must outlive their users. Tables and records must remain unchanged. Reusing
a table invalidates all referring views and iterators.

`find` and `longest_prefix` return a borrowed pointer or null. Prefix queries
and primary iteration yield const references in unsigned-byte lexical order.
Common prefixes run from shortest to longest. Independent forward iterators
retain their view and position, with no shared stack. The named view must
remain alive. `size` and `capacity` count terminals. `node_count` counts
structural nodes and `leaf_count` counts physical nodes without children,
including an empty root. Iteration visits each edge at most a constant number
of times. For a path of length D, lookup costs O(D) navigation operations
with at most 256 labels per step, plus literal tail comparison. A range
enumerating a matching subtree adds O(visited edges) navigation operations.
Reverse lookup scans O(N) ordinals and performs O(D) parent steps, plus
output copying, after preflighting the destination. The scan trades speed
for no inverse table. Each navigation operation costs a bounded number of
ranks and selects with the bounds above.

`make_static_trie<Keys, CompressTails>()` runs the same preparation and
emission during constant evaluation for an array of unique string views.
The image owns exact arrays and implicit input ordinals as records, with
no pointers into the builder. Its lvalue `view()` reconstructs borrows, so
copies and moves can bind to their own arrays. Invalid input fails during
constant evaluation. Compiler evaluation limits constrain large dictionaries.
