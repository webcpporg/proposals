# Native Clang verification

On Debian 13 x86-64, the Clang 23 executable packaged with WASI SDK
listed only wasm32 and wasm64 in its target registry. Its Linux frontend
can inspect C++ declarations. Native code generation failed with
`No available targets are compatible with triple x86_64-unknown-linux-gnu`.
There was no system clang++ in /usr/bin.

The Emscripten SDK's unwrapped Clang 24.0.0git
(f718ebe873411a562ef6e5c27da36d75b7aaec98) also includes x86 code
generation. Its Linux target compiled and linked a C++23 ranges smoke
program as a native ELF binary. The same compiler, libstdc++ 14,
Boost 1.93 and GNU ld compiled the tests below. These direct native runs
are independent of B2 and WebAssembly results. No target pins changed.

The two modes are ordinary C++ exceptions and both exceptions and RTTI
disabled. Each row runs the offline executable with its default options.
The separate downloaded vector suites have their own reports.

| Source | On | Off |
| --- | --- | --- |
| test/trees_allocation_test.cpp | pass | pass |
| test/trees_backends_test.cpp | pass | pass |
| test/trees_concepts_test.cpp | pass | pass |
| test/trees_fold_test.cpp | pass | pass |
| test/trees_forest_test.cpp | pass | pass |
| test/trees_frontier_test.cpp | pass | pass |
| test/trees_mls_test.cpp | pass | pass |
| test/trees_mssmt_test.cpp | pass | pass |
| test/trees_profiles_test.cpp | pass | pass |
| test/trees_sparse_test.cpp | pass | pass |
| test/trees_test.cpp | pass | pass |

All 22 combinations reported zero Boost.Core errors on the recovery run
for hash ff6edd4. Five were rebuilt from the saved commit, including the
two main tests, both frontier tests and the allocation test with exceptions.
The other 17 executables predated the interruption and were run again.
The table refers to that commit, before the follow-up assertions.

## Reproduction

Run the following Bash commands from libs/hash. Set BOOST to the directory
containing boost/version.hpp and BEARSSL to the tree-native-complete
B2 output directory ending in third_party/gcc-14/debug. The backends
test uses the project's existing native BearSSL archives for the matching
exception setting. It compares 256 SHA-256 pairs against Boost.Hash2.

```bash
set -eu
out=$(mktemp -d)
compiler=../../.local/emsdk/upstream/bin/clang++
flags=(-std=c++23 -Wall -Wextra -Werror --target=x86_64-linux-gnu --sysroot=/
       --gcc-toolchain=/usr -Iinclude -I../config/include -I../secure/include
       -isystem "$BOOST")
"$compiler" "${flags[@]}" -fno-exceptions -fno-rtti -c \
  ../../tools/throw_exception.cpp -o "$out/throw.o"
for source in test/trees*_test.cpp; do
  for mode in on off; do
    args=()
    libs=()
    bear_dir=$BEARSSL
    if [[ $mode = off ]]; then
      args+=(-fno-exceptions -fno-rtti)
      libs+=("$out/throw.o")
      bear_dir=$BEARSSL/exception-handling-off
    fi
    if [[ $source = test/trees_backends_test.cpp ]]; then
      args+=(-DWEBCPP_HASH_HAS_BEARSSL=1 -isystem ../../third_party/libs/bearssl/inc)
      libs+=("$bear_dir/link-static/libbearssl.a")
    fi
    "$compiler" "${flags[@]}" --ld-path=/usr/bin/ld "${args[@]}" "$source" \
      "${libs[@]}" -o "$out/check"
    "$out/check"
  done
done
```

## Empty segment regression

The same native Clang procedure at hash
1593487538738b23c9e8fa1416be825a8e9af143 passed all 22 executions.
This includes the new empty_pieces regression and 256 comparisons
between Hash2 with an empty segment and BearSSL over the same bytes
without the segment. The GCC sanitizer runs are recorded in
[the header report](headers.md#empty-segments-under-sanitizers).

## Source coverage at 1593487

The Clang 24 native run with exceptions used the eleven programs plus
the same three external driver executables and inputs as the GCC
[coverage run](headers.md#coverage-with-the-external-profiles). All
fourteen executables ran successfully, including the MLS vectors.
This is an additional measurement. The GCC report remains separate.

| llvm-cov category | Covered | Total | Percent |
| --- | ---: | ---: | ---: |
| Functions | 190 | 192 | 98.96 |
| Instantiations | 642 | 661 | 97.13 |
| Lines | 2019 | 2109 | 95.73 |
| Regions | 1219 | 1290 | 94.50 |
| Branches | 717 | 815 | 87.98 |

The source branch count is below 90%. These are LLVM source mappings.
The public declaration audit and GCC control flow arcs use different
units. llvm-cov also warned of 153 mappings with mismatched data. Its
-dump option identified zero as the requested function hash in all
153 cases. The 43 distinct matching tree names are all present in
the export. Merging without -sparse gave identical totals with 157
warnings.

To check the warning, a second run used an individual raw profile
per executable, including its own external cases. Merging and
exporting each executable with only its matching profile gave
fourteen exports without warnings. In both sets of exports, keep the
functions whose first filename is under include/webcpp/hash/trees/.
Sum counts by header and mangled name. For each region add its source
coordinates, file indices and kind to the key. For each branch also
keep the true and false directions separate. The independent sums
matched the combined export exactly for all 661 functions and
instantiations, 7,639 region keys and 3,156 branch direction keys.
No keys were missing in either direction. These are intermediate
counts before llvm-cov groups template instantiations in its report.

The SDK did not ship a native profiling archive. Its Emscripten runtime
source produced version 10 raw profiles that llvm-profdata rejected.
A minimal native smoke test passed with version 11 from the matching
LLVM compiler-rt revision f718ebe873411a562ef6e5c27da36d75b7aaec98.
Only the external build directory contained this runtime. Use the
Linux compiler-rt profile archive matching the compiler. Compile each
source with the Clang flags above and -O0 -fprofile-instr-generate
-fcoverage-mapping. Link each object with the native Clang flags,
the matching backend archive where applicable, -Wl,-u,__llvm_profile_runtime
and the profiling archive. Set LLVM_PROFILE_FILE to an absolute path
ending in /%m.profraw in an empty directory before running the programs.

From libs/hash, put the matching LLVM tools on PATH. Set RAW to that
directory and PROGRAMS to the fourteen executables as a Bash array.

```bash
llvm-profdata merge -sparse "$RAW"/*.profraw -o "$RAW/trees.profdata"
objects=()
for binary in "${PROGRAMS[@]}"; do
    objects+=(-object "$binary")
done
llvm-cov report "${objects[@]:1}" -instr-profile="$RAW/trees.profdata" \
    -show-instantiation-summary -sources "$PWD"/include/webcpp/hash/trees/*.hpp
```

## Snapshot reads at 42532bf

Repeating the fourteen-program measurement after adding boundary and
failure tests gave 2,037 of 2,116 lines (96.27%), 193 of 194 functions
(99.48%), 666 of 681 instantiations (97.80%), 1,230 of 1,290 regions
(95.35%) and 744 of 813 source branch directions (91.51%). The earlier
87.98% branch measurement used the preceding source. The independent
GCC branch arc measurement in headers.md counts different events.

The combined profile still produced 158 warnings. To check the totals,
each program ran again with its own profile and object. The isolated
exports produced no warnings. All counts agreed across 681 function
keys, 7,760 region keys and 3,188 branch direction keys before grouping.

## Bounded traversals at 5ef052b

The same fourteen programs and external inputs gave 1,981/2,073 lines
(95.56%), 198/199 functions (99.50%), 728/751 instantiations (96.94%),
1,256/1,321 regions (95.08%) and 753/829 branch directions (90.83%).
LLVM reported 155 functions with mismatched data in the combined
profile. Repeating the isolated export check found no missing keys
or count differences over 751 function keys, 8,821 region keys and
3,606 branch direction keys before grouping.

## Read-only operands and private cursor copies

Native Clang 24 on Linux x86-64 passed eleven programs in each
exception mode. The separate source-coverage run used all fourteen
executables and the complete external profiles described above.

| llvm-cov category | Covered | Total | Percent |
| --- | ---: | ---: | ---: |
| Functions | 202 | 203 | 99.51 |
| Instantiations | 803 | 835 | 96.17 |
| Lines | 2007 | 2096 | 95.75 |
| Regions | 1262 | 1325 | 95.25 |
| Branches | 755 | 829 | 91.07 |

The only function without a Clang counter hit was the constexpr
basic_proof<unsigned int, 3>::capacity at proof.hpp line 94. The
test checks its value in a static assertion and in BOOST_TEST.
GCC recorded execution for that declaration. No call was added to
force a profiling counter. The combined LLVM export warned about
155 mismatched functions. All fourteen individual exports completed
without warnings. The per-function count comparison found no missing
or different counts among 835 function keys, 9,737 region keys or
3,984 branch direction keys before grouping. The independent GCC
arc measurement in [headers.md](headers.md) remains below 90%.
