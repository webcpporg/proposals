# webcpp::csv

Read and write RFC 4180 tables with every dialect choice explicit and strict
by default: stream them in chunks, walk them with a cursor, index them over a
stable buffer with raw slices and unescaped values, write them with an
encoder that quotes exactly when needed, and map them to described records
through Wire. This header-only C++23 library uses Boost 1.93 and WebCPP Wire.

| When you need to | Use | Example |
|---|---|---|
| Read a table into records, or write records as a table | `parse_into`, `serialize` | [Quick start](example/quick_start.cpp) |
| See raw slices, unescaped values and quoted output | `parse_view`, `field_view`, `encoder` | [Quoted rows](example/quoted_rows.cpp) |
| Handle a table as its chunks arrive | `basic_parser<Handler>`, `parser_for<T>` | [Streaming](example/streaming.cpp) |
| Find columns by name, select RFC 7111 cells, read generic events | `document_view`, `fragment`, `wire_cursor` | [Inspect a table](example/inspect.cpp) |
| Turn a nested model into tables | `table_source`, `adapters::project` | [The manifest](example/manifest.cpp) |
| Integrate with WebCPP Codecs | `codecs::encode`, `codecs::decode<T>` | [Codecs](example/codecs.cpp) |

Use `<webcpp/csv.hpp>` with the B2 target `/webcpp/csv//csv`. The optional
`<webcpp/csv/codecs.hpp>` uses `/webcpp/csv//codecs`. Keep input storage
alive and unchanged while a cursor, an index or a view borrows it. The
[guide](doc/guide.adoc) explains the dialect, every reader and writer, the
typed mapping, the error codes and limits, and the conformance decisions.

## Build and verify

Place this library at `libs/csv` in a configured WebCPP superproject, with
Wire at `libs/wire`. Check out Codecs and Secure for the optional adapter and
for the B2 examples, tests and documentation. From the superproject root run

```sh
b2 libs/csv/example//quick_start.output
b2 exception-handling=on,off libs/csv/test libs/csv/example
b2 libs/csv/doc
```

B2 runs each example and checks its output against the `.expected`
transcript beside it. The [benchmark](bench/README.md) builds in release mode
outside B2 and records its results and environment.

Distributed under the [Boost Software License 1.0](LICENSE_1_0.txt).
