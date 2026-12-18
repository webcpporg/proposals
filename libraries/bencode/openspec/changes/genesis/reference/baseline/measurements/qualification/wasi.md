# WASI qualification

Each row covers a clean C++20 debug build with Boost 1.92.0 of the [tests](../../source/test/Jamfile)
and [examples](../../source/example/Jamfile). Each exception setting has its own
b2 XML file and WebCPP report verdict. The earlier [direct compiler runs](../wasi/README.md)
measured two acceptance programs separately.

| Target | Exceptions | Headers alone | Positive compiles | Expected compile failures | Programs run | Example outputs matched | WebCPP verdict |
|---|---|---:|---:|---:|---:|---:|---|
| WASIp2 | on | 36 | 5 | 10 | 15 | 16 | 82/82 passed |
| WASIp2 | off | 36 | 5 | 10 | 15 | 16 | 82/82 passed |
| WASIp3 | on | 36 | 5 | 10 | 15 | 16 | 82/82 passed |
| WASIp3 | off | 36 | 5 | 10 | 15 | 16 | 82/82 passed |

Only `unit_allocation`, which replaces the native allocation operators,
is excluded by the test declarations. Each row covers 82 of 83 declared
checks. The 15 runtime programs include both acceptance tests, generated
trees and the mutation smoke test. The 16 examples are executed and checked
against their expected output. A successful negative test means that its
translation unit failed to compile as intended.

The XML actions confirm `-fwasm-exceptions` with the non-legacy Wasm exception
model for the enabled builds and `-fno-exceptions` for the disabled builds.
The first diagnostic for every negative translation unit matched across the
four configurations. These are local Wasmtime runs on Linux x86-64.

All four rows use a fixed copy of the reference source at
`1bd22d9`, including the constrained constructors and the supplied
allocator compile contract. Every configuration exercises the 64 MiB
offset boundary. The Boost.Interprocess remap case inside the allocator
program is specific to native builds with exceptions.

## Earlier runs

Preview 2 passed 82 checks with exceptions enabled at `34c7d63` and
again at `bbbf0d3`. The three other configurations passed with frozen
inputs from `5b10cbb`. These earlier results are excluded from the table.

During an earlier Preview 2 run with exceptions disabled, Clang stopped
while compiling `unit_conversion_codecs` as the source tree was being
edited. The cause was not established. The XML report identified one
failed compile even though b2 exited with status zero. A separate clean
build and run of that target passed. The entire suite then passed in
a fresh build from the fixed copy.

## Reproduce

Follow the [native build instructions](../../source/README.md) first.
In the build directory created by `verify.py`, keep `BOOST_ROOT` set to
the extracted Boost 1.93.0 tree for the new C++23 build. Set `WASI_SDK` to the absolute installation
path for WASI SDK 34.0 (Clang 23.1.0). Put Wasmtime 50.0.1 on the path.

```bash
set -e
export RAYON_NUM_THREADS=1
cat user-config.jam - > wasi-config.jam <<EOF
local wasi-sdk = "$WASI_SDK" ;
modules.poke : WASI_SDK : \$(wasi-sdk) ;
for local preview in wasip2 wasip3
{
    using clang : \$(preview) : \$(wasi-sdk)/bin/clang++
      : <cflags>--target=wasm32-\$(preview) <cxxflags>--target=wasm32-\$(preview)
        <linkflags>--target=wasm32-\$(preview)
        <archiver>\$(wasi-sdk)/bin/llvm-ar <ranlib>\$(wasi-sdk)/bin/llvm-ranlib ;
}
EOF
for target in wasip2 wasip3; do
    launcher=wasmtime
    if [ "$target" = wasip3 ]; then
        launcher="$PWD/tools/boost/asio-wasip3/run.sh"
    fi
    for mode in on off; do
        run="$target-$mode"
        "$BOOST_ROOT/b2" --user-config=./wasi-config.jam -sBOOST_SOURCE="$BOOST_ROOT" \
            -a -j2 --dump-tests --build-dir="bin/$run" --out-xml="$run.xml" \
            "toolset=clang-$target" "testing.launcher=$launcher" "exception-handling=$mode" \
            libs/bencode/test libs/bencode/example
        python3 tools/report/report.py --lane native=native.xml \
            --lane "$target=$run.xml" --out "report-$run"
    done
done
```

Read each `report-*/bencode.html`. The native column comes from the prerequisite
build. Only the WASI column of each report contributes to the corresponding row
above. A missing run cannot establish a pass.
