## ADDED Requirements

### Requirement: Public facade organization

The library SHALL expose a header-only C++20 facade in `webcpp::bitcoin`, with the `primitives`, `consensus`, `chain` and `backends` responsibilities defined in `design.md`, snake_case identifiers, configuration through `<webcpp/config.hpp>`, and recoverable failures expressed through `boost::system::result<T>` and the `webcpp.bitcoin` error category.

#### Scenario: Independent value headers
- **WHEN** a program includes the identifier, amount, public-concept and capability headers without Bitcoin Core headers or archives
- **THEN** those headers compile independently and do not initialize the kernel

### Requirement: Nominal value categories

The library SHALL distinguish identifiers, amount categories, indices, heights, counts, times and units by nominal types without implicit cross-category or underlying-representation conversions. A coinbase null outpoint SHALL remain representable for inspection.

#### Scenario: Identifier and index confusion
- **WHEN** a transaction identifier is supplied to block lookup, or an output-selection index to an input-selection operation
- **THEN** the expression is rejected at compilation by the declared type contract

### Requirement: Raw amounts and checked money

Decoded amounts SHALL remain inspectable as `raw_satoshi_value`, including invalid signed values. `money` SHALL represent only 0 through 2100000000000000 satoshis, using compile-time checks for constant factories and fallible runtime factories and arithmetic for dynamic values.

#### Scenario: Negative decoded amount
- **WHEN** an imported transaction contains a negative output amount
- **THEN** raw inspection preserves that amount, refinement to `money` fails, and parsing alone produces no structural evidence

#### Scenario: Invalid constant
- **WHEN** a money constant is negative or exceeds the bound
- **THEN** compilation fails with the amount-range diagnostic

### Requirement: Header byte extent

The fixed wire-header type SHALL contain exactly 80 bytes. A known incorrect extent SHALL be rejected by a constraint, and a dynamic extent SHALL be checked before native access.

#### Scenario: Wrong header size
- **WHEN** a program supplies an array of 79 bytes, or a runtime span of 81 bytes
- **THEN** the fixed form does not compile and the dynamic form returns a size error

### Requirement: Explicit decoding policies

`parse` SHALL document the pinned adapter's import behavior without implying consensus validity. `parse_exact` SHALL succeed only when native serialization of the imported object matches the complete input, including length, and SHALL report an encoding mismatch without inventing its cause.

#### Scenario: Trailing or normalized input
- **WHEN** native import succeeds but native serialization differs from the original input
- **THEN** `parse_exact` rejects the input and ordinary `parse` makes no exact-encoding claim

### Requirement: Private immutable native ownership

Backend object wrappers SHALL own or retain their native objects, keep mutable native handles private and release each ownership claim correctly. Moves SHALL leave a defined empty state with documented operation behavior; public copying SHALL not promise native deep isolation.

#### Scenario: Released visible parent
- **WHEN** an owner is moved or released while an independently retained child remains
- **THEN** the child retains its required native storage and no native ownership claim is released twice

### Requirement: Views and memory-resource lifetime

Escaping safe child objects SHALL retain their required owners. Explicit borrowed spans, references and iterators SHALL state their lifetime limitations. A supplied memory resource SHALL outlive every control block, retained child, evidence object and queued event using it, unless an owning-resource facility actually retains its owner.

#### Scenario: Retention does not own a raw resource reference
- **WHEN** a caller creates retained children using a referenced memory resource
- **THEN** the documented lifetime includes that resource, rather than claiming native-owner retention also retains the resource

### Requirement: Full representation binding

Evidence and precomputation SHALL bind to the exact immutable transaction or block representation and validation configuration, not solely to txid or block hash. The adapter SHALL serialize access to shared validation caches and isolate parameter-dependent block checks where native copies share cached state.

#### Scenario: Equal identifier with different bytes
- **WHEN** two transactions share a txid but differ in witness, or two block payloads share a header hash
- **THEN** evidence for one representation cannot authorize verification or processing claims about the other

### Requirement: Nominal checked evidence

Checked types SHALL be issued only through library-controlled successful checks and SHALL name the precise property established. Public aggregates, boolean arguments and structurally similar user types SHALL not create evidence. The API SHALL not call parsed or stateless-checked objects `valid_block` or `valid_transaction`.

#### Scenario: Forged structural marker
- **WHEN** user code passes a class with an `is_valid()` method where structural evidence is required
- **THEN** the expression is rejected because that class is not the nominal evidence type

### Requirement: Operational errors and check verdicts

A completed validation check SHALL return either accepted evidence or validation rejection inside the documented outcome model. Operational failure SHALL use the outer result channel. Rejection details SHALL preserve available native enums and only explanations actually supplied by the backend.

#### Scenario: Successful operation with rejected data
- **WHEN** the backend completes a structural check and rejects duplicate transaction inputs
- **THEN** the outer successful result contains rejection and exposes no accepted evidence

### Requirement: Constraints preserve generic detection

Public composition constraints SHALL appear in declarations so unsupported calls are unavailable in `requires` expressions. An unconstrained fallback containing only a body-level failing assertion SHALL not make an unavailable operation appear callable. Named concepts and dedicated constant or integration diagnostics SHALL explain the relevant failure.

#### Scenario: Missing operation in generic code
- **WHEN** generic code probes script verification on a backend without that capability
- **THEN** the probe evaluates as unavailable without instantiating a false-positive callable fallback

### Requirement: Capability contracts and truthful support queries

Internal engine concepts SHALL be split by capability and named subrequirements. Public `supports_v<B, Capability>` queries SHALL work without backend headers and agree with the supported adapters' real engines. Missing native capabilities SHALL not be represented by successful stubs or silently reimplemented consensus.

#### Scenario: Optional newer native getters
- **WHEN** the v32.1 adapter is queried for a getter introduced after its pinned API
- **THEN** support is false unless an independently specified and tested facade projection supplies that capability

### Requirement: Script roles and profiles

The facade SHALL distinguish `script_pubkey`, `script_sig` and witness roles. Static profiles SHALL constrain supported flag combinations, and runtime profiles SHALL validate their bits and dependencies through fallible factories. Profiles SHALL describe requested checks without claiming historical activation or mempool policy.

#### Scenario: Incompatible runtime flags
- **WHEN** a runtime profile contains an unsupported bit or incompatible verification flags
- **THEN** construction fails before entering a native operation that requires valid flags

### Requirement: Aligned caller-supplied prevouts

Prevout preparation SHALL verify cardinality and outpoint alignment against the exact transaction and retain that association. The resulting type SHALL prove alignment and local validity only, without claiming authoritative UTXO availability. Taproot preparation SHALL require complete prevout information.

#### Scenario: Correct count with wrong association
- **WHEN** a caller supplies the expected number of previous outputs but binds one to another input's outpoint
- **THEN** alignment fails rather than creating a prepared Taproot transaction

### Requirement: Prepared verification owns its inputs

`prepared_transaction<B,P>` SHALL retain the transaction, prevouts, native precomputation and profile. Prepared input selection SHALL check range and return an object whose verification cannot receive an independent transaction or cache. Script status and the actual verification verdict SHALL remain distinct.

#### Scenario: Mixing transaction and cache
- **WHEN** code attempts to combine transaction B with a prepared input from transaction A
- **THEN** no safe overload permits that combination, and out-of-range selection returns an error before a native assertion

### Requirement: Network families and exact parameters

Raw transactions, blocks and headers SHALL be network-agnostic. Consensus and chain contexts SHALL carry their network family and a runtime identity for the actual parameters, including custom Signet's challenge; genesis hash alone SHALL not establish parameter equality.

#### Scenario: Different custom Signets
- **WHEN** two parameter objects have the same genesis hash and different Signet challenges
- **THEN** contextual evidence from one parameter domain is rejected by operations requiring the other domain

### Requirement: Backend and instance identity

The API SHALL reject incompatible static backend and network-family compositions at compilation. Chain-owned entries, references and observations SHALL additionally retain and check their originating instance at runtime. Ordinary immutable transactions SHALL remain reusable where no chain-instance guarantee is claimed.

#### Scenario: Two regtest databases
- **WHEN** an index entry from one `chainstate<B,regtest>` is supplied to a different instance of that same type
- **THEN** the operation returns an instance-mismatch error before passing the entry to the other native manager

### Requirement: Explicit chain resources and absence

Chainstate configuration SHALL distinguish data and block directories, cache settings, worker settings, database modes and destructive rebuild options. In-memory database options SHALL not imply a filesystem-free kernel. Missing objects and unknown read failures SHALL be represented honestly without fabricated pruning or not-found reasons.

#### Scenario: Undetermined block-read failure
- **WHEN** a native block read fails without identifying the reason
- **THEN** the facade reports the documented undetermined backend or data-unavailable error

### Requirement: Processing receipts preserve native disposition

A processing receipt SHALL record operation identity, submitted representation identity, native processing disposition and the native new-block indicator with its actual meaning. Neither successful nor unsuccessful native disposition SHALL alone be classified as consensus validity, active-chain membership or operational failure. Available observations SHALL be preserved, and an undetermined cause SHALL remain undetermined.

#### Scenario: Side-chain or unsuccessful submission
- **WHEN** submission succeeds without active-chain connection, or returns an unsuccessful native disposition without a separately established cause
- **THEN** the receipt states that disposition and supplies only the validation or chain observations actually obtained

### Requirement: Coherent revisions and atomic follow-up

Chain mutations and coherent reads SHALL use a per-instance serialization policy. An `expected_revision` check SHALL occur under the same gate as its dependent operation. Historical observations SHALL retain only the facts promised, and a live native view SHALL not be advertised as a persistent snapshot.

#### Scenario: Reorganization between observation and action
- **WHEN** a reorganization changes the revision after an observation and before an operation requiring that revision
- **THEN** the guarded operation returns stale revision rather than acting on a previous `is_current()` result

### Requirement: Undo mapping and coin metadata

Spent-output inspection SHALL preserve the undo collection's exclusion of the coinbase transaction, map non-coinbase transactions and their inputs correctly, and identify a coin's height as its creation or confirmation height. It SHALL not claim a general UTXO lookup API.

#### Scenario: First undo entry
- **WHEN** a block's first undo entry is projected onto its transactions
- **THEN** it maps to the first non-coinbase transaction and never to the coinbase

### Requirement: Callback ownership and event identity

The callback bridge SHALL adopt transferred ownership correctly, copy borrowed information before callback return and prevent exceptions from crossing the C boundary. Events SHALL identify their own block and originating instance; a submission SHALL not be assumed to cause a fresh callback for its input alone.

#### Scenario: Reorganization delivers several block events
- **WHEN** one submission causes multiple blocks to disconnect and connect
- **THEN** each owned event retains its actual block identity and no event is relabeled as the submitted block

### Requirement: Queue overflow and callback teardown

Event delivery SHALL define queue capacity, overflow reporting and shutdown order. User work SHALL run outside native callbacks and mutation locks unless a separately tested synchronous contract permits it. Bridge state SHALL remain alive until native callbacks, including destruction-time callbacks, are impossible.

#### Scenario: Overflow during shutdown
- **WHEN** a callback arrives during teardown and the event queue is full
- **THEN** the bridge remains valid and follows the documented overflow and interruption policy without silently claiming complete observation

### Requirement: Process-wide logging and test time

Logging configuration and mock time SHALL be described as linked-backend process-wide facilities. Test clock controls SHALL be separate from the ordinary umbrella. A configuration guard SHALL restore only a baseline it actually knows, and SHALL not imply access to absent native getters or isolation from external kernel users.

#### Scenario: Unknown previous mock time
- **WHEN** a test session has not established or observed the previous backend clock configuration
- **THEN** it cannot claim to restore that unknown configuration automatically

### Requirement: Allocation and exception claims

Value wrappers SHALL be allocation-free, and facade-owned allocation SHALL use the documented caller resource. Native internal allocation SHALL be identified separately. A result-returning signature SHALL not imply unconditional `noexcept`, recoverable native allocation failure or a backend build without exceptions; each supported profile SHALL have its own evidence.

#### Scenario: Facade built without exceptions
- **WHEN** the facade is tested with exceptions disabled
- **THEN** its report distinguishes facade behavior from the separately compiled kernel's runtime and exception requirements

### Requirement: Optional typed construction

Construction SHALL be an explicitly optional facade feature. Fixed packs SHALL reject missing roles and incompatible types statically, while dynamic counts, duplicate outpoints, sums and sizes SHALL be checked at runtime. Materialization SHALL serialize the draft, import it through the backend and run applicable checks before producing structural evidence.

#### Scenario: Well-typed but structurally rejected draft
- **WHEN** a correctly typed draft contains duplicate input outpoints
- **THEN** materialization returns structural rejection rather than a signed, spendable or consensus-valid transaction

### Requirement: Pinned API inventory and upgrade evidence

The initial adapter SHALL target Bitcoin Core v32.1 commit `f0de87f040621468b956f01f526a43a010310501` and account for all 136 public C functions in an API map. The map SHALL distinguish ownership machinery, facade operations, internal use and optional features. A pin update SHALL regenerate the inventory and rerun capability, behavioral and linkage checks.

#### Scenario: Logging API changes upstream
- **WHEN** an upgrade changes native logging signatures or available functions
- **THEN** the adapter and capability map are updated against that explicit pin before compatibility is claimed

### Requirement: Explicit build and dependency migration

The kernel SHALL be a separately linked dependency with matched source, headers and configuration, b2 integration and appropriate compile/link mismatch diagnostics. Migrating existing Bitcoin pin `9be056a8a72b624dae9623b2f7bded92c2a21c91` SHALL be explicit and SHALL verify existing ctaes, codecs, hash and secp256k1 consumers without adding incompatible duplicate libraries.

#### Scenario: Wrong kernel archive
- **WHEN** an application uses headers for the selected pin and an archive from another supported configuration or pin
- **THEN** the build or link diagnostic identifies the mismatch and the documented corrective dependency

### Requirement: Supported targets and backend boundaries

The initial kernel integration SHALL declare only targets demonstrated by real builds and execution. Type-only reference tests SHALL not establish WASI, browser, consensus or storage compatibility. The facade SHALL document native threads, storage and entropy requirements, and SHALL not claim replaceable kernel storage, arbitrary UTXO access or network transport capabilities absent from the reviewed API.

#### Scenario: Portable types without a portable kernel
- **WHEN** the reference concepts compile for a WebAssembly target without linking the kernel
- **THEN** the result is reported as type-contract evidence only

### Requirement: TDD, diagnostic and integration evidence

Each behavior SHALL begin with a requirement and a failing test. Static rejection SHALL have positive controls and diagnostic checks; runtime tests SHALL cover provenance, lifetime, reorg, callbacks and malformed data; differential cases SHALL compare direct pinned-kernel behavior. Integrated completion SHALL require the actual b2 lanes, documentation, lint and CI evidence, recorded separately from prototype checks.

#### Scenario: False compile-fail success
- **WHEN** a wrong-type test fails because an unrelated include is missing
- **THEN** the test does not count as proof of the intended concept or diagnostic

#### Scenario: Draft with reference checks
- **WHEN** only the reference contracts have compiled and the native adapter has not been implemented
- **THEN** the status remains draft and the evidence names the checks actually performed without marking integration tasks complete
