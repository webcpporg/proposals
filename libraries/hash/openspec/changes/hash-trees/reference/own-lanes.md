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
| native.hash.c-suites | 106 | - | - | blocked, awaiting final XML |
| wasip2.hash.c-suites | 105 | 105 | 0 | pass, local release build |
| wasip3.hash.c-suites | 105 | 105 | 0 | pass, local release build |
| emscripten.hash.c-suites | 106 | - | - | not_run |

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
The other cases have no reliable verdict here.

- native: 4 cases in 113 s
- wasip2: 4 cases in 89 s
- wasip3: 4 cases in 101 s
- emscripten: 4 cases in 107 s
- hash_jamfiles_test: ok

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
directories and fresh XML. Each pass includes 101 sodium cases, one
expected failure, two BLAKE3 cases and the full XKCP target. These
results are separate from the ordinary hash tests and tree family runs.

| Local lane | SHA-256 of the per-lane hash.html |
| --- | --- |
| wasip2 | 1ad341b39a8e6fc28ebcc567d8e9c2900818442605a80e1c821aacb6035c82b5 |
| wasip3 | 25ec0d24bbb0bc076d8edc411a1d3ea82e090158654c6a9ef9f4b07f2f1f7bde |
