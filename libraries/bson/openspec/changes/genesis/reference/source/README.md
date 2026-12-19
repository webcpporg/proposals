# webcpp::bson

Read, check and write BSON 1.1 documents exactly, from fragments, complete
buffers or application records. This header-only C++23 library uses Boost
1.93 or newer and builds on WebCPP Wire for records, events, cursors and
incremental output. It keeps every BSON type, field order, repeated names,
double and decimal128 bits and every binary subtype, and reports each
malformation with a stable error and its byte offset.

| When you need to | Use | Example |
|---|---|---|
| Validate and navigate stable bytes without copying | `parse_view` | [Quick start](example/quick_start.cpp) |
| Handle fragments as they arrive, or pull events | `basic_parser<Handler>`, `cursor`, `wire_cursor` | [Streaming](example/streaming.cpp) |
| Write documents of native BSON types | `encoder<Sink>` | [Native types](example/native_types.cpp) |
| Read and write described records, sequences and maps | `parse_into`, `adapters::project`, `serialize`, `serializer` | [Mapping a manifest](example/mapping.cpp) |
| Integrate with WebCPP Codecs | `codecs::encode`, `codecs::decode<T>` | [Codecs](example/codecs.cpp) |

Use `<webcpp/bson.hpp>` with the B2 target `/webcpp/bson//bson`. The
optional `<webcpp/bson/codecs.hpp>` uses `/webcpp/bson//codecs`. Keep the
input alive and unchanged while views or cursors borrow it, and keep a
serializer's source unchanged until it is done. The [guide](doc/guide.adoc)
explains the readers, the encoder, the serializer, the mapping, every error
and the specification checklist.

## Build and verify

Place this reference at `libs/bson` in a configured WebCPP superproject,
with Wire at `libs/wire`, and Codecs and Secure for the optional adapter,
the tests and the documentation. From the superproject root run

```sh
b2 libs/bson/example//quick_start.output
b2 exception-handling=on,off libs/bson/test libs/bson/example
b2 libs/bson/doc
```

B2 runs each example and compares its output with the transcript beside
it. The test `corpus` checks every reader against the MongoDB BSON corpus,
which [test/external/bson-corpus](test/external/bson-corpus/README.md)
holds unchanged under its own licence, CC BY-NC-SA 3.0 US; a first argument
or `WEBCPP_BSON_CORPUS` names another copy. External test data keeps its
original notices under `test/external/`.
The [benchmarks](bench/README.md) measure every reader and writer in
release mode.

Distributed under the [Boost Software License 1.0](LICENSE_1_0.txt).
