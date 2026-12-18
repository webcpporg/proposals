## 1. Verify the baseline

- [x] 1.1 Reproduce upstream allocation accounting on 1.92.0 and 1.93.0 with the reference probe.
- [x] 1.2 Test rejection of old Boost headers, mixed sources and C++20 mode, then acceptance of the new baseline.
- [x] 1.3 Test a consumer linking only the JSON target and a headers-only consumer without a source tree.

## 2. Migrate the shared build

- [x] 2.1 Pin the 1.93.0 archive, digest, cache keys, installed headers and source checks in CI.
- [x] 2.2 Set the Jamroot language and Boost requirements and propagate Charconv from Boost.JSON.
- [x] 2.3 Update the common public configuration, standalone builds, lint and documentation commands.
- [x] 2.4 Align each library's metadata and active tests, examples and benchmarks with the shared baseline.

## 3. Integrate

- [x] 3.1 Update installation guides, site queries, library examples and OpenSpec authoring contexts.
- [x] 3.2 Run strict validation in every OpenSpec root, regenerate the index and run the proposal checks.
- [ ] 3.3 Exercise GCC, Clang, Apple Clang, MSVC, WASIp2, WASIp3, Emscripten and the browser lanes with supported exception variants.
- [ ] 3.4 Record the reviewed library and site revisions in the superproject and verify checks on the integrated branches.
- [ ] 3.5 After the decision and green integration, record the implementation and archive the deltas. Align the organization purpose text with C++23.
