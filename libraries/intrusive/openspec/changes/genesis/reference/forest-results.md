# External forest and persistent tree checks

The scope of forest-coverage.csv is the native GCC 14.2 profile.
Its 100 initial rows represent 50 scenario IDs, each checked with exceptions
on and off. See the separate project lane report for platform execution.
The profile driver logs identify each compiled C++ source by SHA-256.
Two identical inputs in separate sources are not independent cases.

## Consumer-first controls

The historical GCC 14.2 C++23 -O2 sparse and forest controls are described
in sparse-contracts.md and forest-contracts.md. After the independent new
contracts and test consumers, the initial compile commands used
`g++ -std=c++23 -O2 -Wall -Wextra -Werror -Iinclude -fsyntax-only` plus
the project include paths for Boost, WebCPP hash, config and secure.

| Scope | Initial consumer | First failing include before implementation |
| --- | --- | --- |
| MSM-001 through MSM-020 | test/sparse_test.cpp, test/interop/sparse.cpp | webcpp/intrusive/sparse.hpp |
| UTR-001 through UTR-020 | test/forest_test.cpp, test/interop/forest.cpp | webcpp/intrusive/forest.hpp |
| TOP-FOR-001 through TOP-FOR-006 | test/mmr_test.cpp | webcpp/intrusive/mmr.hpp |
| TOP-FOR-007 through TOP-FOR-009 | test/snapshot_test.cpp | webcpp/intrusive/snapshot.hpp |

These were missing public APIs. This records compilation RED at the family
level only. No separate algorithm-specific failure is claimed for later
regression tests. The new forest driver subsequently checked all retained
positions against expected data and authenticated every regenerated proof
against the resulting stump. TOP-FOR-010 adds a dedicated materialization
and promotion regression in forest_test.cpp. It was added to the green
family, as were additional key-orientation and allocation checks.

## Differential and external cases

Run run_profiles.py with the same fixture layout as sparse-results.md.
Use `utr/rustreexo/test_values` from mit-dci/rustreexo at
b73cbac1f425f0e849faa279982ef4f5ec9f3754 (MIT or Apache-2.0) and
`utr/pytreexo/tests` from utreexo/pytreexo at
dda2e12a58023b829c22af34c06776adb1c452f6 (MIT).
The retained Python fixture reader pins the four JSON files by SHA-256.
It exercises 47 Rust and 29 Python cases, of which 28 overlap. Its
independent Python oracle reconstructs a separate nested tree, discards
unary paths and derives positions and roots for 512 additional changes
using seed 0xC0FFEE. The C++ client performed all cryptographic operations
on candidate values. Cases covered four insertion records, thirteen proof
records including one expected mismatch, fourteen deletions, eight full
update traces and eight retained-proof updates from the Rust suite.
No UTXO encoding, undo log or disk format compatibility is claimed.

## Units, sanitizers and performance

The native unit transcript is forest-tests.log. Compile
`source/test/{forest,sparse,mmr,snapshot,sparse_allocation}_test.cpp`
individually, using the include paths above, -O2 and the same C++23
warnings. For the second run add -fno-exceptions -fno-rtti and link
WebCPP's tools/throw_exception.cpp. The first pass covered the four
families. The second pair of runs included the additional orientation
and ordinary new/delete instrumentation for all four families.

Earlier GCC sanitizer passes used -O1 -g -fno-omit-frame-pointer -no-pie
-fsanitize=address,undefined on the sparse and forest profile examples,
original new unit cases and full external drivers. The forest run also
used -fno-exceptions -fno-rtti. All finished without sanitizer findings.
Later orientation and allocation coverage is reported as normal units only.
The stage included a native time and storage comparison for sparse editing
in sparse-benchmark.csv, with methodology in sparse-results.md.
