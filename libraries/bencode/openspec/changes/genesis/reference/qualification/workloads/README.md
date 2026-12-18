# Replay the ten view workloads

This check uses the [view comparison inputs](../views/experiments/cases.hpp)
and [reader adapter](../views/experiments/web.cpp). It runs the optimized
reader with automatic growth and with an initial estimate of 8,192 records
on each target. The verification performs no timing.

Supply absolute paths to WebCPP, Boost 1.93.0, wasi-sdk and the
[libtorrent 2.1.3 checkout](https://github.com/arvidn/libtorrent/tree/87b77c039e98200e0e7625ddc5bdc55b44c7f2c1).
Make GCC and Wasmtime available on PATH. From this directory run

```sh
export X=/path/to/webcpp B=/path/to/boost_1_93_0
export WASI_SDK=/path/to/wasi-sdk LT=/path/to/libtorrent
out=$(mktemp -d)
bash replay.sh "$out"
```

The [driver](replay.cpp) checks both growth policies for identical traces
and full root coverage. Each trace includes each key and value in preorder,
with kind, encoded begin, exclusive end, payload offset, payload size and
immediate child count. Each line begins with the input name, byte count
and node count. The [runner](replay.sh) checks native sizes and counts
against the [original measurements](../views/summary.csv), compares the
complete WASIp2 and WASIp3 traces byte for byte against GCC and grants
the Wasm programs access to the three fixture copies. All builds use
C++23, `-O3`, `-DNDEBUG` and exceptions. See [the local run](replay.log).

The ten inputs cover 670,166 encoded bytes and 22,855 visited nodes per
policy on each target. Repeated runs use the same ten inputs. The browser step uses
the same three fixtures, embedded in an Emscripten executable.

With Emscripten 6.0.11, Node.js 26.7.0, Python Playwright, Chrome for
Testing and Playwright Firefox, continue in the same shell.

```sh
export CHROME=/path/to/chrome FIREFOX=/path/to/playwright/firefox
bash browser.sh "$out"
```

The [browser driver](compare.py) runs the same Wasm file in each browser,
then compares the complete text output with the original GCC trace.
The [trace digests](browser.log) identify the outputs after byte comparison.
The [performance study](../web/README.md) uses a separate build without
exceptions, covers other operations and times the runtime boundary.
