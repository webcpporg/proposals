# Static analysis of the Bencode reference

**Lint failed.** The independent test matrix records program behavior and
compile contracts. The Linux x86-64 run used GCC 14.2 as the native
toolset, Boost 1.92.0 and the clang-format and clang-tidy executables from
WASI SDK 34.0. It exercised the reference tree in an isolated copy of
[WebCPP](https://github.com/webcpporg/webcpp/tree/fe6c56028143a4901e2781f652287047a20e6b9e)
with Config, Secure and Codecs. The project lint also prepares dependencies
for the tests of those libraries, including OpenSSL's generated headers and
Bitcoin Core's Base58 fixtures. Both dependencies belong to those tests.

## Initial run and allocator fix

The unsharded `tools/lint/lint.sh` invocation used the 138-file Bencode tree in
`5b10cbb`. Its Bencode phase found two Clang errors in `unit_dom_allocator`.
Evaluating default constructibility tried to instantiate allocator arguments
for the byte string and integer even when the allocator needed an explicit
segment manager. That translation unit's other diagnostics were discarded.
The remaining 38 units had 883 distinct Bencode findings. These numbers
cover Bencode only.

The driver completed the 169-unit run and returned 1. Clang-tidy was
the only failing stage. Four constant-time tests from Codecs and Secure
also required `valgrind/memcheck.h`, absent from the host. A separate
replay of their 16 commands passed after adding a local header search
directory with `-idirafter`. It contained Debian's Valgrind 3.24.0 and
Clang 18.1.8 sanitizer headers. This replay did not change Bencode or
the original run's result.

A regression checks all five owning types with a supplied allocator that
deletes its default constructor. On native builds with exceptions it also
checks the Boost.Interprocess allocator. The new assertions failed before
the fix. The corrected allocator test passed on x86-64 Linux with GCC 14.2
and Clang 24, each with and without exceptions. The Clang runtime check
used the x86-64 backend in the Emscripten SDK.

## Updated Bencode tree

The separate Bencode recheck used `1bd22d9` (source tree
`75ef807fde7a7299dd55f3d151c0d0409eef97b9`).
All 94 C++ source and header files passed clang-format. All 14 checks in
`tools/lint/rules.py` passed on their respective inputs, including Doc
Comments, licensing, source boundaries and octal escapes. Pyright 1.1.414
checked the four Python files without warnings or errors. A later
documentation update, `2ea8c75`, added `example/guide.hpp` for the guide.
The 140-file tree passed the same 14 rule helpers, the shell text checks
for the library and formatting on all 95 C++ files. The guide-only header
does not belong to the 39 b2 translation units below.

The project's compilation database contains 387 commands for 169 translation
units across the checkout. Bencode accounts for 39 units, comprising the
36-header aggregate, 16 examples and 22 test translation units. Each has
a native command with exceptions and another without them. The lint discovered
the commands using all four toolsets and compiled each Bencode header alone
in both native configurations before running clang-tidy. The recheck replayed
all 78 Bencode commands from that database in a separate directory, preserving
both exception settings and the project filters. Changes since the first
run include the allocator fix and enabling the 64 MiB offset test under
Emscripten with memory growth. The native test already ran that case.
A fresh full lint is still required on the integrated tree.

## Diagnostics

Clang-tidy completed all 39 Bencode units without a compiler error or
a tool crash. Its project configuration treats warnings as errors.
The Bencode files produced 8,421 diagnostic lines for 896 distinct
locations and checks. The count below uses the path, line, column and first
check name in brackets. It counts repeated reports of a header once at a
given location for a check, even if template arguments change the message.
It excludes notes and primary diagnostics in dependencies. During the
recheck, those consisted of 27 reports of `misc-no-recursion` at one
location in Boost.Container, `allocator_traits.hpp:460:23`.

| Primary check family | Headers | Tests | Examples | Total |
|---|---:|---:|---:|---:|
| `bugprone` | 46 | 21 | 16 | 83 |
| `cppcoreguidelines` | 9 | 2 | 0 | 11 |
| `misc` | 52 | 157 | 35 | 244 |
| `modernize` | 52 | 63 | 2 | 117 |
| `readability` | 272 | 165 | 4 | 441 |
| Total | 431 | 408 | 57 | 896 |

The three largest groups were
`readability-braces-around-statements` (245),
`misc-const-correctness` (227), and
`modernize-use-designated-initializers` (75).

See the [triage notes](triage.md) for specific diagnostics and their
coverage in the tests. These counts measure distinct locations and checks.
They do not count runtime failures. Each outstanding check still matters
for the project's lint verdict.

## Reproduce the archived C++20 lint run

The commands below pin the historical WebCPP and Boost versions to replay these findings.
For the current baseline, use the C++23 superproject and configure Boost 1.93.0.
Start in an empty working directory. Set `REFERENCE` to the
absolute path of the proposal's `reference` directory. Set `BOOST_SOURCE`
to the extracted Boost tree containing `b2`, `WASI_SDK` to the WASI SDK,
and `EMSDK` to the active Emscripten 6.0.11 SDK. Have Python 3, Perl, make,
Node 24 and npm on PATH. Use paths without whitespace for the toolchains.

Include the native test prerequisites for Codecs and Secure. In this
checkout `python3 tools/ci/matrix.py lint-packages` lists `valgrind`,
`libclang-rt-18-dev` and `llvm-18` for Linux. The compiler must be able to
find `valgrind/memcheck.h` when processing their constant-time tests.

```sh
git clone https://github.com/webcpporg/webcpp.git webcpp-check
cd webcpp-check
git checkout --detach fe6c56028143a4901e2781f652287047a20e6b9e
git submodule update --init --depth 1 libs/config libs/secure libs/codecs \
    third_party/libs/bitcoin third_party/libs/openssl
cp -R "$REFERENCE/source" libs/bencode
git init -q libs/bencode
mkdir -p .local
export BOOST_SOURCE
export PATH="$BOOST_SOURCE:$PATH"
cat > .local/user-config.jam <<JAM
using gcc ;
using boost : 1.92 : <include>"$BOOST_SOURCE" <library>"$BOOST_SOURCE/stage/lib" ;
local wasi-sdk = $WASI_SDK ;
modules.poke : WASI_SDK : \$(wasi-sdk) ;
JAM
sed -n '/^# tag::wasip2/,/^# end::wasip2/p; /^# tag::wasip3/,/^# end::wasip3/p' \
    tools/ci/wasi-sdk.jam >> .local/user-config.jam
cat >> .local/user-config.jam <<JAM
using emscripten : : $EMSDK/upstream/emscripten/em++
    : <nodejs>$PWD/tools/ci/actions/emsdk/node.sh ;
JAM
tools/lint/lint.sh --clang-format "$WASI_SDK/bin/clang-format" \
    --clang-tidy "$WASI_SDK/bin/clang-tidy" > ../lint.log 2>&1
```

Initializing an empty repository in the scratch copy of Bencode lets the
lint discover the library and enumerate its files. No commit is needed.
The project generates the test and example commands with
`tools/lint/compile_commands.py`.
It reads the b2 dry runs for native, WASIp2, WASIp3 and Emscripten.
For a source shared by those targets, the project analyzes its native
command and the corresponding exception-disabled command. Compilation
failures that the test suite expects are excluded by the project rule.

The driver should report a failing clang-tidy check on this revision.
To count distinct Bencode diagnostics in a Linux log, first ensure no
Bencode unit failed to compile, then run

```sh
sed -nE 's|^(libs/bencode/[^:]+:[0-9]+:[0-9]+): error: .* \[([^],]+).*|\1 \2|p' \
    ../lint.log | LC_ALL=C sort -u | wc -l
```
