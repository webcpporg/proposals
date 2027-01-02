# Supplemental checks on existing contracts

This earlier experiment uses the coordinates of its original headers.
See the [coverage review](coverage-review.md) for corrections and fresh measurements.

The original 50 programs still have separate counters. These checks
exercise error propagation and boundaries in the existing implementations
used alongside the experimental families. They do not add rows to the
experimental acceptance annex.

## Sequence, cache and dense tree failures

* Given two leaves, when a reader fails or a parent rejects a carry,
  then the result retains the supplied error and a missing sibling
  does not overwrite the destination.
* Given an aligned two-element reply, when the external sibling fails
  to combine, then the range verifier propagates that error. An invalid
  request fails before the callback runs.
* Given a three-to-four consistency witness, when reconstructing the
  old prefix fails after the right pair was combined, then verification
  reports the error rather than a comparison.
* Given an empty cache entry or a position past the table, when looking
  up, invalidating or erasing, then the entry stays absent.
* Given an external single-slot tree, when using an invalid position
  or asking to reconstruct a dirty leaf without children, then the
  operational traits report errors without publishing a replacement.
  Given a complete dense binding, validation must distinguish a missing
  record from a failed reduction.

A dense writer marks parents dirty on edits. A separate read-only view
can outlive that writer, however. Between calls the owner can supply
incomplete columns. The [new external view test](commitment-regressions.md)
corrects the earlier assumption about line 810. The postorder append precondition (mmr.hpp, line 209) requires
a genuine live prefix of the specified size. The leaf-count guard at
226 would need a table beyond the addressable range on this host.

## How to reproduce the expanded counters

Start with the no-exception GCC unit directory in the
[instrumentation procedure](validation.md#instrumentation). Copy the
unit JSON files to a fresh directory before adding the worked examples.
Build the following ten clients from `controls` in that directory
with identical flags and the exception shim.

* [Prefix and succinct](trie-outcomes.md) clients `trie_edges`,
  `trie_height`, `bucket_extremes`, `dictionary_outcomes`,
  `compressed_outcomes` and `succinct_images`.
* [Forest](forest-outcomes.md) client `forest_outcomes`.
* [Linked sparse and snapshot](sparse-outcomes.md) client `sparse_outcomes`.
* [Geometry and traversal](walk-outcomes.md) client `walk_outcomes`.
* The `sequence_outcomes` consumer documented above.

The platform-specific `succinct_limits`
program is measured separately on wasm32. Each new GCC program must
pass before running `gcov -j -b -c` on its own objects. Run
`python3 -B coverage_report.py DIRECTORY` from this reference directory
over the combined JSON files. Include no application example or sanitizer
data in this union. The totals are recorded in
[gcov-extended.csv](evidence/gcov-extended.csv). New instantiations may
raise the number of measured functions and edges as well as hits.
The [remaining lines](evidence/gcov-unobserved.txt) include every
unobserved statement line in this combined GCC run. The
[wasm32 limits](succinct-limits.md) are counted separately.

## Reading the counters

| Linux GCC 14.2, x86-64, no exceptions | Lines | Function instances | Compiler edges |
| --- | ---: | ---: | ---: |
| Unit programs, all installed headers | 4,228/4,404 | 3,569/3,664 | 9,288/13,270 |
| Same units plus ten controls | 4,387/4,412 | 3,957/4,122 | 10,744/15,970 |
| Added or edited header lines in the expanded run | 1,676/1,681 | 1,514/1,614 | 4,975/7,014 |

The [changed-line counters](evidence/tries-extended.csv) use the same
baseline and procedure as the [original edge client](trie-review.md#independent-edge-client).
Eight previously uninstantiated lines entered the overall measurement.
The new programs exercised 151 of the previous 176 uncovered lines.
Only five of the 25 outstanding lines belong to the edited regions.
Ten belong to walks and geometry, seven to forest and multiproof
invariants, two to dense and postorder trees, one to snapshot generations
and five to the succinct limits. The explanations in the linked reports
are open to review. These figures say nothing about uninstantiated
templates or the coverage of a different compiler.
