## Why

Structured protocols need CBOR's native integers, tags, byte strings and arbitrary map keys without forcing messages through JSON or a third-party CBOR backend. Lazy inspection must expose deferred failures rather than hide them as end-of-range.

## What Changes

- Add a native header-only C++20 library with bounded parsing, owned diagnostics, borrowed views, checked indexes, incremental events and explicit-storage encoding.
- Keep view operations in `webcpp::cbor::views` and adapters in `webcpp::cbor::adapters`.
- Integrate whole-value conversions with webcpp::codecs and strict Boost.JSON/document mappings.
- Add a codecs operation-entry hook to clear diagnostic collectors before preflight.
- Supply RFC-based acceptance tests and pinned external fixture provenance.

## Capabilities

### New Capabilities

- `cbor`: native CBOR model, parsing, encoding, views and optional value integration.

### Modified Capabilities

- None in this root. The codecs hook is a separately recorded integration patch against codecs; it does not introduce a CBOR backend.

## Impact

**Kind:** own

**Implementation:** reference/source, with dependency patches in reference/patches.

**Status:** accepted by the owner on 2026-12-06, following approval of the detailed design and complete reference implementation and the request for formal submission and acceptance. [Pull request #45](https://github.com/webcpporg/proposals/pull/45) publishes the decision, reference source and verification. Separate library and superproject integration is not claimed by this acceptance.

Core depends only on webcpp::config, Boost facilities and the C++20 standard library. Optional integration headers add codecs, Boost.JSON or document. No existing CBOR API is migrated. The approved source design is preserved in reference/spec.md.
