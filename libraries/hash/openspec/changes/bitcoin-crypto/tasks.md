## 1. Establish acceptance tests

- [ ] 1.1 Port the [digest tests](reference/source/test.cpp) to Hash's test targets, including negative capability queries, moves, streaming, errors and length boundaries.
- [ ] 1.2 Port the [MAC and HKDF tests](reference/source/keyed_test.cpp). Include RFC 4231 and RFC 5869, little-endian SipHash, counter limits and fragmentation.
- [ ] 1.3 Extend [guard coverage](reference/source/guard_test.cpp) to each public keyed overload, forced failure, state abandonment and the project timing and wipe checks.
- [ ] 1.4 Add failing consumer builds for a missing target, incompatible pins and mixed ownership. Check maps, exports, unused-provider removal and coexistence with ctaes.
- [ ] 1.5 Port [MuHash3072 checks](reference/source/muhash3072_test.cpp), including identities, multiplicity, snapshot stability, self arithmetic and partition reduction.

## 2. Provision the provider in the superproject

- [ ] 2.1 Record the upstream build recipe and notices, reuse the existing submodule and decide the keyed release condition in D5. Review any pin change independently.
- [ ] 2.2 Add the B2 target, private include paths, per-file ISA flags, configuration canary and unsupported-profile diagnostics.
- [ ] 2.3 Select one standalone or kernel-owned provider per program. Exercise static builds first and enable shared profiles only with verified symbol and initialization ownership.
- [ ] 2.4 Run the pinned upstream tests and the superproject test matrix for each supported target.

## 3. Land the Hash changes

- [ ] 3.1 Integrate the optional header and bridge, preserving the existing defaults and the generic Hash target.
- [ ] 3.2 Register five digests, three MACs and both HKDF families in their normal capability files. Check single and pieces forms and asynchronous forwarding where available.
- [ ] 3.3 Run the negative, agreement, guard, no-exception, sanitizer and link tests on the production targets.
- [ ] 3.4 Install the accumulator header, bind the private MuHash implementation and share SHA-256 initialization with digest and Bitcoin consumers.

## 4. Publish evidence

- [ ] 4.1 Document the Jamfile selection, API examples, legacy algorithm scope and provider-specific erasure limits. Regenerate the capability tables with the project's tools.
- [ ] 4.2 Record supported configurations, upstream and library commits and CI outcomes in the status. Coordinate adoption by Bitcoin Genesis separately.

The [implementation plan](reference/plan.md) maps the prototype to the production work. The
unchecked boxes track changes to the implementation repositories after acceptance.
