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
