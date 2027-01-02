# Authenticated path compression contract

CMP-001 through CMP-010 extend the fixed-depth keyed model experimentally.
A terminal at depth D commits to an occupied key. Forks have two occupied
children. A lifted edge begins at the root or immediately below a retained
parent and ends at the next retained position. Its representative key agrees
through that endpoint. Each record owns its endpoint and incoming commitment.
Only an occupied sibling at a divergence strictly inside a skipped edge may
need additional reduction to produce a proof.

## Configuration and capabilities

- Select `basic_compressed_sparse_tree<T,Options...>` or a `basic_tree` with
  `binary_trie`, `compressed_commitments<Mode,Checkpoints>`, `keyed_growth`,
  `lifted_layout`. Supply `sparse_parent` and `sparse_empty`. Independent
  options commute. Last settings win as for sparse trees. Distinct materialization
  identifies authenticated paths, even when no callbacks have been supplied.
- `terminal_paths` keeps terminals and prefixes with at least two descendants.
  `patricia_paths` keeps terminals and forks. `no_checkpoints` is the reference.
  `checkpoint_interval<K>` requires K positive. Retain only strict edge interiors
  at positive multiples of K measured from the leaf. The exclusive immutable
  callback set and path orientation define one binding context. Every changed
  edge releases obsolete checkpoints before publication of a new chain.
- Reuse `trees::keyed`, `trees::materialized` and the existing sparse callback
  contracts. Keys are fixed arrays in the binding and equivalent when their D
  decisions agree. Commitments must additionally be nothrow copy constructible
  for atomic publication into two separate fields. Free slots contain no T.
- `compressed_sparse_aos<T,D,I,H>` accepts a span of `slot_type` and optional
  span of `compressed_checkpoint<T>`. `compressed_sparse_soa<T,D,I,H>` accepts
  endpoint and incoming optional columns, descriptor column and optional
  checkpoint span. They outlive the immobile binding. All spans are disjoint.
  Maximum I means no link. H represents D. Checkpoint indices are size_t.
- `trees::reduction_traits<lifted_layout>::lift<D>` takes a commitment, key,
  source and target depths, bit selector, empty and ordered parent. For each
  step from d to d-1 use bit d-1, sibling height D-d and parent height D-d+1.
  Require target <= source <= D. An invalid depth is an error before callbacks.
- `size` and primary bidirectional traversal count physical endpoints in slot
  order. `nodes` retains that order. `leaves` selects terminals. `leaf_count`
  counts occupied keys. `checkpoint_count` counts useful interiors. Any
  successful edit invalidates views and iterators. `at` returns a commitment
  or the empty leaf. `root` reads the incoming root or the empty at D.
  `prove` writes exactly D leaf-first siblings and reports membership. Discard
  partial proof output on error. `insert_or_assign` accepts a key and commitment
  or a projected client record. `erase` succeeds on absent keys. `apply_batch`
  executes ordered `edit_type` records using an exclusive disjoint shadow store.
  Null values denote removal. Validate `status` before use.

## Resources and failure

For n leaves `compressed_storage_size<D,I,Mode>` checks 2n-1 for Patricia
when n is positive. For terminal paths, add up to min(2^d,floor(n/2))
records per level d to n. `compressed_checkpoint_size<D,Checkpoints>` bounds
interiors by n times floor((D-1)/K) or zero. Reject invalid extents and
overflows. `workspace_size` is D+1 frames for edits. One edit stages all
ordered reductions and capacities before a nonthrowing free-list publication.
Errors preserve the root, records, counters and checkpoints. Scratch is
disposable. Queries, proofs and edits perform O(D) logical decisions plus callback costs.
With fixed-size commitments, an edit also copies O(R * B) key bytes because
`attach` writes the full representative key into each of R retained
endpoints on the edited path. B is the fixed key width in bytes for this
binding. Count this term separately when comparing depths of different types. Split
and absence reconstruction cost at most K-1 parent calls with checkpoints.
Traversal costs O(high-water mark), root O(1), binding O(capacity). Batch
time includes copying the reserved arenas and the sum of these per-edit costs,
with a separate shadow.
No implicit heap, shared cache, recursive traversal or dynamic dispatch.

CMP-002 also requires `compressed_storage_bytes<Store>(slots, checkpoints)`.
It reports the sum of bytes across disjoint arrays before allocation. It
counts each row's ABI padding, or each column stride independently, and
rejects an unaddressable link, byte product or total before arithmetic.
This total excludes arena objects, user payload, scratch and batch shadow.
The default depth field widens beyond 65,535 decisions when necessary.
