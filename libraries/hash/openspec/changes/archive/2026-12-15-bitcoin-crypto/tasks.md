## 1. Establish acceptance tests

- [x] 1.1 Port the [digest tests](reference/source/test.cpp) to Hash's test targets, including negative capability queries, moves, streaming, errors and length boundaries.
- [x] 1.2 Port the [MAC and HKDF tests](reference/source/keyed_test.cpp). Include RFC 4231 and RFC 5869, little-endian SipHash, counter limits and fragmentation.
- [x] 1.3 Extend [guard coverage](reference/source/guard_test.cpp) to each public keyed overload, forced failure, state abandonment and the project timing and wipe checks.
- [x] 1.4 Add failing consumer builds for a missing target, incompatible pins and mixed ownership. Check maps, exports, unused-provider removal and coexistence with ctaes.
- [x] 1.5 Port [MuHash3072 checks](reference/source/muhash3072_test.cpp), including identities, multiplicity, snapshot stability, self arithmetic and partition reduction.

## 2. Provision the provider in the superproject

- [x] 2.1 Reuse the existing Core pin, record the build recipe and notices, and document the HMAC erasure limits in D5 for release review.
- [x] 2.2 Add the B2 target, private include paths, per-file ISA flags, configuration canary and unsupported-profile diagnostics.
- [x] 2.3 Select one standalone or kernel-owned provider per program. Exercise static builds first and enable shared profiles only with verified symbol and initialization ownership.
- [x] 2.4 Run the pinned upstream crypto and hash suites on macOS arm64 and the superproject matrix on supported targets.

## 3. Land the Hash changes

- [x] 3.1 Integrate the optional header and bridge, preserving the existing defaults and the generic Hash target.
- [x] 3.2 Register five digests, three MACs and both HKDF families in their normal capability files. Check single and pieces forms and asynchronous forwarding where available.
- [x] 3.3 Run the negative, agreement, guard, no-exception, sanitizer and link tests on the production targets.
- [x] 3.4 Install the accumulator header, bind the private MuHash implementation and share SHA-256 initialization with digest and Bitcoin consumers.

## 4. Publish evidence

- [x] 4.1 Document the Jamfile selection, API examples, legacy algorithm scope and provider-specific erasure limits. Regenerate the capability tables with the project's tools.
- [x] 4.2 Record the supported configurations, upstream and library commits and CI outcomes in the status.

The [implementation plan](reference/plan.md) describes the original work. The
[implementation record](reference/STATUS.md) documents the limits of the Core 31.1 pin.
Keyed support remains opt-in pending release review. Bitcoin Genesis adoption is separate.
