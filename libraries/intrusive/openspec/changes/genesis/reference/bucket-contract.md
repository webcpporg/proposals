# Experimental burst and HAT dictionaries

BKT-001 through BKT-005 extend the tree selector with explicit byte topology,
bucketed materialization and a strictly positive compile-time burst limit.
No limit is inferred. The direct and bitmap layouts share the mutation protocol.
The linear, ordered and hash organizations share the same external storage shape.
Their tags select slot search and maintenance at compile time. The hash organization
uses suffix hashes and linear probing at most half full. Matching compares bytes,
including zero. This family requires no commitment reduction.

## Interface and lifetime

- `basic_burst_trie<T, Limit, Options...>` selects a linear bucket by default.
  `basic_hat_trie<T, Limit, Options...>` requires a hash bucket. A final conflicting
  topology, growth or materialization does not silently select another dictionary.
- `bucket_arena<T, Index, Order>` borrows disjoint spans of nodes, entries, child
  indices and redistribution scratch. Keys are immutable borrowed `std::string_view`
  objects. Records are borrowed at stable addresses, including records without
  default constructors. No key bytes are copied into the dictionary.
- `Tree::requirements(n)` reports buffer counts or overflow for a budget of n
  physical nodes. The maximum index value is absent. Valid indices start at zero.
  Before allocating, check every product and each conversion to the selected
  unsigned index. Binding never writes beyond the supplied spans.
- `insert(key, record)` returns a checked result. Duplicate keys give `conflict`.
  `erase(key)` returns whether an association existed. `find` and `longest_prefix`
  return const record pointers, null for a miss. `common_prefixes` lists ancestors
  in order of increasing length. `prefix_range` visits descendants in slot order
  without guaranteeing lexical order. A successful change invalidates all iterators
  and views. A failed insertion leaves the mappings, counts and iterators unchanged.
- `size` counts records, `capacity` bounds that count assuming every node is a
  bucket. `node_count` includes branches. `leaf_count` counts occupied buckets.
  Branches can retain a terminal without a bucket. The primary const forward range
  visits each mapping exactly once, independently of empty slots.

## Update and resource invariants

Each physical node reserves one contiguous block of mappings. The block stride is L
for linear and ordered buckets and 2L for hashed buckets. Branches retain only the
empty suffix in slot zero. This simple reservation makes redistribution and failure
costs predictable but wastes slots on long common prefixes. It is experimental.
A fixed-size 256-way child table trades memory for direct addressing. The packed
layout keeps four bitmap words per node and at most n-1 child IDs globally. The
rank of the symbol excludes the tested bit and gives its offset in the local slice.
Changing a packed slice may shift later children and adjust branch offsets.

Before splitting L mappings plus one input, compute the longest shared key prefix,
count the divergent next symbols and reserve the entire unary chain, leaf buckets,
links and L scratch mappings. Only then copy L descriptors, distribute by the next
symbol and publish an internal terminal if a suffix is empty. No recursion or
fallible callback occurs in publication. Vacant nodes form an index free list.
Hash deletion repairs probe runs. Physical erase removes empty branches upward.

## Work bounds

Let N count reserved nodes, L be the positive threshold and K the maximum
byte length of the keys under consideration. Charge a suffix comparison or
hash for every byte examined. A descent reads at most K child labels.
An exact lookup then needs up to L linear comparisons, O(log(L + 1)) ordered
comparisons or one suffix hash and up to L occupied probes. Longest and
common prefix queries can test K + 1 lengths. Complete iteration scans
O(N L) descriptors. Predictive filtering also compares the query prefix
against every occupied mapping it visits.

A split reuses the old node as a branch. If D more bytes are common and
F distinct next symbols occur (F ≤ 256), it acquires exactly D + F new
nodes and adds the same number of links. A key ending at the divergence
stays in the branch. The first pass examines up to O(L K) bytes, scans
the L or 2L slots and tests a fixed array of 256 flags. Publication transfers
L old descriptors to scratch, clears their previous cells, distributes L + 1
descriptors once and clears scratch. A new node consumes an already empty
block. Each packed link addition can shift O(N) IDs and revisit O(N) row
offsets. A direct link update takes constant time. The general packed link
bound is O((D + F) N), with a fast path for insertion at the end. No shift
copies a borrowed record or moves key bytes.

Linear redistribution appends directly to each destination. If the destination
sizes are m[i], ordered redistribution performs at most O(L log(L + 1))
suffix comparisons and O(sum(m[i]^2)) descriptor moves. Hashed redistribution
rehashes each assigned suffix once with at most O(sum(m[i]^2)) probes.
A probe may examine O(K) bytes. Thus the worst-case hash comparison cost is
O(L² K), even at half load. Deletion repairs up to L probe positions and
rehashes their suffixes. Removing a path can release up to K + 1 nodes, with
O(N) row maintenance per removed edge when packed. The tables, bitmaps and
scratch use explicit caller storage. A fixed-size label set and scalar state
suffice for a split, including an arbitrarily long shared prefix.

BKT-004 exercises distinct labels whose standard suffix hash modulo 16 gives
slot 15. It does not require their full hash values to coincide. Probes
continue at slot zero. Erasure shifts an entry back only when its cyclic
probe sequence crosses the new hole. Splitting rehashes the shortened
suffixes independently of the old positions.

## DIC-002 split and reuse control

Given 65 distinct byte labels after zero or 64 common bytes and L = 64,
when one insertion overflows the root bucket, then one old node becomes a
branch and the tree contains exactly D + 66 nodes with 65 leaf buckets.
When alternate labels are erased, 33 slots become available and all 32
survivors remain reachable. Reinserting the 33 labels in reverse order
must restore the mapping in the original arena without additional space.
The native control compares the four configurations on the identical
permutation. Time the last ordinary insert, the split, erasure, reuse and
post-reuse search separately. Validate all record addresses and counts
before accepting a sample. Archive the individual samples for each case.

Given one standard-layout record under the native dictionary ABI, when the
layout probe inspects its members, then each field offset and the complete
record size must satisfy the declared alignment. The probe distinguishes
padding internal to a key from padding in a row of keys, links and pointers.
A column charge is the sum of the three element sizes. It excludes container
descriptors, the allocator and rounding at the end of each separate buffer.

For the supplementary DIC-001/002 Emscripten control, given the same 10,000
binary keys and disjoint misses as the native run, when Node executes the
dictionary smoke test and each of the three radix and four bucket
configurations, then every operation must pass the existing independent
checks. Report only actual observations. Native allocation instrumentation
is absent and the module's fixed memory reservation is a runtime setting.
