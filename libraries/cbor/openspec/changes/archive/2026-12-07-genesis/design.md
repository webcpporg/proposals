## Context

The owner approved the detailed API specification on 2026-12-06. [reference/spec.md](reference/spec.md) preserves that review artifact and is the binding API contract. This genesis converts its requirements into OpenSpec and carries the full reference implementation.

## Goals / Non-Goals

Implement all three surfaces: borrowed inspection, events and explicit-storage encoding, plus exact supported DOM mappings. No external CBOR backend, third DOM, transport stack or implicit lossy JSON conversion is introduced.

## Decisions

### D1: One native wire model

Shared checked headers, UTF-8 and numeric rules underpin every surface. Wrapping jsoncons or QCBOR was rejected by the owner. Fixed-capacity explicit stacks avoid call-stack exhaustion.

### D2: Lazy views and separately checked indexes

Views recognize only requested content. Iterators cache result elements and deliver an error once before end. They do not claim STL complexity guarantees. Caller-backed indexes validate before publication and provide forward/common/borrowed/sized views. No map lookup member combines search with validation.

### D3: Namespace ownership

All view types and operations belong to cbor::views; adapters and factories belong to cbor::adapters. Neither family is re-exported into cbor.

### D4: Errors own metadata

Diagnostics retain error_code, stage, optional physical offsets and a bounded root-most path. The encoder and cursor retain their first error until reset; range traversal yields error then end. Hidden allocation and borrowed diagnostic previews were rejected.

### D5: Explicit resource ownership

Traits bound stack, tag and diagnostic capacity. Runtime limits only tighten them. Encoders own a concrete sink and receive key arena storage for deterministic maps. DOM storage is independent of output allocation.

### D6: Separate syntax, semantics and mapping

General parsing retains every CBOR kind and tag. UTF-8, supported known tags, duplicate equivalence and deterministic profiles are distinct validation choices. Strict DOM mappings reject unsupported values without coercion. Embedded tag-24 validation shares depth/work limits and maps logical bytes to physical offsets.

### D7: Codecs owns public conversion entry

The value_codec bridge cannot observe early core failures. Add a narrow noexcept entry hook to codecs and test it before advertising diagnostic reset behavior. The collector is cleared once per public conversion, never by standalone size calculation.

### D8: Independent acceptance evidence

Use RFC requirements and pinned data with exact provenance. Expected events and values are independent of this decoder. External implementations are research/test sources only.

## Risks / Trade-offs

- Deferred validity is easy to overstate; examples explicitly check errors and complete framing.
- Key comparison can be quadratic; limits and documented costs must remain effective during comparison.
- Fragmented embedded values and nested deterministic keys require bounded state across multiple layers.
- Document decimal128/date mappings must avoid double intermediates and fractional loss.
- Parser suspension must commit each event exactly once, including zero-byte end events.

## Migration Plan

No existing CBOR API exists. Import reference/source as a new library only after verification and owner-controlled publication. Apply the tested codecs hook patch against its recorded base. The reference remains locally reviewable and does not create or push remote repositories.

## Open Questions

None blocks the approved reference scope. Optional allocating sink and random-access index extensions remain outside the required first implementation. Formal public acceptance and publication remain owner actions.
