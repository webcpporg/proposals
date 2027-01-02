# Forest and multiproof regression cases

This earlier experiment uses the coordinates of its original headers.
See the [coverage review](coverage-review.md) for corrections and fresh measurements.

The independent client in [controls/forest_outcomes.cpp](controls/forest_outcomes.cpp)
supplies fixed commitments and witness positions to the inherited public algorithms.
It uses no internal state injection. Its order-sensitive arithmetic combiner
returns ten times the left value plus the right. The four leaves 1, 2, 3, 4
therefore have parents 12 and 34 and a root of 154. This deliberately
non-injective test operation lets us exercise conflicting disclosures that
individually authenticate. No cryptographic properties are assumed.

## Scenarios

| ID | Given | When | Then |
|---|---|---|---|
| FOR-R01 | A four-leaf forest and claims from two rows | Verify a generated parent earlier in row order than the next claim | The root matches with one supplied sibling. A repeated sibling claim conflicts |
| FOR-R02 | A pair and a proof of its first leaf | Run out of cells at the sibling or parent, change the disclosed sibling, or fail the combiner | Capacity errors, authentication failure, generation conflict and the original callback error stay distinct |
| FOR-R03 | A valid original peak and two independently checked disclosures | Overlay contradictory values or an expanded subtree claimed as a terminal | Both attempts conflict. Exhausting the peak ledger also fails without publication |
| FOR-R04 | The first leaf of a four-leaf forest is removed | Fail only when recombining the surviving leaf 2 with subtree 34, then retry | The original stump stays at 154. The retry yields 54 with the historical count intact |
| FOR-R05 | Four additions and one requested retention | Stage the batch with six or seven cells, repeat or exceed a retention index, or fail an addition | Only the complete valid batch publishes. Its retained leaf 2 has siblings 1 and 34 and authenticates without access to the transaction workspace |
| FOR-R06 | The right peak 3 is removed from a three-leaf forest | Append 4 and retain it | The vacant slot absorbs the carry. The promoted terminal at height one has sibling 12 and authenticates against 124 |
| FOR-R07 | Counts at the sizing and historical limits | Size five groups, exceed the historical count on append, or submit out-of-domain count metadata to the verifier | The small bound is 156 cells. The checks report overflow before evaluating a parent |
| MPR-R01 | A fixed four-leaf cover and a caller-owned destination | Validate empty and internal targets, normalize into short storage or against a stale context, or lose a boundary read | Errors preserve their structural, capacity, context or provider category |
| MPR-R02 | Two valid proofs of 154 | Merge contradictory disclosures for a target or a common boundary, or truncate the destination | Conflicts and capacity failures are distinguished even though each input authenticates |
| MPR-R03 | A pair of disjoint disclosures | Fail a right child, a subsequent expansion or the final merged-root evaluation | Each exact provider error propagates. A fresh merge succeeds |
| MPR-R04 | A change of leaf zero from 1 to 9 | Refresh the proof of leaf six with a missing or misplaced replacement, short scratch or short output, then retry | Each failure is reported. The refreshed proof verifies against 954 and the retained original still verifies against 154 |

## Scope and defensive checks

No test fabricates a span, accesses a private helper, mutates inputs from a
callback or uses a partial output after failure. All buffers are real,
disjoint arrays. An oversized historical count is passed solely to test the
documented overflow rejection at the verification boundary.

The following internal guards cannot be forced by these public operations
on well-formed storage with stable inputs. Keep them visible in line coverage.

* In `algorithm/forest.hpp`, both children in authentication are engaged
  claims, successful reads or successful combinations (line 621). Expanded
  nodes originate in that same authentication step, which inserts both
  children. The overlay coalesces duplicate positions without removing
  their representatives (lines 813 and 828). An addition starts with a
  concrete value. A vacant peak passes it through, and a successful carry
  always stores a value (line 913).
* In `algorithm/multiproof.hpp`, a validated perfect shape cannot have
  just one child (line 196). Every evaluated subtree has an exact cover
  after validation or generation (line 261). A sibling of a merged target
  path is necessarily disclosed by at least one input. The input with a
  target in the opposite child already disclosed this maximal untouched
  subtree (line 623).

## Reproduction and result

From this reference directory set `WEBROOT` to the WebCPP checkout and
`BOOST_INCLUDE` to its Boost headers. Use a fresh directory to avoid
accumulating counters from older runs.

```sh
reference="$PWD"
work=$(mktemp -d)
cd "$work"
g++ -std=c++23 -O0 --coverage -Wall -Wextra -Werror \
    -I"$reference/source/include" -I"$WEBROOT/libs/config/include" \
    -I"$WEBROOT/libs/hash/include" -I"$WEBROOT/libs/secure/include" \
    -isystem "$BOOST_INCLUDE" \
    -c "$reference/controls/forest_outcomes.cpp" -o forest_outcomes.o
g++ -O0 --coverage forest_outcomes.o -o forest_outcomes
./forest_outcomes
gcov -b --json-format forest_outcomes.gcno
```

GCC 14.2.0 and gcov 14.2.0 on Linux x86-64 passed the eleven scenarios
with exceptions enabled. Summing the JSON counts by header and source
line across template instantiations showed 42 of the 46 previously
unobserved lines in `algorithm/forest.hpp` and 21 of 24 in
`algorithm/multiproof.hpp` executed in this client. These are incremental
line observations. They do not measure complete branch or protocol
coverage. The seven remaining lines are explained above.
