# Adapting existing applications to caller-managed structures

This crosswalk identifies behaviors and example inputs by stable review ID.
Public consumers only need the structural headers listed below. Digest
algorithms, byte order and unpaired child rules are choices at the call site.

## Carrying an ordered state

Use the [Bitcoin construction](source/example/intrusive/examples/bitcoin/bitcoin_frontier.cpp) for a
bound reduction. The original accumulator's policy and storage now meet
in a single exclusive binding. Where a draft client specialized the table
selector, change its name from frontier_traits to frontier_access.
frontier_traits is now the option for the reduction rules. A plain
frontier still accepts explicit parent and closing callbacks.

## Reading and reproducing the inventory

* [Declaration map](migration.csv) classifies 315 declarations. Each row
  carries an ordinal, basename, line, spelling and a digest of its target
  list. Check the candidate file, test and ownership obligation separately.
* [Example inventory](legacy-examples.csv) identifies 21 earlier inputs by
  topic and ID. Sixteen have a related current program. Five have a test
  covering the behavior. An input digest never counts as a successful run.
* [Specialization inventory](specialization.csv) separates types, views,
  adapters, evaluated alternatives and operations outside this proposal.

A mapped declaration has a direct counterpart. Composition uses several
operations. An adapter belongs to the caller. A partial entry identifies a
remaining obligation. A deferred entry has no current destination.

Run `python3 -B migration-check.py` in this directory. The optional
`--symbols FILE` and `--fixtures DIR` arguments compare the original
declaration manifest, program digests and their adjacent expected outputs.
The report stores no paths to retired clients.

## Choosing includes

Use [algorithm.hpp](source/include/webcpp/intrusive/algorithm.hpp) to
import all algorithms independently. For a single family, use the specific
path in [the inventory](algorithms.md). In particular, an existing table
can provide the required operations or expose a subobject through
frontier_access. [The external Bitcoin example](source/example/intrusive/examples/bitcoin/external_frontier.cpp)
uses this interface without binding any WebCPP container.

## Ownership and behavior by family

All new header names in the table are relative to `webcpp/intrusive/` except the example adapters. Tests are relative to `source/test/`. Structural errors belong to `webcpp.intrusive`. A callback may return a different category.

| Old header and operation | Candidate header and client API | Policy and lifetime | Error or absence | Related test |
|---|---|---|---|---|
| concepts.hpp, ordered_policy | frontier_traits.hpp, ordered_parent | Client supplies a callable for child height and two ordered commitments | Constraint failure or provider error | frontier.cpp |
| frontier.hpp, basic_frontier and compute_root | frontier.hpp and algorithm/compute_root.hpp, frontier and compute_root | Borrow exclusive optional slots. Keep them stable through peak iteration | Capacity or counter overflow | frontier.cpp |
| accumulator.hpp, basic_accumulator | algorithm/append.hpp and algorithm/root.hpp, append_range and root | Client retains operations and storage between batches | Accepted prefix survives a later append failure | frontier.cpp |
| topology.hpp, topology | geometry.hpp, perfect_tree | Value geometry. Keep paired path steps in child-to-root order | Invalid shape or empty optional | geometry_test.cpp |
| hash_tree.hpp, basic_hash_tree and hash_tree_view | dense.hpp, dense_tree::bind and dense_view | Client slots outlive views. Use the same domain for equivalent snapshots | Invalid parameters, missing node or inconsistent commitment | dense_test.cpp |
| cache.hpp, basic_hash_cache | cache.hpp, hash_cache | Caller assigns physical slots and context stamps | Inspect state for dirty, missing or incompatible data | cache_test.cpp |
| fold.hpp, fold_hashes | algorithm/fold_hashes.hpp, fold_hashes | Borrow empty frames and ordered child lookup. Keep sink data independently | Cycle, depth limit or first callback error | fold_test.cpp |
| proof.hpp, proof_view and basic_proof | algorithm/sequence.hpp, verify_inclusion | Client holds exact sibling extent and leaf index | False or malformed proof | sequence.cpp |
| proof.hpp, multiproof_view | algorithm/multiproof.hpp, multiproof_view | Keep target and sibling spans and domain consistent | Conflict or invalid parameters | multiproof.cpp |
| consistency.hpp, verify_consistency | algorithm/consistency.hpp, verify_consistency | Client supplies two trusted log anchors and interval parent rule | False or invalid prefix | consistency.cpp |
| forest.hpp, forest_snapshot and forest_update | algorithm/forest.hpp, forest_stump and forest_change | Value peaks and borrowed change records. Copy needed records before scratch reuse | Invalid target, conflict or insufficient space | forest_test.cpp |
| policies.hpp, hash_pieces | example/intrusive/examples/support/digest.hpp, webcpp::intrusive::examples::support::digest | Example streams bytes via the selected public hasher | Original provider error | digest_test.cpp |
| sparse.hpp, basic_sparse_tree | sparse.hpp, sparse_tree | Exclusive arena and independent empty, path and parent operations. Keep the arena and table alive | Binding status, overflow or callback error | sparse_test.cpp |

A perfect shape includes virtual positions. `dense_view::contains` asks whether a position covers a real leaf. `find` needs a readable value. A dirty slot can still hold an old value. A blank MLS leaf is a real position with a position-sensitive encoding. An all-zero digest can be a legitimate input. Preserve these distinctions when moving data into a cache.

Use `fold_hashes` with a subtree root for the requested `compute_subtree` operation. The query returns a child, successful exhaustion or an error at each ordinal. Initialize state once per occurrence, add each completed child, finish the current state and emit the result. A shared child can be visited more than once. A sink failure can leave a completed output prefix. The dense edit path marks affected ancestors. Separate arbitrary `recompute_subtree`, `prune` and standalone path invalidation still require review. Requests called `validate`, `make_proof` and `verify` refer to structure-specific operations in the map. Choose the proof contract by claim type.

## Bitcoin example

[bitcoin.cpp](source/example/intrusive/examples/bitcoin/bitcoin.cpp) binds the application to ordered
transaction commitments. The caller supplies transaction identifiers in
their internal byte order, optional storage and rules for the final sibling.
[bitcoin_frontier.cpp](source/example/intrusive/examples/bitcoin/bitcoin_frontier.cpp) also shows
rule selection and projections. Both programs check errors before reading
the resulting commitment.

Five little-endian integers 1 through 5 use three slots, leave two peaks and give raw root `2740649f88688e32e5e55053398a26bdb9900d6c4f82f5015f80c0775d20e9e7`.

## Same-input comparisons

[The program review](review_examples.py) executes all current programs
against their checked outputs. It separately compares four expected digest
values in three applications with the values confirmed in the original
fixtures. Only current programs run in this check.

- The BEP 52 fixture retains the 65,537-byte file, 32 KiB pieces and the
  three published piece roots. The external version supplies its own
  partial-root slots and a separate padded base layer.
- [The BIP 341 example](source/example/intrusive/examples/bitcoin/taproot.cpp) accepts
  one child at a time into a two-element state, then sorts each completed
  pair in the profile. The wallet vector binds the grouping. Reversing
  the two siblings at either branch preserves both the script root and
  the tweak digest. Neither output verifies a signature.
- The asset example retains its two-key BranchV1 root and now shows
  BranchV0 as well. See below for the split of responsibilities.

## MS-SMT example

The [two-key client](source/example/intrusive/examples/mssmt/mssmt.cpp) separates address bits,
the empty table, leaf preparation, branch arithmetic and external storage.
These are decisions for the application. The structural algorithms know
only the operations provided by the caller.

1. In `select` separate the asset address from the projected sum commitment. `boost::intrusive::key_of_value<extract_key>` obtains the address. `sparse_storage<columns>` selects separate optional values and 16-bit link pairs. A slot index identifies storage. An address identifies a logical path. No hook conversion is required.
2. In `bind` reserve at most 513 slots for two keys of depth 256. Reserve the greatest index for absence. The application owns both vectors, the workspace of 257 frames and the 257 canonical empty commitments. Keep them at stable addresses while borrowed. Check the sizing result and then `status()` before use. For interleaved versions use independent mutable arenas.
3. `zero_table` reads the empty commitment for a height. `branch` selects V0 or V1. The former hashes both child digests and the checked total. The latter commits each child with its own sum and preserves the canonical empty chain. Occupied zero-sum children need their actual commitment. `lsb_path<256>` consumes the low bit of byte zero first in either profile.
4. In `insert` hash the bytes of `left` and `right` with unsigned big-endian sums 3 and 5. Use all-zero address bytes and an address beginning with 1. Project `asset_record::value` on insertion. Read the root separately. The [expected output](source/example/intrusive/examples/mssmt/mssmt.expected) gives total 8 under both versions and distinct digests.
5. In `proof` check the occupancy reported by `prove`. Verify inclusion for the first address and absence for an address beginning with 2. A remote verifier must supply its own trusted commitment, including the sum. Replacing the left sum with the maximum unsigned value would overflow when combined with 5. Check that the prior root survives.
6. Use `erase` for deletion and `insert_or_assign` for replacement. [Sparse tests](source/test/sparse_test.cpp) complement the example. Keep the encoded wire format in the client. The structural compression and expansion operations handle logical siblings. Revalidate canonical wire lengths and bitmap order separately.

## Error translation and migration gates

| Historical meaning | Candidate interpretation |
|---|---|
| Public hash errors 1 through 9 | Preserve their original hash category and number when returned by the backend. Never translate a backend failure into a zero root or false. |
| Output too small for a witness or arena | Structural `insufficient_capacity`. Preserve the provider output-size error for a digest buffer. |
| Input too long used for an overflowing asset sum | Structural `overflow` for the sum. Preserve actual digest input errors. |
| Invalid shape, malformed proof, conflicting claims | Inspect `invalid_parameters`, `invalid_state` or `conflict` from the selected operation. A well-formed mismatch returns successful false. |
| Missing, pending or stale data | Check the view, cache state or lookup result. An unresolved link needs client resolution. Successful ordinal exhaustion ends a child list. |
| Foreign owner, duplicate link or active ancestor | Handle `wrong_owner`, `already_linked` or `cycle` before publishing a change. |

A historical forest update owned `next` and borrowed `removed`, `added` and `destroyed`. The candidate owns `after` and borrows `cells`. Keep the original count for comparison, inspect each flag separately and materialize needed records before another transition. Historical counts stay below 2^63. The candidate uses 64 physical optionals with at most 63 active peak positions.

The byte-oriented digest example does not establish equivalence for segment-sensitive algorithms. The digest observer in source/test/digest_test.cpp checks one update for every field, including an empty field. A list with no fields produces no update. Tuple-based profiles still require separate fixtures. Validate the historical fixtures, memory bounds, operation traces, error behavior, installation boundaries and removal tests independently before retiring any historical entry. Comparisons with an owning model are deferred to its own approved phase.
