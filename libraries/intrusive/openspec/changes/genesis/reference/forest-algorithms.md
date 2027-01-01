# Forest algorithms and materialized mountains

## Acceptance before extraction

A caller with a postorder table, a range of records and disjoint scratch storage
must be able to derive a stump, prove two claims in distinct peaks and verify a
candidate deletion using the algorithm headers alone. Each projected element is
read once. A failing carry preserves the last successful prefix.

The first GCC 14 C++23 run of `test/algorithm_forest.cpp` with `-fno-exceptions
-fsyntax-only` failed at line 7 because `webcpp/intrusive/algorithm/forest.hpp`
was missing. Replacing `intrusive/algorithm/` by `intrusive/` in the input to
the compiler, without editing the test, reached the API and failed at line 34
with `append_forest_range is not a member of wi`. These checks preceded all
header changes. The existing single-leaf function remains the compatibility
baseline.

## Dependency direction

* `algorithm/forest.hpp` defines the row address, stump snapshot, witness, cell
  and change records. It owns the row conversion, scratch sizing, append,
  generation, verification and candidate-update algorithms. A stump stores a
  historical count and ordered optional peaks. It carries no arena binding,
  lookup strategy or parent implementation.
* `algorithm/mmr.hpp` adds postorder numbering, decoding and common ancestry.
  It uses the same positions and historical bound. Neither algorithm header
  needs a concrete tree, MMR object or hash provider.
* `forest.hpp` forwards to the standalone algorithms for existing callers.
  `mmr.hpp` retains `mmr<T>`, borrowed peak references, iteration and staged
  append. Only the binding can publish its length and destroy a failed tail.
  The old includes and all existing function names remain usable.

## Batch append contract

`append_forest_range` accepts either an input iterator and sentinel or a range,
followed by the ordered parent operation and an optional projection. A separate
name keeps a digest represented by a fixed array unambiguous as a single leaf
of `append_forest`. Both overloads reuse the same single-leaf carry. They visit
each attempted leaf once, permit heterogeneous sentinels and do not retain
references. Input must be disjoint from the stump. A failed carry leaves prior
successful appends in place. Use a candidate copy to obtain all-or-nothing
publication for a batch. For n successful appends from a valid prefix with p
peaks, there are at most n + p carries and p is at most 63. Auxiliary storage
does not depend on the range length.

## Independent check

The six-leaf client uses the ordered operation 10 times the left child plus the
right child. Its manually computed ten-entry postorder table supplies exactly
three missing siblings for two unsorted claims. The expected peaks are 154 and
56 before removal, 44 and 5 after removal. Altering a sibling yields a mismatch.
The client also rejects an incompatible projection at compile time, retries a
failed carry, tests the historical bound and checks both numbering conventions.

GCC 14, C++23, `-fno-exceptions -Wall -Wextra -Wpedantic -Werror` compiled and
ran `algorithm_forest.cpp`, `forest_test.cpp` and `mmr_test.cpp` sequentially.
All three reported no errors. WASI SDK clang-format passed on these four
headers and the new client. The targeted clang-tidy run on the new client
with the superproject configuration, `--target=wasm32-wasip2` and
`-fno-exceptions` reported no findings in the client or algorithm headers.
Static analysis does not count as a WASI execution.
