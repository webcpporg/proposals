## ADDED Requirements

### Requirement: EXT Borrowed storage

Core operations SHALL use caller-owned nodes, buffers and scratch without implicit allocation. A view MUST NOT extend its source lifetime.

#### Scenario: Borrowed storage

- **GIVEN** an external table of exact capacity
- **WHEN** an operation requires another slot
- **THEN** the operation reports insufficient capacity without writing beyond the table

### Requirement: ERR Error identity

Structural errors SHALL have category webcpp.intrusive in both exception modes. Callback errors MUST retain their identity.

#### Scenario: Error identity

- **GIVEN** a provider error during combination
- **WHEN** the client checks the result
- **THEN** the original code is observable and no successful digest is published

### Requirement: OPT Canonical options

Applicable families SHALL resolve independent public Boost.Intrusive options regardless of order. The last repeated option wins.

#### Scenario: Canonical options

- **GIVEN** two permutations with the same final options
- **WHEN** a client compares the resolved implementation types
- **THEN** they have identical types and compatible access

### Requirement: SPR Sparse paths

A sparse tree SHALL select physical access, key extraction, orientation, empty lookup and parent computation independently. It MUST check bounds and sums before publication.

#### Scenario: Sparse paths

- **GIVEN** two keys sharing a long prefix
- **WHEN** the client replaces then removes one leaf
- **THEN** the other commitment remains provable and absence authenticates against the new root

### Requirement: LNK Linked nodes

Linked ordered trees SHALL preserve positional order and external record lifetimes. Public hooks and traits MUST round trip const and mutable references.

#### Scenario: Linked nodes

- **GIVEN** a linked record and a second index
- **WHEN** a client attempts to attach the same link twice
- **THEN** the first index remains intact and reuse requires detachment

### Requirement: GEO Implicit positions

A perfect binary tree SHALL expose checked in-order navigation and zipped direct and sibling paths without materializing edges.

#### Scenario: Implicit positions

- **GIVEN** an eight-leaf tree with blanks
- **WHEN** the client filters empty sibling resolutions
- **THEN** the remaining parents retain their original sibling associations

### Requirement: FLD Postorder evaluation

Clients SHALL be able to enumerate arbitrary external children by ordinal, reduce in order and sink each completed value. Exhaustion, lookup error and cycle MUST be distinguishable.

#### Scenario: Postorder evaluation

- **GIVEN** an irregular ternary tree and finite frames
- **WHEN** the fold visits the tree
- **THEN** every child is emitted before its parent and failure stops traversal

### Requirement: SEQ Ordered peaks

An append operation SHALL carry over occupied levels in order. Reading roots MUST permit continued append.

#### Scenario: Ordered peaks

- **GIVEN** a caller table representing seven leaves
- **WHEN** the eighth leaf arrives
- **THEN** one peak represents the ordered prefix and the count is eight

### Requirement: DNS Materialized commitments

An external tree SHALL distinguish shape membership, materialization and validity. Multiple edits MUST share parent work.

#### Scenario: Materialized commitments

- **GIVEN** a clean sibling pair
- **WHEN** both leaves change before recomputation
- **THEN** each affected ancestor is combined once

### Requirement: CAC Cache and snapshots

A cache MUST qualify commitments by snapshot and computation context. Comparison SHOULD skip equal authenticated subtrees.

#### Scenario: Cache and snapshots

- **GIVEN** two compatible snapshots
- **WHEN** the root commitments compare equal
- **THEN** comparison needs no descendant reads

### Requirement: PRF Independent proofs

Verification SHALL use a trusted commitment and consume the exact witness. Profiles MAY omit implicit siblings when derivable. Malformation is an error and a well-formed mismatch returns false.

#### Scenario: Independent proofs

- **GIVEN** a valid branch
- **WHEN** a peer appends a redundant sibling
- **THEN** the verifier rejects the witness as malformed

### Requirement: FOR Historical forests

A forest SHALL keep the historical counter and peaks separately. A batch MUST validate old membership before publishing a transition.

#### Scenario: Historical forests

- **GIVEN** a removal proof against a different state
- **WHEN** the verifier attempts an update
- **THEN** the original roots and counter remain unchanged

### Requirement: BGL Incidence views

Graph integrations SHALL preserve edge identity, loops and parallel edges when used with Boost.Graph. Clients supply property maps.

#### Scenario: Incidence views

- **GIVEN** two parallel edges and a loop
- **WHEN** the first parallel edge is detached
- **THEN** the second and the loop are still visitable with their original IDs

### Requirement: INT Protocol examples

The reference SHALL exercise Bitcoin, BEP 52, MLS public trees, Utreexo and
MS-SMT in examples with public digest interfaces. Every algorithm MUST
remain independent of the formats and protocols of these consumers.

#### Scenario: Example digest composition

- **GIVEN** ordered digest fragments including an empty span
- **WHEN** a SHA-256 consumer combines the fragments
- **THEN** the digest agrees with the corresponding contiguous input

### Requirement: VAL Reproducible validation

The reference SHALL separate historic, runnable, blocked and unexecuted evidence by model and configuration. Acceptance MUST require actual executions.

#### Scenario: Reproducible validation

- **GIVEN** an empty lane or absent log
- **WHEN** the reporter collects results
- **THEN** no passing execution is inferred

### Requirement: CTR Representable stream length

The frontier SHALL size its active slots from the unsigned leaf counter, with zero slots for zero leaves. An explicitly wider count MUST retain its width on a 32-bit target. An append failure MUST preserve the prior count and peaks.

#### Scenario: Wide counts on a narrow target

- **GIVEN** an unsigned 64-bit count of 4294967296 accepted leaves
- **WHEN** the application requests the number of required levels on WASM32
- **THEN** the result is 33 without an allocation or a narrowing conversion

### Requirement: ATM Publication after successful validation

The application SHALL supply disjoint workspace. Sparse path updates MUST resolve the key width, index bounds, storage capacity and all affected commitments before changing a live slot. Index maximum SHALL denote absence. A storage adapter MUST provide nonthrowing access to both slot columns.

#### Scenario: Failed sparse replacement

- **GIVEN** a live key and a parent callback failing above the updated leaf
- **WHEN** the caller retries after correcting the callback
- **THEN** the failing call leaves the first root, value and free slots usable and the retry yields the rebuilt root

### Requirement: RAD Compressed binary prefixes

A compressed prefix index SHALL distinguish length and significant bits. It MUST retain the identity of client values across split and compaction. The caller SHALL retain the payload until erasure.

#### Scenario: A shorter terminal with two descendants

- **GIVEN** two long bit strings with a common prefix
- **WHEN** the client inserts the prefix itself and erases one descendant
- **THEN** exact lookup still finds the other record and longest-prefix lookup can still return the prefix record

### Requirement: CUR Resumable occurrence visits

The cursor SHALL use caller frames, distinguish exhaustion from a pending reference and reject mismatched resumption. It MUST bound active depth and total visits independently of each step budget. A callback MAY cancel its own cursor. The current record remains valid until the callback returns.

#### Scenario: A suspended shared record

- **GIVEN** two directory links to one record and a child absent from local storage
- **WHEN** the client supplies the missing reference and acknowledges the original version, parent and ordinal
- **THEN** traversal visits both occurrences and preserves the prefix emitted before the wait

#### Scenario: A callback cancels a traversal

- **GIVEN** a visitor holding the current position
- **WHEN** it requests cancellation and inspects the position before returning
- **THEN** the position is live until return and later steps report cancellation without repeating the callback

### Requirement: SNP Immutable versions

A replacement SHALL share unaffected branches and publish only a complete new path. Collection MUST preserve every supplied root and refuse a stale identity. Mutations during path construction MUST fail before consuming a reserved slot.

#### Scenario: Collection and reuse

- **GIVEN** two versions sharing a branch
- **WHEN** the client retains the second root, collects unreachable slots and reuses a slot
- **THEN** the second root remains readable and the old slot generation cannot retrieve the new record

### Requirement: MMR Historical positions

A mountain range SHALL retain peaks in left-to-right order with stable postorder positions. Conversion MUST reject impossible positions and unrepresentable extents.

#### Scenario: Merge of complete peaks

- **GIVEN** seven committed leaves with three peaks
- **WHEN** an eighth leaf is appended
- **THEN** the earlier positions remain unchanged and one peak covers eight leaves

### Requirement: LOG Log witnesses

For append-only profiles the reference SHALL authenticate two externally supplied tree heads with a canonical ordered witness. It MUST distinguish an impossible extent or witness shape from a well-formed commitment mismatch.

#### Scenario: Reversed extents

- **GIVEN** a prefix size greater than the claimed later tree size
- **WHEN** the verifier checks consistency
- **THEN** it reports a structural error before accepting any root

### Requirement: SEG Field-preserving example adapter

The field-preserving client in `example/intrusive/examples/support/digest.hpp` SHALL use WebCPP.Hash and propagate failures from initialization, each field update and finalization. It MUST submit one update per field even when a field is empty, using a valid address.

#### Scenario: Empty field and empty sequence

- **GIVEN** an observing digest provider
- **WHEN** the client feeds two fields with an empty field between them and then a list with no fields
- **THEN** the first call produces three ordered updates and the second produces none

### Requirement: ALG Independent free algorithms

Public container-independent operations SHALL reside under webcpp/intrusive/algorithm with a family header or a single algorithm per header. The algorithm.hpp umbrella SHALL expose those operations without including a concrete container. Constrain each operation by the smallest semantic contract it consumes. Representation-specific linking, lifetime, indexing, binding and publication MUST stay with storage. Use public Boost algorithms and ADL where their contracts already apply.

#### Scenario: Client selects a single algorithm

- **GIVEN** a source file including only algorithm/compute_root.hpp and a client-defined table
- **WHEN** it computes an ordered commitment from projected input
- **THEN** it does not require any Intrusive container, Hash provider, ownership library or additional allocation

#### Scenario: Different layouts share the same reduction

- **GIVEN** borrowed optional slots, an external level table and a read-only view
- **WHEN** clients supply the same callbacks and the same completed subtrees
- **THEN** the roots and callback order agree and the read-only view excludes append by constraint

### Requirement: PUB Transactional carry

A single append SHALL read every needed child and check every parent result before publishing one completed peak. A failure MUST preserve the previous accepted prefix. A query MUST NOT require mutation. An ordered range SHALL support a heterogeneous sentinel, single-pass input and projection without pre-scanning.

#### Scenario: Parent failure on the final carry

- **GIVEN** three accepted leaves and a callback that fails on the second carry
- **WHEN** a fourth leaf is offered
- **THEN** no write occurs, the original error survives and a retry can complete the carry

#### Scenario: Minimal state operations

- **GIVEN** a state that supports appending but has no bulk reset
- **WHEN** an input range is appended and a root requested
- **THEN** both operations are available and the resetting compute_root overload is excluded

### Requirement: FRC Canonical configuration

The frontier SHALL resolve independent options in any order with the last
of each kind winning. A bound construction MUST match the value type and
MUST exclude replacement callbacks. Digest type alone SHALL select no hash.

#### Scenario: FRC-001 Resolve named options

- **GIVEN** two option permutations, repeated counts and explicit defaults
- **WHEN** the client compares their resolved types
- **THEN** equal settings name the same basic_frontier and a mismatched commitment is rejected

#### Scenario: FRC-002 Keep the rules stable

- **GIVEN** a statically configured or stateful model
- **WHEN** the client attempts to override its reduction
- **THEN** only the configured operations participate and unbound tables still accept explicit callbacks

### Requirement: FRC Storage and iteration

A binding SHALL exclusively borrow the representable prefix of optional
slots. It MUST support non-default values and use no internal allocation.
It SHALL provide a common sized bidirectional range of immutable references.

#### Scenario: FRC-003 End lifetimes once

- **GIVEN** preoccupied slots and a non-default commitment
- **WHEN** the client binds, carries, clears and releases the binding
- **THEN** reset retires each affected value once and remaining lifetimes belong to the caller

#### Scenario: FRC-004 Honor logical width

- **GIVEN** zero slots or a 16, 32 or 64 bit counter
- **WHEN** a client requests limits and appends at capacity
- **THEN** the supported count fits without narrowing or full-width shifts and excess input fails

#### Scenario: FRC-005 Inspect thirteen leaves

- **GIVEN** thirteen leaves in eight levels
- **WHEN** a client observes size, capacity, count, limit and distance
- **THEN** the results are 3, 8, 13, 255 and 3 respectively

#### Scenario: FRC-006 Iterate the boundary

- **GIVEN** empty and nonempty prefixes with holes in the slot table
- **WHEN** independent iterators traverse in each direction
- **THEN** they visit only the occupied roots in subtree order or its reverse

#### Scenario: FRC-007 Borrow roots

- **GIVEN** an lvalue and a temporary binding expression
- **WHEN** a caller requests roots
- **THEN** only the lvalue yields a constant-time view sharing the read-only iterators

#### Scenario: FRC-008 Compose projections

- **GIVEN** records with commitment fields and a single-pass input
- **WHEN** a caller projects leaves and transforms the result range
- **THEN** the projection runs once per input and the stored order is preserved

### Requirement: FRC Shared computation

Members and free algorithms SHALL use one carry and finalization path.
Assignment MUST clear before consuming leaves and MUST skip finalization.
Implementation SHALL preserve original error identities.

#### Scenario: FRC-009 Assign five leaves

- **GIVEN** five unique ordered leaves
- **WHEN** the client assigns and then asks for a Bitcoin-style root
- **THEN** three carries precede three finalization combinations and the two stored roots survive

#### Scenario: FRC-010 Publish after success

- **GIVEN** an existing prefix and failure on the second carry
- **WHEN** a client appends, inspects and retries
- **THEN** the prefix and live iterators survive failure and retry succeeds

#### Scenario: FRC-011 Retain the accepted prefix

- **GIVEN** an existing prefix and a failing input
- **WHEN** the client compares append_range and assign_range
- **THEN** assignment discards the previous prefix and each operation retains exactly its successful work

#### Scenario: FRC-012 Reuse across layouts

- **GIVEN** an independent external table and an optional-slot container
- **WHEN** clients use iterator and range forms of assignment and computation
- **THEN** both observe the same ordered roots and failure behavior

#### Scenario: FRC-013 Check resources

- **GIVEN** bounded external storage
- **WHEN** construction, inspection, failure and retry run under allocation instrumentation
- **THEN** the structural implementation makes no heap requests

### Requirement: MRK Structural Merkle names and example adapters

An installed alias SHALL select a canonical structural type from caller
arguments. Every public header MUST compile with the standard library,
Boost and WebCPP.Config alone. Protocol identifiers, concrete digest
providers and wire formats MUST remain outside the public API. The reference
examples SHALL compose the structure with public digest functions and
propagate provider errors. The following protocol scenarios test those
consumers.

#### Scenario: MRK-001 Bitcoin transactions

- **GIVEN** projected precomputed transaction IDs
- **WHEN** real pairs are combined and a lone right child duplicated
- **THEN** two full SHA-256 rounds preserve order and only real equal siblings add a mutation

#### Scenario: MRK-002 BitTorrent blocks

- **GIVEN** real blocks including a short final block
- **WHEN** an incomplete level is finalized
- **THEN** padding starts at a zero digest and uses the corresponding height, with no root for an empty file

#### Scenario: MRK-003 Forest state

- **GIVEN** Utreexo leaf digests
- **WHEN** the client iterates the insertion state
- **THEN** ordered SHA-512/256 peaks remain separate and single-root finalization is unavailable

#### Scenario: MRK-004 Log prefixes

- **GIVEN** RFC 9162 records
- **WHEN** a client selects empty, complete and incomplete prefixes
- **THEN** domain separation and promotion yield the reference roots

#### Scenario: MRK-005 Provider identity

- **GIVEN** a selected failing provider
- **WHEN** an operation returns its error
- **THEN** no substitute root or partially carried peak is published

#### Scenario: MRK-006 Separate representations

- **GIVEN** distinct materialized, sparse, forest and witness contracts
- **WHEN** the client selects a Merkle name
- **THEN** the alias preserves exactly the represented capability and storage lifetime

#### Scenario: MRK-007 Independent compilation

- **GIVEN** only public Boost and Config headers
- **WHEN** the client builds the structural umbrella and a frontier
- **THEN** it needs no cryptographic provider

### Requirement: COST Reproducible comparisons

The reference SHALL separate measurement from inference for native generated
code and throughput. It MUST preserve earlier measurements.

#### Scenario: COST-001 Review code generation

- **GIVEN** identical configured types and corresponding direct and adapted paths
- **WHEN** GCC and Clang build equivalent consumers
- **THEN** the comparison records observed costs, differences and measurement conditions

### Requirement: ACC Independent acceptance of caller storage

The primary verdict for this proposal SHALL cover the operations of Intrusive and its consumers. The reference MUST preserve the combined requirements separately. A test using another caller buffer MUST NOT count as execution of a future owning library. Historical results MUST NOT supply current verdicts.

#### Scenario: Reconcile the inherited requirements

- **GIVEN** 150 original tree cases and 120 topology and integration cases
- **WHEN** the reference reconciles the current clients with those 270 identities for CUT-009
- **THEN** each identity occurs once with its source criterion, current assertion, delta and evidence or remaining obligation, including the five cases with outstanding joint checks

#### Scenario: Replay the protocol examples

- **GIVEN** the selected Bitcoin, BEP 52, MLS, Utreexo and MS-SMT records and independent expected results
- **WHEN** the native clients run with and without exceptions for CUT-008
- **THEN** the report accounts for every selected input, including expected errors, incomplete metadata, overlaps and documented exclusions

#### Scenario: Build the installed consumers

- **GIVEN** a fresh include prefix and copies of all registered examples outside the source tree
- **WHEN** the clients build and run for CUT-010
- **THEN** the dependency paths resolve to the staged public installation and every output matches its golden file using only the structural API, example adapters and public digest operations

#### Scenario: Share a semantic test

- **GIVEN** two independent layouts of caller-managed records
- **WHEN** clients apply the same ordered operations through test adapters
- **THEN** shared assertions check results, calls, lifetime and failure behavior without counting either layout as a library-owned object

### Requirement: EXM Keep application helpers outside the public API

The sole library target SHALL expose only structural headers. Bitcoin,
BitTorrent, MLS, Utreexo, MS-SMT and transparency log helpers MUST live
beside their example programs under `example/intrusive/examples/`.
Application names SHALL be scoped under `webcpp::intrusive::examples`.
A program MAY reuse multiple examples. Headers containing fixture data
MUST remain separate from the reusable helpers. Neither an example build
target nor a header SHALL constitute a supported protocol API.

#### Scenario: EXM-001 Keep examples out of an installation

- **GIVEN** the generic headers and their dependencies, with or without WebCPP.Hash
- **WHEN** a client uses only those public include directories
- **THEN** the structural API is usable and a lookup for an example header fails

#### Scenario: EXM-002 Reuse an example explicitly

- **GIVEN** a client with its selected example files and their dependencies
- **WHEN** it adds the example root and includes `<intrusive/examples/bitcoin/merkle.hpp>` or another selected helper
- **THEN** each helper compiles alone and each program produces its expected output without the rest of the source tree

### Requirement: TRE Compile-time selection of tree operations

The library SHALL expose `basic_tree<T, Options...>` as the canonical type
selected by `make_tree`. Independent options MUST commute. A repeated option
SHALL use the final choice. Unsupported combinations SHALL be excluded in
dependent requirements. The selector MUST NOT allocate, add a dispatch table,
or require a common base of externally supplied structures. Tree concepts
SHALL reside in `webcpp::intrusive::trees`. A public alias MUST select the
same implementation as its fully specified configuration.

#### Scenario: TRE-001 Resolve the default and explicit options
- **GIVEN** a binary sequence reduced to one root per occupied level
- **WHEN** the caller names the alias, reorders independent options or overrides a counter
- **THEN** equivalent choices have identical implementation and trait types and the final counter wins

#### Scenario: TRE-002 Reject inconsistent settings
- **GIVEN** a fixed extent and storage that can retain only peaks, an invalid count or an incomplete keyed configuration
- **WHEN** a generic client checks for a nested type
- **THEN** the incompatible request is excluded without making unrelated client code ill-formed

#### Scenario: TRE-003 Check the capability matrix
- **GIVEN** the four representations and a caller model
- **WHEN** a constrained client requests traversal, access, extension, replacement or keyed editing
- **THEN** each published capability agrees with compilable operations, including read-only restrictions

### Requirement: TRE Storage and traversal

Each primary range SHALL count the elements actually visited by its iterators.
The tree MUST retain exactly the records selected by the materialization.
It SHALL preserve caller lifetimes, publication rules, bounds and protective
checks. Complete peaks SHALL remain available after non-destructive queries.

#### Scenario: TRE-004 Keep only completed roots
- **GIVEN** a bounded stream, configured rules and a projected input
- **WHEN** the prefix grows from seven leaves to eight and later reaches thirteen
- **THEN** the occupied counts are three, one and three and a failure leaves the accepted prefix readable

#### Scenario: TRE-005 Materialize a fixed extent
- **GIVEN** thirteen inputs in both in-order and heap records
- **WHEN** a caller traverses and edits real positions
- **THEN** both sequences have 27 positions, exclude padding-only nodes, and agree after selective recomputation

#### Scenario: TRE-006 Materialize append history
- **GIVEN** a postorder table and a projection
- **WHEN** thirteen leaves arrive and a further carry fails
- **THEN** the original 23 nodes and three independent roots remain available and the leaves retain their input order

#### Scenario: TRE-007 Retain paths to occupied keys
- **GIVEN** equivalent interleaved and split-column arenas
- **WHEN** a client inserts, erases and reuses paths
- **THEN** iteration skips holes, returns references to live commitments and agrees with the occupied count

#### Scenario: TRE-008 Reuse external operations
- **GIVEN** an independent model with a different layout
- **WHEN** a constrained client consumes a range through shared operations
- **THEN** no library container base, copied table or runtime selection is needed

### Requirement: TRE Observable configuration costs

The reference SHALL exercise the public aliases in a compiled example and
compare a protected C application with the equivalent C++ consumer. It
MUST distinguish equality of code bytes, executed calls, and performance.

#### Scenario: TRE-009 Compile the guide
- **GIVEN** a source-only client without a digest backend
- **WHEN** the caller follows the configuration chapter
- **THEN** the example builds, runs and produces the documented output

#### Scenario: TRE-010 Compare C17 and C++23
- **GIVEN** the same precomputed identifiers, BearSSL archive and context cleanup contract
- **WHEN** a C implementation and the C++ example append and query each prefix
- **THEN** their roots, mutation flags, provider calls and verified wipes agree with independent controls and differences in generated code are reported

### Requirement: TRE Independent layout and storage

The selector SHALL resolve node numbering and backing storage independently.
Each tree MUST select operational traits statically and retain its existing
lifetime, transaction, error and complexity contracts. A layout SHALL specify
where a logical node goes. A store SHALL specify how its fields are held.
Neither choice may introduce a runtime selector or hidden allocation.

#### Scenario: TRE-011 Resolve two dimensions
- **GIVEN** the same configuration written with independent options in either order
- **WHEN** a client inspects the resolved tree and its traits
- **THEN** it sees one type, the last choice in each dimension, compatible legacy spellings and no type for unsupported pairings

#### Scenario: TRE-012 Cross dense layouts and stores
- **GIVEN** in-order and heap numbering with either records or separate columns
- **WHEN** a client binds, edits and refreshes the same leaves
- **THEN** logical traversal, roots, dirty paths, capacity checks and failures agree across all four configurations

#### Scenario: TRE-013 Share optional slots across two retention rules
- **GIVEN** borrowed optional spans and consecutive ordered inputs
- **WHEN** a reduced tree and a postorder forest complete the same carries
- **THEN** their peaks agree while only the history retains earlier nodes and a failed carry cannot publish a partial prefix

#### Scenario: TRE-014 Use the same key decisions across arenas
- **GIVEN** interleaved, split and caller-defined stores with indexed links
- **WHEN** a keyed edit fails and is retried and a path is erased
- **THEN** the last successful root and traversal survive the failure and reuse preserves lookup, sibling order and free slots

#### Scenario: TRE-015 Check the generated code
- **GIVEN** probes that take runtime inputs with statically resolved tree types
- **WHEN** the reference builds, disassembles and compares them on GCC and Clang
- **THEN** it records the compiler, flags, retained instructions and calls, checks results and distinguishes equivalent behavior from byte identity

### Requirement: Independent prefix capabilities and binary indexes

Trees SHALL expose observation independently of mutation. Binary record indexes
SHALL preserve borrowed record identity, checked capacities and significant-bit
comparison. All new bindings SHALL be experimental and remain free of protocol
dependencies and implicit allocation.

#### Scenario: PFX-001 Select only supported operations
- **GIVEN** mutable, immutable and external bindings
- **WHEN** key capabilities are checked
- **THEN** each query stands alone and the existing checked erase contract still requires its workspace

#### Scenario: PFX-002 Compare significant prefixes
- **GIVEN** byte ranges, partial labels, empty and invalid lengths
- **WHEN** bits are compared in either orientation
- **THEN** unused bits do not affect the result and an invalid extent reports an error

#### Scenario: PFX-003 Resolve a compressed index
- **GIVEN** independent options and the original class
- **WHEN** equivalent options are reordered or an incompatible option supplied
- **THEN** valid choices share an implementation and incompatible choices fail substitution

#### Scenario: PFX-004 Preflight a split
- **GIVEN** bounded external records or columns and narrow indices
- **WHEN** an insertion needs two slots or a column has an invalid extent
- **THEN** the capacity is checked before any write and absence never names a slot

#### Scenario: PFX-005 Traverse prefix records
- **GIVEN** terminals with descendants and a query ending inside an edge
- **WHEN** exact, longest, common or descendant matches are requested
- **THEN** all matching records occur in bitwise order and independent iterators agree with the counts

#### Scenario: PFX-006 Recycle slots
- **GIVEN** deterministic edits with variable lengths, empty keys and repeated collapse
- **WHEN** a reference map and both physical representations receive the same edits
- **THEN** all live borrowed addresses and logical matches agree

#### Scenario: PFX-007 Compare generated code
- **GIVEN** the same record, lookup and bit comparison in direct and configured consumers
- **WHEN** GCC and Clang optimize both
- **THEN** the report identifies static calls and remaining work separately

#### Scenario: PFX-008 Validate consumers
- **GIVEN** checked standalone examples and two exception modes
- **WHEN** a supported lane is reported
- **THEN** executable tests must have run and their results and limitations must be recorded

### Requirement: Compressed authenticated paths
An experimental compressed sparse binding SHALL implement the existing D-step binary commitment contract regardless of physical retention. Failure SHALL preserve previously published tree and checkpoint state.

#### Scenario: CMP-001 Resolve an authenticated trie
- **GIVEN** a binary trie with compressed commitment materialization, keyed growth, a lifted layout and compatible empty and parent functions
- **WHEN** options are supplied in any independent order
- **THEN** the compressed alias and generic tree resolve to one type and an incomplete or incompatible configuration fails substitution

#### Scenario: CMP-002 Size caller arenas
- **GIVEN** depth and index widths chosen independently
- **WHEN** calculating capacities or binding separate columns
- **THEN** sizing checks overflow, reserves the maximum link for absence, rejects inconsistent columns and permits non-default-constructible commitments

#### Scenario: CMP-003 Retain terminal paths
- **GIVEN** keys differing only near their ends
- **WHEN** one key becomes two and then one again
- **THEN** every prefix containing multiple leaves remains materialized and a singleton suffix collapses to one edge

#### Scenario: CMP-004 Lift an edge
- **GIVEN** an endpoint at depth d in a tree of depth D
- **WHEN** reconstructing toward an ancestor
- **THEN** the operation uses sibling height D-d, parent height D-d+1 and bit d-1, rejects invalid depth bounds and propagates callback errors unchanged

#### Scenario: CMP-005 Compare logical proofs
- **GIVEN** complete and compressed paths for the same key set
- **WHEN** proving inclusion, absence or replacement
- **THEN** all D siblings match in leaf-first order and existing sparse verifiers, compression and expansion remain applicable

#### Scenario: CMP-006 Bound reconstruction
- **GIVEN** checkpoints at positive heights divisible by K inside each edge
- **WHEN** a key diverges at any of 256 decisions after a split, replacement, merge or removal
- **THEN** lifting the occupied sibling needs at most K-1 parent operations from a current checkpoint or endpoint

#### Scenario: CMP-007 Compress all unary paths
- **GIVEN** a Patricia retention policy over either row or column storage
- **WHEN** N distinct keys are present
- **THEN** there are exactly N leaves and N-1 forks for N positive and no records otherwise, and primary iteration visits exactly these records

#### Scenario: CMP-008 Publish atomically
- **GIVEN** an edit or an ordered batch using a disjoint shadow arena
- **WHEN** a callback, capacity check or sum fails
- **THEN** no partial root or edited checkpoint becomes visible and a retry can succeed

#### Scenario: CMP-009 Preserve independent sum commitments
- **GIVEN** MS-SMT V0 and V1 rules using caller-provided empty tables
- **WHEN** inserting, replacing, deleting and reading proofs
- **THEN** both hash and sum match the appropriate reference and overflow and foreign proofs cannot be accepted

#### Scenario: CMP-010 Compare physical costs
- **GIVEN** the pinned 10,000-key MS-SMT V0 corpus
- **WHEN** measuring lookup, proof construction and edits
- **THEN** the control checks the trusted root and sum, compares all applicable proof packets and reports measured timings and memory separately from the historical frozen study


### Requirement: Bounded byte dictionaries
The library SHALL support allocation-free experimental byte tries borrowing keys and records.
It SHALL resolve growth, layout and storage at compile time and report capacity failures before
publication. No burst threshold SHALL be implicit.

#### Scenario: BKT-001 Contiguous and ordered suffix buckets
- **GIVEN** a linear or ordered arena and an explicit positive limit
- **WHEN** the caller inserts distinct byte keys, including an empty key
- **THEN** records keep their addresses, iteration covers exactly size() entries and an internal terminal remains searchable

#### Scenario: BKT-002 Reserve before splitting
- **GIVEN** a saturated bucket and keys with a long shared path
- **WHEN** one insertion needs repeated bursts and a missing buffer prevents publication
- **THEN** the old mappings and counts remain observable, and successful erasure frees capacity for reuse

#### Scenario: BKT-003 Byte order and prefixes
- **GIVEN** a packed child bitmap or a direct child table, byte zero and byte 255
- **WHEN** the caller requests exact, longest, common or predictive matches
- **THEN** the same records as a linear oracle are returned, independently of bucket iteration order

#### Scenario: BKT-004 Hash bucket collision resolution
- **GIVEN** distinct suffixes mapping to the final bucket slot after the suffix hash is reduced modulo the slot count
- **WHEN** probes wrap around and insertion, deletion, lookup and redistribution interleave
- **THEN** survivors remain reachable with the original borrowed references

#### Scenario: BKT-005 Differential and lifetime checks
- **GIVEN** a deterministic sequence of operations on records without default constructors
- **WHEN** all bucket strategies perform those operations on caller-owned storage
- **THEN** membership agrees with an independent model and no internal allocation occurs

### Requirement: Comparable dictionary measurements
The reference SHALL verify observations against independent expected answers before measuring.
It SHALL separate owning and borrowed data, report explicit capacity and avoid inferring defaults from external documentation alone.

#### Scenario: DIC-001 Validated lookup controls
- **GIVEN** distinct keys and disjoint negative queries
- **WHEN** the same operations run on available controls and radix representations
- **THEN** lookup returns the original identifiers and misses return no match before timing

#### Scenario: DIC-002 Reproducible experiments
- **GIVEN** fixed seeds, corpus manifests and explicit burst limits
- **WHEN** repeated release builds compare available dictionary layouts
- **THEN** evidence identifies compiler, observations, operation counts, elapsed time, memory accounting and exclusions

### Requirement: BIT External bit vectors and navigation

For an array of unsigned 64-bit words, bit zero SHALL be the least
significant bit of the first word. Rank SHALL count the half-open
prefix and select SHALL use zero-based ordinals. Length SHALL mask
unused high bits. Directory construction MUST use disjoint caller
arrays. Inspection and unindexed queries SHALL permit constant evaluation.

#### Scenario: BIT-001 Logical extent
- **GIVEN** zero bits or an incomplete last word
- **WHEN** a client tests membership and the first and next set positions
- **THEN** padding is invisible and exhausted searches return the sentinel

#### Scenario: BIT-002 Rank and select
- **GIVEN** all zeros, all ones or mixed words
- **WHEN** a client counts the first k bits and locates the i-th occurrence of either value
- **THEN** results match an independent loop and invalid positions return the sentinel

#### Scenario: BIT-003 Caller directories
- **GIVEN** word-prefix totals and optional occurrence samples
- **WHEN** a client builds indexes over a valid span
- **THEN** indexed answers equal unindexed answers and short output leaves all arrays untouched

#### Scenario: BIT-004 Invalid storage
- **GIVEN** a length exceeding the borrowed word count or a sentinel length
- **WHEN** a client validates, counts, selects or builds indexes
- **THEN** it obtains a failure without reading unavailable words

### Requirement: SUC Static and borrowed succinct dictionaries

An immutable trie SHALL describe an ordered byte tree in breadth-first
order, each node contributing one bit per child followed by a zero.
There is no super-root. One label per edge, one terminal flag per node
and one original record ordinal per terminal SHALL suffice to recover
the dictionary. An optional tail SHALL retain a leaf's remaining bytes
exactly. Roots may be terminal. The binding MUST neither allocate nor
depend on a protocol. Stable borrowed records and tables SHALL outlive
all views and iterators into them.

#### Scenario: SUC-001 Build the same dictionary
- **GIVEN** distinct sorted and permuted keys including the empty key
- **WHEN** a caller sizes and builds both into independent tables
- **THEN** the same tree and terminals identify the corresponding input records

#### Scenario: SUC-002 Exact and inverse lookup
- **GIVEN** keys with embedded zero and high bytes
- **WHEN** the caller searches by key and reconstructs by original ordinal
- **THEN** both directions agree including output limits and missing queries

#### Scenario: SUC-003 Two prefix searches
- **GIVEN** terminals at multiple depths
- **WHEN** a client asks which terminals prefix a query or which keys extend it
- **THEN** it sees shortest first or unsigned-byte lexical order respectively and can copy iterators independently

#### Scenario: SUC-004 Validate external tables
- **GIVEN** invalid degrees, ordering, bits, record identifiers or directories
- **WHEN** a client binds the tables as read-only spans
- **THEN** malformed data fails before the view becomes available

#### Scenario: SUC-005 Protect output capacity
- **GIVEN** a duplicate key or a short workspace or output column
- **WHEN** the client attempts construction
- **THEN** no destination column is modified and no record is moved

#### Scenario: SUC-006 Compile a dictionary
- **GIVEN** a compile-time array of unique byte strings
- **WHEN** a client builds and copies an exact static image and queries it in a constant expression
- **THEN** its offsets remain local to the copy and lookups preserve the original ordinals

#### Scenario: SUC-007 Optional terminal tails
- **GIVEN** a unique suffix and a prefix ending inside it
- **WHEN** a client uses a tail table or one node per byte
- **THEN** it obtains equivalent answers and can measure the distinct label, bit and tail storage costs

#### Scenario: SUC-008 Independent dictionary comparison
- **GIVEN** deterministic dictionaries in external buffers
- **WHEN** the caller cross-checks exact, longest, common and predictive queries and terminal iteration
- **THEN** a sorted reference agrees and the primary distance equals the terminal count

### Requirement: COV Commitment and record identity

A supplied commitment MUST occupy its destination even when the value type defines a conversion
to an empty optional. Algorithms SHALL use actual object addresses for self-assignment checks
and record lookup. A dense reader MAY outlive the writer while the caller keeps its storage live.

#### Scenario: COV-001 Replaying an occupied zero

- **GIVEN** a valid zero commitment convertible to an empty optional
- **WHEN** the caller authenticates a proof or adds that commitment to an empty or nonempty stump
- **THEN** authentication succeeds and each batch preserves the occupied peak of individual append

#### Scenario: COV-002 External address operators

- **GIVEN** a value type whose associated namespace overloads address-of for records
- **WHEN** the client verifies a singleton multiproof or merges deletion and retention witnesses
- **THEN** the result agrees with the same records under built-in addressing

#### Scenario: COV-003 Incomplete external columns

- **GIVEN** a complete dense view whose writer has ended and whose columns remain live
- **WHEN** the caller removes the right commitment between synchronized validation calls
- **THEN** the first check succeeds and the next reports a missing child

### Requirement: COV Bounded calculations and evidence

The implementation SHALL check size, ordinal and generation arithmetic before publication.
It MUST preserve failure cleanup and the documented domain of each iterator.
Reviews SHALL retain missing lines and source outcomes, identifying the build and target for
each observation. Checks of static selections MUST distinguish instantiation from execution.

#### Scenario: COV-004 Aggregate lengths in a native dictionary

- **GIVEN** ordered overlapping keys whose total length is one more than the largest size
- **WHEN** the caller requests the compact plan and then shortens the last key by one byte
- **THEN** the first call reports overflow, the second sizes all labels and suffixes exactly,
  and neither modifies the guards around scratch storage

#### Scenario: COV-005 Preflight and traversal

- **GIVEN** valid traversal inputs, a finite visit budget and bounded caller storage
- **WHEN** an arithmetic limit, occupied frame or failing callback prevents progress
- **THEN** the operation preserves the error and releases only frames acquired by this call

#### Scenario: COV-006 Compare source decisions and generated code

- **GIVEN** a frozen include tree and a candidate with identical public calls
- **WHEN** a reviewer builds the consumers with the same release flags on each compiler
- **THEN** the comparison includes called code and residual differences, and the separate
  instrumented run reports actual tests, missing lines and both directions of source decisions

### Requirement: REV Structural state independent of payload operations

The library SHALL inspect slot engagement independently of the stored type's conversions and
operators. It MUST compare engagement before comparing present values. Ordered updates SHALL
publish only on success. The public API MUST preserve caller-defined payload equality.

#### Scenario: REV-001 Occupied zero

- **GIVEN** a regular payload whose namespace overloads logical negation of an optional
- **WHEN** an occupied zero is read, verified, promoted, combined or compared
- **THEN** its slot stays present and no such overload decides occupancy

#### Scenario: REV-002 Eight independent regressions

- **GIVEN** two witness orientations, two carry directions, a contraction, distinct roots and two dense views
- **WHEN** each operation processes zero as a real value
- **THEN** its result and ordered combinations agree with the independent expectations

#### Scenario: REV-003 Dependent operators

- **GIVEN** a client supplying unrelated operators for a wrapper around its type
- **WHEN** a generic operation checks a result, slot, address or coordinate
- **THEN** the operation uses structural observers and propagates failures independently of the overload

### Requirement: REV Geometry, proofs and sizing

A perfect geometry SHALL resolve both child indices together. Joining proofs MUST preserve
the distinction between missing, matching and contradictory records. Sizing SHALL reject
unrepresentable dimensions before publication and MUST preserve every emitted symbol.

#### Scenario: REV-004 Paired navigation

- **GIVEN** an in-order position in or outside a perfect tree
- **WHEN** both children are requested
- **THEN** one check yields both ordered children or no pair, consistently with individual navigation

#### Scenario: REV-005 Read a union boundary

- **GIVEN** two ordered sets of proof records
- **WHEN** the boundary is present in neither, one or both
- **THEN** lookup distinguishes absence, successful agreement and conflict

#### Scenario: REV-006 Count unique suffixes

- **GIVEN** a plain LOUDS plan with one remaining nonterminal key in a prefix group
- **WHEN** sizing the suffix
- **THEN** count its edges in one checked step, one terminal and one leaf without changing emission order

#### Scenario: REV-007 Numeric boundaries

- **GIVEN** a scalar label count, key count and workspace extent
- **WHEN** planning or binding an image at and immediately beyond each limit
- **THEN** the shared operations preserve error precedence without requiring fictitious spans

### Requirement: REV Reproducible verification of the candidate

The candidate SHALL distinguish functional tests, compile-time properties, diagnostics and
measured code generation. It MUST inventory each public trait and algorithm and retain all
unobserved counters. It MUST NOT count an assertion termination as a successful functional call.

#### Scenario: REV-008 Assertion diagnostics

- **GIVEN** an internal observer with a documented engagement assertion
- **WHEN** a separate diagnostic process encounters an empty optional
- **THEN** the harness verifies the exact assertion before dereference and rejects normal return

#### Scenario: REV-009 Compile-time contracts and unit tests

- **GIVEN** the supported geometries, trait specializations and algorithm overloads
- **WHEN** compiling the property checks and running individual tests
- **THEN** each public operation has an identified test and unsupported combinations remain excluded

#### Scenario: REV-010 Generated code

- **GIVEN** the same release clients on frozen and current headers
- **WHEN** GCC and Clang compile each operation
- **THEN** retain both disassemblies and account for helper code and differences

#### Scenario: REV-011 Instrumented execution

- **GIVEN** a fresh directory for each compiler
- **WHEN** measuring successful clients and examples
- **THEN** report lines, functions, arcs and source outcomes with denominators and named populations

#### Scenario: REV-012 Residual audit

- **GIVEN** the recorded and current counter sets
- **WHEN** checking the evidence against source coordinates
- **THEN** every remaining gap has a rationale and next check without silently dropping any counter

### Requirement: ELM Primary sequence and stored values

A binding that advertises a primary sequence SHALL name its iterated value with
`value_type`. The mutable and const reference types MUST match dereference,
including values returned by copy. Its size SHALL equal the number of increments
to reach the end. A different stored type MUST have a separate name. Views
MAY expose different elements when they select a different sequence.

#### Scenario: ELM-001 Check each representation

- **GIVEN** a tree with mutable and const iteration, including a record distinct from a position
- **WHEN** a generic client inspects types and walks the primary sequence
- **THEN** the container, iterator, range and tree descriptor agree on the element and its count

#### Scenario: ELM-002 Edit a position without changing the sequence

- **GIVEN** a padded dense table in either order with records or columns
- **WHEN** a client binds it, replaces leaves, refreshes, compares, invalidates and clears it
- **THEN** only logical positions appear in the sequence and lookup still returns stored commitments

#### Scenario: ELM-003 Iterate borrowed records and descriptors

- **GIVEN** a linked sequence and an incidence range projected from it
- **WHEN** a client converts a mutable cursor to a const cursor and copies an incidence iterator
- **THEN** the cursors agree on position, const access preserves qualifications and a projected value advertises its actual iterator category

#### Scenario: ELM-005 Project graph descriptors by value

- **GIVEN** a bound graph with isolated vertices, parallel edges and a loop
- **WHEN** an algorithm saves a descriptor, advances the iterator and scans the sequence in reverse
- **THEN** the saved descriptor stays valid, the reverse order is correct and Boost.Graph and standard iterator checks both hold

### Requirement: ELM Atomic ordered growth

Each append-only layout SHALL supply a complete single insertion through its
growth trait. The free algorithms MUST share input traversal and preserve the
successful prefix on failure. They MUST NOT require a concrete container.

#### Scenario: ELM-004 Fail and retry a carry

- **GIVEN** a level table and a postorder history with several occupied peaks
- **WHEN** a parent callback rejects a carry and the client retries
- **THEN** the old prefix survives the failure and the retry publishes exactly one leaf with the coordinates required by that layout

### Requirement: ELM Member and iterator checks

The test inventory SHALL distinguish overloads and identify the applicable
constructions. A primary iterator MUST keep the promised relationship between
its dereference type, element lifetime, position and traversal capabilities.
A member lacking executable evidence MUST remain visible in the inventory.

#### Scenario: ELM-006 Keep a dereference through advancement

- **GIVEN** a populated forward sequence and two equal independent cursors
- **WHEN** one cursor advances and the prior result is still in scope
- **THEN** a borrowed record still identifies the prior record and a saved descriptor retains its prior value

#### Scenario: ELM-007 Exercise the advertised traversal

- **GIVEN** empty, singleton and populated sequences
- **WHEN** the client tests prefix and postfix movement, end comparisons, and reversal where supported
- **THEN** the traversal agrees with independent counts and every supported backward step undoes a forward step

#### Scenario: ELM-008 Detect a missing member case

- **GIVEN** a public overload inventory and its test evidence
- **WHEN** a member is added or a test for a distinct overload disappears
- **THEN** a reviewer can identify the affected member and the evidence that is missing

### Requirement: QLT Observable iterator contracts and unsuppressed diagnostics

The candidate SHALL verify the iterator interface used by consumers, including
the dereference type, public exception specifications and traversal semantics.
Diagnostics MUST be resolved at their source. A weaker check configuration,
a skipped target or a warning exemption SHALL NOT count as a fix.

#### Scenario: QLT-001 Preserve test observations

- **GIVEN** the 47 reported diagnostics in the element tests
- **WHEN** the tests run after separating movement from observations and checking optional values
- **THEN** prior values, identity and failure behavior are still checked and no new diagnostic replaces the old ones

#### Scenario: QLT-002 Project a vertex without shadowing

- **GIVEN** projected vertices of a linked graph
- **WHEN** a client uses indexing, dereferencing, iterator differences and a reverse view
- **THEN** each descriptor remains a value, the iterator models random access and no inherited overload is hidden

#### Scenario: QLT-003 Audit the existing population

- **GIVEN** the 348 earlier diagnostics in the same twenty translation units
- **WHEN** the unchanged analyzer settings are applied
- **THEN** each prior finding has a disposition and any remaining finding stays visible

#### Scenario: QLT-004 Preserve guards

- **GIVEN** the two unexecuted statements and 23 source outcomes from the previous review
- **WHEN** the compiler profiles are updated
- **THEN** the report accounts for every residual outcome and retains required checks

#### Scenario: QLT-005 Measure a quiet replay

- **GIVEN** equivalent protected C and C++ clients, and dense cursor alternatives
- **WHEN** the timing driver runs without competing builds and cursor code is inspected in both exception modes
- **THEN** call records, timing distributions, generated code and public exception specifications are reported separately

#### Scenario: QLT-006 Review current inputs

- **GIVEN** a revised candidate and the previous evidence
- **WHEN** the guide, acceptance checks and release inventory are reviewed
- **THEN** measured results refer to the current inputs and distinguish applicable tests from joint criteria

#### Scenario: QLT-007 Use a Boost iterator interface for every custom cursor

- **GIVEN** a cursor that needs a projection or custom traversal
- **WHEN** the implementation selects its iterator machinery
- **THEN** it MUST use Boost.Iterator or Boost.STLInterfaces even when a generated public operator loses `noexcept`
- **AND** tests SHALL check the public concept, category, lifetime, independent copies and supported movement, with separate evidence for exception specifications and generated code

### Requirement: ANA Static analysis and observable conversions

The candidate SHALL retain the deliberate implicit conversion of both commitment
value categories in the forest regression and the reference template parameter
in the static dictionary. It MUST preserve numeric error codes and the unsigned
width of postorder arithmetic. No diagnostic may be silenced to meet this requirement.

#### Scenario: ANA-001 Verify both conversion paths

- **GIVEN** the zero commitment as a const lvalue and a temporary
- **WHEN** each is copy-initialized into an optional during constant evaluation
- **THEN** both conversions SHALL produce absence while direct construction, assignment and in-place construction preserve an engaged zero
- **AND** nonzero conversions SHALL retain their payload

#### Scenario: ANA-002 Preserve enum meaning on narrow targets

- **GIVEN** the eleven error codes and both numbering conventions
- **WHEN** a client reads the underlying values and converts positions on native and WebAssembly targets
- **THEN** the error numbers SHALL remain unchanged and all supported postorder calculations SHALL retain 64-bit unsigned arithmetic

#### Scenario: ANA-003 Compare analyzers with unchanged severity

- **GIVEN** the recorded LLVM 23 reports and a project selection of clang-tidy from LLVM 24
- **WHEN** the two regression translation units are analyzed
- **THEN** the reports SHALL distinguish the historical failures on synthetic parentheses and intentional conversions from newly discovered diagnostics
- **AND** no new suppression or relaxed warning severity is permitted
- **AND** the focused and complete scans MUST identify the same LLVM 24 executable even when the caller supplies a local tool path

#### Scenario: ANA-004 Account for all candidate clients

- **GIVEN** every candidate C++ source and a generated aggregate with the project license notice and every public header included exactly once
- **WHEN** static analysis runs with exceptions enabled and disabled
- **THEN** the report MUST retain every command outcome and reject duplicate or missing cases, stale inputs and tool failures
- **AND** the candidate SHALL preserve the behavioral tests while fixing diagnostic causes
- **AND** the ring successor check MUST work with both raw and wrapped array iterators, including wraparound after the last peer

#### Scenario: ANA-005 Isolate reader coordinates

- **GIVEN** a level reader that accepts and modifies both coordinates by reference
- **WHEN** it constructs inclusion and range witnesses
- **THEN** the algorithms MUST pass private copies and retain control of their loop bounds and output positions
- **AND** verification SHALL diagnose an unexpectedly vacant reduction slot before accessing it

#### Scenario: ANA-006 Report unexpected client exceptions

- **GIVEN** a test, benchmark or example that calls operations which may throw
- **WHEN** an exception reaches the executable boundary
- **THEN** the executable SHALL report failure and return a nonzero status
- **AND** the same client SHALL run its checks in a build with exceptions disabled
