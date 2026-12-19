# webcpp::bencode

Read BitTorrent metadata and DHT messages, preserve the bytes of a signed or
hashed field, or decode application records directly. This header-only C++23
reference uses Boost 1.93 or newer. It implements the Bencode grammar locally.

| When you need to | Use | Example |
|---|---|---|
| Validate and navigate stable bytes with a fixed memory budget | `views::parse_view` | [Inspect a file entry](example/inspect.cpp) |
| Extract the original bytes for an info hash | `views::find_view` | [Read and update a torrent](example/torrent.cpp) |
| Handle fragments as they arrive | `basic_parser<Handler>` | [Stream a byte string](example/events.cpp) |
| Pull events from a complete buffer or a sequence of messages | `cursor` | [Walk a query and its reply](example/cursor.cpp) |
| Send a nested message into a caller buffer | `encoder` and `span_sink` | [Construct a DHT ping](example/dht.cpp) |
| Edit data in application-owned containers | `parse_into`, `parser_for<T>`, `adapters::project`, `serialize` | [Boost.Container and Boost.MultiIndex](example/records.cpp) |
| Convert nested records, renamed fields and binary-key maps | Boost.Describe and `adapters::field_name` | [Read and edit a manifest](example/mapping.cpp) |
| Integrate with WebCPP Codecs | `encode` and `decode<T>` | [Binary round trip](example/codecs.cpp) |
| Use generic WebCPP Wire algorithms | `adapters::wire_cursor`, `adapters::event_writer` | [Read and copy through Wire](example/wire.cpp) |

Use `<webcpp/bencode.hpp>` with the B2 target `/webcpp/bencode//bencode`.
The optional `<webcpp/bencode/codecs.hpp>` uses `/webcpp/bencode//codecs`.
Keep input storage alive and immutable when borrowing. A node also needs the
original index in place. The [guide](doc/guide.adoc) explains lifetimes,
canonical encoding and differences from Boost.JSON.

## Build and verify

Place this reference at `libs/bencode` in a configured WebCPP superproject.
WebCPP Config supplies the platform and exception settings. The library's
umbrella header uses Config alone among the WebCPP libraries. Check out
Codecs and Secure for the optional adapter and for all B2 examples, tests and
documentation targets, including the inspect example. From the superproject root run

```sh
b2 libs/bencode/example//inspect.output
b2 exception-handling=on,off libs/bencode/test libs/bencode/example
b2 libs/bencode/doc
```

B2 runs each example and checks its output. The torrent example reads a small
[offline binary fixture](example/torrent.input) on standard input. Pass a
filename to the executable to try a v1 torrent of at most 4096 bytes.
It writes the modified metadata into a separate buffer in memory.
The original file stays unchanged.

B2 generates the API reference with MrDocs and combines it with the guide at
`doc/html/index.html`. The [benchmark chapter](doc/benchmarks.adoc) compares
strict borrowed reads and navigation with libtorrent. See the
[view results](doc/view-results.adoc) for latency, instructions and heap use.
The [native suite](bench/) also measures field selection, events,
application records and canonical output. The [browser tables](doc/browser-results.adoc)
compare WebAssembly with WebTorrent's JavaScript codec in Chrome and Firefox,
including a separate profile for byte transfers. Results apply to the builds
and workloads identified in each section.

Distributed under the [Boost Software License 1.0](LICENSE_1_0.txt).
