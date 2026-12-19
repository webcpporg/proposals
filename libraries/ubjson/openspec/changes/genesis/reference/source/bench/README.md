# Native UBJSON measurements

`native.cpp` times the readers and writers of the library on deterministic
corpora, in a release build, and verifies every operation before timing it.
It is a program, not a registered test, and it compares nothing outside this
library.

## Reproduce

Run from this directory with an extracted Boost 1.93.0, the WebCPP
superproject (for Config) and the include directory of the Wire library:

```sh
export BOOST=/path/to/boost_1_93_0
export WEBCPP=/path/to/webcpp
export WIRE=/path/to/wire/include
export CXX=clang++
bash run.sh /tmp/ubjson-check --check
bash run.sh /tmp/ubjson-bench
```

The script compiles exactly

```sh
$CXX -std=c++23 -O3 -DNDEBUG -I../include -I"$WIRE" -I"$WEBCPP/libs/config/include" \
    -isystem "$BOOST" native.cpp -o native
```

and writes `environment.txt` (compiler, system, flags, hashes of the sources)
and `timing.csv` (`corpus,operation,input_bytes,median_ns,min_ns,mib_per_s`).
`--check` stops after the verification.

## Corpora

A 64-bit linear congruential generator with seed 20261219 builds every corpus.

| Corpus | Bytes | Content |
|---|---:|---|
| small | 27 | the shared `file_entry{"demo", 42}` |
| records | 39,943 | a manifest of 1,024 entries whose lengths spread over every integer marker (H above 2^63-1 included) and 16 tags |
| binary | 262,183 | a name and 256 KiB of binary data, `[$U#n` |
| numbers | 147,484 | 8,192 doubles and 8,192 int64 values in two counted arrays |

## Operations

* **events**, **events_64**: the push parser with a native-event handler that
  counts events, over the whole input or in 64-byte writes.
* **cursor**: a cursor walked to its end.
* **view**: `parse_view` into a growable index from the default resource.
* **parse_into**, **parser_for_64**, **cursor_typed**: the destination filled
  through `wire::typed_reader`, by the parser over the whole input, by the
  parser in 64-byte writes, and by a cursor through `wire::drive`.
* **project_only**: `adapters::project` from an existing index;
  **view_and_project** includes the index.
* **serialize**: the complete encoding into a new string through the
  serializer; **serializer_64**: the serializer drained through a 64-byte
  buffer, without collecting the output.
* **round_trip**: serialize then parse_into.
* **native_handler**: a hand-written handler of named callbacks that fills
  the records manifest, against **parse_into** (the shared Wire typed reader).
* **encoder_direct**: a hand-written loop over the push encoder writing the
  records manifest, against **encoder_wire** (the Wire output traversal and
  structural writer over the same encoder, into the same sink).

Each operation runs three warm-up calls, then 15 batches of at least 20 ms;
the median and the minimum time per operation are reported. Timed calls
include constructing and destroying their results.

## Results

Measured on 19 December 2026: Apple M5 Max (18 cores), macOS 27.0,
Apple clang 21.0.0 (clang-2100.5.3.3), arm64, Boost 1.93.0, the flags above.
Other builds ran on the machine at the same time (load averages 14.6 to 22.0
over 1, 5 and 15 minutes before and after the run), so the numbers are
pessimistic and noisy. Median time per operation and throughput over the
input size:

| Operation | small | records | binary | numbers |
|---|---:|---:|---:|---:|
| events | 79 ns | 75.8 us (503 MiB/s) | 2096 us (119 MiB/s) | 136.5 us (1030 MiB/s) |
| events_64 | 78 ns | 85.8 us (444 MiB/s) | 2021 us (124 MiB/s) | 170.6 us (825 MiB/s) |
| cursor | 83 ns | 83.4 us (457 MiB/s) | 2115 us (118 MiB/s) | 145.1 us (969 MiB/s) |
| view | 110 ns | 97.8 us (389 MiB/s) | 131 ns | 207.2 us (679 MiB/s) |
| parse_into | 127 ns | 144.0 us (265 MiB/s) | 3903 us (64 MiB/s) | 277.4 us (507 MiB/s) |
| parser_for_64 | 127 ns | 156.5 us (243 MiB/s) | 3835 us (65 MiB/s) | 306.6 us (459 MiB/s) |
| cursor_typed | 123 ns | 138.5 us (275 MiB/s) | 3883 us (64 MiB/s) | 275.6 us (510 MiB/s) |
| project_only | 26 ns | 35.2 us (1083 MiB/s) | 3.06 us | 133.4 us (1054 MiB/s) |
| view_and_project | 137 ns | 132.5 us (288 MiB/s) | 3.29 us | 336.3 us (418 MiB/s) |
| serialize | 149 ns | 119.6 us (318 MiB/s) | 13.4 us | 278.9 us (504 MiB/s) |
| serializer_64 | 129 ns | 125.6 us (303 MiB/s) | 17.7 us | 289.6 us (486 MiB/s) |
| round_trip | 287 ns | 263.8 us (144 MiB/s) | 3919 us (64 MiB/s) | 561.1 us (251 MiB/s) |

Native loops against the shared Wire paths, records corpus:

| Work | Native loop | Wire path |
|---|---:|---:|
| fill the manifest from the parser | native_handler 87.6 us | parse_into 144.0 us |
| write the manifest with the push encoder | encoder_direct 75.9 us | encoder_wire 105.0 us |

Reading the tables:

* The index of the binary corpus has five slots: the elements of `[$U#n`
  have none, so **view** takes 131 ns and projection copies the payload at
  once. The events, the cursor and typed parsing see one event per byte; the
  typed reader fills `std::vector<std::byte>` one element at a time, because
  its leaf conversion has no per-value state (a Wire gap). Use
  **view_and_project** for large binary values.
* The typed reader costs about 65% over the hand-written handler and the
  Wire output traversal about 38% over the hand-written encoder loop, for
  schema-independent code.
* Linux, WebAssembly and browser timings are unavailable: they were not
  measured for this stage.
