## Why

A block verifier can keep partial roots in a fixed buffer. A wallet may need to
replace a single asset in a sparse index. A messaging client already has public
nodes in a pool. Each needs control of placement, lifetime and authenticated
order. Reordering two children or confusing missing data with a blank node
changes what peers verify.

## What Changes

Specify the primary element separately from the stored payload. Test the
iterator and range contracts of every tree binding and graph projections.
Give each append-only growth trait one complete insertion operation.

WebCPP.Intrusive extends the Boost.Intrusive programming model with containers
and algorithms for web applications, especially cryptographic and peer-to-peer
systems. Applications manage the lifetime and placement of their objects and
share traversal, update and proof algorithms. This independent WebCPP project
targets the development series 0.1.0. The reference is a candidate for review.

Separate slot lifetime from a stored value's truth or comparison rules.
The [structural review](reference/review12.md) covers this distinction,
checked geometry, LOUDS planning and individual trait and algorithm tests.
Compare release clients and keep a decision for every unobserved outcome.

Keep reusable computation in independent algorithm headers. Express each
contract using the minimum required access to records, iterators, projections
and caller storage. An application's index and a borrowed container can use
the same reduction. The [design](design.md) records this rule for new families.

Select materialization, growth, node layout, storage and operations of a binary tree
with named options on `basic_tree`. Use aliases for a reduced stream, a dense
table, a postorder history or occupied paths. Verify the capability matrix
and compare the example with a protected C application. Keep a frontier
as a first-class, read-only range of completed roots. Bind
reduction rules through named traits or supply callbacks to an unbound
table. Protocols supply the interpretation of their records. Six
[worked examples](reference/source/example/README.md) bind the same structures
to protocol rules and digest functions. Their headers are convenient to
include from the source tree, but carry no compatibility guarantee. Only
generic operations and storage are reachable from the library target.

## Capabilities

### New Capabilities

- `intrusive` - caller-owned trees, forests, paths, commitments, witnesses and graph algorithms.

### Modified Capabilities

None.

## Impact

**Kind:** own

**Implementation:** The [reference](reference/STATUS.md) belongs to this change.

**Status:** Draft for review.

The core uses C++23, WebCPP.Config and public Boost interfaces. Examples
and their tests use WebCPP.Hash. The draft table selector moves from
frontier_traits to frontier_access. Existing specializations in the draft
must follow that rename. frontier_traits now selects the reduction rules.
The public digest API remains intact. Hash gains no dependency on
Intrusive. Ownership and retirement require separate review after
integration into main. The draft consumes the superproject's separate
[clang-tidy selection](reference/analyzer.md). The proposal itself
changes no dependency selection.

The primary local review concerns Intrusive alone. The reference retains the
combined migration criteria and records separate evidence for caller storage.
See [the acceptance procedure](reference/acceptance-review.md) for the
inherited scenarios, native profile controls and installed clients.

The candidate also evaluates variable-length binary indexes, compressed
commitment paths, bursting buckets and immutable byte dictionaries under
the same named option and caller storage contracts.
