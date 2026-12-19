## Why

Decision 31 gives complete conversions a single owner. An owning decode creates a new
value, which prevents a service from keeping a record's reserved storage between
requests. The owner chose option D on 2026-12-19 to make direct reuse part of Codecs.

## What Changes

- Add `codecs::decode_into(format, input, destination)` for mutable application values
  with a direct value codec hook. Reuse the existing operation entry and input budgets.
- Give the caller an explicit failure contract for a partially populated destination.
- Apply the existing saturated-size refusal to value encoders using caller spans.
- Keep `encode(format, value)` and `decode<T>(format, input)` as the owning forms.
- Remove redundant complete operations including `serialize` and `parse_into` from the
  format modules. Keep their parsers, cursors, views, projection, encoders and serializers.
- Consolidate the six adapters under the optional targets of `webcpp::data_formats`.
  Wire remains independent of Codecs and all concrete formats.

## Capabilities

### New Capabilities

- `decode-into` covers typed value decoding into existing application storage.

### Modified Capabilities

None. Existing codecs opt in without changing the behavior of their owning operations.

## Impact

- **Kind:** own, header-only C++23, BSL-1.0, Copyright (c) 2026 WebCpp.org.
- **Implementation:** [Codecs branch](https://github.com/webcpporg/codecs/tree/wire/decode-into)
  and [verification record](reference/STATUS.md).
- **Status:** draft. The new overload is additive in Codecs. Moving CBOR to the family
  namespace without aliases is a breaking change for the next incompatible release.
- **Compatibility:** A value encoder returning `SIZE_MAX` now gives `input_too_long`
  for span output as well as owning output. Consumers that retry `output_too_small`
  should check their format budget when the size is refused.
- **Dependencies:** no format includes or new dependencies in Codecs. A consumer of a
  complete conversion selects the corresponding optional adapter.
