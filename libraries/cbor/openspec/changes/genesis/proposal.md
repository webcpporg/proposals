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

**Implementation:** [webcpporg/cbor at e9fca29](https://github.com/webcpporg/cbor/tree/e9fca293e955db5f9d83d2619225cae2c5b33992), imported from reference/source with the integration corrections recorded in reference/STATUS.md. The accepted dependency patches remain in reference/patches; [superproject pull request #73](https://github.com/webcpporg/webcpp/pull/73) registers this merged library commit.

**Status:** implementing. The owner accepted the design and reference implementation on 2026-12-06, recorded in [pull request #45](https://github.com/webcpporg/proposals/pull/45). The library, its dependency prerequisites and the superproject registration are integrated, with main CI passing for CBOR, codecs and crypto. The superproject's complete main CI and the published development-site checks remain pending before this proposal becomes implemented and is archived.

Core depends only on webcpp::config, Boost facilities and the C++20 standard library. Optional integration headers add codecs, Boost.JSON or document. No existing CBOR API is migrated. The approved source design is preserved in reference/spec.md.
