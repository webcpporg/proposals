### Fold and MLS initial failures

With GCC 14.2 and Boost 1.93 in libs/hash, the isolated fold header and its
positive and negative assertions compiled. Instantiating the algorithms
and linking the interoperability driver failed as expected.

```sh
flags="-Wall -Wextra -Werror -std=c++23 -Iinclude -I../config/include -I../secure/include -I/workspace/scratch/boost/include"
g++ $flags test/trees_fold_test.cpp -o /workspace/scratch/mls/fold
g++ $flags test/trees_mls_test.cpp -o /workspace/scratch/mls/mls-test
```

| Requirement | Target and tests | Exit | Initial failure |
| --- | --- | --- | --- |
| GEN-003, GEN-005, GEN-015, GEN-018, GEN-019, GEN-026 | trees_fold, ordered_fold, bounded_fold, failed_fold | 1 | fold_hashes declared but never defined for the test callbacks |
| MLS-001 through MLS-020 | trees_mls, geometry, wire_format, blanks, parent_metadata, tree_math, validate_tree, proposal_case | 1 | Undefined adapter symbols at link including navigation, filtered_path, decode, tree::fold and tree::apply |

An additional constraint regression used a callback taking a mutable
ordinal by reference. Its negative assertion failed before the lookup
argument changed to a value. A lookup cannot alter the frame cursor.

### Verification

On Debian 13 x86-64, GCC 14.2 with Boost 1.93.0 and the default Hash2
backend, both programs completed successfully with warnings promoted to
errors. Both also passed after adding `-fno-exceptions -fno-rtti` and
linking the project's `tools/throw_exception.cpp`. Each configuration ran
the external cases below. Counts describe unique cases across those runs.

| Scenario | Case in trees_mls_test.cpp | Result |
| --- | --- | --- |
| MLS-001 | tree_math | 10 trees, 2,036 positions passed |
| MLS-002, MLS-014 | geometry | Single leaf, eight leaves and two filtered paths passed |
| MLS-003 to MLS-006 | wire_format | Valid and invalid vector forms passed |
| MLS-007, MLS-008, MLS-012 | blanks | Three known answers and suite dispatch passed |
| MLS-009 to MLS-013 | validate_tree | 98 trees, 3,178 node hashes, 3,178 resolutions, 219 SHA-256 blank leaves passed |
| MLS-013, MLS-018, MLS-019 | parent_metadata | Ordered unmerged leaves, selective parent edit and independent sibling and parent hash answers passed |
| MLS-015 to MLS-017, MLS-020 | proposal_case | Two Add, one Update and two Remove proposals passed |

The independent mls-rs corpus added seven root hashes and seven transitions
with serialized before and after trees. Those seven transitions supply
no expected hashes, so the check compares the serialized states and a
rebuild. The one distinct mls_stuff Update also passed. In total, 128
external cases were read from the pinned sources in mls-sources.csv.
All fixture processing uses the C++ implementation. The Python driver checks
input SHA-256 and transports fields over standard input.

From the library directory, after compiling as above, run the following
against local data. Add `--fetch` for a separate first-time download into
an empty directory outside the source tree.

```sh
/workspace/scratch/mls/fold
/workspace/scratch/mls/mls-test
python3 test/trees_mls_vectors.py /workspace/scratch/mls/mls-test /workspace/scratch/mls
```

The test reader accepts the public tree profile of these fixtures, with
basic credentials, at most 1,023 logical nodes and single proposals.
The test owns dynamically sized payloads and cached digests. The generic
fold works with caller-owned frames and a borrowed child view. Credential,
key package and signature authentication remain the responsibility of an
MLS implementation. The ParentHashInput check covers one known answer
with an exclusion set. Validating group membership and complete chains
requires the higher MLS layer.
The external language implementations were read for behavior and fixtures.
No upstream language test runners are counted as executed.

### Memory checks

GEN-027 in `trees_allocation_test.cpp` passed under GCC 14.2 with and
without exceptions using `support/counting.hpp`. The test observed no
additional allocations around these operations on the default backend.

| Case | Operations inside the measured region |
| --- | --- |
| streaming | Hash five precomputed leaves, reject overflowing storage size, handle empty and singleton ranges, stop at a full frontier |
| folding | Sum three external nodes, report a short frame span, propagate a failed writer |
| cache_storage | Insert, reject a full cache, find, invalidate and erase an entry, reject a short materialized store |
| dense_proofs | Build four leaves, compute their parents, generate and verify a proof, test short output, interrupt and retry recomputation |

The allocation counter observes heap calls in these specific regions.
Dynamic fixture parsing and test assertion reporting are outside them.
