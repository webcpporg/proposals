## Why

An ordered set of digests may authenticate a block, a file or a prefix of
a log. Other consumers bind node payloads, empty positions, amounts and
historical counters. Reimplementing tree navigation in each consumer risks
computing a different commitment over the same bytes.

## What Changes

Add bounded reduction, materialization, path updates and proof algorithms
as a synchronous header-only family. Keep the five protocol profiles in
examples and tests. Test an additional append-only log against RFC 9162.

## Capabilities

### Modified Capabilities

- `hash` gains generic trees over its existing digest engines.

## Impact

- **Kind:** remains wrapper.
- **Implementation:** targets webcpporg/hash and its existing B2 target.
- **Status:** is draft. This local candidate carries no approval.
- Existing calls and error values remain available. The umbrella includes
  more templates. Consumers can still include only digest.hpp.
