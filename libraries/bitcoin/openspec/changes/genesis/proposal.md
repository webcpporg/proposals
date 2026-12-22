## Why

Applications that use Bitcoin Core's validation engine need an interface that
distinguishes Bitcoin meanings, preserves backend ownership and makes invalid
API composition fail where it is written. A transaction identifier and a block
hash have the same byte count but different purposes. A structurally checked
transaction is not a transaction whose inputs are known to be spendable. A
successful block-processing call is not proof that the block is on the active
chain. An unchecked pointer or boolean does not express these distinctions.

webcpp::bitcoin will give applications rich value types, immutable domain
objects and constrained operations over a pinned libbitcoinkernel backend.
Named C++20 concepts will describe both application-facing domain contracts
and internal backend capabilities. Diagnostics will identify the rejected
operation and the required type or capability. Runtime checks will produce
refined objects or scoped evidence only after the backend has established the
corresponding fact.

The objective is the strongest useful static API composition contract. Data
read from the network or a file, signatures, scripts, consensus context,
backend-instance identity and chain reorganizations still require execution.
The design makes those boundaries part of the interface.

## What Changes

- Introduce the `webcpp::bitcoin` namespace with `primitives`, `consensus`,
  `chain` and `backends` areas, and one public header per responsibility.
- Add nominal value types for identifiers, amounts, indices and protocol
  quantities, with explicit representation conversions and checked factories.
  Fixed literals can be checked during compilation; dynamic values return
  `boost::system::result<T>` after runtime validation.
- Wrap transactions, blocks, scripts and related backend objects with explicit
  ownership. Public objects preserve immutable contents, and views either keep
  the owner alive or state and enforce the applicable lifetime contract.
- Keep parsed transactions and blocks independent of a network. Bind consensus
  parameters, chain managers and contextual evidence to a typed network, with
  runtime identity checks for the exact parameter set and custom signet.
- Distinguish parsing, structural checks, script verification, header
  processing and chainstate submission. Contextual evidence records what was
  observed and where; no permanent `valid_block` type is introduced.
- Define public domain concepts and internal concepts per backend capability.
  Public support queries can describe available operations without promising
  an external backend plugin ABI or a public engine customization contract.
- Implement the first adapter against libbitcoinkernel's public C API, keeping
  native handles, dependency headers and upstream result conventions behind
  `detail` and the explicit backend header.
- Cover parsing, inspection, serialization, transaction and block structural
  checks, scripts, headers, chainstate, callbacks, undo data, logging and
  context configuration. Preserve upstream success, rejection and observation
  distinctions in the public results.
- Describe an optional construction extension that assembles Bitcoin wire
  bytes in the facade, reimports them through the backend and runs the
  applicable checks. It is not a claim that the kernel has a transaction or
  block builder. This extension has its own tests and implementation phase.
- Add reference contracts, an implementation plan, compile-pass and
  compile-diagnostic requirements, runtime cases, differential tests and
  documented integration gates.

## Capabilities

### New Capabilities

- `bitcoin`: typed Bitcoin values and immutable backend-backed objects;
  constrained validation and chain operations; explicit ownership, provenance,
  errors, capability support and backend resource boundaries.

### Modified Capabilities

None. Integration work may require a separate, explicit change to the
superproject's Bitcoin dependency pin and build recipe. This proposal does not
silently change crypto, codecs or hash behavior.

## Impact

**Kind:** `wrapper`.

**Implementation:** The executable reference lives in reference/source/.
It includes the C++20 adapter, an offline regtest fixture generator, unit and
acceptance programs, an isolated b2 harness and the reproduction scripts in
reference/. The proposed future repository is https://github.com/webcpporg/bitcoin.
This is a proposed destination. No remote implementation commit is recorded.

**Status:** `draft`. Acceptance, implementation, source integration and CI
completion remain future events. Reference checks must be reported separately
from checks of a real kernel adapter and the integrated webcpp library.

**Public surface:** New headers under `<webcpp/bitcoin/>`, an umbrella header
`<webcpp/bitcoin.hpp>`, and the b2 interface target `/webcpp/bitcoin//bitcoin`.
The optional kernel backend is included and linked explicitly. Identifiers use
snake_case, failures use `boost::system::result<T>`, and library error codes
belong to the `webcpp.bitcoin` category.

**Backend baseline:** The proposed API target is Bitcoin Core v32.1 at
`f0de87f040621468b956f01f526a43a010310501`. The current superproject's
`third_party/libs/bitcoin` pin is
`9be056a8a72b624dae9623b2f7bded92c2a21c91`, used by existing consumers.
Selecting the build strategy, migrating that pin and verifying consumers are
explicit implementation tasks. The kernel API remains a pinned integration
surface rather than an assumed stable cross-version ABI.

**Resource behavior:** The facade's allocations and scheduling are described
separately from the kernel's internal allocations, storage, threads, logging
and clock behavior. A facade allocator does not replace the kernel allocator
or database. Backend-backed handles are process-local objects, not relocatable
shared-memory values.

**Targets:** The first kernel integration is to be demonstrated natively.
The reference type system can be checked independently of the linked backend.
WASI and Emscripten support are not declared for the kernel until target-specific
build and behavioral evidence exists.

**Dependencies and reuse:** Reuse webcpp configuration and Boost.System.
Where conversion helpers are added, use webcpp::codecs contracts and existing
hash and crypto facilities instead of defining a competing conversion or
cryptographic framework. Audit the existing standalone secp256k1 dependency
before linking the kernel, so a program does not acquire incompatible copies.

**Compatibility and scope:** This genesis introduces a new API and requires no
application migration. Networking, wallet operations, signing, mempool
management, replaceable kernel storage and Utreexo are outside the initial
kernel-backed scope. No unsupported upstream capability is synthesized merely
to satisfy a concept.
