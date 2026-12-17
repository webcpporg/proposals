# Editable CBOR documents

## Why

Jade messages contain byte strings and WebAuthn credentials use negative integer keys. Applications must edit documents even without knowing a schema. The existing strict JSON projection cannot preserve these types.

## What Changes

Add an optional allocator-aware document tree and binary input and output over the existing event engine. Retain direct codecs for external document types. Provide a cross-reference to Boost.JSON, tested protocol examples and reproducible performance and storage comparisons including JavaScript in Chrome and Firefox.

## Capabilities

### Modified Capabilities

- `cbor` gains an owning document, exact conversions and tests for native and WebAssembly environments.

## Impact

- **Kind:** own
- **Implementation:** https://github.com/webcpporg/cbor
- **Status:** accepted by the owner on 2026-12-17 after review of the interface and reference implementation. See [pull request #53](https://github.com/webcpporg/proposals/pull/53).

Existing event and view clients that use the encoded item discriminator must rename `kind` to `wire_kind`. The editable interface expands the scope of the original design. Native DOM users opt into Boost.Variant2 and Boost.Container headers. The event core needs no DOM dependency. The CBOR reader and encoder remain WebCPP implementations.
