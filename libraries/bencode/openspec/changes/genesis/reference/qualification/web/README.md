# WebTorrent and WebCPP in the browser

Read the [benchmark chapter](../../source/doc/benchmarks.adoc) and
[generated browser tables](../../source/doc/browser-results.adoc).
The CLI uses already installed Chrome for Testing and the Playwright build
of Firefox. It intercepts all browser requests locally. No tracker, peer,
network transfer, hashing or WebTorrent application work is part of a sample.

## Reproduce

Start in this directory. Use the C++23 WebCPP superproject, Boost 1.93.0,
Emscripten 6.0.11 with its environment activated, Bash, GNU tools,
Node.js with npm, Python 3.10 or newer and Python Playwright. Point
`LIBTORRENT` at a Git checkout of libtorrent 2.1.3 at
`87b77c039e98200e0e7625ddc5bdc55b44c7f2c1`. Only the three named torrent
fixtures are read from that commit. The Wasm program links no libtorrent
code. The [peer source check](driver/PEER.md) documents the pinned browser
dependencies. Run the commands with absolute paths and fresh output folders.

```bash
export WEBCPP=/path/to/webcpp BOOST=/path/to/boost_1_93_0
export LIBTORRENT=/path/to/libtorrent
export CHROME=/path/to/chrome FIREFOX=/path/to/playwright/firefox
run=$(mktemp -d)
bash driver/build.sh "$run/build"
args=(--build "$run/build" --libtorrent "$LIBTORRENT" --chrome "$CHROME" --firefox "$FIREFOX")
python3 -B driver/run.py "${args[@]}" --out "$run/check" --check
python3 -B driver/run.py "${args[@]}" --out "$run/results"
python3 -B driver/report.py --input "$run/results" --chapter "$run/tables.adoc" --generate
```

The first run verifies both browsers without timing. The second must run
alone after compilation on an otherwise idle host. The third command validates
the measurements and creates the CSV summary and AsciiDoc. To audit the
archived data without a toolchain or browser, run `python3 -B driver/report.py`.
The command also detects changes in the generated tables. After collecting
an approved replacement data set, copy only `environment.json` and
`web-samples.csv` here, run `python3 -B driver/report.py --generate` and
review the surrounding prose with the new values.

## Workloads

| Operation | Input and output |
|---|---|
| Decode | Build a fresh owning result and keep it in its own runtime. Consume the identifier and payload size of the last record, plus the record count for the array. |
| Encode | Prepare the input object once, then produce a fresh canonical byte sequence per call. |
| Round trip | Decode and re-encode in one call without first returning the intermediate object to JavaScript. |
| Read field | Return the 20-byte node identifier at `a.id` in the DHT ping or the raw bytes of `info.name` in each torrent. |

The small, large binary and 1,024-object cases reproduce the same bytes
as the native suite. Both codecs must re-encode the owning records
byte for byte after their decode buffers have been overwritten.
For extraction, compare the requested field with independently specified
bytes. The v2 fixtures contain binary dictionary keys outside this field.
The test makes no claim that JavaScript can re-encode those documents
losslessly. Key ordering, spelling and overflow rules differ on general
inputs. Only well-formed canonical messages in the stated domain are timed.

The JS arm calls the original WebTorrent codec on a `Uint8Array`. The
C++ arm uses the public `parse_into` and `serialize` functions on described
records. Field selection uses `parse_view` plus two lookups. The input
allocation stays live across calls. The resident profile starts with bytes
in Wasm and observes a borrowed output span. The copy profile includes
`HEAPU8.set` on decode, round trip and field extraction, and
`HEAPU8.slice` on encode, round trip and field extraction. That slice
creates a JS-owned byte array. Both profiles include the JS to Wasm
calls and result checks. Decode leaves objects in C++ and does not measure
translation to dynamic JavaScript objects. The schema is known to WebCPP.
In JavaScript the decoder dynamically constructs objects. The timings
describe these application workflows, including those differences.

## Sampling and files

[The driver](driver/run.py) starts a fresh headless browser per seed
(193, 311 and 572), alternates browser order and shuffles 13 jobs.
[The page](driver/timing.js) runs all timed code with `performance.now()`.
For each job and implementation, calibration chooses an iteration count
targeting 10 ms. Five warm-up blocks precede 15 measured blocks per seed.
The three arms run in randomized order within each block. Every loop checks
a result token sum. The page compares the complete result before and after
the batches. Loading, Wasm instantiation, data transfer from the harness,
initial decoding for encoding, and full byte comparisons are outside the
timers. Allocations and garbage collection during the measured loops
contribute to elapsed time.

- [Environment](environment.json) records browser versions, CPU, binary sizes
  and SHA-256 digests of the executed artifacts and inputs.
- [Raw measurements](web-samples.csv) record the seed, block, run order,
  loop count and elapsed milliseconds per batch.
- [Summary](web-summary.csv) reports median and nearest-rank p95 of 45
  batch means in microseconds per operation. These percentiles characterize
  batches. They cannot estimate the tail of individual calls.

The browser setup has no equivalent hardware instruction or per-operation
heap counter across both engines. The configured Wasm linear memory size is
an addressable buffer size. It does not measure allocation demand or RSS.
