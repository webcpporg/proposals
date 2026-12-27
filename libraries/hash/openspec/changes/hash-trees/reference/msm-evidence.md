# Sparse validation

From libs/hash run GCC 14.2 in C++23 mode with Boost 1.93 on x86-64 Linux.
The initial checks were run against the declared interfaces. No functional
sparse or protocol implementation was present. The first interop command
used an output name that collided with a research directory. The table
uses only the corrected run.

```sh
g++ -std=c++23 -O2 -Wall -Wextra -Werror -Iinclude -I../secure/include \
    -I../config/include -isystem"$BOOST_ROOT/include" "$source" -o "$program"
```

| Requirements | Source | Target | Initial diagnostic |
|---|---|---|---|
| Sparse contracts, updates, proof operations | test/trees_sparse_test.cpp | trees_sparse | Positive and negative concept assertions accepted. GCC reports sparse constructors, replace, verify and compress used but never defined. |
| MSM-001 through 009, 013 through 017 and 020 | test/trees_mssmt_test.cpp | trees_mssmt | Link fails on policy::parent, leaf, sparse tree and proof definitions. |
| MSM-010 through 012, 015, 018 through 020 | test/interop/mssmt.cpp | mssmt | Link fails on initialize, sparse_storage_size, basic_sparse_tree and proof algorithms. |

The corpus runner requires the precise files in msm-sources.csv beneath
a directory containing the taproot-assets, bips and mssmtrb checkouts.
Only files whose applicable_cases count is positive are required. Python
authenticates the file bytes, decodes the source containers and streams
instructions. The C++ executable computes the commitments, re-generates
the proofs, checks the trusted roots and verifies the decoded witnesses.

```sh
python3 test/interop/mssmt.py "$program" "$corpus"
```

## Observed results

All three executables passed in GCC 14.2.0 C++23 native builds (Linux x86-64,
Boost 1.93, Hash2 SHA-256) with exceptions enabled and with
`-fno-exceptions ../../tools/throw_exception.cpp`. Both builds use the flags
above. The standalone example's stdout matched trees_mssmt.expected.

| Corpus | Root cases | Error cases | Inclusion | Exclusion |
|---|---:|---:|---:|---:|
| Taproot Assets | 4 | 1 | 1,000 | 10 |
| Draft BIP (distinct data only) | 2 | 0 | 0 | 0 |
| mssmtrb | 1 | 0 | 1 | 0 |

Observed runner output in each build

```
No errors detected.
MS-SMT checked 8 cases including 1001 inclusion and 10 exclusion proofs
```

The 1,019 applicable checks include 8 case verdicts and 1,011 individual
proof checks, counted once across configurations. The ten-thousand-leaf
case compares both components of the supplied root, including the sum
21,467,536,808,295. Source file digests and exclusions are in
[msm-sources.csv](msm-sources.csv).

The same tests and corpus passed under GCC with
`-O1 -g -DWEBCPP_TEST_SPARSE_SANITIZER -fsanitize=address,undefined -fno-omit-frame-pointer`.
LeakSanitizer required execution outside the sandbox's ptrace wrapper.
The sanitizer build omits the allocation overrides. The regular sparse
unit test separately counts allocations inside a fixed-storage window.

## Regression sensitivity

Temporary copies of the policy adapter and sparse header were compiled
one change at a time with GCC C++23 against trees_mssmt_test.cpp.
The following counts are failed assertions. All copies were discarded.
No primitive was changed.

| Changed behavior | First failing check | Failures |
|---|---|---:|
| Exchange left and right in path folding | V0 synthetic root | 2 |
| Omit the right sum from the total | V0 synthetic root | 5 |
| Read high bit first | Key direction at bit zero | 21 |
| Accept a trailing byte in the wire adapter | 35-byte all-empty proof | 1 |

Relaxing the adapter's preliminary exact-size check alone left validation
unchanged. The independent bitmap length check in expand_proof still
rejected the extra byte. Limiting the adapter to the first 32 bitmap
bytes as well exposed the intended behavioral change.

The sparse header, tests and demonstration were checked with the project's
clang-format and clang-tidy (wasi-sdk Clang 23.1.0 targeting x86_64 Linux,
project configuration, system Boost includes). The final checks passed.
