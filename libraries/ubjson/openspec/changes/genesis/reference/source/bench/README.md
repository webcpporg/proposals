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

Measured on 19 December 2026 from the committed sources (the hashes of
`native.cpp`, `run.sh` and every header are in `environment.txt`): Apple M5
Max (18 cores), macOS 27.0, Apple clang 21.0.0 (clang-2100.5.3.3), arm64,
Boost 1.93.0, the flags above. Other builds ran on the machine at the same
time (load averages 9.3, 12.6 and 12.6 over 1, 5 and 15 minutes before the
run, 7.8, 11.9 and 12.4 after it), so the numbers are pessimistic and noisy.
Median time per operation and throughput over the input size:

| Operation | small | records | binary | numbers |
|---|---:|---:|---:|---:|
| events | 77 ns | 79.0 us (482 MiB/s) | 2128 us (118 MiB/s) | 136.9 us (1027 MiB/s) |
| events_64 | 78 ns | 89.1 us (428 MiB/s) | 2008 us (124 MiB/s) | 174.2 us (808 MiB/s) |
| cursor | 84 ns | 85.8 us (444 MiB/s) | 2139 us (117 MiB/s) | 146.7 us (958 MiB/s) |
| view | 113 ns | 100.4 us (380 MiB/s) | 135 ns | 210.0 us (670 MiB/s) |
| parse_into | 131 ns | 146.8 us (260 MiB/s) | 3989 us (63 MiB/s) | 278.4 us (505 MiB/s) |
| parser_for_64 | 131 ns | 163.3 us (233 MiB/s) | 3946 us (63 MiB/s) | 311.0 us (452 MiB/s) |
| cursor_typed | 125 ns | 146.9 us (259 MiB/s) | 3928 us (64 MiB/s) | 275.9 us (510 MiB/s) |
| project_only | 26 ns | 34.0 us (1121 MiB/s) | 3.09 us | 131.0 us (1074 MiB/s) |
| view_and_project | 137 ns | 134.0 us (284 MiB/s) | 3.25 us | 341.1 us (412 MiB/s) |
| serialize | 150 ns | 121.7 us (313 MiB/s) | 13.8 us | 277.9 us (506 MiB/s) |
| serializer_64 | 131 ns | 129.5 us (294 MiB/s) | 18.3 us | 289.7 us (486 MiB/s) |
| round_trip | 292 ns | 273.1 us (140 MiB/s) | 3974 us (63 MiB/s) | 557.5 us (252 MiB/s) |

Native loops against the shared Wire paths, records corpus:

| Work | Native loop | Wire path |
|---|---:|---:|
| fill the manifest from the parser | native_handler 93.1 us | parse_into 146.8 us |
| write the manifest with the push encoder | encoder_direct 77.5 us | encoder_wire 106.9 us |

Reading the tables:

* The index of the binary corpus has five slots: the elements of `[$U#n`
  have none, so **view** takes 135 ns and projection copies the payload at
  once. The events, the cursor and typed parsing see one event per byte; the
  typed reader fills `std::vector<std::byte>` one element at a time, because
  its leaf conversion has no per-value state (a Wire gap). Use
  **view_and_project** for large binary values.
* The typed reader costs about 58% over the hand-written handler and the
  Wire output traversal about 38% over the hand-written encoder loop, for
  schema-independent code.
* Linux, WebAssembly and browser timings are unavailable: they were not
  measured for this stage.
