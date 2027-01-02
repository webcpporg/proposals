# Diagnostics on the candidate

The [WASI check](trie-review.md#wasi-diagnostics-regression) preserves
the failing probe and its repair. Two negative concept probes had
unused function templates. Direct constant-evaluation checks exercise
the two valid calls. Both negative checks are retained. The follow-up
build used the original warning options.

## Bounds and lifetime

[These 50 runs](evidence/tries-sanitizers.log) use GCC 14.2 on Linux
x86-64, C++23, `-O1 -g0 -Wall -Wextra -Werror -fno-exceptions
-fno-omit-frame-pointer -fsanitize=address,undefined -no-pie`, with
`ASAN_OPTIONS=detect_leaks=1:halt_on_error=1` and
`UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1`. Use the unit sources
in `source/test/Jamfile` with the same include roots and throw shim as in
[validation](validation.md). The revised radix_tree probe was rerun
after the constant-expression change. Its coverage reproduces the
primary and supplemental tables. The [edge control](evidence/trie-edges.log)
is separate. No sanitizer diagnostic was observed.

## First static analysis pass

The extra Clang-Tidy 23.1 sweep used the WebCPP configuration with
`--header-filter='include/webcpp/intrusive|intrusive/examples'`, C++23,
the x86-64 Linux target, system libstdc++ and Boost as a system include.
It includes the three native benchmark sources in addition to the changed
tests and examples. The initial [per-unit table](evidence/tries-tidy.csv) covers
30 translation units, plus a generated include-only unit consisting of
the umbrella and the changed public headers, each included once.
The [findings](evidence/tries-tidy-findings.csv) group equal diagnostics by
file, line, column, check and message. Source paths in messages are relative
to this directory. Do not interpret a green B2 run as a successful lint run.

Twenty-seven translation units and the generated unit had diagnostics treated
as errors. Of 369 distinct observations, 205 are in benchmarks, 114 in examples
and their support headers, 41 in tests and 9 in public headers. This includes
unchanged dependencies. In the public headers, five concern earlier sparse
code and four concern the compressed binding. Two naming diagnostics depend
on the callback type. One concerns const qualification of the acquired cache
position. The [height counterexample](trie-review.md#callback-category-check)
shows why the fourth auto-fix is unsafe. The leading checks across all files
involve const qualification, braces and designated initialization.
The files retain the original observations for review. Their line
numbers refer to the pre-correction inputs.

## Corrective work

The corrections apply const qualification, named initializers, braces and
checks on I/O results. The replay uses the same project diagnostics. The
[height probe](controls/trie_height.cpp) exercises the callback overload
selected by the C++23 expression `auto(node_height)`. Substituting a named
lvalue would change a valid program.

Four narrow Clang-Tidy exceptions are visible in the source. Two member
declarations in `compressed_sparse.hpp` retain the private member suffix
when the substituted functor is const. Two expressions in `succinct.hpp`
pass a named array reference as a template argument. The redundant
parentheses fix attempted to delete the array name, although no parentheses
surround it. No compiler warnings or global configuration checks were
disabled. The aggregate file starts with `webcpp/intrusive.hpp`, then
includes each changed public header. The scope of this sweep excludes
the standalone tools under `controls/` and unchanged translation units.

The [repeated sweep](evidence/tries-tidy-final.csv) checked 30 translation
units and the combined include file with no remaining errors from the
selected checks. Run `clang-tidy --config-file="$WEB/.clang-tidy"
--header-filter='include/webcpp/intrusive|intrusive/examples' FILE --
-std=c++23 --target=x86_64-linux-gnu --sysroot=/ --gcc-toolchain=/usr`
with the include directories from the [native controls](compact-results.md#reproduction).
Use `clang-format --style=file:"$WEB/.clang-format" --dry-run --Werror`
on changed C++ sources and headers, including the separate controls.
