# Indexed sparse commitments, pre-implementation contract

The original GCC 14.2 C++23 -O2 sparse and MS-SMT units at webcpporg/hash
020541374a5d4e434c80e26a64277cc207949837 passed. Its mssmt.py harness ran eight
records with 1,001 membership checks and ten absences. A consumer of Boost
1.93 make_set resolved key_of_value and constant_time_size in both orders
and the explicit true default after false to one type, then found the original
object by key. See sparse-design.csv. These are controls only.

The proposed customization is as follows.

```cpp
using model = sparse_tree<sum, sparse_empty<zero_table>, sparse_parent<branch>>;
using split = sparse_tree<sum, sparse_empty<zero_table>, sparse_parent<branch>,
    sparse_storage<sparse_soa<sum, std::uint16_t>>,
    boost::intrusive::key_of_value<extract_key>, sparse_depth<256>>;
```

* The value is the commitment. The record overload of insert_or_assign
  consults a stored key extractor and a caller projection for the commitment.
  The direct overload accepts a key and a commitment. No record survives a call.
  A custom sparse_bits object defines key_type and a deterministic decision
  for root-first depth i. The default uses low bit first and D=256 bits.
  Keys are identical when all D decisions agree.
* sparse_empty maps a height (leaf 0) to result<T>. sparse_parent maps a parent
  height and left and right commitments to result<T>. They must agree on
  canonical empty parents. No constructor of T is required for an unused slot.
  Neither operation changes the profile mid-call. Commitments support equality,
  copy construction and nonthrowing moves. Result errors retain their category.
* A tree holds one exclusive binding to a noncopyable client arena. Spans are
  disjoint, initially disengaged and outlive that binding. No client may rewrap
  or mutate those spans while bound. A second binding to the same arena fails.
  Check status() before use. clear() and destruction release live values.
  Nodes and leaves are read-only, in physical order, valid until mutation.
* size() counts live positions including branches. capacity() counts slots.
  leaf_count() counts occupied keys. root() and at(key) use the empty table for
  absence. prove(key, out) writes D siblings leaf-first and reports membership.
  Verification consumes exactly D entries. Inclusion rejects the empty leaf,
  absence authenticates the empty leaf and update authenticates both trusted
  roots against the same siblings. A mismatch is false. A malformed transcript
  or failed operation is an error. A partial output on failure must be discarded.
* sparse_storage_size<D,I>(n) sums min(n,2^level) with checked arithmetic.
  I is unsigned (excluding bool). Only its maximum is reserved. The tree
  preflights missing slots, builds D+1 candidate frames in disjoint caller
  scratch, then publishes bottom-up without callbacks. A failed edit leaves
  the arena, root and counters unchanged. Empty commitments are reserved for
  absence. erase removes exclusive prefixes and is idempotent. Edits and
  proving take O(D), verification O(D) time and O(1) internal space. Materialized
  nodes use O(n D) slots, a root read O(1), iteration O(high-water mark).
* Given identical paths, when only arena layout changes, then proofs and roots
  match byte for byte. Given independent stateful V0 and V1 combiners, when
  queries and a failed update interleave, then their anchored results remain
  independent. Given a 256-step Taproot path, when canonical bitmap bits
  replace empty siblings, then decompression and recompression preserve the
  wire bytes. A wrong height, redundant empty, trailing byte or overflow fails.
