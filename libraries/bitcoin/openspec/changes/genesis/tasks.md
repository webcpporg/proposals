Reference implementation and evidence: [execution plan](reference/plan.md), [scenario index](reference/acceptance.md) and [status](reference/STATUS.md). The numbered sections below track committed integration work.

## 1. Confirm the implementation baseline

- [ ] 1.1 Read the current superproject and proposals instructions, then record
  the source commits, complete public kernel header and the selected target
  matrix in the reference source manifest.
- [ ] 1.2 Compare the proposed v32.1 kernel commit
  `f0de87f040621468b956f01f526a43a010310501` with the superproject Bitcoin pin
  `9be056a8a72b624dae9623b2f7bded92c2a21c91`; identify every existing consumer
  before selecting a separate dependency migration change.
- [ ] 1.3 Map each public operation to a pinned C API function or explicitly
  facade-owned behavior. Record absent capabilities rather than providing
  placeholder success results.
- [ ] 1.4 Record the kernel's resource, callback, exception, global-state and
  thread behavior as integration constraints, including differences between
  facade builds without exceptions and the linked Core build.

## 2. Establish the contract and diagnostic harness

- [ ] 2.1 Add a library skeleton with configuration, error category,
  responsibility-specific headers, documentation and b2 metadata, following
  the current webcpp conventions.
- [ ] 2.2 Add compile-pass controls and compile-fail cases for each forbidden
  type combination before implementing its constraint.
- [ ] 2.3 Add `webcpp.compile-diagnostic` cases for the actionable diagnostic
  text on Clang, using `alone` where one refusal must suppress cascades.
  Keep GCC and MSVC negative compilation controls as separate evidence.
- [ ] 2.4 Make the harness reject a negative test that fails only because of a
  missing include, unrelated syntax error or unavailable test dependency.
- [ ] 2.5 Add headers-alone checks and capability introspection cases that
  compile without including or linking the kernel backend.

## 3. Implement rich values and safe composition

- [ ] 3.1 Write failing cases for interchange of transaction identifiers,
  witness transaction identifiers, block hashes and unrelated digests; add
  nominal wrappers and explicit conversions that satisfy those cases.
- [ ] 3.2 Write literal and dynamic boundary cases for amounts, indices,
  heights and protocol quantities; implement checked factories and checked
  arithmetic with defined overflow behavior.
- [ ] 3.3 Prove that serialized transaction and block objects carry no
  unjustified network claim. Add typed network contracts at the consensus
  parameter and chain-context boundaries.
- [ ] 3.4 Add public domain concepts with minimal requirements and internal
  capability concepts with named subrequirements; verify correct and
  deliberately incomplete models.
- [ ] 3.5 Test unavailable operations, supported operations and missing
  backend headers separately. Preserve the distinction between a false
  support query and a hard error caused by invoking an unavailable operation.

## 4. Integrate the pinned backend and object ownership

- [ ] 4.1 Select and document the source-build recipe and exact archive/header
  pairing. Add compile-time configuration checks, link canaries and MSVC
  mismatch checks as applicable to the selected recipe.
- [ ] 4.2 Test the missing dependency, wrong commit and wrong configuration
  failures with matching successful controls.
- [ ] 4.3 Audit secp256k1 and other transitive symbols against the existing
  superproject dependencies; demonstrate one compatible linked implementation
  per program.
- [ ] 4.4 Write lifetime and failure tests before adding handle adoption,
  copying, moving, release and owner-retaining view operations.
- [ ] 4.5 Cover moved-from values, null backend results, allocation failures,
  destruction order and the rejection of handles from another backend type.
- [ ] 4.6 Add runtime checks for distinct manager or context instances of the
  same C++ type. Verify that no static same-type check is treated as an
  instance-identity proof.

## 5. Add parsing, inspection and serialization

- [ ] 5.1 Use the pinned backend to test and implement transaction, block,
  header, script, input, output, outpoint and witness inspection.
- [ ] 5.2 Add malformed, truncated, boundary and trailing-data cases; document
  the exact parse contract instead of equating successful parsing with
  consensus validity or canonical input encoding.
- [ ] 5.3 Compare facade serialization and inspected fields with direct calls
  to the pinned C API, including witness-bearing and witness-free fixtures.
- [ ] 5.4 Test byte order and display conversions of every identifier; route
  optional text conversion through the existing codecs contract.
- [ ] 5.5 Measure facade allocations separately from allocations performed
  internally by the backend. Test allocator failure where a hook exists.

## 6. Add validation refinements and script contexts

- [ ] 6.1 Write failing cases distinguishing parsed objects from structural
  checks; implement factories that issue refinements only after success.
- [ ] 6.2 Ensure users cannot construct trusted refinements or provenance
  evidence from a boolean, a public aggregate initializer or an arbitrary
  native pointer.
- [ ] 6.3 Test the association of a transaction with its previous outputs,
  input order, input index and precomputed verification data. Reject mismatched
  inputs and stale or unrelated precomputation at runtime.
- [ ] 6.4 Test statically declared script profiles and dynamically supplied
  flags separately, including dependencies between witness and Taproot
  verification inputs. Do not equate all exposed flags with historical
  activation rules or mempool policy.
- [ ] 6.5 Add invalid signatures, script failures and structurally invalid
  transaction and block fixtures; compare domain results with the pinned
  backend, keeping operational errors distinct from validation rejection.

## 7. Add chainstate and contextual observations

- [ ] 7.1 Test typed network mismatches at compile time and exact parameter
  identity, including custom signet challenges, at runtime.
- [ ] 7.2 Implement context and manager factories with explicit directories,
  cache options, worker options, destruction order and backend resource
  limitations.
- [ ] 7.3 Test header processing, block submission and active-chain
  observation as separate operations. Cover a block not yet rejected that
  does not become part of the active chain.
- [ ] 7.4 Add hash lookup, height lookup, ancestor traversal, block reading
  and undo reading, including missing data and the undo-to-input mapping.
- [ ] 7.5 Test reorganization, manager replacement and concurrent state
  changes against contextual receipts or snapshots; require fresh observation
  where the API promises current active-chain membership.
- [ ] 7.6 Add invalidation and lifetime cases for live chain views. Do not
  introduce a permanent `valid_block` type or let a cached height stand for
  current chain membership.

## 8. Add callbacks, logging and shutdown

- [ ] 8.1 Test callback ownership, borrowed callback data and ordered teardown
  before implementing callback adapters.
- [ ] 8.2 Keep C ABI callbacks free of escaping exceptions. Test the chosen
  error-reporting path and ensure any queued event owns the data it needs.
- [ ] 8.3 Document and test callback reentrancy and threading restrictions;
  dispatch application work through its supplied executor where an async
  adapter is introduced.
- [ ] 8.4 Test interruption, callback delivery during teardown and pending
  event cleanup. Distinguish a stop request from confirmed completion.
- [ ] 8.5 Give global kernel logging configuration and test clock controls an
  explicit scope, with conflict tests for multiple wrappers sharing the
  process. Keep test clock mutation out of ordinary production defaults.

## 9. Optional facade-owned construction extension

- [ ] 9.1 Specify typed construction inputs and the invariants expressible
  by compile-time state before implementing any builder. Keep dynamic
  collection sizes, amounts and outpoint associations runtime-checked.
- [ ] 9.2 Add wire-format construction cases with independent fixtures and
  allocation limits. Identify this encoder as facade-owned code, not a native
  kernel builder or a wallet/signing API.
- [ ] 9.3 Reimport the produced bytes through the pinned backend and run
  `CheckTransaction` or the applicable block checks before issuing a checked
  result. Test parse failures, duplicates, limits and arithmetic failures.
- [ ] 9.4 Document which structural property the completed construction
  proves and which signature, UTXO or chain-dependent checks remain pending.

## 10. Verify and document the real integration

- [ ] 10.1 Run runtime and differential tests against the pinned kernel on
  each declared native target, including facade exception configurations.
  Record unsupported backend build configurations explicitly.
- [ ] 10.2 For any later WASI or Emscripten backend declaration, first add a
  build and behavioral lane that exercises its real resource requirements.
- [ ] 10.3 Run the library's declared tests, examples and own lanes with
  `b2 -a`, then documentation, lint and applicable build-tool tests. Record
  command, source commit, target and result without inferring unrun lanes.
- [ ] 10.4 Verify dependency migration against existing ctaes, codecs, hash
  and secp256k1 consumers before integrating the changed superproject pin.
- [ ] 10.5 Publish user examples of successful use and rejected compositions,
  document each diagnostic and its correction, and state all runtime
  invariants and backend limitations in the guide.
- [ ] 10.6 Validate this OpenSpec root strictly and run the proposals
  repository's metadata checks in its real checkout. Keep this local draft's
  status distinct from a submitted or accepted proposal.
- [ ] 10.7 Update `reference/STATUS.md` with exact evidence and remaining
  work. Change implementation and integration statuses only after the
  corresponding repository and CI events have actually occurred.
