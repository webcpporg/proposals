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
because its default is WebAssembly. The coverage inputs are GCC 14.2.0
`-O0 --coverage` builds of trees, trees_profiles, trees_sparse, trees_forest,
trees_mssmt, trees_mls, trees_fold and trees_frontier. Run the programs and
then run `gcov -b -j *.gcno` in their coverage directory. Set REF to this
reference directory and COV to the directory with the compressed JSON.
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
