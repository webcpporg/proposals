# Hash integration checks

The own lanes exercise upstream C library suites separately from the C++
tree tests. Count one target per test including the expected failure that
checks the libsodium output comparison. There are 101 ordinary libsodium
targets, one output control, one XKCP target and two BLAKE3 targets.
The native and Emscripten configurations add one Botan target.

The lane plan comes from `python3 tools/ci/matrix.py own-lanes --library hash`.
This run uses local Linux x86-64 with GCC 14.2 for the native lane. The CI
plan specifies Ubuntu 24.04 with Clang 18 for that lane. Local results
describe the actual toolchains only.

| Lane | Planned targets | Passed | Failed | Verdict |
| --- | ---: | ---: | ---: | --- |
| native.hash.c-suites | 106 | 105 | 1 | fail, sodium_misuse |
| wasip2.hash.c-suites | 105 | 105 | 0 | pass, local release build |
| wasip3.hash.c-suites | 105 | 105 | 0 | pass, local release build |
| emscripten.hash.c-suites | 106 | 106 | 0 | pass, local release build |

The first attempt specified just the directory. B2 returned zero and
the official report correctly rejected each empty lane. The explicit
`//c-suites` target selects the tests. A WASIp2 attempt also exposed
an unwritable Wasmtime cache. The retry uses a writable cache directory.
The WASIp2 retry exceeded the default 600-second launcher timeout during
XKCP's KT128 case. Wasmtime reported an interrupt under shared CPU load.
Only a complete XML verdict can qualify a lane. For constrained machines,
the launchers accept `WEBCPP_WASIP2_TEST_TIMEOUT` and
`WEBCPP_WASIP3_TEST_TIMEOUT` durations in seconds.

Run from the configured superproject with Boost.Build and the target
toolchains on PATH. Use a separate output directory for each invocation.

```sh
export XDG_CACHE_HOME="$PWD/bin/wasmtime-cache"
mkdir -p "$XDG_CACHE_HOME"
run_c_suite() {
    name="$1.hash.c-suites"
    shift
    b2 -a --user-config=.local/user-config.jam -j2 --build-dir="bin/$name" \
        --dump-tests --out-xml="bin/$name.xml" "$@" libs/hash/test/c_suites//c-suites
    python3 tools/report/report.py --lane "$name=bin/$name.xml" --out "bin/report-$name"
}
run_c_suite native toolset=gcc
run_c_suite wasip2 toolset=clang-wasip2 testing.launcher=tools/boost/asio-wasip2/run.sh
run_c_suite wasip3 toolset=clang-wasip3 testing.launcher=tools/boost/asio-wasip3/run.sh
run_c_suite emscripten toolset=emscripten
```

## Consumer Jamfiles

Run `python3 tools/test/hash_jamfiles_test.py` from the same checkout.
The first attempt stopped because the WASI fixture needed wit-bindgen.
A second attempt found that the local B2 default was WASIp2 even on the
native run. This attempt was stopped without a verdict. After installing
the matching tooling and configuring GCC as the first local toolset, the
focused run used all four targets with the following command.

```sh
python3 tools/test/hash_jamfiles_test.py app b3 canary_blake3_missing canary_blake3_other_commit
```

The selected fixtures cover a legacy Hash2 consumer, a BLAKE3 consumer
and the missing and mismatched BLAKE3 link checks. The full harness
contains 18 native, 16 WASIp2, 16 WASIp3 and 72 Emscripten cases.
The first run covered only the four named cases on each target.

- native: 4 cases in 113 s
- wasip2: 4 cases in 89 s
- wasip3: 4 cases in 101 s
- emscripten: 4 cases in 107 s
- hash_jamfiles_test: ok

### Complete consumer run at d11ab10

From webcpp d35ce63d8a9aa7797c204a83a7289ce2a5862759 with hash
d11ab102d661bcd26b6da8b98bad7f96055d58c2, the unfiltered command was
`python3 -u tools/test/hash_jamfiles_test.py`. The Emscripten tools
used EMCC_CORES=1 and BINARYEN_CORES=1. The harness selected all
applicable cases from 75 fixture directories. It builds each consumer
with its own Jamfile. A positive case must run with the expected output.
A negative case must fail to build and meet its diagnostic expectations.

| Target | Programs checked | Expected build failures | Passed | Seconds |
| --- | ---: | ---: | ---: | ---: |
| Native | 8 | 10 | 18 | 251 |
| WASIp2 | 7 | 9 | 16 | 162 |
| WASIp3 | 7 | 9 | 16 | 164 |
| Emscripten | 7 | 65 | 72 | 405 |
| Total | 29 | 93 | 122 | 982 |

The Python process returned 0 and printed `hash_jamfiles_test: ok`.
The captured log had SHA-256
12530a3e0c814b7cd59ee2f7bcca7b6c8cb03f6f038565d291d592fb44d4a3cb.
The four counts matched the fixture outcomes. No cases were deferred.
These 122 results include the previously selected cases.

The enclosing login shell returned 1 after saving the Python status.
An isolated `set -e; exit 0` reproduced that status in the login shell
with no build. An ERR trap identified the console cleanup command in
the logout script. The same check returned 0 in a non-login shell.
No test or shell configuration was changed.

## Native regression plan

The following dry run exited successfully. It discovered 36,484 targets
and scheduled 8,477, including 1,350 C++ and 2,557 C object builds, 255
capture-output actions and 74 example comparisons. The example plan
included all 19 tree examples. A configuration check warned of the
known Boost.Cobalt issue 287 for pending coroutine moves with libc++
and exceptions disabled. The local native toolchain uses libstdc++.
A dry run establishes the build graph only. These counts contribute no
passes to any suite.

```sh
b2 -a -n --dump-tests --build-dir=bin/hash-native-dry \
    --user-config=.local/user-config.jam toolset=gcc libs/hash/test libs/hash/example
```


## Release reruns

The Linux x86-64 host ran the WASI C suites with Wasmtime 50.0.1.
Use the commands above with variant=release and an explicit timeout
of 2400 seconds in WEBCPP_WASIP2_TEST_TIMEOUT and
WEBCPP_WASIP3_TEST_TIMEOUT. Builds used -a, -j2, separate output
directories and fresh XML. Each WASI run includes 101 sodium cases, one
expected failure, two BLAKE3 cases and the full XKCP target. These
results are separate from the ordinary hash tests and tree family runs.

| Local lane | SHA-256 of the per-lane hash.html |
| --- | --- |
| wasip2 | 1ad341b39a8e6fc28ebcc567d8e9c2900818442605a80e1c821aacb6035c82b5 |
| wasip3 | 25ec0d24bbb0bc076d8edc411a1d3ea82e090158654c6a9ef9f4b07f2f1f7bde |
| native | 1e654d815f64a8fed7b9a1effcde437f970e2baf92cae60b980e2170eca86052 |
| emscripten | cd0ed73617e2105ef9877ff7cc54ec40569a5adef940c7d53cb8cefa46aa88ba |

The native and Emscripten runs resumed after an interruption before XML
generation. The fresh reports include Botan in both configurations.
Emscripten 6.0.11 used the configured Node launcher. Across all four
XML files, the executed target names and actions match the Jamfile,
including the sodium list. Each target built once per applicable lane.
The combined report failed with one failed run and 421 passing results.
These counts include four successful run-fail controls.

### Native signal handling

The host was Debian 13 with glibc 2.41 and GCC 14.2.0. The native command
above with variant=release returned zero from B2. The official XML
report correctly failed the lane. Only sodium_misuse failed at run time
with exit status 134. The control sodium_writes_nothing passed as an
expected failure. Running the native executable outside the sandbox
reproduced status 134. The default debug configuration also failed.

Run the isolated debug check from the superproject.

```sh
b2 -a -j2 --user-config=.local/user-config.jam toolset=gcc --dump-tests \
    --build-dir=bin/c-debug-misuse --out-xml=bin/native-misuse-debug.xml \
    libs/hash/test/c_suites//sodium_misuse
python3 tools/report/report.py --lane native.hash.c-suites=bin/native-misuse-debug.xml \
    --out bin/native-misuse-debug-report
```

The isolated report's hash.html had SHA-256
2f5d852b86ac05bbce19bda19608fe3d3ce2e715286c96287cbd67573fa2c5e1.
The upstream test at libsodium 77e1ce5d6dee871c49ef211222ba18ef0c486bda
uses successive SIGABRT handlers on native Linux. A separate C program
linked only to libc handled a single abort and exited successfully.
With a second abort inside the first handler, the first handler ran
and the process terminated with SIGABRT before the second handler
could exit normally. This reproduces the signal behavior independently
of any tree code. It does not establish a verdict on the Ubuntu CI host.
No configuration, test, dependency or pin was changed to bypass the failure.

## Full native regression

Hash commit 39c0616a1729aca440de4a0afe6eabf4fa9b0f5c, Debian 13 x86-64,
GCC 14.2.0, Boost 1.93.0. The dry run above serves as a manifest. The
actual invocation used a fresh directory and the default debug variant.
The build ran from the configured superproject with four workers.

```sh
b2 -j4 -a --user-config=.local/user-config.jam --dump-tests \
    --build-dir=bin/hash-native-full-39c0616 --out-xml=bin/hash-native-full.xml \
    toolset=gcc libs/hash/test libs/hash/example
python3 tools/report/report.py --lane native=bin/hash-native-full.xml \
    --out bin/hash-native-full-report
```

B2 updated 8,477 targets. Both B2 and the official reporter returned
zero. An independent check matched the 327 planned test names and 74
example output names to the XML rows from tools/report/lanes.py with a
nonempty verdict. Every row had exactly one build. All 401 passed with
no missing names, unexpected names or failures outside these targets.
The hash.html report had SHA-256
6fd77cbae4f48c735c968ae89c4f0b73a5af8c0d004e1d54986f740bc372ad87.

| Action | Passed |
| --- | ---: |
| Run | 255 |
| Compile | 56 |
| Expected link failure | 10 |
| Same program comparison | 6 |
| Checked example output | 74 |

The expected link failures check that the caller cannot omit a required
provider or silently use the wrong one. The XML includes declarations
for other toolsets. The planned set excludes those declarations and
the explicit C suites. The five categories count targets, not assertions.

## Aggregate documentation

The hash page and its API reference passed the rendered check. The
superproject build with `b2 -a doc` did not finish successfully. The
first pass lacked CMake for libdatachannel. With CMake 3.31.6 on PATH,
the static provider built successfully. The installed MrDocs 2026.9.29
reported ambiguous deduction of std::pair in Emscripten libc++ at
__algorithm/unwrap_range.h:65 for Asio, Beast, WebRTC and Trystero.
The superproject specifies a separately built MrDocs for Emscripten
references in tools/ci/mrdocs-emscripten. That generator was unavailable.
No failed generator invocation was retried with a different generator.

## Full WebAssembly regression

The three full library runs used hash d11ab102d661bcd26b6da8b98bad7f96055d58c2
and webcpp d35ce63d8a9aa7797c204a83a7289ce2a5862759 on Debian 13 x86-64.
The WASI SDK compiler was Clang 23.1.0 with Wasmtime 50.0.1. Emscripten
6.0.11 used the configured Node.js 24.22.3 launcher. This run gives
no browser verdict. The native run above used a different hash commit.

| Verified B2 action | WASIp2 | WASIp3 | Emscripten |
| --- | ---: | ---: | ---: |
| Test program run | 203 | 203 | 208 |
| Compile | 50 | 51 | 52 |
| Compile diagnostic | 54 | 54 | 0 |
| Expected compile failure | 0 | 0 | 1 |
| Expected link failure | 8 | 8 | 10 |
| Same program comparison | 5 | 5 | 5 |
| Checked example output | 65 | 65 | 68 |
| Total passed | 385 | 386 | 344 |

The three B2 builds, three individual reports and combined report returned
zero. For each lane the set of output paths in the XML matched the dry run.
There were no extra, missing, repeated, skipped or failed planned outputs.
Every run and example had one successful execution. The negative checks
failed at the expected step. Across the three lanes there were 1,115
target results, including 614 test program executions and 198 example
comparisons. The full results include the tree tests, the examples and
the trees_check benchmark correctness target. Do not add the 53 focused
checks per lane again. The explicit upstream C suites are separate.

### Reproduction and audit

Use Bash in the configured superproject. Set REF to this proposal's
reference directory. The optional timeout increases the WASI launch limit
on a shared machine. Keep the build paths identical in each pair of
invocations. The dry run lists scheduled outputs, including negative
tests. An unselected declaration alone does not schedule an output.

```bash
set -eu
export PYTHONPATH="$PWD/tools/report"
export WEBCPP_WASIP2_TEST_TIMEOUT=2400 WEBCPP_WASIP3_TEST_TIMEOUT=2400
export EMCC_CORES=1 BINARYEN_CORES=1
python3 -B "$REF/verify_lane_test.py"
out=bin/hash-regression
mkdir -p "$out"
check_hash_lane() {
    local name=$1
    shift
    local args=(-a -j2 --user-config=.local/user-config.jam --dump-tests
                --build-dir="$out/$name" "$@" libs/hash/test libs/hash/example)
    b2 -n "${args[@]}" > "$out/$name-plan.log" 2>&1
    b2 --out-xml="$out/$name.xml" "${args[@]}"
    python3 tools/report/report.py --lane "$name=$out/$name.xml" --out "$out/$name-report"
    python3 -B "$REF/verify_lane.py" "$name" "$out/$name-plan.log" "$out/$name.xml"
}
check_hash_lane wasip2 toolset=clang-wasip2 testing.launcher=tools/boost/asio-wasip2/run.sh
check_hash_lane wasip3 toolset=clang-wasip3 testing.launcher=tools/boost/asio-wasip3/run.sh
check_hash_lane emscripten toolset=emscripten
python3 tools/report/report.py --lane wasip2="$out/wasip2.xml" \
    --lane wasip3="$out/wasip3.xml" --lane emscripten="$out/emscripten.xml" --out "$out/all"
```

These SHA-256 digests identify the local reports. XML includes paths
and timing data that can vary between builds.

| Lane | XML | hash.html |
| --- | --- | --- |
| WASIp2 | 9b0cfc226ef807fe33732b0d152d562c0920c4e70386ded96f196ec2274c8ec8 | 12477668ca788afef8aac1ea2e600c5b0122f0fa6e79c497d5722623069dc51a |
| WASIp3 | b0d1ad5bca9ab8ebf9f12b49e943674ab737fd5f88d351780a558a4755acb11a | 3f1f5737c7b6db4c808068e26ada428f7eb01777c1531db78737d54dfd872c2e |
| Emscripten | 13e38f035e70fe66a243990c2a8061deb152ac2372afb9b667329b8d1184432c | dbef0ff756bac543b76098cefa1dbfd854dbebe884a1917c1d7bf85bfa93f312 |
| Combined | Three inputs above | 0a62f7e8120247fbea08dc7a919f6d05071eb41696494ec96187689bf1fb15d7 |

## Four full configurations at d11ab10

A fresh full native build used the same hash commit as the WebAssembly
runs above. The four input files thus all describe
d11ab102d661bcd26b6da8b98bad7f96055d58c2, before the empty-piece fix.
The native rows again comprise 255 runs, 56 compilations, 10 expected
link failures, six program comparisons and 74 checked examples.
Both the official report and the native plan audit passed. Each
scheduled output appeared exactly once. Of the 1,516 passing targets,
869 ran test programs and 272 checked example output. The remaining
375 checked compilation, diagnostics, linking or binary comparisons.
These counts exclude the consumer harness and separate C suites.

| Report | Passed | SHA-256 of hash.html |
| --- | ---: | --- |
| Native GCC 14.2.0 | 401 | 6fd77cbae4f48c735c968ae89c4f0b73a5af8c0d004e1d54986f740bc372ad87 |
| Native, WASIp2, WASIp3 and Emscripten | 1516 | fe607ec31142987a5bf1174b02e29f26f2ee97fed534bed31c5c6eb4f2fa6d3c |

The native XML had SHA-256
36df497df804ac5452bd8c9b93e3ff7ac63f7386e9fc57855df8677efa580214.
The HTML is identical to the previous native report because the test
names and verdicts did not change. The XML records the fresh build.

Continue the reproduction above. The local native run used four workers
instead of two.

```bash
check_hash_lane native toolset=gcc
python3 tools/report/report.py --lane native="$out/native.xml" \
    --lane wasip2="$out/wasip2.xml" --lane wasip3="$out/wasip3.xml" \
    --lane emscripten="$out/emscripten.xml" --out "$out/four"
```

## Chromium at 1593487

Hash commit 1593487538738b23c9e8fa1416be825a8e9af143 passed an additional
browser check. The official Emscripten launcher for hash runs Node.js.
The [supplemental driver](verify_chromium.py) follows the in-memory
Playwright approach in libs/data_formats/test/browser. It reads the two
hash Jamfiles and relinks the debug objects as browser modules with the
same exception modes, throw support and BearSSL archives. Node-specific
filesystem options stay out of the browser link. No sources are recompiled.

| Host | With exceptions | Without exceptions | Examples with checked output |
| --- | ---: | ---: | ---: |
| Chromium 156.0.8078.79 on Linux x86-64 | 11/11 | 11/11 | 19/19 |

All 41 runs returned zero from main and reported one successful exit.
Each test printed the Boost.Core success marker. All 19 examples matched
their expected output. There were no page errors, unexpected requests
or aborts. Each program ran in a fresh browser context with all resources
served from memory and service workers blocked. These are supplemental
executions of the same programs, separate from B2 totals. Firefox was
unavailable. No Firefox verdict is implied.

Use Python 3.12 with Playwright 1.62.0, Emscripten 6.0.11 and Chromium.
From the superproject root, set REF to this reference directory, BIN to
the webcpp/bin subdirectory of the completed Emscripten debug build and
OUTPUT to a dedicated writable output directory. EMXX and CHROME can
select the em++ and Chromium executables by absolute path.

```sh
python3 -B "$REF/verify_chromium.py" check "$BIN" "$OUTPUT"
python3 -B "$REF/verify_chromium.py" relink "$BIN" "$OUTPUT"
python3 -B "$REF/verify_chromium.py" run "$BIN" "$OUTPUT"
```

The initial Chromium launch failed when the sandbox denied setsockopt.
Only the run step needed repeating on a host permitting Chromium startup.
The driver rejected a missing object directory and a simulated change
to the expected output after linking. It also checks the input and
module digests before starting a browser. The generated reports stay
in OUTPUT. Their paths and times are specific to the local run.

| Artifact | SHA-256 |
| --- | --- |
| verify_chromium.py | 2fcf913b29e71ca8a526304773bcfbe93f058e87ebc6c2aa4426060b10938e68 |
| linked.json | c6ad0e45248f5b7f579127a5b38d913afdbb59a34307266dd87d890b42e927f0 |
| chromium.json | b1bb0e508c5941dd574c2b2fe4dd75dc5ce1c54d2720c5f06d9eef91d32528ff |

## Native Ubuntu recheck

The native.hash.c-suites release rerun used the WebCPP CI environment
ghcr.io/webcpporg/ci-environment@sha256:3a02e2fd0e6413ca1803cea4a8ac17b57a3aa70f864e54ef478fe5683983a59a
on x86-64 with Ubuntu 24.04, glibc 2.39 and Clang 18.1.3. The container
had read-only sources, no network and separate writable evidence storage.
Neither the dependency pins nor upstream code changed. Use the native
hash C entry from matrix.py own-lanes as LANE, a user-config.jam naming
the checkout's Boost distribution as CONFIG, and a fresh directory OUT.

```bash
export CC=clang-18 CXX=clang++-18
python3 tools/ci/matrix.py own-lane "$LANE" --user-config "$CONFIG" \
    --out-dir "$OUT" -- --build-dir="$OUT/build" -j2 variant=release
python3 tools/report/report.py \
    --lane native.hash.c-suites="$OUT/native.hash.c-suites.xml" \
    --out "$OUT/report"
```

Both commands exited zero. The 106 native cases passed, including
sodium_misuse. The native XML SHA-256 was
676b07546ae6e8d1ccced7362d402b6b5ee32450e9d137b0774d9880ad1c175e.
Combining this XML with the prior release XMLs for WASIp2 (105),
WASIp3 (105) and Emscripten (106) produced 422 passes in report.py.
The combined hash.html SHA-256 was
96509784d4273fe3d6ba92ae2ec654e515a6910e6d42c3f1e06afc888cc533ee.
Each active test had one build and run. The four sodium_writes_nothing
runs returned the expected failure. All other runs returned zero.
The Debian 13 result above remains a separate reproducible failure.
This local run used the CI image and does not establish a hosted CI verdict.

## Aggregate guide with the project generator

A fresh documentation job used the Emscripten-specific generator built
by tools/ci/mrdocs-emscripten/build.sh. That build passed its own tests
and reported LLVM 23.1.8. The hash input was dc8b301. The hash page
completed before the next source edits. The remaining libraries then
finished. From the configured superproject, with CMake on PATH and
GENERATOR pointing at the separate installation directory, run

```sh
bash tools/ci/mrdocs-emscripten/build.sh "$GENERATOR"
b2 -a -j2 --user-config=.local/user-config.jam \
  --build-dir=bin/hash-doc-dc8b301 \
  -sMRDOCS_EMSCRIPTEN="$GENERATOR/bin/mrdocs" toolset=gcc doc
```

The aggregate build exited successfully with 533 updated targets and
no warning or error diagnostics. SHA-256 of the local aggregate log
was 0fc421787a102375b24f3879c868cdec96ba6ce11085c34dfcfbca2e53aa448c.
At 5ef052b a separate hash-only guide and API reference build passed
the rendered check and updated 166 targets. These results distinguish
the earlier generator failure from the new, independently configured job.

At 0205413 the hash-only build again updated 166 targets. An incremental
run of the aggregate command above without `-a` updated 107 targets.
B2 exited zero and the log contains no warning or error diagnostics.
Its SHA-256 was
ed8676c29627ccccaa4e97d82a851d65ec63607d44498ab8c85b609f32ceb3c1.
The resulting hash page matched the standalone guide byte for byte.
To check the generated links, tree sections and API anchors, set
REFERENCE to this directory and run from the superproject root

```sh
python3 "$REFERENCE/verify.py" libs/hash --strict \
  --rendered libs/hash/doc/html/index.html
```
