# Source coverage of the prefix families

This earlier experiment uses the coordinates of its original headers.
See the [coverage review](coverage-review.md) for corrections and fresh measurements.

The target is every reachable source outcome, including failure results.
Line execution cannot establish this. A missing outcome needs a test or
a documented reason, even when the aggregate exceeds a numeric floor.

Given the nine family tests and the separate edge, height and bucket
controls, when instrumented with Clang source mapping, record both
directions of each condition in the six implementation headers. Keep
the native compiler report separate from gcov and from the wasm32 limits
consumer. A run fails if a client fails, a profile is missing, or the
report omits a selected header. This is a focused diagnostic, not a
replacement for the full suite or an acceptance waiver.

## SUC-004, SUC-005 and SUC-008 small images

* Given an ordered tree with at most five nodes, when the parent index
  of every non-root node is enumerated, then a nondecreasing sequence
  of earlier parents must encode exactly the valid degree words. Assign
  increasing byte labels so sibling order cannot affect the comparison.
* Given every possible degree word of that length, terminal mask and
  record count, when binding external columns, then validity must agree
  with that independent set and the terminal rules. The empty root is
  the one permitted leaf without a record. Every accepted image must
  preserve the record mapping through reverse and forward lookup.
* Given a dictionary spanning two words, when an optional rank column
  has just one word or an offset column is one entry short, then building
  must reject the buffers and preserve their contents.
* Given a compressed terminal, when recovering it into a short buffer
  or searching beyond the tail, then no partial key is written or returned.

## PFX, BKT and CMP additional checks

* Given an invalid prefix length, a truncated column or an empty arena,
  lookup and erase must leave a valid record available. Forward cursor
  copies have independent positions. Decrementing a nonempty node end
  finds the last occupied slot.
* Given buckets sharing a record address, splitting with a short arena
  must preserve the original entry. A missing child and an ordered lower
  bound at another record are both misses. Distinct positions remain
  distinct when records alias. Erasing the last child keeps a parent key.
* Given a trie with holes in both the node and the checkpoint arena, an
  undersized shadow must fail without publication. A successful batch
  preserves reusable holes. Dirty or incomplete columns fail at binding.

## Reproduction

Use a matching native Clang, `llvm-profdata`, `llvm-cov` and profile
runtime on x86-64 Linux. This run used Clang 24.0.0git with libstdc++
and Boost 1.93, C++23, `-O0 -fno-exceptions`. From the reference directory
set `WEBROOT` to the superproject, `BOOST_INCLUDE` to the Boost include
directory and `PROFILE_RT` to the Clang profile archive. Run the following.

```sh
python3 -B controls/trie_outcomes_test.py
bash controls/trie_outcomes.sh /tmp/fresh-trie-outcomes
```

Export each executable with its own profile. Merging the binaries before
export can give a profile mismatch for same-named translation-unit-local
functions. Combine the exports by header, start line and column and end
line and column. Record the two counter sums for each expression. The
review asks whether each sum is positive. Neither the sums nor their
ratios estimate workload frequencies. This grouping cannot establish
coverage of every specialization. Keep a range even when both counts
are zero. There are no line exclusions. The [raw outcomes](evidence/trie-outcomes.csv)
give the location of every expression. The [run record](evidence/trie-outcomes.log)
identifies the sources and checksums.

## Reading the missing outcomes

The comparison keeps the same six headers. The first column includes
nine test programs, `trie_edges`, `trie_height` and `bucket_extremes`.
The last column adds `dictionary_outcomes`, `compressed_outcomes` and
`succinct_images`. Each cell counts true and false observations by
source position, including miss-only entries. The [first export](evidence/trie-outcomes-before.csv)
allows a direct comparison with the expanded run.

| Header | First | Expanded |
| --- | ---: | ---: |
| `algorithm/prefix.hpp` | 31/32 | 32/32 |
| `bit_vector.hpp` | 86/86 | 86/86 |
| `bucket_tree.hpp` | 195/206 | 201/206 |
| `compressed_sparse.hpp` | 236/240 | 240/240 |
| `radix.hpp` | 152/162 | 159/162 |
| `succinct.hpp` | 239/256 | 249/256 |
| Total | 939/982 | 967/982 |

### Fifteen unobserved directions on native Clang

| Header | Line and column | Missing | Analysis |
| --- | --- | --- | --- |
| `bucket_tree.hpp` | 267:20 | true | `room` checks capacity before creating a root, a child or a split. Each has a positive total node count. |
| `bucket_tree.hpp` | 411:20 | false | The loop condition is the literal `true`. A return leaves this loop. |
| `bucket_tree.hpp` | 680:43 | true | The packed link stride is a constexpr choice. Both one-link and 256-link layouts have tests. |
| `bucket_tree.hpp` | 682:13 | true | The constexpr limit compares index and size widths. Narrow indices are tested, including a 16-bit boundary. |
| `bucket_tree.hpp` | 691:40 | false | This operand depends only on the bucket limit and entry size. Successful ordinary sizing and overflow of the oversized configuration are checked separately. |
| `radix.hpp` | 735:16 | false | The rightmost descent breaks at an occupied leaf. Decrement of the end of an empty sequence is outside the iterator contract. |
| `radix.hpp` | 827:32 | false | A decrementable record position has a preceding record. Reaching the sentinel first would require decrementing the beginning or an inconsistent tree. |
| `radix.hpp` | 1002:74 | false | The comparison contract requires the same query. Distinct owners at an equal non-end position violate it. |
| `succinct.hpp` | 223:17, 261:24 | true | The label cap and its propagation are checked by the plain wasm32 walk in L3. |
| `succinct.hpp` | 290:13 | true | A valid descriptor array cannot span this extent on the tested address models. L5 checks the numeric workspace boundary independently. |
| `succinct.hpp` | 299:17 | true | L1 exceeds the aggregate byte count in wasm32 using overlapping windows. |
| `succinct.hpp` | 474:12 | false | Reaching the last node requires at least E edges for E labels. More than E was rejected when parsing each degree. |
| `succinct.hpp` | 613:16 | false | Literal `while (true)`. Leaving the loop does not evaluate this expression to false. |
| `succinct.hpp` | 836:13 | true | L4 binds a real label array at the wasm32 overflow threshold on Node. |

See [the five boundary checks](succinct-limits.md). These analyses explain
the outstanding counters. They do not remove them, establish path coverage
over arbitrary input combinations or certify every client specialization.
