# bitcoin genesis: design

Status: draft for implementation. Prepared on 2026-12-13.

The intended public API is specified below. The executable native reference in reference/source/ demonstrates the C++20 contracts, Core v32.1 adapter and tests. See reference/STATUS.md for actual measurements, reference/acceptance.md for scenario coverage and section 24 for decisions made during implementation.

## 1. Purpose and governing principle

Provide a C++20 library in `webcpp::bitcoin` with rich nominal types, immutable wrappers over a pinned Bitcoin Core kernel, and constrained operations whose requirements are visible at the call site.

The API SHALL make invalid combinations of categories, capabilities, and states unrepresentable when those distinctions are available in C++ types. Data received at runtime SHALL pass through checked factories or backend validators before it receives a refined type. Each refined type SHALL describe only the property actually checked, against the representation and parameters actually used.

A satisfied concept establishes an interface contract. It does not prove cryptography, correct backend behavior, lifetime of arbitrary references, UTXO existence, or continuing membership in the active chain.

## 2. Sources and integration baseline

The initial adapter targets Bitcoin Core v32.1, commit `f0de87f040621468b956f01f526a43a010310501`. Its public C header contains 136 exported functions. The header blob SHA is `066f2d584a857c1760e7d9b6c25e9d97a1b7850a`; a blob SHA is not a source commit.

The reviewed webcpp superproject is commit `7553b4611f346f89b21aac408557b58171e77caa`. It already records Bitcoin commit `9be056a8a72b624dae9623b2f7bded92c2a21c91` for existing crypto and codec consumers. That pin lacks public standalone transaction and block checks needed by this design. A separate, explicit dependency migration is a prerequisite. Adding another implicit copy of Bitcoin or secp256k1 is not the solution.

The reviewed proposals repository is commit `1eae5bb5a8895d47b23b785764022909ea95c87b`. This package follows its genesis layout and remains `draft`.

Primary sources:

- [webcpp language and design rules](https://github.com/webcpporg/webcpp/blob/7553b4611f346f89b21aac408557b58171e77caa/CODING-GUIDELINES.md)
- [webcpp working and testing rules](https://github.com/webcpporg/webcpp/blob/7553b4611f346f89b21aac408557b58171e77caa/AGENTS.md)
- [proposal format](https://github.com/webcpporg/proposals/blob/1eae5bb5a8895d47b23b785764022909ea95c87b/CONTRIBUTING.md)
- [kernel public C API](https://github.com/bitcoin/bitcoin/blob/f0de87f040621468b956f01f526a43a010310501/src/kernel/bitcoinkernel.h)
- [kernel implementation](https://github.com/bitcoin/bitcoin/blob/f0de87f040621468b956f01f526a43a010310501/src/kernel/bitcoinkernel.cpp)
- [standalone transaction checks](https://github.com/bitcoin/bitcoin/blob/f0de87f040621468b956f01f526a43a010310501/src/consensus/tx_check.cpp)
- [block checks and processing](https://github.com/bitcoin/bitcoin/blob/f0de87f040621468b956f01f526a43a010310501/src/validation.cpp)
- [chain parameters](https://github.com/bitcoin/bitcoin/blob/f0de87f040621468b956f01f526a43a010310501/src/kernel/chainparams.cpp)
- [upstream C++ wrapper](https://github.com/bitcoin/bitcoin/blob/f0de87f040621468b956f01f526a43a010310501/src/kernel/bitcoinkernel_wrapper.h)
- [kernel build manifest](https://github.com/bitcoin/bitcoin/blob/f0de87f040621468b956f01f526a43a010310501/src/kernel/CMakeLists.txt)

An upgrade SHALL regenerate the API inventory, compare capabilities, and rerun adapter behavior and linkage tests. Master is not a dependency pin.

## 3. Architecture

| Namespace | Responsibility | Representative types |
| --- | --- | --- |
| `webcpp::bitcoin::primitives` | Values, immutable Bitcoin objects, serialization and inspection | `txid`, `money`, `transaction<B>`, `block<B>`, `block_header<B>`, `outpoint` |
| `webcpp::bitcoin::consensus` | Checks delegated to a backend, profiles and precisely scoped evidence | `structure_checked_transaction<B>`, `stateless_checked_block<B,N,P>`, `prepared_transaction<B,P>` |
| `webcpp::bitcoin::chain` | Parameters, contexts, persistent chainstate, index and observations | `chain_parameters<B,N>`, `chainstate<B,N>`, `block_index_entry<B,N>`, `processing_receipt` |
| `webcpp::bitcoin::backends` | Backend selection tags | `bitcoinkernel` |
| `webcpp::bitcoin::construction` | Optional typed transaction assembly before importing into a backend | `input_spec<B>`, `output_spec<B>`, `transaction_draft<...>` |
| `webcpp::bitcoin::diagnostics` | Typed logging and diagnostic payloads | `log_subscription`, `log_options` |
| `webcpp::bitcoin::testing` | Explicit backend test controls, excluded from the normal umbrella | `mock_time_guard` |
| `webcpp::bitcoin::detail` | Handle owners, engine specializations, capability concepts and C bridges | Internal implementation only |

`B` is a backend tag; `N` is a network family tag; `P` is a check or script profile.

The public facade contains no `btck_*` or `btck::` parameter, return type, data member accessible to consumers, or implicit conversion. Initial dispatch uses templates, not public virtual interfaces. A runtime choice of backend, if needed later, is a separate type-erasure layer with explicit costs.

The initial adapter calls the C API directly. The upstream C++ wrapper is a useful reference and oracle, but its exception behavior, ownership model and installation layout do not define webcpp's public contract.

All public identifiers, including concepts, use `snake_case`. `<webcpp/bitcoin/config.hpp>` includes `<webcpp/config.hpp>` first. Fallible operations use `boost::system::result<T>` and the `webcpp.bitcoin` error category.

## 4. Meaning of "everything is a wrapper"

There are three explicit representations:

1. **Domain value wrappers.** Small integers, identifiers and fixed byte sequences have their own semantic types. There is no native `btck_money` or `btck_input_index` to wrap. These values do not carry unnecessary backend ownership.
2. **Backend object wrappers.** Transactions, blocks, headers, scripts, contexts and chainstate retain the appropriate native objects and delegate their Bitcoin behavior to the adapter.
3. **Evidence wrappers.** A successful check produces a new value that retains the immutable object and records what was verified. It does not copy or reimplement the consensus engine.

An optional transaction draft is facade-owned construction data. The kernel exposes transaction import from serialized bytes, not an incremental transaction builder. Its draft serializer is an explicit additional feature, followed by backend import and structural checking. It SHALL NOT be described as an existing native builder.

## 5. Value taxonomy

| Type | Meaning and construction |
| --- | --- |
| `txid` | A transaction identifier, distinct from `wtxid` and `block_hash` |
| `wtxid` | A witness transaction identifier; the value type may exist even when a backend cannot compute it |
| `block_hash` | A block-header identifier |
| `merkle_root` | A root value, not interchangeable with any identifier merely because it is 32 bytes |
| `raw_satoshi_value` | The signed 64-bit amount found in decoded data, including invalid amounts |
| `money` | An amount in the closed interval from zero through 2,100,000,000,000,000 satoshis |
| `input_index` | An in-memory selection index; no proof that it is in range for a particular transaction |
| `output_index` | A distinct selection index |
| `vout_index` | The unsigned 32-bit index encoded in an outpoint |
| `block_height` | A non-negative height; absence of a chain tip is a separate optional value |
| `confirmation_count` | A count, distinct from height |
| `transaction_version` | The signed version field; no automatic claim of policy acceptance |
| `sequence` | Raw sequence semantics with named helpers; not a block height |
| `lock_time` | The encoded lock-time field, with named block-height and timestamp factories |
| `header_timestamp` | The unsigned header time field, not a host clock sample |
| `compact_target` | The encoded nBits field, not a proven valid difficulty target |
| `byte_count`, `weight_units` | Distinct units |
| `wire_hash_bytes<Tag>`, `display_hash_hex<Tag>` | Explicitly different hash representations |

There SHALL be no implicit conversion between semantic categories or to their underlying integer/array. Named extraction is allowed. Equality SHALL be defined only within the same category unless a separately named operation explains the conversion.

An outpoint with a null transaction identifier and reserved vout value must remain representable for coinbase inspection. Transaction-level rules determine whether its use is valid.

### 5.1 Constants and runtime inputs

The production API shall offer both forms:

```cpp
auto fee = primitives::money::constant<2'000>();
// Compile-time checked constant.

boost::system::result<primitives::money>
amount = primitives::money::from_satoshis(external_value);
// Runtime checked value.
```

The constant factory uses a value template and `static_assert` with a stable diagnostic identifier. Negative values and values above the monetary bound fail at compilation. The runtime factory returns an error for the same invalid range.

Arithmetic cannot silently break the invariant. Addition and subtraction return checked results when their operands are runtime values. A valid individual output does not prove that the transaction's output sum is valid.

A fixed-size header representation holds exactly 80 bytes. A dynamic span must pass through a size-checking factory. A fixed-size array of another extent is rejected by a constraint.

## 6. Decoding does not establish consensus

The baseline kernel parser constructs a transaction without running its separate structural check. Invalid output amounts, duplicate inputs and other structural failures can therefore exist in a decoded object.

The facade SHALL preserve this distinction:

| State | Guaranteed property | Not guaranteed |
| --- | --- | --- |
| `transaction<B>` | Successfully imported representation | Monetary range, distinct inputs, available UTXOs, valid signatures |
| `structure_checked_transaction<B>` | The pinned backend's standalone structural check passed | Inputs available or unspent, scripts valid, mempool acceptance |
| `block<B>` | Successfully imported block representation | Merkle validity, PoW, contextual validity |
| `stateless_checked_block<B,N,P>` | The selected independent block checks passed for exact parameters | Acceptance at a height, active-chain membership, finality |
| `script_verification_evidence<B,P>` | A particular input check passed for the exact transaction, prevouts and flags | Authenticity or availability of caller-supplied UTXOs |
| `active_chain_observation<B,N>` | Observed membership at a recorded revision | Continuing membership after a later operation |

Do not introduce `valid_transaction`, `valid_block` or `verified_utxos` as aliases for weaker properties.

Parsed output inspection returns `raw_satoshi_value`. `try_amount()` can refine it to `result<money>`. A checked transaction can expose a checked output projection returning `money`, because the structural check established the required range.

### 6.1 Exact serialization contract

Two import policies are explicit:

- `parse` follows the adapter's documented decoding behavior; it does not claim to reject every trailing byte unless the backend provides that evidence.
- `parse_exact` requires that serialization of the imported object exactly matches the entire supplied sequence. This deliberately rejects trailing data and any representation the backend normalizes.

If the backend provides no consumed-length result, `parse_exact` may compare the native serialization stream with the original input and its length. A mismatch is reported as an encoding mismatch, without inventing a more specific cause that the backend did not report. No duplicate Bitcoin parser is needed for this check.

The encoding's witness behavior and hash byte order SHALL be documented and tested against the pinned backend and known vectors. Text codecs reuse `webcpp::codecs`.

## 7. Ownership and immutable representation

### 7.1 Safe defaults

Small value getters return values. A child object that can escape its parent retains the required parent owner. For example, a transaction input returned from a transaction carries enough ownership to keep its native view alive.

Plain `std::span`, `string_view` or borrowed iterators returned for performance are explicitly documented borrows; they SHALL NOT be advertised as statically lifetime-safe. If an owning alternative exists, name both clearly.

Public objects do not expose mutable native handles. Refinement retains exactly the representation that was checked. A user cannot replace the native transaction while keeping its evidence.

Moved-from wrappers have a defined empty state. Operations that need a native object return an empty-object error, or are explicitly restricted by a documented precondition where an infallible observer makes a recoverable result inappropriate. C++ does not enforce single-use or prohibit use after `std::move`.

### 7.2 Shared native objects are not independent copies

The kernel's transaction and block copies can share native state. A retained wrapper copy is not a promise of deep isolation.

The adapter SHALL serialize validation of the same underlying block representation. It SHALL isolate native block caches when validating against a different parameter domain; copying the native handle alone is insufficient. An independently materialized native block or another verified isolation strategy is required.

An evidence token is tied to the immutable representation and validation configuration. It is not keyed solely by txid or block hash: txid excludes witness, and a header hash does not uniquely identify every byte of a block payload.

### 7.3 Runtime allocation

Value wrappers are allocation-free. Wrapper control blocks and queues use a caller-supplied allocator or resource. Native kernel allocations are an explicitly documented backend limitation and are measured separately.

Native handle owners are runtime process objects, not relocatable shared-memory objects. An export containing bytes and semantic values can be stored in a separate allocator-aware representation when needed. Do not pretend that a native pointer becomes Interprocess-safe by templating a wrapper on an allocator.

A caller-supplied memory resource must outlive every wrapper control block, retained child, evidence object and queued event allocated through it. Retaining a native owner does not retain the resource. An optional owning-resource facility must actually retain the resource owner; a raw reference cannot imply that guarantee.

## 8. Public concepts and internal engine concepts

### 8.1 Public domain concepts

Public concepts are justified by actual generic call sites:

- `transaction_type` and `block_type` recognize their nominal facade families.
- `structure_checked_transaction_type` recognizes library-issued structural evidence.
- `backend_bound` checks the presence of a backend association.
- `same_backend<A,B>` expresses compile-time backend compatibility.
- `same_network_family<A,B>` expresses compile-time network-family compatibility.
- `wire_header_extent<N>` expresses the known 80-byte extent.
- `input_spec_type` and `output_spec_type` constrain construction expressions.
- `static_script_profile` checks a compile-time profile's declared flags and dependencies.

Evidence recognition SHALL use library-controlled nominal types. A user-defined class that happens to expose a method called `is_valid()` is not evidence.

### 8.2 Capabilities

Do not require a universal backend that implements every operation. Internal engine concepts cover:

| Concept family | Responsibility |
| --- | --- |
| `transaction_import_engine` | Import, ownership and destruction |
| `transaction_inspection_engine` | Input/output and supported field access |
| `transaction_serialization_engine` | Native serialization |
| `transaction_structure_engine` | Standalone transaction checks |
| `block_import_engine` | Block/header import and ownership |
| `block_inspection_engine` | Transactions, headers, identifiers |
| `block_check_engine` | Independent block checks |
| `script_verification_engine` | Verification and precomputed data |
| `chain_parameters_engine` | Built-in and supported custom parameters |
| `chainstate_engine` | Context, initialization and processing |
| `block_index_engine` | Lookup, ancestry and active-chain access |
| `spent_outputs_engine` | Undo/spent-output inspection |
| `notifications_engine` | Owned callback translation |
| `logging_engine` | The baseline logging API |
| `transaction_wtxid_engine` | Optional witness identifier access |
| `header_merkle_root_engine` | Optional direct root access |

These concepts live under `detail`. Subrequirements are named, such as `has_transaction_handle`, `has_input_count` and `has_transaction_destroy`, rather than hiding every failure in one large requires-expression.

Public `supports_v<B, Capability>` queries work without including the backend implementation. A generated or centrally maintained table is checked against engine concepts in both directions for the supported backend list.

The genesis does not publish an ABI or a supported extension contract for arbitrary third-party backend implementations. Public facade concepts and backend selection remain useful without such a promise. A future external-backend contract would be a distinct design change.

### 8.3 Example shape

The following is a design sketch, not the reference prototype's complete API:

```cpp
template<class engine>
concept has_transaction_handle = requires {
    typename engine::transaction_handle;
};

template<class engine>
concept transaction_inspection_engine =
    has_transaction_handle<engine> &&
    requires(
        engine const& implementation,
        typename engine::transaction_handle const& handle)
    {
        { implementation.input_count(handle) }
            -> std::same_as<std::size_t>;
    };
```

These requirements establish expression validity and return types. Destruction exactly once, callback ownership and correct input counts are semantic requirements proved by tests.

## 9. Diagnostics are an API feature

Constraints belong in the declaration. Unsupported expressions must evaluate as unavailable in a generic `requires` test. An unconstrained catch-all whose body contains a failing `static_assert` is not an adequate substitute, because it can appear callable during overload inspection.

Use three complementary mechanisms:

1. Named concepts in signatures explain category and capability failures.
2. `static_assert` in constant factories explains an invalid constant.
3. An explicitly requested `diagnose_backend<B, Capability>()` emits targeted integration guidance. It supplements constraints rather than changing overload viability.

Suggested stable messages:

| Identifier | Intended explanation |
| --- | --- |
| `WEBCPP_BITCOIN_E_AMOUNT_RANGE` | money requires 0 <= satoshis <= 2100000000000000 |
| `WEBCPP_BITCOIN_E_HEADER_EXTENT` | a serialized Bitcoin block header requires 80 bytes |
| `WEBCPP_BITCOIN_E_SCRIPT_CAPABILITY` | this backend does not provide script verification |
| `WEBCPP_BITCOIN_E_BACKEND_LINK` | add the documented bitcoinkernel target to the application's link |
| `WEBCPP_BITCOIN_E_FLAGS_DEPENDENCY` | the requested script profile has incompatible flags |

The exact surrounding diagnostic text varies by compiler. Tests establish a useful named constraint or a stable identifier, a positive control, and the intended reason for rejection. They do not assert identical GCC, Clang and MSVC prose.

The project harness uses `webcpp.compile-diagnostic` with Clang annotations and `alone` where appropriate. Merely observing a nonzero compiler exit is insufficient: a missing include must not satisfy a test for a wrong hash type.

## 10. Errors, verdicts and evidence

The facade distinguishes operational failure from a completed check that rejected its input.

- `boost::system::result<T>` reports recoverable wrapper/backend operation failures.
- `validation_outcome<Evidence>` is a sum type: accepted evidence or a validation rejection.
- `processing_receipt` reports the processing attempt, without certifying active membership.
- `optional<T>` represents absence when the backend can identify absence.

A proposed signature is:

```cpp
template<class backend>
auto check_structure(
    primitives::transaction<backend> const& transaction)
    -> boost::system::result<
        validation_outcome<
            structure_checked_transaction<backend>>>;
```

A successful outer result does not itself create evidence. Only the accepted alternative carries the refined type. A rejection carries the validation domain, original backend enum where available, and an owned explanation if the backend actually supplies one. The current C API does not expose every internal reject string; the adapter SHALL NOT invent them.

The error category uses fixed numeric enumerators after publication. Its initial set covers invalid encoding, encoding mismatch, invalid range, index out of range, empty object, mismatched object, mismatched context, stale revision, missing prevouts, invalid flags, backend failure, data unavailable, cancellation and notification overflow.

Resource exhaustion follows the project's documented allocation policy. A result-returning signature is not by itself a promise that every allocation is recoverable or that the function is `noexcept`. The no-exceptions facade profile and the separately compiled backend's own exception requirements are documented independently.

## 11. Script verification

### 11.1 Typed roles

`script_pubkey<B>`, `script_sig<B>` and `witness_item` are distinct. A role says how bytes are used; it does not prove that a script is well formed or satisfiable.

Verification profiles expose known static combinations such as legacy, witness and taproot. A profile describes checks requested by the caller. It does not automatically identify historically activated rules for a block.

An advanced runtime profile is constructed by a fallible factory that verifies supported bits and dependencies. Bare unchecked integer flags do not enter the safe API.

### 11.2 Prevouts and prepared objects

A factory accepts outpoint/output bindings and a transaction, checks cardinality, aligns the entries with the transaction's inputs, and produces `aligned_prevouts<B>`. The value retains the transaction representation to which it was aligned.

The type proves alignment and local field validity, not membership in an authoritative UTXO set. Its documentation calls these caller-supplied prevouts.

`prepared_transaction<B,P>` owns or retains:

- the exact transaction;
- the relevant prevout data;
- the native precomputation;
- the profile and configuration identity.

Its input-selection operation yields a retained `prepared_input<B,P>` whose verification takes no independent transaction or cache argument. This removes a common opportunity to combine a cache from transaction A with transaction B.

A Taproot profile has no preparation overload without complete prevouts. A legacy profile may have a narrower overload where the backend contract permits it.

Before every native call, the adapter establishes the native preconditions. In particular, it checks input range, prevout count, supported bits and valid flag combinations. It must not rely on a native assertion to reject ordinary user data.

Script invalidity is a completed verification outcome. A status value reporting that the call's arguments were acceptable does not imply that the script passed.

## 12. Chain identity and network types

Network family tags are `mainnet`, `testnet3`, `testnet4`, `signet`, `custom_signet` and `regtest`.

Raw transactions, blocks and headers have no network template argument. Their network relationship is established by a check or a chain context.

`chain_parameters<B,N>` retains a backend parameter object. A runtime parameter identity includes the actual selected settings. For custom Signet it includes the challenge. The genesis hash alone is insufficient, because different Signet challenges can share a genesis block.

A chainstate instance has a separate identity. Two `chainstate<B,regtest>` objects can have the same static type and different databases and histories. Block-index entries, chain-bound references and observations retain/check the originating instance.

Normal immutable transaction values are not unnecessarily bound to one chainstate. Their reuse across instances is allowed where no instance-specific guarantee is claimed.

## 13. Chainstate facade

The main shape is:

```cpp
template<class backend, class network>
class chainstate {
public:
    using backend_type = backend;
    using network_type = network;

    static auto open(
        chain_parameters<backend, network> const& parameters,
        storage_options const& storage,
        execution_options const& execution,
        notification_sink sink,
        std::pmr::memory_resource& resource)
        -> boost::system::result<chainstate>;

    auto submit(primitives::block<backend> const& block)
        -> boost::system::result<processing_receipt>;

    auto process_header(primitives::block_header<backend> const& header)
        -> boost::system::result<header_processing_outcome>;

    auto find(primitives::block_hash const& hash) const
        -> boost::system::result<
            std::optional<block_index_entry<backend, network>>>;

    auto observe_active_chain() const
        -> boost::system::result<active_chain_observation<backend, network>>;

    auto read_block(block_index_entry<backend, network> const& entry) const
        -> boost::system::result<primitives::block<backend>>;
};
```

These are planned signatures. `storage_options`, `execution_options` and `notification_sink` are named wrappers, not interchangeable collections of integers and callbacks.

Storage settings explicitly distinguish the data directory, block directory, database modes and any destructive rebuild option. In-memory index/chainstate options do not promise that the entire kernel performs no filesystem I/O.

The adapter maps an unknown native read failure to an honest backend/data-unavailable error. It does not report "pruned" or "not found" unless it can establish that reason.

An empty or unknown best entry is represented explicitly. It must not be converted into an invalid reference by a convenience wrapper.

### 13.1 Receipts are not validation certificates

The native process call's success does not establish active-chain connection or final contextual validity. A duplicate or a side-chain submission must not receive fictional connection evidence.

A nonzero native processing return can also accompany block rejection. It must not automatically become an operational-failure claim. Preserve the native disposition in the receipt, include validation observations when available, and leave the cause undetermined when the public API cannot distinguish it.

A receipt records the submitted object's identity, operation identity, the native processing disposition and the native new-block indicator with its actual documented meaning. It can reference observations received, but does not promise that every submission produces a fresh validation callback.

Events are associated with their own block and instance. A submission may connect or disconnect several other blocks during a reorganization. Do not correlate every callback only with whichever input was most recently submitted.

### 13.2 Revision and atomicity

All chain-mutating facade operations and coherent reads use a per-instance serialization policy. A revision records a coherent observation boundary; conservative invalidation after any possibly mutating operation is acceptable if documented.

A live native chain view is not called a snapshot. A persistent snapshot requires copied data or an explicit scoped read guard that keeps the relevant state stable. A lightweight active-chain observation owns only the values it promises to preserve.

A follow-up operation with an `expected_revision` verifies that revision under the same serialization gate as the operation. Checking `is_current()` and acting later is not an atomic guarantee.

Events captured on a backend thread carry an event sequence and the facts available at capture. The adapter must not invent an exact chain snapshot for an asynchronous event. The implementation audit determines which queries are safe under the gate and which observations are historical.

## 14. Block index and spent outputs

`block_index_entry<B,N>` is a retained chain-owned handle with instance identity. Height, header and hash retrieval use the proper value categories. Previous and ancestor operations use checked heights and explicit absence/error where needed.

Undo data is named `block_spent_outputs<B>` and `transaction_spent_outputs<B>`. These types are not a general UTXO database API.

The wrapper must document that the block undo collection omits the coinbase transaction. It must not accidentally pair its first entry with the block's coinbase transaction. A convenience projection maps a non-coinbase transaction to its corresponding spent outputs explicitly.

A coin's height is its creation/confirmation height, not the height at which it was spent. Coin ownership and output role follow the same rules as transaction child objects.

There is no public arbitrary `get_utxo(outpoint)`, UTXO-provider replacement or transaction-index lookup in the baseline facade, because the reviewed kernel API does not provide those operations.

## 15. Events and callbacks

Public event values include block checked, proof-of-work-valid block observed, block connected, block disconnected, block/header tip updates, progress, warnings and operational failures.

The C bridge transfers owned blocks correctly and copies borrowed validation information before the native callback returns. No exception may cross the C boundary. User handlers run outside native callbacks and outside the facade's mutation lock unless an explicitly constrained synchronous observation mode is designed and tested.

The facade's queue has an explicit capacity and overflow policy. Observation loss cannot silently become a successful receipt. A bounded design must record overflow and fail/interrupt its operation according to the documented policy.

Shutdown keeps bridge state alive until the kernel can no longer invoke callbacks, including callbacks during native destruction. Reentrancy and destruction from a callback require defined behavior. Retaining an owner alone is not a synchronization policy.

An optional Asio adapter posts to a caller-supplied executor. It does not start or drive an event loop internally, and does not imply control over threads started inside Bitcoin Core.

## 16. Construction with rich types

The design supports an optional construction layer while keeping validation in the backend.

### 16.1 Assembly shape

An input specification uses an `outpoint`, `sequence`, `script_sig<B>` and witness items. An output specification uses `money` and `script_pubkey<B>`.

A fixed heterogeneous pack can encode at compile time that inputs and outputs are nonempty and use compatible backends. A dynamic collection is refined by a checked factory; the compiler cannot know whether a runtime vector is empty.

One intended style is:

```cpp
auto draft = construction::transaction(
    version,
    construction::inputs(input_a, input_b),
    construction::outputs(output_a, output_b),
    lock_time);

auto result = construction::materialize<backend>(draft, resource);
```

The first expression describes composition, not blockchain validity. Any operation that allocates fallibly returns a result; a fluent API must not conceal an allocation failure or require unchecked extraction from a result. A fixed-pack draft can store/move already-owned values without additional allocation; dynamic assembly has a separate fallible API.

Missing input/output packs, wrong script roles, wrong monetary categories and incompatible backend types are compile-time errors. Duplicate outpoints, aggregate monetary limits, actual serialization size, coinbase structure and runtime collection bounds are checked at runtime.

### 16.2 Materialization and checks

The implementation serializes construction data with the exact Bitcoin transaction format, imports the bytes through the adapter, and runs the backend structural check. It returns the accepted structural evidence or a rejection through the same outcome model as imported transactions.

Do not call the result signed, spendable, relayable or consensus-valid merely because assembly succeeded. Transaction signing, wallet policy, PSBT and script-program DSLs are separate features.

The construction serializer is a declared facade feature with its own vectors and differential tests. It does not quietly compensate for a missing native consensus operation. If not built, the construction capability is absent.

## 17. Complete public kernel coverage

The companion `backend-api-map.md` inventories all 136 C entry points at the chosen baseline. The facade maps each family as follows.

| Native family | Facade responsibility |
| --- | --- |
| transaction / input / output / outpoint / witness | Primitive handles, retained children and typed field access |
| txid / block_hash | Domain identifier values, explicit wire and display conversions |
| script_pubkey | Script role wrappers and script verification adapter |
| precomputed_transaction_data | Prepared verification lifetime and provenance |
| tx_validation_state | Structural rejection translation |
| block / block_header | Import, serialization, inspection and independent checks |
| block_validation_state | Block/header check outcome translation |
| chain_parameters | Typed network families and runtime parameter identity |
| context_options / context | Configured runtime and cancellation |
| chainstate_manager_options | Typed resource, storage and rebuild settings |
| chainstate_manager | Header/block processing, imports, lookup and coherent observations |
| block_tree_entry / chain | Instance-bound index navigation and active-chain access |
| block_spent_outputs / transaction_spent_outputs / coin | Owned undo inspection with explicit coinbase offset |
| logging | Scoped subscriptions and explicit process-wide configuration limits |
| set_mock_time | Separate test-only global facility |

Native create/copy/destroy functions become ownership operations and factories. They are not mechanically exposed as manual public destruction APIs.

### 17.1 Optional newer features

The v32.1 adapter must not claim direct native access to transaction version, witness presence, wtxid or header merkle root through APIs introduced later. The corresponding capability queries remain false unless a separately specified facade projection is implemented and tested.

The value types themselves can still exist. A value type's existence does not imply that every backend can produce it.

## 18. Logging, time and process-wide state

Kernel logging configuration and mock time are global to the linked backend, not independent state per context.

The facade adds no mutable process-global registry to disguise this limitation. Runtime ownership explicitly scopes configuration, prevents unsupported overlap where it can enforce that locally, and documents external users of the same linked kernel as an interoperability boundary.

`diagnostics` provides subscriptions and baseline-specific options. `testing/mock_time.hpp` is excluded from the default umbrella. Its use is restricted to controlled tests, with conflict detection and restoration only where a prior value is known.

Do not promise that a guard can discover and restore arbitrary external global configuration when the C API supplies no getter. A test session can establish and own a known baseline instead.

## 19. Header and dependency boundaries

Planned header responsibilities:

| Header | Purpose |
| --- | --- |
| `webcpp/bitcoin.hpp` | Ordinary facade umbrella; excludes backend implementation, construction and test controls when heavy/optional |
| `webcpp/bitcoin/config.hpp` | Project configuration first |
| `webcpp/bitcoin/error.hpp` | Error category and codes |
| `webcpp/bitcoin/capabilities.hpp` | Capability tags and public support queries |
| `webcpp/bitcoin/concepts.hpp` | Public domain concepts |
| `webcpp/bitcoin/primitives/identifiers.hpp` | Identifier and representation types |
| `webcpp/bitcoin/primitives/amount.hpp` | Raw and refined amounts |
| `webcpp/bitcoin/primitives/fields.hpp` | Height, indices, sequence, time, target and units |
| `webcpp/bitcoin/primitives/transaction.hpp` | Transaction owner and retained projections |
| `webcpp/bitcoin/primitives/block.hpp` | Block/header owner and projections |
| `webcpp/bitcoin/primitives/script.hpp` | Script roles and witness data |
| `webcpp/bitcoin/consensus/transaction.hpp` | Structural checks and evidence |
| `webcpp/bitcoin/consensus/block.hpp` | Independent block checks and profiles |
| `webcpp/bitcoin/consensus/script.hpp` | Prevout alignment and prepared verification |
| `webcpp/bitcoin/chain/parameters.hpp` | Network families and parameter owners |
| `webcpp/bitcoin/chain/chainstate.hpp` | Stateful facade |
| `webcpp/bitcoin/chain/events.hpp` | Owned event values and observations |
| `webcpp/bitcoin/chain/index.hpp` | Retained index and chain access |
| `webcpp/bitcoin/chain/spent_outputs.hpp` | Undo inspection |
| `webcpp/bitcoin/diagnostics/logging.hpp` | Logging ownership |
| `webcpp/bitcoin/construction/transaction.hpp` | Optional draft assembly |
| `webcpp/bitcoin/backends/bitcoinkernel.hpp` | Selected adapter and native dependency |
| `webcpp/bitcoin/detail/concepts/*.hpp` | Capability-level engine constraints |
| `webcpp/bitcoin/testing/mock_time.hpp` | Explicit global test clock |

Headers for value types, public concepts and capability queries must compile without Bitcoin Core headers or linking. Including a facade without using a native operation must not force initialization of the kernel.

The wrapper remains header-only; the kernel is a separately compiled linked dependency. Build selection is explicit in b2 and verified by configuration checks, a source/configuration canary and MSVC mismatch metadata.

A missing capability is not a runtime "not supported" stub used to satisfy a concept. An unavailable operation is absent through its constraints.

## 20. Build and migration decisions

The initial supported backend target is native, subject to real integration tests. No browser, WASIp2 or WASIp3 support is claimed by this specification or prototype. Adding a target requires real builds, execution, storage/thread/entropy analysis and the project's test lanes.

Migration work includes:

1. An explicit Bitcoin source-pin update and regression checks for ctaes and codec vectors.
2. Audit of Bitcoin Core's secp256k1 objects against webcpp's existing secp256k1 dependency. One compatible copy per program is required.
3. A documented build recipe that respects the existing source-build policy. If using upstream CMake as a manifest is necessary, describe and approve that concrete build-policy change rather than silently inventing an exception.
4. A link canary incorporating commit and configuration; static linkage is the initial reproducible profile.
5. Separate tests of facade exceptions enabled/disabled and the native dependency's own requirements.
6. Clear native allocation, thread, storage and global-state limitations.
7. A generated compatibility table and adapter tests when the pin changes.

The choice to wrap the C ABI avoids taking the upstream C++ wrapper's throwing constructors into webcpp's public API. It does not make the native implementation independent of its own C++ runtime.

## 21. Validation strategy

### 21.1 Compile-time acceptance and rejection

Positive controls cover every negative test in the same environment. Negative cases include identifier confusion, amount conversion/range, input versus output selection, fixed header extent, script role, missing capability, mixed backends, mismatched static networks and direct evidence construction.

Also test that generic detection using `requires` reports unsupported calls as unavailable. This detects the catch-all/static-assert trap.

### 21.2 Runtime semantics

Required tests cover:

- Decoded negative/oversized amounts, duplicate inputs and structural rejection.
- Wrong index and count without invoking a native assertion.
- Correct prevout count but wrong object provenance.
- Two chainstates of the same static type.
- Custom Signets with different challenges and the same genesis.
- Equal txid with different witness data, and equal header hash with different block payloads.
- Validation under differing parameter domains and native-cache isolation.
- Child lifetime after releasing its original visible parent.
- Moved-from state, callback teardown and queue overflow.
- Duplicates and side-chain submissions without fabricated connection evidence.
- A reorganization that invalidates a current-membership observation.
- Atomic expected-revision checks and concurrent callers.
- Undo collection alignment excluding coinbase.
- Exact serialization import and normalized/trailing input.
- Global logging/test-clock limitations.
- Missing/incorrect native configuration and linkage.

### 21.3 Differential evidence

Compare facade results with direct calls to the pinned public kernel on the same fixture. Include invalid as well as valid data and preserve the distinction between native return status and validation verdict.

Use backend-owned tests and published vectors where applicable. A mock backend tests dispatch, shape and ownership instrumentation; it does not prove Bitcoin consensus.

Every behavior begins with a requirement and a failing test. Integration acceptance uses the real project's `b2 -a` lanes, documentation, lint, link diagnostics and CI. Prototype syntax checks do not substitute for these gates.

## 22. Alternatives and decisions

| Alternative | Decision and reason |
| --- | --- |
| Directly alias upstream `btck::` classes | Rejected for the public API: it exports upstream naming, ownership, errors and change surface |
| Reimplement Bitcoin consensus in the facade | Rejected: backend validation is the source of behavior |
| Tag every parsed transaction with a network | Rejected: the bytes carry no such provenance |
| Use a single raw hash/amount/index type | Rejected: it permits category mistakes at call sites |
| Use an immutable owner plus precise evidence | Chosen: it preserves what was actually checked |
| Build a giant all-capabilities backend concept | Rejected: it hides missing subrequirements and blocks useful partial backends |
| Publish an external backend plugin API now | Deferred: the initial engine contract stays internal |
| Use a full static type for every runtime UTXO/state fact | Rejected: external values and changing state require checks |
| Put a failing assertion only inside an unconstrained function | Rejected: generic call detection can report a false positive |
| Treat native success as a validated active block | Rejected: this contradicts the processing contract |
| Keep weak borrowed pointers and call them safe views | Rejected: lifetime must be owned or documented as borrowed |
| Add construction through a native builder that does not exist | Rejected: optional assembly is a declared facade-owned feature |

## 23. Remaining implementation decisions

These are concrete implementation gates, not unresolved claims in the type contract:

- Exact private ownership representation and allocator strategy.
- Precise b2 provisioning recipe and the secp256k1 consolidation plan.
- Details of the event queue, overflow response and callback shutdown ordering.
- Exact public ergonomics of `validation_outcome` visitation/extraction.
- Final construction-pack and dynamic-builder signatures after a compiled API prototype.
- Measured native support matrix and no-exceptions behavior.

The required semantics in this design and in `specs/bitcoin/spec.md` remain binding whichever implementation is chosen. No later implementation choice may weaken an advertised invariant silently.


## 24. Decisions verified by the executable reference

- The value-only umbrella includes values.hpp. The explicit kernel.hpp adds the native adapter, capability-constrained namespace aliases and the composition checks. The reference specializes transaction and block for a single backend. The nested primitive aliases constrain the backend at the call site. No external engine ABI is offered.
- The standalone block profile always requests all v32.1 stateless checks. A fresh decode precedes each parameter-dependent block check and submission. The original object remains immutable. The script cache is private and access is serialized.
- Transaction inputs, outputs and undo coins expose detached data. A block transaction receives a native retained copy. Moved transaction and block owners have zero counts, return empty-handle errors for operations on the object, and reject child selection by range. Evidence is copyable. Its get() result borrows from that evidence.
- Each chain state serializes mutations and observations under a single mutex. The reference uses a conservative revision that advances on native mutation attempts, including resubmissions. The manager re-resolves entry hashes within its own gate. A caller must supply the expected revision when an action depends on a previous observation. Close affects all copies. Context interruption in this reference is serialized and cannot preempt a call holding the gate.
- The callback queue keeps 64 records, truncates text after 191 bytes with an explicit flag and drops the newest record on overflow. Observation delivery fails for each dropped event. The linked kernel continues processing. Receipts include the cumulative loss at return. Poll lost() after close for final accounting. No receipt promises complete event delivery. Reconcile with a new coherent read after loss. No user handler is invoked during a native callback. Manager destruction precedes context destruction and both precede queue release.
- Logging and the explicit test clock affect all linked users. No unknown previous state is restored. A test changing the clock uses a dedicated process. The kernel has its own allocator, worker threads, entropy needs and filesystem access. Resource pointers are borrowed and non-null. Ordinary container copies follow standard polymorphic allocator propagation. A thread-safe resource is required for cross-thread ownership.
- Transaction assembly covers version 2, zero locktime, explicit scriptSig and sequence, and legacy serialization. The fixture checks its bytes independently. Dynamic duplicate input rejection comes from the native check. Assembly does not produce signatures.
- The isolated b2 harness loads the library build.jam against a scratch root. The real project's native test Jamfile requires a new /webcpp/third_party//bitcoinkernel target. The current parent third_party/Jamfile builds ctaes, supplies Bitcoin Base58 vectors and has a separate secp256k1 v0.8.0 build. The isolated process links only Core's kernel. No mixed crypto or hash dependency result follows from it.
