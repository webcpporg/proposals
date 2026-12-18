> Historical owning reference. For current decisions see [the candidate design](../../design.md).

## Context

A signature or a content address binds a byte sequence. An indexed field can
supply that sequence without assembling a second object. An editable value
has a different lifetime and a different duty when writing. The example
`d4:infod4:name1:xee` locates `d4:name1:xe` at [7,18). It excludes the key and
the outer terminator. A program that hashes the root, the payload of the name,
or an edited reconstruction has answered another question.

The [normative delta](baseline-spec.md) names 18 requirements. The
[wire contract and protocol matrix](spec.md) give their vocabulary,
exact profiles and sources. The [verification record](STATUS.md)
describes the evidence for this submission. The maintainers decide whether
to accept the proposed library and the exception in D9.

## Goals / Non-Goals

Support exact scalars, canonical output, byte identity, controlled memory,
C++23 ranges, error results and streaming, from small datagrams to metadata.
Allow a caller to buy only event recognition, add an index, or own an editable
tree. Keep user-defined conversions independent of the transport.

Out of scope are validating torrent paths or DNS, issuing DHT requests,
hashing, signing, scheduling, storage, text transcoding, application limits,
a generic arithmetic package, and treating a native memory image as a
cross-platform interchange format.

## Architecture

```text
stable span / disposable fragments / input range
                    |
           grammar + explicit stack
                    | provisional events
         +----------+---------------+---------------+
         |                          |               |
   validation / handler        DOM builder       index builder
                                  |              stable input only
                           basic_value<A>           |
                                  |            document_view
                                  |                 |--> encoded_bytes()
                                  |                 |--> payload_bytes()
                                  +-------+---------+
                                          |
                              canonical traversal cursor
                                   /       |       \
                                count    iterator    sinks / read(buffer)
```

The [state table](source/doc/events.adoc) specifies transitions,
workspaces, event lifetimes, pauses and terminal failures. An owned read
copies each completed scalar directly from a stable source. For disposable
fragments it accumulates the scalar before the source expires. The builder
holds one pending key per open dictionary.
A scalar is appended only on completion. A child container is attached
after its close. The builder transfers the root only after framing succeeds.
The index builder records the absolute start and end, scalar payload offset
or container count, kind, key flag, subtree jump and first nonminimal length.
It reuses the link to the parent as a subtree jump when a node closes.
A failed build never exposes its table.

```text
application type --value_traits::from--> DOM --value_traits::read--> application type
        |
        +--value_traits::write--> direct encoder --> checked sink
        |
        +--optional Codecs format --> the same conversion and wire contracts
```

The direct encoder accepts an already ordered stream of fields. It shares
packet formatting and admission rules with traversal. A supplied write function
cannot be suspended midway without a cursor of its own. The writer therefore
offers incremental pull for the repeatable tree and indexed forms.

## Decisions

### D1. Use four owning alternatives and default to zero

`basic_value<A>` uses Boost.Variant2 with a decimal integer, a byte sequence,
an array and an object. `value{}` has precisely the meaning of `i0e`.
Absence stays in the result or in the surrounding application. A fifth
sentinel would require rules for ordering, equality and impossible output.
A document arena with child indices would couple every extracted node to
the document. The selected type supports owning a small subtree after the
original document dies. Store recursive children out of line. A handwritten
tagged union incurs extra lifetime and rollback obligations.

### D2. Keep decimal integers exact

Use one signed decimal spelling without markers for every magnitude. A
checked conversion scans the digits on request. For example a 20-digit
integer can be valid, exceed uint64_t, and still re-encode exactly. A machine
integer cache could speed repeated conversion at the expense of a second
representation, invalidation and a new formatting path. A fixed 64-bit
ceiling conflicts with the unbounded grammar. Limits remain resource choices.

### D3. Count bytes and make text explicit

A byte string owns octets. A span lends them. A sized character view is an
explicit interpretation and never validates UTF-8. Character arrays exclude
only a final terminator. Callers use a length when the last zero is data.
A bare string interface would make it easy to lose a NUL or mistake a binary
key for printable text. There is no Base64, hexadecimal or Unicode policy.

### D4. Keep the object ordered at rest

A private vector of real pairs allows the const iteration
contract and an end fast path on ordered input. Lookup uses binary search
with unsigned lexicographic comparison. Random edits can shift the suffix
and invalidate every position. A tree pays for links and allocations but
can suit random edits. A hash table needs a second ordering step before
canonical output. The [storage study](research/maps.md) used
fixed-size surrogate entries. The [codec study](source/bench/README.md)
measures different operations. Neither establishes a universal winner.
The public contract allows a future flat_map implementation subject to
allocator, reference and failure tests.

### D5. Separate strict parsing, inspection and output

The strict profile rejects ambiguous dictionaries, out-of-order keys,
redundant lengths, malformed integers and extra roots. Inspection relaxes
only leading zeroes in lengths, including key lengths. It keeps the input
and marks each affected subtree. An explicit serialization always chooses
the shortest representation. Recover received bytes through the view.
Accepting duplicated keys is especially risky because first-match lookup
and last-write materialization can disagree on one document.

### D6. Propagate a byte allocator and expose storage

Select the allocator on copy construction and honor explicit allocator
destinations. Keep resource lifetime separate from object ownership.
Use PMR for local memory and explicit spans for recoverable fixed capacity.

The sequence uses Boost.Container vector for the default and fancy-pointer
allocators. For `std::pmr::polymorphic_allocator` it uses `std::pmr::vector`.
Boost.Container 1.93 [checks the allocator copy selector](https://github.com/boostorg/container/blob/boost-1.93.0/include/boost/container/allocator_traits.hpp#L588-L600)
while instantiating the vector. For PMR the check instantiates the recursive
value before the enclosing object is complete. Standard vector
[supports incomplete element types](https://timsong-cpp.github.io/cppwp/n4950/vector.overview)
until an operation needs the complete type. The [allocator regression](source/test/unit/dom_allocator.cpp)
constructs the object first and checks nested resource propagation,
cross-resource copies, movement and exhaustion.

A resource pointer with shared ownership as in Boost.JSON does not by itself
support remapping. Relative-pointer allocators may allow relocation in the
same ABI. No cross-ABI or cross-width promise follows from that observation.
The reference imposes an additional 256-container ceiling for owning trees
to size the explicit traversal arrays used for copying, structural equality
and teardown. Manual insertion checks the same ceiling. An initial recursive
destructor exhausted the default wasm32 stack on a 256-deep tree in a debug
build. The revised postorder traversal removes descendants from the back
before destroying an empty child. It requires no heap allocation. The
regression case retains all 256 levels and checks mixed objects and
arrays, copy, replacement and equality.

### D7. One incremental machine and two framing contracts

A direct state switch, explicit frames, counters and callbacks keep the next
action observable. A second parser invites grammar drift. Boost.MSM could
express transitions but still needs state for lengths, partial digits, open
containers and event resumption. There is no timing claim about MSM.
A prefix consumer can leave raw metadata untouched. A complete consumer
must observe end of input. For streamed keys, comparison requires the
previous key until the new one has arrived, even across nested dictionaries.

### D8. Validate once before lending positions

Construct a preorder table with forward subtree jumps. This pays O(T) for
T tokens and permits constant-time encoded byte access and sibling advances.
The stable index path runs adjacent transitions of the same reader together
and skips scalar fragment callbacks. It retains the structural events, key
checks, resource limits and byte offsets. The pausable event path remains
available to applications.

The common strict format uses three 32-bit words. At most 64 MiB of input
needs 26 bits for the first byte and 27 for the exclusive end. A 21-bit
link and three tags leave 19 bits for a container count. For a scalar,
the high bits of the first word instead hold its short header length.
The builder selects the format before reading, using the input size,
token budget and per-container limits. Inspection retains a warning per
subtree in the five-word format. Larger budgets also select this format,
using native offsets where 32 bits would be insufficient. Fixed tables
always use native words. The initial allocation is bounded by the input
size and the token limit.

`views::find_view` uses the same non-pausing reader without building a
table. It tracks the start and end of one top-level object value,
validates the remaining document and then publishes the borrowed encoding.
This keeps a constant number of offsets in addition to the parser frames.

Searching an object view may still scan its siblings. A secondary child
index would spend extra memory for random access. Fully lazy validation
would allow an apparent successful lookup before a malformed tail. Events
serve consumers that never need a second pass. Explicit materialization
performs another checked read of the selected span under its own budget.

### D9. Adapt types by direction and request a narrow one-verb exception

Use `value_traits<T>` with independent `from`, `read` and `write` abilities.
A specialization owns its mapping, including keys and treatment of missing
fields. ADL and tag_invoke are alternatives but supporting both along with
traits would need ordering and ambiguity rules. Reflection is outside
C++23. A future Boost.Describe adapter would need explicit wire names.

[Decision 31](https://github.com/webcpporg/proposals/blob/9c981c476576d7836634c1f07045cd80649f94dc/libraries/codecs/openspec/changes/one-verb/proposal.md)
assigns complete conversions to Codecs. This proposal retains that route
and requests the two DOM names `bc::parse` and `bc::serialize`. They give
the owning representation an idiom familiar to Boost.JSON users, with
native diagnostics and allocator selection without importing Codecs.
The price is two discoverable entry paths. There is no competing generic
`bc::encode<T>` or `bc::decode<T>`. The optional format delegates to the
same engines and has parity tests. Codecs can reject a destination before
the adapter runs. That remains a Codecs failure. The exception is proposed
for Bencode only and needs review.

### D10. Use actual iterator guarantees

Arrays expose random access. Objects expose constant pairs and keyed
edits. A writable nested reference could bypass depth checks or allow
a changed key. Indexed containers return forward multipass handles. Their
iterators keep a position independent of the short-lived range descriptor.
The source and index must still live. Reuse standard projections and filters.
There is no contiguous-range promise for recursive nodes or arbitrary
allocator pointers. See the [concept matrix](contracts.md).

### D11. Group headers by use

`<webcpp/bencode.hpp>` includes the main facilities. The header for Codecs
is opt-in. `views` contains borrowed types, factories and traversal,
`adapters` the optional bridge helpers, and `detail` private machinery.
Separate the event-only path from the DOM and views. Keep `materialize.hpp`
as an explicit join. A header for every parser state would make private
decisions part of the installed surface. Adding a second alias for every
factory would obscure the canonical namespace.

### D12. Keep production dependencies small

Use C++23, `webcpp::config` and Boost 1.93 or newer. The core uses Boost.Config,
System, Container, Variant2 and headers for integral conversion and allocation
support. The checked allocation path recognizes Boost.Interprocess allocation
failure. The optional adapter depends on Codecs and Secure through its target.
Boost.JSON, libtorrent, fbdtemme and WebTorrent supply design or comparison
evidence only. Hash2 occurs in an external example. No socket, filesystem,
database, digest or event loop is necessary to parse or write bytes.

### D13. Keep a single index in the initial release

The first version uses the preorder table for navigation and a linear
search among object entries. A secondary child index adds another
allocation or a larger fixed workspace to each document. For a single
query on an input buffer, `views::find_view` can return an encoded field
with no table. The [lookup study](source/bench/README.md)
compares single queries. It does not measure the break-even point for
repeated random lookups. Defer a secondary index until an application
trace shows that the saved comparisons cover its construction and memory.

### D14. Retain bounded, configurable defaults

Adopt the [document, token and workspace budgets](spec.md#security-and-operational-model)
in the reference for the initial profile. The [metadata study](measurements/qualification/corpus/README.md)
includes 40 published documents and ten test fixtures. All 40 documents
and nine fixtures fit. The deliberately deep fixture hits the configured
limit of 64 open containers. A larger default stack would penalize small
messages even when the caller never uses the extra depth.

These are application limits. They do not restrict the wire grammar.
The sample has few large directory trees. Revisit the limits with such
workloads before increasing them. Applications with tighter budgets can
lower them now. Increasing depth can also require caller-supplied frames.

## Risks / Trade-offs

- A caller can create a dangling span before entry or lose a named result
  holding the index. Guard temporary owning ranges where the type system
  permits it. Document the remaining obligations explicitly.
- A bounded wire size may still expand to many tokens or many allocations.
  Gate tokens, depth, children and lengths independently. Test exact bounds,
  exhaustion and error recovery. See the [security model](spec.md).
- A two-pass writer needs a stable source. Count and emission must agree.
  Side effects of user callbacks and iterators cannot be undone.
- Repeatedly inserting into the front of a flat sequence can be quadratic.
  Prefer ordered construction and batch adaptation. Revisit on measured
  edit-heavy workloads before adding a second storage strategy.
- A byte string may span many fragments. Transfer the builder's owned
  string directly into the DOM. Avoid reserving an unbounded declared
  length before bytes arrive. Integer fragments still need a temporary
  decimal sequence and growth can keep two blocks live during a move.
- A successful syntax or example run on one target leaves others open.
  Allocation failure with exceptions disabled can terminate the program.

## Migration Plan

This is a new library. Review the naming exception and safety contracts first.
After acceptance, import a reviewed source tree into its own repository,
register its submodule and targets, and run the matrix against those commits.
Existing code needs no change. Reverting the proposal removes the new proposal
and its index entry without affecting other libraries.

## Open Questions

- O1. Will maintainers approve the two DOM names alongside Codecs decision 31?
- O4. Which maintainer will own the new repository, its support matrix and
  release? The proposed location is `webcpporg/bencode`.

D13 resolves O2 for this submission. D14 resolves O3. Keep the original
question numbers so that review comments continue to identify each decision.
