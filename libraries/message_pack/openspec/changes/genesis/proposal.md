## Why

> **Migration input.** The [unified Data Formats proposal](../../../../data_formats/openspec/changes/genesis/proposal.md)
> now owns this component. This record preserves the standalone prototype, its
> original API and its qualification history. New consumers use
> `webcpp::data_formats::message_pack` and the optional Codecs adapter.

MessagePack is a widely used binary format for RPC, caches, logs and storage. WebCPP has no
MessagePack library. The common implementations take positions the specification does not
require, and some lose data, as reading their sources shows (msgpack-c `cpp_master` 3863319,
jsoncons v1.10.0): msgpack-c allocates from an untrusted count before reading the
elements and accepts invalid timestamps as plain extensions; jsoncons converts non-str map keys to
strings, reports extension types without their sign and reads negative 96-bit timestamps with the
wrong sign. Applications need every legal value preserved, bounded resource use on untrusted
input, and the same application types they already map to Bencode and CBOR through WebCPP Wire.

## What Changes

- Add `webcpp::message_pack`, a header-only implementation of the MessagePack specification at
  msgpack/msgpack commit 8aa09e2, with one resumable token recognizer stepped by every input path.
- Push parsing (`basic_parser<Handler>`) over fragments of any size, a pull `cursor` that models
  `wire::event_cursor`, and borrowed views (`parse_view`, `document_view`, `value_view`) with
  exact original intervals, over a caller-selected `std::pmr` resource or caller storage.
- A validating `encoder<Sink>` over Wire sinks: minimal widths by default, any legal width on
  request, the specification's compatibility mode, an optional UTF-8 check and a deterministic
  profile (keys ordered by their encodings) that is a library policy, not part of the
  specification.
- The timestamp extension: decoding and encoding of the 32, 64 and 96-bit layouts with checked
  nanoseconds, conversions to and from `sys_time`, and a typed leaf.
- The Wire binding: described records as maps with str keys in declaration order, `std::string`
  as UTF-8 str with an opaque opt-in, `std::vector<std::byte>` as bin, exact integers, floats that
  keep their width, `parse_into`, `parser_for<T>`, `adapters::project`, `serialize`, the pull
  `serializer`, an event writer for `wire::forward` and an optional Codecs format. See the
  [compiled manifest example](reference/source/example/manifest.cpp).

## Capabilities

### New Capabilities

- `message_pack` specifies the grammar, the readers, the encoder, the timestamp extension, the
  typed mapping, diagnostics and budgets.

### Modified Capabilities

None. The binding uses Wire's existing extension points and the optional Codecs adapter uses
Codecs' existing `value_codec` point.

## Impact

- **Kind:** own. BSL-1.0, Copyright (c) 2026 WebCpp.org.
- **Implementation:** [reference implementation](reference/source/). The intended repository is
  webcpporg/message_pack (not created; the owner creates it).
- **Status:** draft. Local reference tested on Apple Clang, GCC 14 on Linux, WASIp2 and
  Emscripten in both exception modes; Clang 18 on Linux passes only with a one-line Wire change
  ([O8](design.md#open-questions)). See [status](reference/STATUS.md).
- **Dependencies:** C++23, Boost 1.93 or newer (System, Container, Describe, Mp11, Variant2,
  Compat through Wire) and WebCPP Config and Wire. Only the optional adapter needs WebCPP Codecs.
- **Targets:** native, Emscripten, WASIp2 and WASIp3.
