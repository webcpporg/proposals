## Context

WebCPP targets native, WASIp2, WASIp3 and Emscripten, with and without
exceptions. Independent examples supply observable behaviors and test
oracles. Each protocol is a consumer of the structural interface. See [precedents](reference/boost-design.csv).

## Goals / Non-Goals

Use real borrowed values where clients have objects. Use actual indices where
clients have tables. Keep network wire formats, cryptographic providers,
device interaction and secret management outside the structural headers.
## Decisions

### D1 - Storage and identity

A hook binds a live object to one index. A distinct hook permits another
membership. In an indexed structure the storage access object interprets slot
handles. No synthetic hook, heap or address cast is required. The caller keeps
objects, fields, callbacks and external buffers alive and stable, synchronizes
mutations and detaches before destruction. Disjoint buffers are required unless
an algorithm explicitly permits aliasing. A borrowed view does not pin a record.

### D2 - Option resolution

Use public Boost.Intrusive make types, pack_options, value traits and hooks.
Check the resolved configuration. Defaults, option order and last-option-wins
must be observable by type tests. Implicit geometry needs no value traits.
Authenticated child order excludes automatic balancing and key sorting.
Adapters pass leaf, parent, empty, bit and projection operations independently.
An owner, allocator, virtual dispatch or protocol-wide policy would couple
unrelated choices.

### D3 - Geometry, order and failure

An index at depth d in a complete binary tree has two ordered descendants
until leaf depth. Bounds checks precede shifts. A path step pairs a parent
and the sibling before filtering. External children are queried by ordinal.
A successful empty optional ends enumeration. A failed lookup propagates.
Fold frames live in explicit scratch. An unfinished operation may overwrite
scratch and produce a prefix of sink events, never a successful partial root.
A cache hit requires the same context, generation and position.

Use boost::system::result and the webcpp.intrusive category for structural
errors. Codes in order from 1 are invalid_parameters, insufficient_capacity,
invalid_state, overflow, cycle, depth_exceeded, already_linked, wrong_owner,
missing_node, conflict and stale. Preserve provider and callback errors.
Well-formed mismatches return false. Output buffers come with capacities.

### D4 - Measurement and review

Use checked native equivalents for narrow counts. Compare generated roots
against independent fixtures. Report each lane separately. Old results stay
in a separate baseline. An interface without a consumer is deferred. No
acceptance status is inferred from creating the change.

### D5 - Named sparse options and documentation

Boost.Intrusive 1.93 pack_options resolves the options. The first working
implementation used BOOST_INTRUSIVE_OPTION_TYPE and the constant macro.
The project documentation checker found eleven generated nested members with
no individual documentation. The five WebCPP-specific options now express
the public pack<Base> contract explicitly so that their members have real
documentation. The option order, explicit defaults and duplicate-option
tests apply unchanged. Standard key_of_value, size_type and hook options
stay Boost types.

## Risks / Trade-offs

A borrowed buffer may be invalidated by relocation. Index width limits
capacity even in a wider address space. Bounded DFS costs one frame per
active vertex. Cycle checks by active-path search cost up to depth per edge.
The application must bound repeated visits in graphs with shared descendants.

## Migration Plan

Retain stable scenario IDs and public expected values. Move format-specific
rules to example support and remove associated public dependencies. Rebuild
every example and all structural headers before accepting the change.
Review pending ownership work separately.

## Open Questions

Maintainers decide acceptance, repository creation and the release mapping.

## Algorithm boundaries for this and future families

Select a public free algorithm when its meaning survives changing the physical
representation. State its semantic requirements with concepts and traits,
reuse iterator and range contracts, and accept projections without materializing
the input. Express each computation once. An owning client may supply the
same access operations later. It must not be named, imported or anticipated
with a dummy type in this library. Keep physical lifetime, link mutations,
publication of completed work and address translation with storage. Leave
customization of a concrete type, including graph ADL operations, with that
type. Prefer a standard or public Boost algorithm when it is sufficient.

Put algorithms in algorithm/ with one header per independent operation or
closely coupled family. The algorithm.hpp umbrella collects these headers.
Historical entry points may re-export them in one direction. All dependent
calls use the public namespace or the intended customization mechanism.
Require stand-alone compilation, an external client and evidence of unchanged
bounds before extending a family. Check the full transitive include graph.
See [algorithm contracts and review](reference/algorithms.md).

## D6 - Reduction and physical access

Use basic_frontier as the one canonical exclusive binding. The public
frontier_traits option selects reduction rules. Rename the former
table selector to frontier_access to keep its purpose unambiguous.
The [binding contract](reference/frontier-contracts.md) separates
publication from cryptographic reduction. Shared free templates use
concepts over the selected state. A static algorithm class adds no
independent state or customization to these functions. A second adaptor
would duplicate the binding. The default model has no built-in reduction.

## D7 - Keep the protocol at the call site

A public Intrusive operation must describe a structure or an operation on
caller-managed records. A reviewer should be able to exercise it with an
ordinary value, externally owned storage and a user-supplied function.
Placement, traversal, proof positions and the order of child calls satisfy
that rule. A transaction ID, the number of bytes in a file block, a digest
algorithm and a wire image all require a decision by a specific consumer.

The single library target supplies Config, Boost and the structural include
tree. Its Merkle aliases accept caller types. None selects a digest.
WebCPP.Hash has no reverse dependency.

Keep applications together under [example/intrusive/examples](reference/source/example/README.md).
A developer who wants a starting point for Bitcoin can add `example/` to
the include search path and include `<intrusive/examples/bitcoin/merkle.hpp>`.
The extra `examples` namespace under `webcpp::intrusive` makes this choice
visible at the use site. These headers may change or move without an API
deprecation period. There is no per-protocol B2 target, umbrella or
installation rule. We rejected publishing named protocol targets because
they would suggest a supported library interface.

A program may combine several examples explicitly. Keep inputs, encoded
constants and expected outputs out of the reusable helpers. A digest example
adds WebCPP.Hash and can reuse the two helpers in `support/`. The linked
MLS program uses only the core. A clean-prefix test first checks that both
the structural installation and the installation with Hash hide the examples.
It then copies just the files each program needs, including shared helpers,
into a separate consumer directory. These checks guard against accidental
publication and assumptions about other examples on disk.

## D8 - Family boundaries

The [family decision matrix](reference/family-decisions.md) evaluates
physical layout, access, invariants, lifetime, reusable algorithms and
configuration separately. An MMR retains nodes discarded by a frontier.
A proof view borrows evidence without vouching for its root. There is no
uniform mutation contract across these families. A future owning client
can supply the same access operations. This review introduces no owning
counterpart.

## D9 - Independent acceptance

Evaluate the available behavior of each caller-managed model before deciding on Intrusive. Requiring a second library before approving its prerequisite would create a circular review dependency. Dropping those requirements would hide migration work. Retain a joint ledger and derive a separate [Intrusive decision](reference/acceptance-review.md) over the same IDs. Each applicable projection needs its own evidence. Keep combined tests of allocators, copy and move, dependency edges and eventual retirement open until their actual subjects exist.

Run the shared assertions through adapter functions over existing public entry points. A test adapter may provide observations or caller buffers. It must never implement a missing owner or duplicate a reduction. Use public headers in an isolated prefix for the consumer checks. A staged subset can demonstrate use of the new API. Only a future installed distribution after retirement can establish the absence of an old API.

## D10 - Resolve representations before binding storage

`basic_tree` is a type alias. `make_tree` packs named options once, resolves
dependent defaults from the final selections and yields a canonical trait
set and implementation. The primary entry points are `basic_incremental_tree`,
`basic_dense_tree`, `basic_mmr` and `basic_sparse_tree`. Keep the narrow aliases
usable without unrelated engines. The common selector includes all choices.
The [contracts](reference/tree-contracts.md) define the compatibility matrix.

We chose one type selection path with constrained operations. The resolved
implementation is the actual binding. Adding another forwarding object would
change overload resolution, construction and type identity. Public mixins
could provide conflicting members with the same names. A common virtual base
would couple unrelated access models, require type erasure or assume a single
position type. The selected engines share operations through free functions.
Use the smallest structural contract at the call site. Member availability
depends on actual capabilities. Some operations require an explicit callback.

Physical storage, growth and retained records are separate decisions. A
mountain range commits postorder positions, a compact stream combines by
child height and a dense table combines by logical position. Never route the
same numeric argument to an unrelated callback just because its type fits.
The snapshot pool allocates multiple roots in a separate lifetime domain.
It remains an explicit version store. No persistent version is implied by
keeping materialized nodes.

## D11 - Check emitted code independently

Verify option equivalence both with C++ type checks and by comparing code
bytes per compiler. Compare an independent C17 tree with WebCPP.Hash using
the same C provider and protection contract. Inspect call sites in ordinary
builds and audit executed calls in separate instrumented builds. A loop
can reuse a single instruction. Compare every digest against an independent
level-wise oracle. Report any code left for errors, iteration or lifetimes.
An observed identity is scoped to the recorded compiler, inputs and flags.

## D12 - Independent addresses and records

Choose a logical topology, a retention rule and permitted growth first.
Then select a compatible address calculation with `node_layout` and a record
adapter with `storage`. Dense trees need both in-order and heap offsets with
each of two physical record formats. A span of optionals can equally support
an array of completed levels or postorder history. A trie follows explicit
links and preserves the arena's own index width. The older order markers
inside `storage` still select only the address calculation.

Keep the public aliases and expression-based concepts. `tree_traits` describes
a resolved binding. Operational traits implement the work selected by that
binding. Keep their functions static, with state in the borrowed store,
the binding and any supplied callbacks. Keep publication behind the binding's
invariants. A common virtual base would require a single iteration and mutation
interface for four different sequences. Encoding the Cartesian product as
storage tags would duplicate the index calculation for each record format.
A single runtime choice would also make both formulas reachable in one client.
Use compile probes and actual object code to test these decisions.

## Experimental prefix and authenticated trees

Extend the [same selector](reference/trie-review.md). A binary path can index
a borrowed record or retain logical commitments. An explicit materialization
distinguishes those contracts. A byte trie can redistribute buckets or borrow
a validated immutable dictionary. Query concepts require only the operation
they describe. Count terminals for record iteration. Use a distinct physical
node count. Never infer a reducer from the lack of a lookup or update member.
Compare retained bytes with reconstruction, burst and directory costs. Keep
these choices experimental until measured on the target application.

### How to review coverage

Aim for every applicable contract and every reachable line, function and
decision outcome, including failures. Keep a missing outcome open until
a test exercises it or a reviewer can check why the contract or target
excludes it. Keep the original instrumented totals visible. A compiler
edge, a source decision, a template specialization and an acceptance
scenario measure different things. The [source audit](reference/trie-outcomes.md)
shows how to investigate them separately. A passing program alone does
not establish complete coverage.

## D13 - Keep payload construction separate from absence

An empty slot represents structural absence. A conversion supplied by a value type cannot
decide occupancy. Construct the payload explicitly in the destination optional. Obtain the
address of a record with the standard address utility so associated operators never supply
its identity. Preserve support for non-default-constructible values and external stores.

Use common arithmetic checks for equivalent sizing rules. A private invariant may explain
an unobserved branch. Removing a diagnostic or violating an iterator precondition for the
sake of instrumentation would weaken the contract. Keep the Linux address-space experiment
out of ordinary test targets. It reserves virtual address space on a scale that is unsuitable
for general CI. See the [native coverage review](reference/coverage-review.md).

## D14 - Observe structure and test each abstraction

Structural state belongs to the container. A client-defined operator on an optional
can change the meaning of a negation and can even affect library comparisons.
Inspect engagement explicitly and use payload comparisons only for present values.
Preserve runtime checks at trust boundaries. Share the perfect binary child query,
boundary reconciliation and arithmetic used by planning and binding. During plain
LOUDS sizing count a unique suffix once. Emission still visits every symbol.
Measure the release clients before measuring coverage. Keep internal assertion
diagnostics in separate processes outside the passing functional profiles.

The [review record](reference/review12.md) binds each scenario to evidence.
Require a [unit case for each overload](reference/individual-algorithms.md)
and [independent checks of each trait](reference/individual-traits.md).
Private publication remains accessible through the owning transaction.
A source inventory can detect a missing case, while only compiling the call
establishes overload resolution. Check each separately.

### Alternatives and consequences

Inspecting an optional with unqualified negation can change the answer for a
user-defined type. Removing the empty-slot branches altogether would weaken
the internal checks during later maintenance. Keep the explicit engagement
tests and count any unobserved results. A parent free to have one child would
need a different topology contract. Limit paired navigation to perfect trees.

The planning shortcut saves traversal work for unique suffixes, while the
extra decision can make short-key workloads slower. Preserve the simple
emitter and measure both distributions. Keep release disassembly, the
instrumented build and the assertion-handler executable distinct. Running
all three as one binary would change the question each experiment answers.

## D15 - Distinguish selection, storage and growth

Use the primary sequence to define an element. A dense reader can enumerate
a dirty position or an unset leaf. Yielding only clean commitments would make
size and traversal depend on refresh state and remove useful editing positions.
Keep the position sequence. Expose the payload separately through `stored_type`
and let external views with a single element type keep their existing contract.
Test both types with unrelated records so a 32-bit ordinal cannot mask a mistake.

One insertion belongs to the growth specialization. A level table prepares a
carry locally and then publishes it. A postorder history stages records in its
unused tail and rolls them back on error. Forcing both through the same scratch
format would lose this distinction. Share projection and one-pass input handling
in the free algorithms and select each transaction at compile time.

## Boost iterator interfaces

Every new iterator uses Boost.Iterator or Boost.STLInterfaces, as required by
the WebCPP coding guidelines, chapter 4. Reuse existing standard or library
iterators directly where their behavior suffices. An interface supplies the
mechanics. The model supplies the storage identity, projection and movement
between valid positions. The [earlier experiment](reference/elements.md)
measured a difference in public exception specifications. This revision
accepts that difference even when a handwritten operator was non-throwing.
A lost `noexcept` can change generic overload selection. Test the public
expression and record code generation independently.

Dense traversal uses a bidirectional Boost.Iterator facade. It returns
positions by value and explicitly states its C++23 concept. Incoming and
outgoing graph cursors adapt intrusive lists. For vertices a Boost transform
iterator copies the counter value, and the STLInterfaces interface derives
subscripting from that projection. This preserves the precise reference
type required by random access without hiding an inherited subscript.
The immutable succinct dictionary uses the constexpr STLInterfaces v1 interface.
Its consteval builder still owns its tables and retains no cursor state.

A check of the Clang syntax tree verifies the iterator inventory. Unit tests
check public expressions, saved descriptors, independent movement, reverse
traversal, and record identity with raw and fancy pointers.

## D16 - Preserve meaning when adopting an analyzer

A diagnostic is evidence to investigate. Before applying a fix, determine
which overload a client calls and what result it observes. In the forest
regression, copy initialization invokes the payload's conversion. Making
that conversion explicit changes the interpretation of a legitimate zero.
Both ref-qualified operators state their intent with `explicit(false)`.
The two tests must fail independently when either conversion is made explicit.

Keep enum extraction separate from arithmetic. The fixed underlying type of
the error enum is already the integer type required by Boost.System. For
postorder numbering use an explicit widening step after extraction to
preserve 64-bit arithmetic on wasm32. The key table in the succinct trie
remains a reference template argument. A compiler-generated expression with
no matching pair of source tokens cannot be safely removed by a source edit.

The reader concept permits references to both coordinates. Pass copies of
the height and index so a callable cannot modify iteration state by writing
through these references. Use the same operation for aligned ranges and
inclusion witnesses. Validate the resulting peak before access.

Use the [project analyzer](reference/analyzer.md) for both the focused
regression set and the complete translation unit matrix. Keep the LLVM 23
reports with their original nonzero exits. The superproject supplies the
LLVM 24 pin independently of the compiler and formatter in the WASI SDK.
Require matching analyzer digests for both runs. An explicit local path
selects the tool for a replay without changing the project selection.
The test process must turn an unexpected exception into a failed test. The
core retains its Boost.System result contracts and does not catch callbacks.
