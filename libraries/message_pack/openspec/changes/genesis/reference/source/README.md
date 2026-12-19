# webcpp::message_pack

Read and write [MessagePack](https://github.com/msgpack/msgpack/blob/8aa09e2a6a9180a49fc62ecfefe149f063cc5e4b/spec.md)
with every legal value preserved: integers from -(2^63) to 2^64-1, floats with
their exact bits, str and bin as distinct families, map keys of any type,
extensions with signed types and the timestamp extension. This header-only
C++23 library uses Boost 1.93 or newer and the shared WebCPP Wire contracts.

| When you need to | Use | Example |
|---|---|---|
| Write values one by one, with checked counts and minimal widths | `encoder<Sink>` | [Quick start](example/quick_start.cpp) |
| Navigate a complete document repeatedly, with exact original bytes | `parse_view` | [Quick start](example/quick_start.cpp) |
| Handle input fragments as they arrive | `basic_parser<Handler>` | [Streaming](example/streaming.cpp) |
| Pull events or run Wire algorithms | `cursor` | [Quick start](example/quick_start.cpp) |
| Read and write application types described with Boost.Describe | `parse_into`, `parser_for<T>`, `adapters::project`, `serialize`, `serializer` | [Manifest](example/manifest.cpp) |
| Use application extensions and timestamps | `encoder::ext`, `encoder::timestamp`, `value_view::as_timestamp` | [Extensions](example/extensions.cpp) |
| Integrate with WebCPP Codecs | `codecs::encode` and `codecs::decode<T>` with `formats::message_pack` | [Codecs](example/codecs.cpp) |

Use `<webcpp/message_pack.hpp>` with the B2 target
`/webcpp/message_pack//message_pack`. The optional
`<webcpp/message_pack/codecs.hpp>` uses `/webcpp/message_pack//codecs`. Keep
input storage alive and unchanged while views, cursors or events borrow it. The
[guide](doc/guide.adoc) explains every reader, the encoder, the errors and the
limits; [mapping](doc/mapping.adoc) covers application types and
[conformance](doc/conformance.adoc) the specification checklist and the
decisions where the specification is silent.

## Build and verify

Place this tree at `libs/message_pack` in a configured WebCPP superproject,
with Config and Wire. Check out Codecs and Secure for the optional adapter and
for the B2 examples, tests and documentation, which select it. From the
superproject root run

```sh
b2 libs/message_pack/example//quick_start.output
b2 exception-handling=on,off libs/message_pack/test libs/message_pack/example
b2 libs/message_pack/doc
```

B2 runs each example and checks its output. [bench/](bench/) measures every
input and output path in release mode; its README holds the build command and
the results.

Distributed under the [Boost Software License 1.0](LICENSE_1_0.txt).
