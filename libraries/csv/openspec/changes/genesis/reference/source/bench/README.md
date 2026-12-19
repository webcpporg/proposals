# Native CSV measurements

`native.cpp` times every reading and writing path of the library over the
same two deterministic tables, the direct native loops beside the shared Wire
paths. It is not a test and B2 does not build it. Every measurement below is a
release build (`-O3 -DNDEBUG`); nothing was measured in debug.

## Reproduce

From this directory, with an extracted Boost 1.93.0, the WebCPP superproject
(for Config, Codecs and Secure) and the Wire source tree:

```sh
export BOOST=/path/to/boost_1_93_0
export WEBCPP=/path/to/webcpp
export WIRE=/path/to/wire        # the directory holding include/webcpp/wire.hpp
export CXX=clang++
bash run.sh /tmp/csv-bench --check   # build and verify every result, no timing
bash run.sh /tmp/csv-bench           # build, verify, then write timing.csv
```

`run.sh` compiles Boost.Charconv's sources and `native.cpp` with
`-std=c++23 -O3 -DNDEBUG`, writes `environment.txt` (compiler, system,
flags) and `timing.csv`. Before any timing the program checks that every
reader returns the generated records and that every writer produces the same
bytes as `csv::serialize`.

## Inputs

A splitmix64 generator with seed `0x6373762D62656E63` ("csv-benc") builds
20,000 records of a described `item` (`std::string name`, `std::uint64_t
size`, `double ratio`, `std::string note`). The `plain` table needs no
quotes; in the `quoted` table 30% of the notes hold a comma and two quotes, so
those fields are quoted with doubled quotes. Both tables have a header and CRLF
line breaks: 1,202,413 and 1,395,309 bytes.

## Operations

| Operation | What one run does |
|---|---|
| `parser_events` | `basic_parser` with a counting handler over the whole table in one write |
| `parser_events_4k` | the same in writes of 4,096 bytes |
| `cursor_native` | `csv::cursor`, counting field_end events (the direct loop) |
| `cursor_wire_drive` | `csv::wire_cursor` pumped by `wire::drive` into a counting visitor (the shared Wire path) |
| `view_index` | `parse_view` with the default memory resource |
| `view_fixed` | `parse_view` into caller storage |
| `parse_into` | the table into `std::vector<item>` through `wire::typed_reader` |
| `project` | `adapters::project` of a prebuilt index into `std::vector<item>` (the index is not timed) |
| `encoder_native` | the native encoder, field by field, numbers formatted by the caller (the direct loop) |
| `write_wire` | `adapters::write`: the shared Wire traversal into the same encoder and sink |
| `serialize` | `csv::serialize`, through the pull serializer |
| `serializer_4k` | `csv::serializer` read into a 4,096-byte buffer |
| `codecs_encode` | `codecs::encode`: an exact counting pass, then the write |
| `round_trip` | `serialize` then `parse_into` |

## Results

Apple M5 Max, macOS 27.0, Apple clang 21.0.0 (clang-2100.5.3.3), measured on
2026-12-19. Each figure is the median of 7 batches of at least 50 ms. The raw
file is `results/apple-clang-21-m5max.csv`.

| Operation | plain MB/s | plain ns/row | quoted MB/s | quoted ns/row |
|---|---:|---:|---:|---:|
| `parser_events` | 441.4 | 136.2 | 453.5 | 153.8 |
| `parser_events_4k` | 408.7 | 147.1 | 390.5 | 178.7 |
| `cursor_native` | 411.3 | 146.2 | 413.8 | 168.6 |
| `cursor_wire_drive` | 351.5 | 171.0 | 373.0 | 187.0 |
| `view_index` | 381.7 | 157.5 | 408.7 | 170.7 |
| `view_fixed` | 401.9 | 149.6 | 385.6 | 180.9 |
| `parse_into` | 245.7 | 244.6 | 238.5 | 292.5 |
| `project` | 678.2 | 88.6 | 593.7 | 117.5 |
| `encoder_native` | 322.7 | 186.3 | 315.4 | 221.2 |
| `write_wire` | 287.5 | 209.1 | 309.0 | 225.8 |
| `serialize` | 262.3 | 229.2 | 266.2 | 262.1 |
| `serializer_4k` | 266.0 | 226.0 | 318.0 | 219.4 |
| `codecs_encode` | 183.3 | 328.0 | 217.4 | 320.9 |
| `round_trip` | 133.4 | 450.7 | 136.2 | 512.0 |

Linux (GCC 14, Clang 18), WebAssembly and Windows timings: `unavailable`;
they were not measured for this proposal.

## Reading the numbers

- The Wire cursor takes about 17% more time than the native cursor on the
  plain table (171 against 146 ns per row): it unescapes no field there, so the
  difference is the generic event and the pump.
- The typed paths do the conversions the native loops leave to the caller:
  `parse_into` converts two numbers per row and copies two strings, so it
  runs at about 245 MB/s against 440 MB/s for the bare events.
- `write_wire` takes 12% more time than `encoder_native` on the plain table
  and 2% more on the quoted one; `serialize` adds the serializer's packet.
- `codecs_encode` writes the table twice, once to count and once to store,
  as the Codecs contract asks.
