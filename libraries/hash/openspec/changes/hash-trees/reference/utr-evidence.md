# Utreexo TDD evidence

Working directory `libs/hash`. All commands used GCC 14.2 with `-std=c++23
-Iinclude -I../config/include -I../secure/include -isystem /workspace/scratch/boost/include`.
The tests used declarations of the forest API and profile. A compile-only run
first found and corrected test-side aggregate initialization. Actual RED
commands compiled and reached the linker.

| Requirements | Test and target | Initial evidence |
| --- | --- | --- |
| UTR-001 to UTR-006, UTR-009, UTR-012 to UTR-014, UTR-016, UTR-017, UTR-019, UTR-020 | `g++ <flags> test/trees_forest_test.cpp -o unit` | exit 1, undefined references to verify_forest_proof, make_forest_proof, update_forest, forest_requirements, update_forest_proof and fixture functions |
| UTR-004 to UTR-006 | `g++ <flags> test/trees_forest_test.cpp -o unit` with frontier comparisons | exit 1, additionally undefined references to basic_frontier::append and peak |
| UTR-007 to UTR-013, UTR-015 to UTR-019 | `g++ <flags> test/interop/utreexo.cpp -o interop` | exit 1, undefined references to the forest reduction, update and fixture functions |

## Native execution

GCC 14.2.0 and Boost 1.93.0, x86-64 Linux, default Boost.Hash2.
The initial implementation passed the offline test and all 47 Rust and
29 Python vectors with exceptions, with `-fno-exceptions` plus
`../../tools/throw_exception.cpp`, and with
`-O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -no-pie`.
LeakSanitizer could not enumerate threads in a traced process. The same
instrumented test run outside tracing passed with leak detection enabled.
The Utreexo example and the four snapshot examples passed exact output
comparisons on the native build.

To reproduce, use the pinned checkouts in [utr-research.md](utr-research.md)
and set `RUSTREEXO`, `PYTREEXO` and `BOOST` (the Boost include directory).
Use Python with hashlib SHA-512/256 support for the independent rebuilds.
The Python driver checks SHA-256 of the selected JSON files before running
any case. The optional pytreexo checkout adds 29 tests, 28 already covered
by Rust. One negative proof in each corpus is expected to return false.

```sh
flags="-std=c++23 -Wall -Wextra -Werror -Iinclude -I../config/include -I../secure/include"
g++ $flags -isystem "$BOOST" test/trees_forest_test.cpp -o /tmp/forest
/tmp/forest
g++ $flags -isystem "$BOOST" test/interop/utreexo.cpp -o /tmp/utreexo
python3 test/interop/utreexo.py /tmp/utreexo "$RUSTREEXO/test_values" "$PYTREEXO/tests"
```

## Differential regression UTR-019

An independent Python implementation recursively rebuilds the entire forest,
omitting erased leaves and collapsing every unary parent. It also determines
the retained members' new coordinates by walking the rebuilt trees from
their roots. Each generated mixed batch uses 1 to 31 historical leaves,
0 to 16 additions and arbitrary subsets for deletion and retention.
The random seed is 0xC0FFEE. Generated case 70 (zero-based) failed at
`check_cache` with no returned proof lengths. Removal of a full peak had
incorrectly promoted a target in a separate incomplete tree. The permanent
`vacant_peak` test reduces this case to three historical leaves. Empty
peaks can move adjacent survivors only when consumed by a carry.

The corrected C++ driver and unit tests passed in GCC 14.2.0, with
warnings as errors. The final differential run reported the following.

```text
No errors detected.
No errors detected.
Checked 47 Rust and 29 Python cases (28 overlap if included) and 512 independent rebuilds
```

The final regression run repeated the 512 generated cases and 76 upstream
cases plus the updated offline unit test with GCC 14.2.0 using
`-O0 -fno-rtti -fno-exceptions -fno-omit-frame-pointer -fsanitize=address,undefined -no-pie`
and `../../tools/throw_exception.cpp`. All passed with leak detection enabled.
The allocation suite's `forest_storage` passed natively on success, short
workspace and an injected backend failure, including a retained proof.
