# Conversion semantics and static analysis

## When is zero an element?

A commitment is a value supplied by a client. A client is free to attach
a second meaning to a conversion of that value. For example, one consumer
of the [forest test](source/test/algorithm_forest.cpp) needs to treat zero
as absent when converting to an optional. The tree still has to store zero.

| Expression in the test | Result for zero | Reason |
| --- | --- | --- |
| Copy initialization of an optional from a const lvalue | Absent | The client's const lvalue conversion participates |
| Copy initialization from a temporary | Absent | The rvalue conversion participates |
| Direct construction of the optional | Engaged zero | The optional constructs its stored object |
| Assignment to an initially empty optional | Engaged zero | Assignment initializes the payload |
| Construction with `std::in_place` | Engaged zero | The arguments construct the payload directly |

The declaration `explicit(false)` makes the conversion implicit. Replacing it
with `explicit` leaves a compiling program that can produce a different value.
A trait that reports convertibility alone misses this regression because
`std::optional` also offers a converting constructor. The two constant
evaluations check the actual values, including a nonzero control. A disposable
[mutation test](controls/conversion_faults.py) first compiles the original,
then changes each declaration independently and requires a failed static
assertion. The [succinct dictionary](source/include/webcpp/intrusive/succinct.hpp)
retains its reference to the compile-time key table.

## How wide is an index?

`std::to_underlying` expresses one conversion to the exact underlying type of
an enum. That type is `int` for [error codes](source/include/webcpp/intrusive/error.hpp).
In [postorder numbering](source/include/webcpp/intrusive/algorithm/mmr.hpp)
the extracted base is then widened to `std::uint64_t`. A perfect tree with
2^62 leaves has its final peak at 2^63 − 2 in zero-based numbering and
2^63 − 1 in one-based numbering. The [test](source/test/mmr_test.cpp)
converts in both directions without constructing the nodes. WebCPP.Hash
has the same integer conversion at its error-code boundary, exercised
through the example clients. No cryptographic backend selection changes.

## Does the conversion change the binary?

A function declared constexpr can still take a runtime argument. In an
unoptimized build a library function that returns the underlying value
can introduce a call. All 124 [installed example runs](install-check.md)
on each side agreed on output. At `-O0`, 80 pairs also matched byte for
byte. Eleven examples in four configurations each accounted for the
remaining differences.

The two provider manifests differ at `digest.hpp` and `error.hpp`.
To isolate them, copy the local installation to a third directory.
Replace just its staged `providers/include/webcpp/hash/error.hpp` with
the corresponding pinned header. Rebuild the differing clients with
the original compiler, flags, include order, source paths and exception
settings. Compare each executable against the SHA-256 of the pinned run
and run it against the expected output. This [third build](evidence/analyzer/contrast.csv)
reproduced all 44 pinned executables, leaving the local digest header
in place. It required no edit to either original installation.

An isolated C++23 function taking a Hash error and returning
`make_error_code(error_value).value()` was compiled against the local
and third installations. GCC 14 and Clang 24 on Linux x86-64 both
[emitted the conversion](evidence/analyzer/numeric.log) at `-O0`.
At `-O2` both removed that call. The [object file hashes](evidence/analyzer/objects.sha256)
match within each compiler at `-O2`. This experiment measures the error
conversion alone. It does not establish binary equivalence for complete
optimized applications or for other targets.

## What can a reader change?

The reader accepts two lvalues. A reader may use its arguments as scratch
space after computing an answer. Previously, writing to the height in the
inclusion reader could skip siblings or prevent progress. The
[reader regression](source/test/algorithm_proofs.cpp) increments the height
and clears the index for each lookup. For four leaves and target zero it
must observe sibling positions (0, 1) and (1, 1). The compact numeric
encoding of those positions is 1 and 11. Both inclusion and aligned ranges
pass a private pair of coordinates. Range verification checks the occupied
peak before moving its payload. An invariant failure reports invalid state.
A reader or reduction error keeps its original error code.

## Is an array iterator a pointer?

The [ring routing check](source/test/graph_network_test.cpp) searches for
the first peer at or above an identifier and wraps an end result to the
first peer. Applying the [native pointer qualification suggestion](evidence/analyzer/ring.log) to an
array iterator broke both Emscripten builds. Its standard library returns
a wrapped iterator. Naming the array iterator explicitly in turn triggered
the check that asks for type deduction.

The test now passes a pointer pair from the same nonempty array to
the iterator overload of the lower-bound algorithm. The one-past
pointer is used only for comparison. The result type follows from the
arguments on every target. The ring, wraparound and routing assertions
are unchanged. No library iterator had to change.

## Which analyzer does the project use?

The LLVM fixes for [explicit conversion intent](https://github.com/llvm/llvm-project/commit/b3aee63b6f31f6ec839e0c2087cbbd21573fb4bb)
and [synthetic parentheses](https://github.com/llvm/llvm-project/commit/448badfab126bdee384360a9355fa707068203c2)
address different failure modes. In the latter case Clang represents a
reference template argument with a synthetic parenthesized expression.
The source has no pair of parentheses for an automatic fix to remove.
Applying such a fix can delete a required token. The regression keeps the
key table and its access unchanged.

The WebCPP superproject pins clang-tidy independently of its WASI SDK.
The reviewed [LLVM revision](https://github.com/llvm/llvm-project/commit/f11cb31a3155f587beacc7903020b8e565d7b01f)
is a development snapshot. The [package record](evidence/analyzer/selection.log)
lists the four Ubuntu package digests checked against the superproject
installer, followed by the digest of the extracted executable. Both
current scans used that binary on Linux x86-64. The analyzer records the
digest of the invoked file, so a local launcher script will have its own
digest. The [quality check](controls/quality_review.py) requires the
same tool identity for both scans. The installer verifies the selected
revision. A major version check alone cannot identify a particular build.

The [historical comparison](evidence/analyzer/three.log) ran the two
regressions without exceptions on three builds. Its label `current`
denotes the WASI SDK analyzer at the time of that experiment. The final
row uses the [new focused run](evidence/quality/tidy.csv).

| Run | Analyzer revision | Forest | Succinct |
| --- | --- | ---: | ---: |
| Historical current | WASI SDK 34.0, 23.1.0, 895aa2c896ad | 2 | 2 |
| Historical 23 | Debian LLVM 23.1.9, f0b172f3201d | 2 | 2 |
| Historical nightly | Debian LLVM 24 development, 3aacc49f9571 | 0 | 0 |
| Project selection | Ubuntu LLVM 24 development, f11cb31a3155 | 0 | 0 |

The 23.1.9 point release retained the two defects. The project snapshot
includes both fixes. The [old failures](evidence/quality/llvm23/open.csv)
and [exit statuses](evidence/quality/llvm23/tidy.csv) remain available
for comparison. Neither the conversion operators nor the dictionary
required source workarounds.

## How much did the expanded scope find?

The initial exception-disabled survey of 95 sources and an aggregate
produced 1,640 findings. A header instantiated by several clients can
occur many times. The [initial register](evidence/analyzer/initial.csv)
counts 1,094 distinct combinations of canonical path, line, column and
check in 48 files. Nine were in the Intrusive public headers. Test
clients accounted for 788, examples for 221 and benchmarks for 76.
The survey used an Intrusive-only header filter. The final matrix also
checks WebCPP headers included from dependencies. The inventories differ
and their totals should not be subtracted to claim a regression rate.

With exceptions enabled, 49 additional program entry points exposed
paths through potentially throwing calls, including a checked Boost
result dereference. The check does not establish that a particular
path threw. Tests now report an unexpected exception as a failed
assertion. Examples and benchmarks return failure. A disposable
[probe](evidence/analyzer/probes.log) checks the new boundary. Compiling
the branch with exceptions disabled exercises the same success checks.

The Bitcoin example accepts tag literals and still supports explicit
extents. The example deduces the array type as a second template
parameter. Taking the address of a specialization with only an extent
now requires a target pointer type or the explicit array type. This
helper belongs to the example directory and has no installed API.

## Tests and replay

The [conversion tests](evidence/analyzer/conversions.log) include GCC,
Clang, WASIp2, WASIp3 and Emscripten. All five compiled the unmodified
client and rejected each single-overload mutation. The [Hash tests](evidence/analyzer/hash.csv)
run both exception modes on the same targets. Each run checks all nine
Hash error codes. The [preservation check](evidence/analyzer/preserved.csv)
compares the entire succinct header and the commitment definition with
the inputs captured before this change.

The full [matrix](evidence/analyzer/matrix.csv) contains 192 successful
analyzer invocations on Linux x86-64. Each mode covers 58 translation units
under test, 31 under example, six under bench and one [aggregate](evidence/analyzer/aggregate.cpp)
that includes all 63 public headers. Both modes reported zero project
diagnostics. This is source coverage by the analyzer. A run of the analyzer
does not execute the test cases. The independent
[focused scan](evidence/quality/tidy.csv) also passed for all 22 clients
without exceptions. These clients overlap the complete inventory.

Use the checkout's WebCPP configuration and Boost headers on Linux
x86-64. From the reference directory, export WEBROOT and BOOST_INCLUDE
as described in [the quality procedure](quality.md#reproduction).
Install the project tool using `bash tools/ci/actions/clang-tidy/install.sh`
in the superproject root on Ubuntu 24.04. Pass `--source` if the snapshot
packages are unavailable. These replay drivers target x86-64 Linux even
when the tool is built from source. The focused driver defaults to the local
installation. To run both checks with another installation of the
selected build, set CLANG_TIDY to its full path. Use fresh output
directories for both runs.

```sh
work="$(mktemp -d)"
export CLANG_TIDY="${CLANG_TIDY:-$WEBROOT/.local/clang-tidy/bin/clang-tidy}"
python3 -B controls/quality_test.py
python3 -B controls/conversion_faults.py g++
python3 -B controls/conversion_faults.py clang++ --target=x86_64-linux-gnu --sysroot=/ --gcc-toolchain=/usr
python3 -B controls/quality_tidy.py "$work/focused" -j 2
python3 -B controls/analyzer.py "$work/full" --analyzer "$CLANG_TIDY" -j 2
python3 -B controls/analyzer.py "$work/full" --verify
python3 -B controls/analyzer.py evidence/analyzer --receipts
```

The driver records the [tool and flags](evidence/analyzer/analyzer.txt)
and [input digests](evidence/analyzer/inputs.sha256). The WebCPP configuration
treats all enabled warnings as errors. The header filter extends the project
expression to include the uninstalled test, example and benchmark trees.
The two modes use the same target and include paths. As in other WebCPP
checks, raw logs also show counters for non-user headers and pre-existing
annotations in dependencies. Zero in the matrix means zero diagnostics
reported for the configured project scope. The [quality check](controls/quality_review.py)
separately rejects suppression markers in every candidate source and header.
No check was disabled or demoted to obtain this result.

The driver rejects failed commands, visible warnings, missing or repeated
units and input drift. Raw verification also reads every log and checks its digest.
Receipt verification checks the inventory, statuses and inputs only.
The [sixteen control tests](evidence/analyzer/checks.log) include a synthetic
failing diagnostic and negative cases. The intentional sample in that log
does not come from a candidate translation unit.

Use the [scenario index](evidence/analyzer/cases.csv) alongside the test
files. For the MMR and numeric code checks, run the registered
`mmr_test` and `error_test` clients in the Intrusive build. The separate
Hash error tests are the targets `libs/hash/test//error` and
`libs/hash/test//error_no_exceptions` in the superproject.
