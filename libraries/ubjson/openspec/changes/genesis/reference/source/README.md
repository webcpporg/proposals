# webcpp::ubjson

Read and write Universal Binary JSON (UBJSON) Draft 12: stream events from
input split anywhere, pull them from a stable buffer, navigate an index
without copying, write with a validating encoder, or map described C++
records directly. This header-only C++23 library uses Boost 1.93 or newer
and the WebCPP Wire core, and implements the UBJSON grammar in one
resumable recognizer.

| When you need to | Use | Example |
|---|---|---|
| Write and read a described record | `serialize`, `parse_into` | [Quick start](example/quick_start.cpp) |
| Handle input that arrives in pieces | `basic_parser<Handler>` | [Streaming](example/streaming.cpp) |
| Map a nested manifest through every path | `parser_for<T>`, `cursor` with `adapters::typed_reader`, `parse_view` with `adapters::project` | [Manifest](example/manifest.cpp) |
| Write counted and optimized containers, binary data | `encoder` | [Counted containers](example/counted.cpp) |
| Forward generic events into the encoder | `adapters::event_writer` and `wire::forward` | [Bridge](example/bridge.cpp) |
| Integrate with WebCPP Codecs | `codecs::encode` and `codecs::decode<T>` | [Codecs](example/codecs.cpp) |

Use `<webcpp/ubjson.hpp>` with the B2 target `/webcpp/ubjson//ubjson`. The
optional `<webcpp/ubjson/codecs.hpp>` uses `/webcpp/ubjson//codecs`, which
needs Codecs and Secure. Keep input storage alive and unchanged while a
cursor or a view borrows it. The [guide](doc/guide.adoc) explains the
grammar, the readers, the writers and their lifetimes; the
[mapping](doc/mapping.adoc) explains application types;
[errors, limits and capabilities](doc/reference-tables.adoc) and the
[specification status](doc/specification.adoc) list every code, budget,
decision and difference from jsoncons 1.10.0.

## Build and verify

Place this library at `libs/ubjson` in a configured WebCPP superproject with
Config, Wire, Codecs and Secure. From the superproject root run

```sh
b2 exception-handling=on,off libs/ubjson/test libs/ubjson/example
b2 libs/ubjson/doc
```

B2 runs every example and compares its output with the `.expected`
transcript next to it. The tests cover every vector of the specification
checklist, every split and truncation of the fixtures, the cursor, the
views, the encoder, the serializer, the Wire mapping, the bridge, Codecs, a
deterministic differential and property suite, negative compile checks and
a fuzz entry (`test/fuzz.cpp`, for libFuzzer) with a deterministic smoke
run. The [benchmark](bench/README.md) measures release builds.

## Scope

Draft 12 only: BJData and the markers of earlier drafts are invalid. UBJSON
has no binary type; binary data is the optimized uint8 array `[$U#n`, which
is how `std::vector<std::byte>` is written. Infinity and NaN are refused on
output unless the encoder options say otherwise.
