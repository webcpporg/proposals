# Public tree header verification

GEN-001 and GEN-002. From `libs/hash`, run
`python3 -u test/interop/headers.py "$BOOST"`, where BOOST names the include
directory containing `boost/version.hpp`. The two independently runnable
phases accept `--only headers` and `--only mutations`. Both were run in
the candidate workspace on x86-64 Linux, with GCC 14.2.0 and Boost 1.93.0.

## Include and link checks

All twelve public headers were discovered by scanning include/webcpp/hash,
including the trees umbrella. Each had exactly one entry in a
`webcpp.headers-alone` declaration and included hash/config.hpp first.
No tree header directly included another WebCPP library. Each standalone
unit included its own header twice and no other header. Two additional
units in the same program included the tree headers in opposite order.
The hash umbrella came first in one and last in the other. One unit also
declared an application namespace and 23 common global variable names.
This checks composition on GCC. MSVC's C4459 diagnostic requires its own
platform run. The two linked test programs executed successfully.

| Options | Isolated units | Combined units | Linked | Ran | Strong tree definitions via nm |
| --- | ---: | ---: | --- | --- | ---: |
| -std=c++23 -Wall -Wextra -Werror | 12 | 2 | yes | yes | 0 |
| same, -fno-exceptions and tools/throw_exception.cpp | 12 | 2 | yes | yes | 0 |

## Mutation checks

Each variant uses a temporary include overlay containing only the changed
header. A baseline run for each test must pass. A variant must compile,
execute, return a positive failure code and print a Boost.Core assertion
and a nonzero error summary. The overlay is deleted automatically.
No cryptographic primitive changes. Command
`python3 -u test/interop/headers.py "$BOOST" --only mutations`.

| Behavior changed | Test | Assertion rejecting the variant |
| --- | --- | --- |
| Carry with reversed operands | trees_test.cpp, properties | `*work.root(p) == expected` |
| Keep invalidated cache entry readable | trees_test.cpp, changes | !cache.find(1, {0, 0}) |
| Ignore one extra proof sibling | trees_forest_test.cpp, validation | !trees::verify_forest_proof(state, targets, proof, pending, policy) |
| Increase compressed length by one | trees_sparse_test.cpp, packing | trees::compress_proof(nodes, packed, bits, profile) == 1U |

All three baselines passed and all four variants were rejected on execution.
The observed exit codes in table order were 129, 1, 1 and 1.
A repeat after the final header refactoring yielded the same results.
The failing assertions in this last run appeared at lines 293 and 199
of trees_test.cpp, 115 of trees_forest_test.cpp and 243 of trees_sparse_test.cpp.

## Public surface and native execution

[headers.csv](headers.csv) maps headers to test cases, overloads, concepts,
examples and gaps. The test naming convention is `trees_fold.ordered_fold`
for the function `ordered_fold` in `test/trees_fold_test.cpp`. The targets
column lists intended B2 lanes. Execution evidence for each lane is separate.
[symbols.csv](symbols.csv) lists the individual declarations returned by
Clang for `webcpp::hash::trees`, excluding implementation namespaces,
implicit members and private members.

| Declaration | Count | Evidence |
| --- | ---: | --- |
| Callable overloads, including explicit constructors and operators | 121 | 121 have at least one executed instantiation in GCC coverage |
| Explicitly deleted overloads | 11 | Separate from executable APIs |
| Public class, struct and enum declarations | 21 | Header matrix |
| Concepts | 6 | Positive and negative compile assertions |
| Type aliases | 8 | Header matrix |
| Data members | 35 | Header matrix |
| Constants | 1 | Header matrix |
| Enumerators | 2 | Header matrix |

Each disjoint declaration location counts once. Runtime coverage matches
the header and qualified name, groups instantiations by definition line and
matches overloads in declaration order. A target in the last column means
that at least one specialization ran there. It does not imply all template
arguments, errors or branches ran. Non-callable and deleted declarations
have no runtime target. The test-surface audit is independent of line and
branch coverage.

From `libs/hash`, use Clang 23 and the gcov JSON directory from the matching
checkout. The cloud compiler needed explicit Linux target and sysroot flags
because its default is WebAssembly. The public API check uses all eleven offline tree test
programs built with GCC 14.2.0 at `-O0 --coverage`. Set REF to this
reference directory and COV to the directory containing just the eleven
trees*.gcov.json.gz files from the procedure below.
The supplied output path may point to a temporary file.

```sh
printf '#include <webcpp/hash/trees.hpp>\n' > /tmp/tree-api.cpp
clang++ --target=x86_64-linux-gnu --sysroot=/ --gcc-toolchain=/usr \
  -std=c++23 -Iinclude -I../config/include -I../secure/include -isystem "$BOOST" \
  -fsyntax-only -Xclang -ast-dump=json -Xclang -ast-dump-filter=webcpp::hash::trees \
  /tmp/tree-api.cpp > /tmp/tree-api.json
python3 test/interop/api.py /tmp/tree-api.json "$COV" /tmp/symbols.csv \
  --matrix "$REF/headers.csv" --strict
```

The checker fails on a missing header, a stale symbol list or count, a
missing positive or negative concept assertion, missing coverage input,
or an unconfirmed public callable overload in strict mode. It checks the
source of assertions. The B2 reports provide separate evidence that they
compiled.

## Coverage with the external profiles

The [GCC report](coverage.csv) adds the profiles, Utreexo and sparse
drivers to the eleven programs above. The MLS vector driver runs the same
instrumented executable as the regular MLS test. The declaration audit
in symbols.csv keeps only the eleven registered B2 test program names.
All four external drivers completed. Counts are in STATUS.md and the
protocol reports. Checks of external implementations contribute no
third-party code to the tree header totals.

Run from libs/hash in Bash. Use a new empty output directory. Set BOOST
to the Boost include directory, BEARSSL to the absolute path of the
native static archive built by the trees_backends test with exceptions
enabled, and REF to this directory. Follow test/interop/README.md for
the local fixtures. The MS-SMT and Utreexo directories can be separate
from DATA. All fixture reads are offline.

```bash
set -eu
out=$(mktemp -d)
flags=(-std=c++23 -O0 --coverage -Wall -Wextra -Werror
       -Iinclude -I../config/include -I../secure/include -isystem "$BOOST")
for source in test/trees*_test.cpp
do
    name=$(basename "$source" _test.cpp)
    extra=()
    if [[ "$name" = trees_backends ]]; then
        extra=(-DWEBCPP_HASH_HAS_BEARSSL=1 -isystem ../../third_party/libs/bearssl/inc "$BEARSSL")
    fi
    g++ "${flags[@]}" "$source" "${extra[@]}" -o "$out/$name"
    "$out/$name"
done
python3 test/trees_mls_vectors.py "$out/trees_mls" "$DATA/mls"
for name in profiles utreexo mssmt
do
    g++ "${flags[@]}" "test/interop/$name.cpp" -o "$out/$name"
done
python3 test/interop/profiles.py "$DATA/bitcoin" "$DATA/bep" "$DATA/ct" \
    "$DATA/lt" "$DATA/ana" > "$out/input"
"$out/profiles" < "$out/input"
python3 test/interop/utreexo.py "$out/utreexo" "$UTR/rustreexo/test_values" "$UTR/pytreexo/tests"
python3 test/interop/mssmt.py "$out/mssmt" "$MSM"
(cd "$out" && gcov -b -j *.gcno)
python3 "$REF/coverage.py" "$out" > "$out/coverage.csv"
COV="$out/unit"
mkdir "$COV"
cp "$out"/trees*.gcov.json.gz "$COV/"
```

The measured totals were 1,334 of 1,349 lines, 629 of 646 generated
functions and 3,068 of 5,302 GCC branch arcs. The 98.89% line result
exceeds 95%. The 57.86% raw branch result leaves the 90% reachable
branch goal unproven. All arcs remain in the denominator. GCC marked
1,045 as throw arcs, two of which were taken. Another 1,191 missed
arcs have no throw flag. Each distinct specialization can add its own
arcs even when the public declaration has already been exercised.

The uncovered lines include an incompatible forest update, a failed
recompute coordinate, a failed read of a non-root parent during
validation, read and write errors during snapshot copying,
and checks for inconsistent peak occupancy or a missing sparse slot
value. The latter two protect internal invariants. The ordinary public
operations do not expose setters for corrupting those invariants.
GCC also attributed misses to closing braces in consistency.hpp and
range constructors in topology.hpp. These are retained in the report.
