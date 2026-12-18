# Emscripten qualification

The isolated build used the headers, tests, examples and `build.jam` from
proposal commit `1bd22d9096580e5ad34eabfa37b6c37191f01761`. All 112 files
matched that revision byte for byte. The WebCPP superproject was
`fe6c56028143a4901e2781f652287047a20e6b9e`.

On Linux x86-64, the clean b2 debug build used Emscripten 6.0.11 and
Boost 1.92.0. Node 24.22.3 ran the programs. The WebCPP XML report and
the [per-configuration check](../../../matrix.py) both passed. The
earlier run at `bbbf0d3` gave the same verdicts. The full matrix was
rebuilt after the allocator constructor change.

| Exception handling | Standalone headers | Compile | Expected rejection | Runtime | Examples matching output | Total |
|---|---:|---:|---:|---:|---:|---:|
| On | 36 | 5 | 10 | 15 | 16 | 82/82 |
| Off | 36 | 5 | 10 | 15 | 16 | 82/82 |

The ten rejected sources in each build failed on the intended constraints
or operations. The native-only global allocation counter has no Emscripten
result.

Headless Chromium 156.0.8078.79 and Playwright 1.62.0 then ran all
31 executable cases per mode. [The browser results](browser.csv) record
62 zero exits and 32 matching example outputs. An empty stdout field
means that the test asserts inside C++. These results cover Chromium
only.

## One target needs a growing heap

Before the test configuration change in `bbbf0d3`, Node aborted in `unit_views` when the index growth test
requested a 26,333,184-byte heap against a fixed 16,908,288-byte heap.
Relinking the same object with memory growth enabled passed. The
[Jamfile](../../../source/test/Jamfile) now gives only this test
`-sALLOW_MEMORY_GROWTH=1` on Emscripten. The [boundary tests](../../../source/test/unit/views.cpp)
exercise the 19-bit child count at 524,287 and 524,288 entries and
the 26-bit offset around 64 MiB. The change also restores the 64 MiB
check previously excluded on Emscripten. Applications set their own
memory budget.

## Reproduce the Node lane

Start in the isolated build directory created by the [native verification
instructions](../../../source/README.md#reproduce-the-native-review). Keep
`BOOST_ROOT` and `WEBCPP_ROOT` set. Provide the Emscripten 6.0.11 SDK root
as `EMSDK`, place Node and Python 3 on the path and use a writable cache.
Use an unmodified native `user-config.jam` as the starting point.

```sh
export PATH="$EMSDK/upstream/emscripten:$PATH"
export EM_CONFIG="$EMSDK/.emscripten"
export EMCC_CORES=1 BINARYEN_CORES=1
cp tools/ci/actions/emsdk/node.sh node-wrapper
chmod +x node-wrapper
sed -e "s|/path/to/emsdk|$EMSDK|" -e "s|/path/to/node|$PWD/node-wrapper|" \
    tools/ci/emsdk.jam > register-ems.jam
cat user-config.jam register-ems.jam > ems-config.jam
"$BOOST_ROOT/b2" --user-config=./ems-config.jam -sBOOST_SOURCE="$BOOST_ROOT" \
    -a -j2 --dump-tests --build-dir=bin --out-xml=ems.xml toolset=emscripten \
    exception-handling=on,off libs/bencode/test libs/bencode/example
python3 tools/report/report.py --lane emscripten=ems.xml --out report-ems
```

## Replay the executable cases in a browser

Set `REFERENCE` to the absolute path of this proposal's `reference` directory.
From the same build directory, use Python with Playwright, Chromium and
a fresh output directory. Set `CHROMIUM` to the executable, or omit the
option to use a Chromium previously installed by Playwright.

```sh
python3 "$REFERENCE/measurements/qualification/ems/browser.py" ems.xml browser --chromium "$CHROMIUM"
```

The [runner](browser.py) reads the object dependencies of each executable
from the XML. It links the same objects at `-O0`, drops debug symbols,
replaces the Node-specific filesystem with the web runtime and sets
`-sEXIT_RUNTIME=1` so the test driver can observe the return status from
`main`. Each program gets a fresh page. Playwright intercepts all requests
and supplies the HTML, JavaScript and Wasm files directly. No server or
external connection is needed. An abort, nonzero exit, timeout or example
output mismatch fails the run. Compile checks remain part of the b2 result.
