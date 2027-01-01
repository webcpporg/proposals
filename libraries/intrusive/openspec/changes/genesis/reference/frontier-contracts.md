# Frontier contracts

A frontier is the collection of subtree roots that marks the boundary between completed reductions and future combinations during incremental tree construction.

## Type resolution

- basic_frontier<T, Traits, SizeType = std::size_t> is the canonical type.
  make_frontier<T, Options...>::type and frontier<T, Options...> name it.
  Boost.Intrusive pack_options chooses the last frontier_traits<Rules>
  and boost::intrusive::size_type<Count>. The default rules are unbound.
- readable_frontier, appendable_frontier and resettable_frontier keep
  their existing contracts. frontier_access<State>::access selects the
  stable table by reference, defaulting to identity. The specialization
  previously written as frontier_traits<State> moves to frontier_access.
  The physical protocol remains leaf_count, peak, leaf_capacity, publish
  and clear. A bound model exposes traits() by const reference.
- A rule type provides value_type equal to T. const parent(height,left,right)
  returns boost::system::result<T>. const leaf(projected) may convert an
  input and report a provider error. Plain reductions may accept T directly.
  Single-root reduction additionally requires copy construction, const
  unpaired(height,right) and empty_root() returning result<T>. All callbacks
  may be static or use state. Heights refer to the children, starting at
  zero. Commitments are passed by const reference. Rule state that affects
  results must stay stable. Diagnostic counters may advance on error.
  No generic equality or second finalize step has a distinct use here.
- A configured binding never accepts explicit replacement combiners.
  Callers of unbound algorithms must supply coherent operations for the
  lifetime of each nonempty prefix. Nested reduction or mutation of the
  same slots during a callback is outside the contract.

## Where to define digest rules

The structural library calls the supplied operations on typed values.
[An example provider](source/example/intrusive/examples/support/hash_provider.hpp) turns
nonempty byte segments into one ordered byte stream. An empty segment
contributes no bytes. This behavior is valid for the illustrated digests.
For a protocol where field boundaries or an empty field affect the result,
encode the boundary explicitly or provide another callable. The
[field observer](source/test/digest_test.cpp) exercises a separate
field-preserving contract. Neither convention is implicit in a frontier.

## Interface and lifetime

value_type, traits_type, size_type, difference_type, reference and
const_reference (const T&), pointer and const_pointer (const T*), iterator
and const_iterator, reverse_iterator and const_reverse_iterator, slot_type
(optional<T>), storage_type (span<slot_type>) and storage_for<N> (array).
Construct from storage and optionally an instance of Traits. The caller
exclusively lends a stable prefix of min(span size, counter digits) levels.
Construction and clear reset that prefix in O(capacity). The binding never
copies, moves or swaps. Destruction leaves remaining optional values in
caller storage. Two live bindings over overlapping levels are forbidden.
There is no ownership registry. Destructive assignment and moving the
underlying buffer would invalidate the count.

begin/end, cbegin/cend, rbegin/rend and crbegin/crend are constant time.
front/back require nonempty input. roots() returns a constant-time lvalue
view over the same immutable sequence. No borrowed_range opt-in. Mutations
invalidate all iterators and element references on publication or clear.
Reacquire after mutation. A failed single append preserves them. Traversal
uses the set bits from highest to lowest, with constant work per occupied
level for fixed-width counters. End is distinct from level zero.
size, capacity, max_size, leaf_count and leaf_capacity return size_type.
empty and full include the zero-slot case where both are true.
The leaf limit is two to the power of capacity minus one, saturated at the
counter maximum. required_levels uses bit width, including for 64-bit
logical counts on wasm32.

## Single computation path

append(state,leaf), append_range(state,range,projection), assign_range
with the same arguments and root(state) are also members without state.
Iterator/sentinel pairs can replace ranges. compute_root(range,state,projection)
is free. Explicit calls on unbound models add the parent after the inputs
and before the projection, and parent, unpaired and empty after state for
root and compute_root. Assignment consumes leaves even though iteration
emits roots. Inputs and slots must be disjoint. Projection and provider
calls are synchronous and ordered. No calls are retried automatically.

A failed carry never publishes. Range append preserves the successful
prefix. Assignment clears first, then behaves as range append. A failed
finalization returns its error and leaves the completed prefix available.
Overflow of the counter takes precedence over slot exhaustion. There are
at most log2(n) carries per insertion and n minus popcount(n) for a fresh
prefix, plus trait costs. Root uses at most logarithmically many operations.
Internal temporaries are constant in number. No allocations are required.
The caller synchronizes conflicting accesses, including instrumentation.

## How examples supply protocol inputs

The merkle::frontier<Rules, Options...> spelling binds the named rules.
basic_bitcoin<Crypto> lifts 32-byte raw TXIDs once, compares real sibling
hashes and duplicates a lone child without introducing mutation.
basic_bittorrent_v2<Crypto> consumes independently framed blocks of 1 to
16384 bytes. Empty files omit their root and a root request reports
invalid_parameters. basic_utreexo<Crypto> accepts precomputed digests
and exposes only insertion peaks. basic_rfc9162<Crypto> hashes records
with a leaf prefix, promotes unmatched nodes and commits an empty log.
The [example provider](source/example/intrusive/examples/support/hash_provider.hpp) selects
WebCPP.Hash once. The constructions belong to `bitcoin`, `torrent`, `utreexo` and `ct` respectively under `webcpp::intrusive`. The installed
`webcpp::intrusive::merkle::frontier` takes a user rule as a template
argument. An application can select its own digest or supply an arithmetic
operation without including any cryptographic header.

Declaring leaf_type disables implicit use of a preassembled commitment.
The Bitcoin profile uses this rule to prevent importing unverified mutation
metadata. A full binding fails before leaf conversion. As with other range
algorithms the caller's projection may already have run. The view obtained
from roots() is a ref_view, so obtaining a fresh iterator from a live view
reads the current state. Never reuse an iterator across publication.

## Reusing the algorithms

The unbound spelling frontier<T> also retains carry(value, parent) and
finish(parent, unpaired, empty) as forwarding members for earlier draft
clients. Configured bindings exclude these overloads. The traits option
in merkle::frontier<Rules, Options...> is applied last so that a conflicting
option cannot silently substitute a different protocol for a named one.

The publication boundary is intentionally small. The caller must not
circumvent a configured binding through its table selector. A client
specializing frontier_access promises that both overloads return the same
stable subobject. The access object itself performs no reduction.
A second storage option would add no useful customization to a span. The
external reversed table in source/example/intrusive/examples/bitcoin/external_frontier.cpp and the
column model in source/test/frontier_container.cpp test direct use of
the contracts without a new binding class.

There is no assign_leaves synonym. The range input is the same as for
append_range. The guide distinguishes input from iteration and documents
the disjoint-storage precondition. General erase, resize and pop require
values that the carry has already discarded. Swapping only the borrowed
tables would disconnect rules from counts. Swapping the complete bindings
would impose relocation and lifetime guarantees that are unnecessary for
these clients. The candidate exposes neither operation.

Providers are const-callable with a temporary webcpp::hash::byte_pieces
and return boost::system::result of the 32-byte digest. Each call spells
out the view type, including the empty log case, so an overload for a
single span does not compete with the list. The provider must consume
all pieces before returning. A non-const lvalue reference alone cannot
bind this temporary.
