# Reproduce the local validation

Start with a configured disposable checkout of the WebCPP superproject,
the Boost include tree and an empty external build directory. Paths below
use Bash. Let `REF` point at this directory, `WEB_CPP` at the superproject,
`BOOST_INCLUDE` at the directory containing boost/version.hpp and `OUT` at
the build directory. Use the normal WebCPP PATH and user-config.jam with
WASI SDK, Wasmtime, Emscripten, Node, MrDocs and the documentation tools.
The checkout used a development link from libs/intrusive to source. A
separate working copy with the same contents also works. Never overwrite
an existing library to set up the review.

## Ordinary tests and the reference page

From the superproject root run the following commands with all four
toolsets configured. Node is supplied by the project. The WASI launchers
must match the target. For each run use a separate build directory and
force compilation so unchanged programs still produce execution evidence.

```bash
set -eu
cd "$WEB_CPP"
python3 tools/ci/matrix.py plan --library intrusive
python3 tools/ci/matrix.py own-lanes --library intrusive
lanes=()
for target in wasip2 wasip3 emscripten native; do
    args=()
    case "$target" in
        wasip*) args=("toolset=clang-$target" "testing.launcher=tools/boost/asio-$target/run.sh") ;;
        emscripten) args=(toolset=emscripten) ;;
    esac
    xml="$OUT/clean-$target.xml"
    b2 -a -j4 variant=debug debug-symbols=off --user-config=.local/user-config.jam \
        --dump-tests --build-dir="$OUT/checked-$target" --out-xml="$xml" \
        "${args[@]}" libs/intrusive/test libs/intrusive/example
    lanes+=(--lane "$target=$xml")
done
python3 tools/report/report.py "${lanes[@]}" --out "$OUT/report"
python3 -B "$REF/verify.py" --webcpp "$WEB_CPP" --import-lanes debug "${lanes[@]}"
b2 -a -j1 variant=release --user-config=.local/user-config.jam \
    --build-dir="$OUT/manual" libs/intrusive/doc
python3 -B "$REF/controls/guide_review.py" \
    "$OUT/manual/webcpp/bin/libs/intrusive/doc/reference.adoc" \
    libs/intrusive/doc/html/index.html
```

The last command checks the beginner chapters, concept coverage, catalog
descriptions, internal anchors and rendered MrDocs section counts. Replace
the `webcpp` build path component if the enclosing B2 project uses a
different directory name. This review runs offline. It checks the presence
of the reading links without fetching the books, papers or protocol sites.
Read the [results](evidence/guide-review.log) separately from the number of
executables or the code coverage totals.

Use a disposable copy of the proposal for a replay. The `--import-lanes`
mode validates only the named B2 set and replaces its tables in
`evidence/`. It requires both `-a` and `--dump-tests` in the recorded command. It rejects
invalid verdicts, duplicate inputs, wrong build variants and any discrepancy
between the registered and reported tests.
The complete acceptance procedure at the end verifies the other controls.

The official reporter reads the build actions. A successful B2 exit alone
cannot establish execution. [verify.py](verify.py) additionally checks the
exact names and kinds of all expected rows from the repository, all four
target families, isolated headers, both exception configurations, example
registration, golden output, presence of the tagged programs and host
driver fingerprints. Headers and examples each count once in the project
lane. The 63 isolated headers, 53 test programs with exceptions, 53
test programs without exceptions and 31 examples give 200 rows. The
31 examples are also replayed in both modes by the [standalone installation
check](install-check.md). A B2 benchmark correctness run has its own XML.
Do not concatenate its results
with ordinary runs. The browser is outside this Node execution.

Rebuild each of the four debug lanes and both release lanes in separate
directories. Generate each XML file from a single invocation. Do not
merge results or reuse object files from an earlier configuration. The
Emscripten test for the Bitcoin example supplies a provider by reference.
Checking move construction before default construction preserves that
case for a type that cannot supply a default reference.

## Host-only checks

Run the offline procedure in [profiles.md](profiles.md). Its two invocations
of run_profiles.py should have stdout and stderr captured together in
evidence/profiles.log and evidence/profiles-no.log. Store regenerated reports
in a separate copy of this draft if preserving the historical measurement.
The structural controls require no digest include directory. The separate
hash-only client uses no structural include directory.

```bash
cd "$REF"
python3 -B controls/boundaries.py "$WEB_CPP" "$BOOST_INCLUDE"
bash controls/isolation.sh "$WEB_CPP" "$BOOST_INCLUDE" "$OUT/isolated"
bash controls/replay.sh "$WEB_CPP" "$BOOST_INCLUDE" "$BEARSSL_ARCHIVE" "$OUT/replay"
python3 -B migration-check.py
python3 -B review_examples.py "$NEW_PROGRAMS" > "$OUT/example-review.log"
cp "$OUT/example-review.log" evidence/
```

The replay uses public digest functions with Hash2, OpenSSL and a native
BearSSL archive. [The comparison](evidence/comparison.log) checks the sparse
callback transcript against a hand-derived table. NEW_PROGRAMS is the native
B2 example directory. Every client compares its standard output against the
compiled guide's expected result. [The source crosswalk](migration.md)
distinguishes partial API matches from runtime assertions.

### How to read the records

[acceptance.csv](acceptance.csv) is the consolidated set of expected cases.
Each case has one identity, an assertion or gate, relevant program, model and
source table. Family tables capture incremental work. Some earlier records
predate added controls. In particular contract-coverage.csv, extra-coverage.csv
and comparison-coverage.csv extend the initial core and review tables. The
two exception settings in forest-coverage.csv share one set of identities.
The traceability report resolves the consolidated records against actual
evidence. Each reference to lanes.csv means the relevant program was checked
in the project matrix. Native fixture and comparison programs are marked
separately. A case using both requires both checks. A negative compile
constraint is part of its compiled test. Client algorithms using public
Boost primitives are integration evidence only.

Input checks reject a missing scenario, a duplicate scenario, a missing log
and an empty lane. The negative tests use in-memory variations. They keep
the real evidence unchanged. The checker verifies the declared mapping
and executable results. Code review is still needed to decide whether a
particular assertion covers every interpretation of a requirement. It
cannot infer protocol conformance or statement coverage from an executable
returning success.

### Local examples and application boundaries

Run the [downstream client](controls/profile_clients.sh) as described in
[the example replay](profiles.md). Check the 13 individual helper includes
and the combined program. Include each of the four [fixture headers](evidence/example-fixtures.log)
twice by itself in a syntax-only C++23 translation unit with the example
path, the core and the digest dependencies. Both compilers must accept
each unit with and without exceptions. Those fixture headers hold test
inputs or decoding helpers. They are kept outside the 13 reusable
example headers and the public header checks. The header inventory compares
the include tree to all Jamfile patterns and follows nested umbrellas from
`webcpp/intrusive.hpp`. Each public header must be reachable and have one
isolated translation unit. Repeated, empty or missing patterns fail the audit.

### Instrumentation
The [additional GCC checks](prior-outcomes.md) and [Clang source review](trie-outcomes.md)
use their own tables. The primary counters below keep the same test inventory.


Build each unit translation unit with GCC 14.2.0, the project include
directories, C++23, -Wall -Wextra -Werror, -O0, --coverage and
-fno-exceptions. Add tools/throw_exception.cpp and link umbrella_other.cpp
only with umbrella_test.cpp. Run every program once in an empty directory.
Use `gcov -j -b -c *.gcno` there and
`python3 coverage_report.py PATH_TO_NOTES` from this directory.
For tests that include example helpers add `-Isource/example`. This path
is local to the consumer. To reproduce the [separate example table](evidence/gcov-examples.csv),
add the 31 programs under `source/example/intrusive/examples/*/` to this
run with the same flags and distinct object names. Compare their outputs
with the adjacent expected files, run gcov on those additional objects
and invoke `python3 coverage_report.py PATH_TO_NOTES --examples`. This
second denominator covers 13 reusable helpers and four fixture headers.
These files are excluded from the public library measurements.

Lines count once per library source location across instantiations. Functions
use mangled names within each file, including template instantiations.
A branch arc is keyed by the containing header, location, instantiation
when supplied, block IDs and branch ordinal. An observed nonzero count in
any unit is a hit. No compiler-generated arcs on those lines are excluded.
A directive-only header can report zero executable lines. Header compilation
and dynamic coverage have different denominators. System headers, examples,
tests, native corpus drivers and Boost are outside these library metrics.
The acceptance verifier compares each report with the files in its source
tree, rejects missing or duplicate rows and recomputes the totals. A zero
row for an alias or concept records the absence of executable instructions.

Run the representative umbrella with WASI SDK clang-tidy and the original
WebCPP rules. The check covers the diagnostics visible from this translation
unit. It does not represent lint of every specialization. The 13 file rules
were run on zero-delimited library paths through tools/lint/rules.py.
See [the benchmark notes](benchmarks.md) for the scope of the performance
comparisons, and [navigation measurements](navigation-benchmarks.md)
for additional workloads.

## Additional native and browser checks

The [release checks](evidence/release.csv) repeated the full list of
programs with GCC 14.2 and Clang 24 targeting Linux x86-64. Use the native
command above with variant=release, toolset=gcc or toolset=clang-24 and
separate build directories. Configure the native Clang with the Linux
sysroot and GCC toolchain before running B2. The review used the Emscripten
distribution's Clang driver with --target=x86_64-linux-gnu, --sysroot=/,
--gcc-toolchain=/usr and --ld-path=/usr/bin/ld for linking. Set the
report labels to the toolset directory names gcc-14 and clang-linux-24.
The [counts and XML fingerprints](evidence/release.log) refer to these
two release runs. The project declares no extra own lanes for this library.

To refresh the native release receipts, save each run's XML in the
output directory and import the pair together.

```bash
cd "$WEB_CPP"
release=(--lane "gcc-14=$OUT/gcc.xml" --lane "clang-linux-24=$OUT/clang-24.xml")
python3 tools/report/report.py "${release[@]}" --out "$OUT/release-report"
python3 -B "$REF/verify.py" --webcpp "$WEB_CPP" --import-lanes release "${release[@]}"
```

The [original sanitizer replay](evidence/sanitizers.log) covered ten programs
before algorithm separation. [The new focused replay](evidence/algorithm-sanitizers.log)
also covers the configured frontier, providers, aliases and external clients.
Compile the corresponding test sources with the native include paths and
GCC 14.2, C++23, -O0, -fsanitize=address,undefined, -fno-omit-frame-pointer
and -no-pie. Run with ASAN_OPTIONS=detect_leaks=1 and UBSAN_OPTIONS=halt_on_error=1.
This subset does not imply sanitizer coverage of every program or every SDK.
The [file checks](evidence/rules.log), [umbrella analysis](evidence/umbrella-tidy.log)
and [OpenSpec and proposals checks](evidence/governance.log) apply to this local
candidate. The proposal tools' own tests intentionally run a malformed table
in a temporary directory. The governance log records the real index check
and the test runner summary.

The default Emscripten link uses node-pre.js and NODERAWFS, which can
introduce a dependency on Node's path module even in a console example.
The browser control uses the same object files with a separate web link.
Keep the exception settings and the no-exceptions throw object. Only the
browser version omits both Node facilities. The runner serves the generated
script and Wasm bytes directly through Playwright routes in an isolated
Chromium context. No web server or network data are required. It checks
completion, the exit code, script errors and every golden example output.
Both a test and an example can be called mls or consistency, so the mapping
uses the program kind as well as the stem. The web run is supplemental.
It does not add test identities to the B2 matrix.

Import the current debug reports before replaying the browser. The
runner checks each Node program by name and kind. A roster from the
previous revision lacks both variants of the three new units. A failure
at this step means that no browser execution has taken place.

```bash
cd "$REF"
python3 -B controls/web_link.py "$OUT/checked-emscripten" "$EMXX" "$OUT/web-linked"
python3 -B controls/browser.py "$OUT/web-linked" "$CHROMIUM" \
    --lanes "$REF/evidence/lanes.csv" > "$OUT/browser.csv"
```

See [Chromium results](evidence/browser.csv) for each exit status and the
fingerprint of the linked module. [The supplementary verifier](controls/results.py)
cross-checks release and web program identities against the clean B2 set.
The 137 browser programs include both exception variants of every unit and
all 31 examples. The verifier checks names and kinds against the current
Jamfiles before comparing the release and browser rows.
It also checks timing samples against reference digests and verifies stable
fields across both native measurement series. Run it after the benchmark
steps in [benchmarks.md](benchmarks.md).

## Direct algorithm clients

The layout comparison only needs Config, Boost and the candidate headers.
It checks all small prefixes and every split of the longest input in two
exception configurations. Run the inventory after the XML and release
reports. Its source-only option can also be used before a build.

```bash
cd "$REF"
for flag in -fexceptions -fno-exceptions; do
    extra=()
    if [[ $flag == -fno-exceptions ]]; then extra=("$WEB_CPP/tools/throw_exception.cpp"); fi
    g++ -std=c++23 -Wall -Wextra -Werror -O2 -Isource/include \
        -I"$WEB_CPP/libs/config/include" -isystem "$BOOST_INCLUDE" "$flag" \
        controls/layout.cpp "${extra[@]}" -o "$OUT/layout"
    "$OUT/layout"
done
python3 -B controls/algorithm_inventory.py --sources-only
python3 -B controls/algorithm_inventory.py > "$OUT/algorithm-inventory.csv"
```

The [targeted analysis log](evidence/algorithm-tidy.log) records the
umbrella, two direct clients and the external Bitcoin example. Each run
uses the WebCPP clang-tidy configuration with the WASIp2 target. The
compiler's suppressed diagnostic count is retained. These invocations
are distinct from executing the programs under Wasmtime.

## Compile-time tree configuration

The `tree_test` program checks type identity and excluded operations in
both modes. A relative include brings each of the
[dense](source/test/support/dense_operations.hpp) and
[level and postorder](source/test/support/level_operations.hpp)
test groups into that program. The inventory checks each include, function
definition and call in addition to requiring both execution results. The
split files describe the same executable. These checks establish source
connections. The execution and coverage reports show which paths ran.

Keep the logical position fixed when comparing dense tables. Change only
the layout first, then only the store. In-order and heap indexing each
support records and separate columns. The incremental and postorder
bindings borrow the same kind of optional slot but keep different nodes.
The keyed tests exercise records, columns and a caller-defined arena.
The `tree` example uses structural headers alone and runs with each
installed prefix.

Compare the [capability checks](controls/tree_matrix.cpp) with the
[recorded matrix](evidence/tree-matrix.log). The standalone replay requires
a fresh scratch directory and the configured compilers.

```bash
cd "$REF"
python3 -B controls/tree_matrix.py
python3 -B controls/tree_matrix.py --replay "$WEB_CPP" "$BOOST_INCLUDE" "$OUT/tree-matrix"
```

Inspect the generated `$OUT/tree-matrix/tree-matrix.log` and copy it to
`evidence/` in the disposable proposal before rechecking the snapshot.

Repeat the [C17 and C++23 comparison](tree-comparison.md) before recording
the final acceptance reports. The ordinary lanes need no BearSSL dependency.
Run `python3 -B controls/tree_comparison/check.py` here to check the recorded
native comparison without rebuilding the executables. Run
`python3 -B controls/tree_comparison/check_test.py` to check that invalid
or incomplete inputs are rejected.

To review TRE-015 offline, run `python3 -B controls/layout_assembly.py`.
Compare the [layout probes](evidence/layout-assembly/summary.csv) with
the capability checks. A passing runtime test checks behavior. An assembly
observation applies only to the recorded compiler, target and flags.

## Frontier review

Run [the code generation and throughput controls](frontier-performance.md)
before recording the final traceability report. The acceptance file keeps
the original 340 identifiers and adds 13 FRC, seven MRK, one COST and 15 TRE cases.
Check the name mapping before and after the build. An input-only run does
not publish pass results.

The layout probe does no large allocation. For each representable count it
records the measured element, result, binding, cursor and backend state
sizes and multiplies slot size by the required bit width. Each file has
132 data rows, including 64-bit counts on 32-bit targets.

```bash
cd "$REF"
flags=(-std=c++23 -O2 -Wall -Wextra -Werror -Isource/include -Isource/example
       -I"$WEB_CPP/libs/hash/include" -I"$WEB_CPP/libs/config/include"
       -I"$WEB_CPP/libs/secure/include" -isystem "$BOOST_INCLUDE")
g++ "${flags[@]}" controls/measure_levels.cpp -o "$OUT/levels"
"$OUT/levels" > "$OUT/levels-native.csv"
probe=(-fno-exceptions controls/measure_levels.cpp "$WEB_CPP/tools/throw_exception.cpp")
for target in wasip2 wasip3; do
    wasm32-"$target"-clang++ "${flags[@]}" "${probe[@]}" -o "$OUT/$target.wasm"
    "$WEB_CPP/tools/boost/asio-$target/run.sh" "$OUT/$target.wasm" > "$OUT/levels-$target.csv"
done
"$EMXX" "${flags[@]}" "${probe[@]}" -o "$OUT/levels.js"
node "$OUT/levels.js" > "$OUT/levels-emscripten.csv"
python3 -B verify.py --webcpp "$WEB_CPP" --check-inputs
```

The allocation test measures ordinary scalar and array new and delete,
including a positive control. It makes no claim about aligned allocation
or C allocation by arbitrary callbacks. The structural clients do not
require a provider. Only the example and test clients select a provider.
The guide build uses Clang 24 for the comment reader. The first AST
extraction with Clang 23 stopped making progress on this host. This
observation is separate from running compiled tests under WASI.

## Provider errors

The [host-only fault test](controls/frontier_errors.cpp) uses the Hash
test engine through a local specialization in a separate program. It
injects errors at initialization, update and finish. It checks failure
propagation, lifetimes, retry and the exact calls needed for a single
Bitcoin parent. The mock transform is unsuitable for protocol verification.
This test adds no dependency on test facilities to an installed header.

```bash
cd "$REF"
for mode in -fexceptions -fno-exceptions; do
    extra=()
    if test "$mode" = -fno-exceptions; then extra=("$WEB_CPP/tools/throw_exception.cpp"); fi
    g++ "${flags[@]}" -O0 --coverage -I"$WEB_CPP/libs/hash/test" "$mode" \
        controls/frontier_errors.cpp "${extra[@]}" -o "$OUT/control$mode"
    "$OUT/control$mode"
done
```

The [control log](evidence/frontier-errors.log) and its
[separate coverage](evidence/frontier-faults-gcov.csv) are supplemental.
Run gcov from a fresh output directory for these input files. The ordinary
coverage report uses only the registered no-exception unit programs.

## Independent Intrusive decision

[The acceptance review](acceptance-review.md) defines the scope of the
376 identities, including the 270 inherited assertions. Run the following
controls before the final XML import. Use an external build directory and
a copy of the proposal when recording new results. Under Linux the native
Clang 24 driver in the configured Emscripten SDK can target x86-64. The
WASI SDK compiler here supports wasm32 only. Set PINNED_HASH_INCLUDE to
`$deps/libs/hash/include` from the [clean export](install-check.md).

```bash
set -eu -o pipefail
cd "$REF"
export CLANGXX="$WEB_CPP/.local/emsdk/upstream/bin/clang++"
bash controls/shared_replay.sh "$WEB_CPP" "$BOOST_INCLUDE" "$OUT/shared"
cp "$OUT/shared"/shared-{host,clang,top,gen}.log "$OUT/shared/shared-inputs.sha256" evidence/
bash controls/borrowed.sh "$WEB_CPP" "$BOOST_INCLUDE" "$OUT/borrowed" "$PINNED_HASH_INCLUDE" \
    > "$OUT/borrowed.log" 2>&1
cp "$OUT/borrowed.log" evidence/
python3 -B controls/boundaries.py "$WEB_CPP" "$BOOST_INCLUDE" \
    > evidence/acceptance-boundaries.log
bash controls/profile_edges.sh "$WEB_CPP" "$BOOST_INCLUDE" "$OUT/edges" \
    > "$OUT/profile-edges.log" 2>&1
cp "$OUT/profile-edges.log" evidence/
```

Run the [example replay](profiles.md) and the [installed client build](install-check.md)
to generate the independent CUT-008 and CUT-010 records. Preserve the
originals and review the new reports before copying them into the disposable
proposal's evidence directory. The profile checker consumes the two complete
logs, the classification table, probes, input digests and receipt. The
installation checker consumes the staged manifest, results, dependencies
and receipt. Use the pinned build for the primary matrix.

The [borrowed control](controls/borrowed.cpp) reports the size of the
binding separately from the size of one caller-owned record. The dense
tree with a runtime choice of layout measures 48 bytes on the Linux
x86-64 runs and 32 bytes on wasm32. The previous binding measured 64
and 40 bytes respectively. The record used for this check still occupies
12 bytes. These observations describe the named builds and element type.
They do not establish an ABI for other implementations or commitments.

The [shared replay](controls/shared_replay.sh) records source and header
fingerprints before running the four host reports and verifies them again
after the tests. [The borrowed replay](controls/borrowed.sh) includes
the nine shared cases on WASIp2, WASIp3 and Node in both exception modes.
The dedicated controls run outside the ordinary B2 manifest. The completed
B2 lanes remain mandatory for writing the combined and projected reports.

```bash
python3 -B controls/acceptance_test.py -v
python3 -B verify.py --webcpp "$WEB_CPP" "${lanes[@]}"
python3 -B controls/acceptance_review.py
```

The last command recomputes the decision from recorded inputs and rejects
stale outputs. It never rewrites them. Keep the new profile, installation
and B2 runs together when updating the evidence. The scripts check the
specific compilers and ABI observations used by this review. Porting a
control to another platform requires a fresh measurement.

## Experimental trie annex

Start with the 37 rows in [tries.csv](tries.csv). The same Jamfile
invocations cover these programs and the original tests. Keep the two
modes of each test. Use a fresh build directory on each target. Before
the build, save the sorted input list from the source directory.

```bash
cd "$REF/source"
find include example test build.jam -type f \
    \( -name '*.cpp' -o -name '*.hpp' -o -name '*.expected' -o -name Jamfile -o -name build.jam \) \
    -print0 | LC_ALL=C sort -z | xargs -0 sha256sum > "$OUT/tries-build.sha256"
```

Verify this manifest again after building. Compare it with
`evidence/tries-build.sha256`. Run the following after the browser,
release and benchmark checks. The audit reads evidence, never fetches
third-party inputs and never marks a failed execution successful.

```bash
cd "$REF"
python3 -B controls/tries_test.py
python3 -B controls/tries.py
python3 -B controls/trie_coverage_test.py
python3 -B controls/trie_coverage.py "$before/reference/source/include" "$gcov_directory"
```

Use the pre-experiment Genesis folder at
`82363346817d42a8edb1406c06faa4467acf4881` for `before`.
The [study](trie-review.md) explains its denominators. The coverage
directory must contain GCC 14 unit notes only, or separate clients whose
filenames start with `client-`. Run the examples separately. Reporting
a missed line is intentional, including overflow and failure branches.
