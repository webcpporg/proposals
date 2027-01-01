# External commitment tables

DNS follows the external bucket placement contract of boost::intrusive::unordered_set
(Boost 1.93, intrusive/unordered_set.hpp, bucket_traits). No hash lookup is
needed because a position uniquely determines a slot. std::span is the
borrowed range. No table owns its elements. Dense nodes are optional and
have a separate validity bit. Physical positions include padding. A logical
node covers at least one actual leaf. A non-empty logical tree has a perfect
physical extent rounded up to the next power of two. Callers supply virtual
leaf commitments explicitly. Parent functions see only the logical position
and ordered child commitments. Mutation and iteration are externally synchronized.

Given a checked dense_tree<T> over either in-order or heap order, update_leaf
SHALL dirty the affected ancestors and no others. recompute_dirty SHALL visit
only dirty paths bottom up. A failed combination leaves the root unreadable
and preserves completed child work for retry. The recursive helpers have an
absolute limit of numeric_limits<size_t>::digits active levels. Construction
requires no commitment default constructor. Views borrow a read-only binding over one span of records or two equal,
disjoint value and flag spans. A view
reflects mutations. A stable snapshot requires separate unchanged storage.
diff SHALL compare compatible domains, report leaf changes in order, skip
matching subtrees and preserve callback failures. Distinct layouts may compare
by logical position. Equality refers to commitments under the supplied domain.

The named configuration selects `node_layout<inorder_layout>` or
`node_layout<heap_layout>` independently of `storage<dense_aos<T>>` or
`storage<dense_soa<T>>`. Unequal column lengths give zero usable capacity
and fail before any reset. Binding visits the checked physical prefix.
Position and value lookup use constant space and time. A split reference
borrows both fields. The read-only view cannot publish through that reference.
The named aliases select the address calculation statically. The original
`dense_tree<T>` also accepts a runtime order.

CAC uses a caller-supplied span of indexed cache_entry<T> records. A table
lookup costs constant work. A record has an explicit stamp covering tree,
algorithm version, topology, extent, snapshot and external context. invalidate
marks dirty without discarding the commitment. Erase resets its lifetime.
A stale record cannot be read as valid. No caller record may be relocated
or written behind a live mutable handle.
