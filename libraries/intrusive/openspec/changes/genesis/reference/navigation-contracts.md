# Partial reads and compressed prefixes

A depth_first_cursor borrows empty traversal slots and visits ordered child
occurrences. The precedent is the public visitor interface of Boost.Graph
1.93 depth_first_visit. Synchronous traversal has no suspended lookup state.
Use a step machine for partial sources. Pending is a missing_node callback
result naming the current parent and ordinal, distinct from end. The client
fills that exact source entry and acknowledges the same handle, ordinal and
version before another read. Each lookup or visitor call spends one unit of
a per-call budget. The total limit counts entered vertices, including the
root. An error, cancellation, visitor stop or completion is sticky. Pruning
still emits exit. No recursion. O(active depth) slots, O(depth) comparisons
per descent and no implicit identity deduplication.

A radix_index uses external records, indexed slots and a linked list of free
slots. A Boost.Intrusive set orders keys but offers no split edge or internal
prefix terminal. Treat keys as explicit MSB-first bit strings with bounded
arrays. Index slots hold their own label and a pointer to a caller's payload.
No payload is constructed or destroyed. The caller keeps each object alive
through erase. On split exact available slots are required before changing
links. On erase remove unary nonterminals. Exact and longest prefix lookup
walk only discriminating bits and label segments. Each comparison reads at
most the fixed key capacity. Insert and erase may copy fixed-size labels.
