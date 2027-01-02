# Implementation and review plan

Work against an isolated checkout of the proposal repository. The deliverable
for this change is the library under [source](source) and its review record
here. The status in the parent metadata remains draft. The checklist tracks
integration commits. Local validation is recorded independently.

## Task 1.1 - Identify the applications

1. Record the working revisions, dirty path inventory and observable reference
   behavior before introducing the candidate. Keep the original source in
   its working tree. Run the historical clients with the native B2 reporter.
2. Classify every historical declaration in [migration.csv](migration.csv),
   and index the old examples and specializations. Run
   `python3 migration-check.py --symbols PATH_TO_SYMBOLS --fixtures PATH_TO_EXAMPLE_INPUTS`.
   Expect 315 declarations, 21 examples and 31 structural groups. Follow
   [migration.md](migration.md) to compare clients with matching inputs.
3. Acquire fixtures separately according to [profiles.md](profiles.md).
   Reuse public vectors only. Keep the large corpora outside this change.

## Task 1.2 - Select extension points

1. Read [boost-design.csv](boost-design.csv), the linked, sparse, sequence
   and multiproof matrices and [linked-contract.md](linked-contract.md).
   Node-based clients can bind public hooks and value traits. Implicit
   positions have no record to attach. Use a borrowed table when identities
   are indices. Use an ordinal lookup when records can be missing.
2. Check permutations, repeated options, unsupported count types and
   weak callback signatures in the linked, sparse, frontier and contract
   programs. Successful type tests compile. Rejected operations fail in
   dependent requirements. Retain the release and failure controls separately.

## Task 2.1 - Commit keyed assets

1. Start with [sparse-contracts.md](sparse-contracts.md) and
   [the asset consumer](source/example/intrusive/examples/mssmt/mssmt.cpp). Bind initially empty
   slots with separate access, bit, key, branch and empty options using
   [sparse.hpp](source/include/webcpp/intrusive/sparse.hpp).
2. Exercise layout substitution, 256 decisions, absence, replacement,
   checked sum and canonical compression. Compare all root bytes and sums.
   The two-key example must print the two distinct roots in
   [mssmt.expected](source/example/intrusive/examples/mssmt/mssmt.expected), each with sum eight.
3. Exercise exact and longest matching prefixes in radix_test against the
   deterministic map oracle. Exercise incremental path failures before
   recording new roots. Compare native sparse inputs with the pinned corpus.

## Task 2.2 - Link records and adapt graph access

1. Define two memberships in [linked_mls.cpp](source/example/intrusive/examples/mls/linked_mls.cpp).
   Resolve the hook, value traits and size options in linked_tree.hpp.
   Test identity, right-only children, unlinking, and end-iterator stability.
2. Exercise incidence, parallel edges, exterior maps, one-visit and
   per-occurrence semantics in graph.hpp and graph_walk.hpp. Validate
   Boost.Graph clients and projections in the graph test family. Check
   [the output](source/example/intrusive/examples/mls/linked_mls.expected) and the extra queue
   and projection controls in [controls](controls).
3. Check the waiting, paused, completed and failed states against
   [navigation-contracts.md](navigation-contracts.md) and cursor_test.cpp.

## Task 2.3 - Build, authenticate and change ordered inputs

1. Follow [sequence-contracts.md](sequence-contracts.md). Bind free-standing
   frontier operations to caller slots, then reproduce the Bitcoin and
   BitTorrent programs under source/example. Expect the 32-byte values in
   their .expected files, including the piece layer length of 96 bytes.
2. Use [multiproof-contracts.md](multiproof-contracts.md) to test covers,
   extraction, normalization, merging and conflicting records. Check all
   255 nonempty subsets of eight leaves. Verify log prefix and subtree
   fixtures through the independent sequence consumer.
3. Confirm [dense-contracts.md](dense-contracts.md) with both layouts.
   Count one parent per affected level and check recovery after failure.
   Test cache domains and snapshot generations before and after collection.

## Task 2.4 - Reduce public nodes and update forests

1. Use [reduction-contracts.md](reduction-contracts.md), geometry.hpp and
   fold.hpp. Verify the blank public subtree under the MLS adapter and
   independently verify the script tree and tweak hash under BIP 341.
   Neither computation needs a new digest implementation.
2. Apply the instructions in [mls-results.md](mls-results.md) and check the
   calculated extension bytes independently of the expected post-state.
3. Check [forest-contracts.md](forest-contracts.md). Preserve the historical
   leaf count on deletion. Authenticate old peaks and retained witnesses,
   perform carries and verify the result. Check the separate postorder
   controls in mmr_test.cpp. The expected demonstration output is
   [utreexo.expected](source/example/intrusive/examples/utreexo/utreexo.expected).

## Task 3.1 - Rebuild the candidate

1. In a disposable configured WebCPP checkout, expose source as
   `libs/intrusive`. Use the B2 and reporter commands in [the runbook](validation.md).
   Check 63 isolated includes, 53 programs in both modes and 31 examples
   in each lane. Run isolation, comparison and pinned-corpus checks separately.
2. Inspect the machine-readable report, the gcov tables and the source hash
   inventory. Preserve any failing assertion and add a regression test before
   a correction. Rebuild the changed translation units.

## Task 3.2 - Explain the measurements

1. Render the [guide](source/doc/intrusive.adoc) and the reference. Validate
   tagged excerpts with review_examples.py and the B2 comparison tests.
2. Run the six release benchmarks in correctness mode first. Check
   [benchmarks.md](benchmarks.md) and [navigation-benchmarks.md](navigation-benchmarks.md)
   for input generation and measurement limitations. Compare matching roots
   and operation counts before comparing timing.

## Task 3.3 - Submit for a maintainer decision

1. Review [STATUS.md](STATUS.md), the coverage records and explicit gaps.
   Verify that no previous checkout was replaced. Prepare an independent
   import from source only after review.
2. The maintainer controls the decision, repository, release mapping and
   pins. Leave the ownership phase and retirement out of this draft.

## Task 3.4 - Independent algorithms

1. Specify ALG and PUB. Reject accidental dependencies on storage types.
2. Exercise read-only and writable external clients before separating bodies.
3. Review every free operation and classify storage and algorithm responsibilities.
4. Re-run the registered targets, release control, examples and documentation.

## Task 3.5

Check FRC, MRK and COST against the frontier contracts, profile consumers,
structural-only builds, measured controls and the family decision matrix.
Review the optional provider dependency before integration.

## Task 3.6 - Enforce the protocol boundary

Build every public header with Config and Boost alone. Compile the
executable [profile examples](source/example) using only their local adapters
and the public digest API. Check the installed paths and the individual
interoperability inputs in [the review](acceptance-review.md).

## Task 3.7 - Accept Intrusive on its own terms

1. Preserve the combined contract and separate pending ownership and retirement from the Intrusive decision. Bind the inherited table to the 150 tree and 120 integration source rows.
2. Audit assertions against the migrated clients. Separate historical evidence and keep unresolved clauses visible. Check failure on dropped, duplicated or mismatched records.
3. Repeat the five profiles and verify all active examples as external clients of an isolated prefix. Exercise the same contracts on different caller representations.
4. Reconcile the results with the B2 lanes and the supplemental checks. A local review verdict cannot accept the proposal, integrate a library or authorize removal of the historical implementation.

## Task 3.8 - Check the example boundary

1. Follow the [example map](source/example/README.md). Confirm that no
   protocol header, namespace or target ships with the structural library.
2. For EXM-001, check [staged clients](install-check.md) before adding any
   files from the example tree. Neither public include path exposes helpers.
3. For EXM-002, compile each helper alone, then run the programs with the
   minimum required files. The composition selects three constructions.
4. Recheck [external cases](profiles.md) in both exception modes. Confirm
   the actual compiler inputs, including local fixture paths.

## Task 3.9 - Select a tree and verify the resulting program

1. Check [the tree contracts](tree-contracts.md) against the new TRE scenarios.
   Use dependent negative tests for invalid combinations and test the unqualified
   element sequence of every configured type against its documented size.
2. Build the tree_test target in both exception modes. Run the independent
   example, regenerate the API reference and check links and sample output.
3. Compare C and C++ against the same archive using [the study](tree-comparison.md).
   Review the separate static and dynamic evidence before drawing conclusions.

## Task 3.10 - Separate layout from storage

1. Specify independent selection and compatibility before adapting the four
   families. Test invalid combinations by substitution and prove type identity.
2. Exercise each family through its existing API, including transaction failures.
   Cross each dense layout with records and columns. Check external arenas.
3. Walk through the selector in the guide. Compare optimized consumers under
   GCC and Clang and retain evidence of differences as well as equalities.

## Task 3.11 - Evaluate trie representations

1. Audit existing slot, path and iteration rules and reproduce the frozen corpus.
2. Specify read and edit capabilities, bit semantics, selection and layout. Run the
   radix differential suite and time the direct controls.
3. Compare terminal and full compression, checkpoints and logical proofs.
4. Check rank, select, burst and hash buckets, LOUDS and static construction.
5. Compare executable examples, portability, memory, coverage and assembly.
   Keep a separate record of the experimental scenarios.

## Task 3.12 - Audit unobserved outcomes

1. Freeze the input headers. Reproduce each commitment regression against the unmodified code.
2. Exercise an incomplete dense view and a separately budgeted 64-bit compact plan.
3. Review ordinal, generation and table bounds, iterator domains and active frame invariants.
4. Rebuild the native coverage sets, compare optimized clients, and reconcile each missing
   source coordinate with its executable test or documented constraint.

## Task 3.13 - Preserve structural semantics across clients

Complete REV-001 through REV-012 in order. Begin with a frozen reproducer, retain
the eight regression cases, then audit other operators. Verify paired children,
record reconciliation, unique-suffix counting and numeric preflight. Run assertion
diagnostics independently of unit and compile-time checks. Compare release code,
then collect new profiles and reconcile remaining decisions.

Review the [twelve cases and results](review12.md) in order. Verify the
[per-trait contract](individual-traits.md) and
[per-overload cases](individual-algorithms.md). Run the inventory's
negative controls to catch drift. Keep the raw profile even when separate
compile-time and boundary checks prove a property.

## Task 3.14 - Check primary elements and ordered growth

Check ELM-001 through ELM-008. Compile the element matrix against each binding,
exercise the position and stored-value APIs with distinct types, verify linked
and projected traversal and call both growth traits directly. Compare optimized
append clients and rerun the registered tests. Keep earlier results dated by
their own input manifests.
Check saved values and references independently of iterator movement, including
reverse traversal and postincrement. Track public member overloads separately
from execution counts of compiler-generated functions.

## Task 3.15 - Review the public iterator interface and current evidence

Check QLT-001 through QLT-007. Replay the original twenty translation units
with the same checks. Count distinct source coordinates and rules, then report
any additional findings separately. Inspect the Boost bases of all custom
iterators in the Clang syntax tree and reject a standalone replacement.
Exercise both exception configurations and verify the full register of
current members. Retain the source coordinates and explanations for uncovered
outcomes. Isolate the protected C and C++ timing run from concurrent builds.
Document the operator contract separately from the optimized code.

## Task 3.16 - Check conversions and full static analysis

Check ANA-001 through ANA-006. Use independent assertions for const lvalues and
temporaries. Test each with a deliberately explicit conversion in a disposable
copy. Check numeric codes, both MMR bases and a high postorder value. Record
the historical LLVM 23 failures separately from the LLVM 24 replay. Analyze every
source under the candidate and a public-header aggregate twice. Keep the
project check set and warning severity. Run functional replays for altered
consumers. Report blocked platforms and outstanding diagnostics.
Exercise readers that modify their coordinates. Verify that the exception
boundary reports failure, then compare the complete client inventory in
both modes. Require the focused and full scans to identify the same LLVM 24
executable. Retain the WebCPP license notice in the generated aggregate.
