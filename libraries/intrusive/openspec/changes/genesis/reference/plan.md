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
   Check 55 isolated includes, 42 programs in both modes and twelve examples
   in each lane. Run isolation, comparison and pinned-corpus checks separately.
2. Inspect the machine-readable report, the gcov tables and the source hash
   inventory. Preserve any failing assertion and add a regression test before
   a correction. Rebuild the changed translation units.

## Task 3.2 - Explain the measurements

1. Render the [guide](source/doc/intrusive.adoc) and the reference. Validate
   tagged excerpts with review_examples.py and the B2 comparison tests.
2. Run the three release benchmarks in correctness mode first. Check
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
