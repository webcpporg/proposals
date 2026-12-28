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
