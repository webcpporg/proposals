## Why

A program identifying a torrent needs the exact bytes of its nested info value.
A publisher constructing a new record needs reproducible bytes from typed data.
Converting the first through a mutable tree can change the byte sequence. Exchanging
a dictionary with repeated keys can even change which value a consumer sees.
WebCPP needs one grammar, an explicit source interval and a separate canonical
writer that applications can use without a network, filesystem or cryptography.

## What Changes

- Introduce a C++20 header-only Bencode library. Four kinds cover arbitrary octets,
  exact decimal integers, ordered lists and dictionaries sorted by unsigned bytes.
- Share an incremental recognizer among validation, events, owning values and
  indexed views. Support a single complete root and an explicit prefix boundary.
- Measure and emit canonical values to caller memory, output iterators and sinks,
  including bounded incremental output. Keep access to input bytes explicit.
- Include allocator-aware containers, constrained conversions and an optional
  Codecs integration. Request a narrow exception to Codecs decision 31 for the
  DOM functions `bencode::parse` and `bencode::serialize` (design D9).
- Supply a reference tree, executable examples, behavioral specifications and
  tests. The implementation and acceptance gates are recorded separately.

## Capabilities

### New Capabilities

- `bencode` covers syntax, storage, observation, incremental processing,
  canonical emission, conversions, diagnostics and bounded use.

### Modified Capabilities

None. The requested exception applies only to this library. General Codecs
operations and other formats retain their current names and behavior.

## Review requested

Review the [byte contract](reference/spec.md) and the
[exception for the two owning DOM functions](design.md#d9-adapt-types-by-direction-and-request-a-narrow-one-verb-exception).
The proposed defaults are backed by a [metadata corpus](reference/measurements/qualification/corpus/README.md).
A separate child index is deferred pending measurements of repeated
random queries. Reviewers can build the [sixteen examples](reference/source/example/README.md)
and compare [views and owning readers](reference/source/bench/README.md)
under the stated workloads and validation policies.

## Impact

- **Kind:** own, BSL-1.0, Copyright (c) 2026 WebCpp.org.
- **Implementation:** the [reference source](reference/source/) is available
  with this proposal. The intended repository is `webcpporg/bencode`,
  to be registered as `libs/bencode` after approval. The index links the
  reviewable source until an implementation repository exists.
- **Status:** proposed. See [verification and remaining work](reference/STATUS.md).
- **Dependencies:** webcpp::config, Boost headers and the C++20 standard library.
  The Codecs adapter alone brings Codecs and its transitive requirements.
  External comparison tools and example hashing stay outside the library.
- **Targets:** native, Emscripten, WASIp2 and WASIp3. A target requires its
  own evidence. Integration would add the library and its lanes to the
  superproject. The proposal changes no published target.
