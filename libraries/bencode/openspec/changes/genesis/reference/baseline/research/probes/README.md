# Reproducing the external codec comparison

These small drivers record how three upstream releases process [20 ASCII samples](inputs.txt). The JavaScript driver also exercises two binary dictionary cases. They use no WebCPP implementation. Results describe these specific releases and build settings. They do not establish conformance, interoperability, or performance.

Set `BOOST_INCLUDE` to the absolute path containing the Boost 1.93.0 headers. From a writable working directory, run `bash /path/to/probes/run.sh`, substituting its actual path. A fresh `codec-run.*` directory under the working directory holds the peer checkouts, binaries and new observations. The script prints its location. Compare the three text files there with [the recorded outputs](observed/). Diagnostic formatting may vary.

The recorded run used Debian 13 x86-64, GCC 14.2, Python 3.12.14, Node 24.22.3 and npm 11.19.1. It used C++20 and Boost 1.83 for libtorrent. The current script uses C++23 and the supplied Boost headers. It requires Bash, Git, cmp and network access to GitHub and npm. It verifies the release commits, uses the npm lockfile and compares both JavaScript codec files with their upstream sources. Downloads and compilation are local to the newly created directory.

The fbdtemme driver selects expected-lite's nonstandard implementation with `nsel_CONFIG_SELECT_EXPECTED=nsel_EXPECTED_NONSTD`. Version 1.0.1 calls `nonstd::make_unexpected`. Its pinned expected-lite release otherwise selects C++23 `std::expected`, which lacks this factory. Both the probes and comparison benchmarks use the same setting.

| Driver | What the output means |
| --- | --- |
| [libtorrent](libtorrent.cpp) | Builds the v2.1.3 codec translation units and error support with RTC disabled. Calls the span overload of `bdecode` with default limits and an error code, then separately calls `has_soft_error`, field accessors, conversion to `entry`, and `bencode`. `bytes` measures the root's `data_section()`. |
| [fbdtemme](fbdtemme.cpp) | The [Python wrapper](fbdtemme.py) runs each 1.0.1 API in a fresh process. `view` prints the root and, where present, the `info` slice. `dom` prints `encode(decode_value(s))`. A line beginning with `caught` records a caught exception. On this Linux run, status `-6` records a child ending with SIGABRT before the outer catch. Core files are disabled. The configuration uses release contract settings, SWAR integers, serial lengths, fmt 8.1.1, gsl-lite 0.40.0 and expected-lite 0.6.2. |
| [WebTorrent](webtorrent.mjs) | Invokes npm `bencode` 4.0.1 with `uint8-util` 2.3.3. `bytes` reports the input size. `position` records the cursor. `encoded` records the ASCII output after re-encoding. The final two records use hex for unambiguous display. |

The probes intentionally use short, fixed examples. There is no browser, WebAssembly, network protocol, streaming or resource usage measurement. They exercise the upstream public decoding paths directly, outside the WebCPP build. Token size is a local observation on this compiler.
