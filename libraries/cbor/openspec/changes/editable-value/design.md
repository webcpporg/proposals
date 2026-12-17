# Design

## Context

The original wire API preserves tags, integer arguments and float fields. JSON projects a subset. An editable CBOR document needs independent ownership.

## Goals and non-goals

Use Boost.JSON access conventions where they have the same meaning. Preserve binary fields and typed keys. Keep semantic interpretation, base64, signing and application-specific views outside the owner.

## Decisions

- D1. Use a recursive Boost.Variant2 value and allocator-rebound Boost.Container storage. Extending Boost.JSON by inheritance loses derived data in its containers. Marker objects require escaping user keys and restricting mutation.
- D2. Preserve sign and unsigned integer argument, and validated float width and payload. Exact access returns the stored alternative. Mathematical extraction checks range and precision.
- D3. Use explicit arrays and maps. A value index always selects an array element. Select an integer map label through the map. Compare keys by CBOR data-model equivalence and reject duplicates.
- D4. Reuse the event parser and encoder. Keep the direct Boost.JSON adapter for compatible documents. Report access failures through the existing owned diagnostic and guard throwing conveniences.
- D5. Record timing and memory separately. Run JavaScript and Wasm on the same input in each browser and identify costs outside the measured interval.

## Risks and migration

Deep user-created trees require explicit limits during serialization. Unequal allocators can force a copy. Do not infer original wire bytes from an edited tree. Existing protocols can keep codecs and handlers. The editable document is optional. The wire-level enum is now `wire_kind` so the owning layer can expose `kind`. Update explicit references and switch labels in event and view consumers. The existing core convenience header remains independent of ownership. `dom.hpp` opts into the new headers. The public DOM distinguishes the outer tag from its content.

## Resource behavior

Construction rejects duplicate keys and preserves insertion order. Map equality compares matching entries regardless of order. Floating keys compare by widened IEEE payload, with both signs of zero equivalent. Integer keys and floating keys are distinct. A linear map scan avoids allocating an index. Inserting many unique keys can take quadratic time. Configure input, item and depth limits for untrusted sources. The parser also caps combined tag and container depth at 128.

The native adapter continues to use Boost.JSON storage for the JSON subset. Owned CBOR storage follows allocator rebinding through strings, keys and descendants. An extended Boost.Container allocator falls back to construction-based growth for immutable keys. This preserves relative pointers without requiring assignment to a key.

## Open questions

Benchmark thresholds and the need for an auxiliary map index depend on workloads. No performance threshold is a correctness requirement.
