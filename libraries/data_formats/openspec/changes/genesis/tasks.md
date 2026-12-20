## 1. Component ownership

- [x] 1.1 Consolidate the six header trees, native targets and optional adapters.
- [x] 1.2 Migrate native entry points, macros and customization namespaces.
- [x] 1.3 Move cross-format conformance to the new component targets.
- [ ] 1.4 Qualify the published CBOR replay and record source and ABI migration.

## 2. Typed conversion

- [x] 2.1 Implement adapter hooks and route owning and direct reads through one handler.
- [x] 2.2 Exercise retained string storage through one schema and all six adapters.
- [x] 2.3 Verify nested storage, allocator propagation and recovery from failed input.
- [x] 2.4 Exercise Extended JSON and Decimal128 text errors through the licensed corpus.
- [ ] 2.5 Qualify allocation refusal and unsupported input paths on all final targets.
- [x] 2.6 Check transient event delivery, fragmented metadata and fixed sink refusals in the affected components.

## 3. Verification

- [ ] 3.1 Qualify native, Wasm, browser and MSVC builds with both exception modes.
- [ ] 3.2 Run sanitizers, fuzz smoke tests, strict docs, lint and proposal gates.
- [ ] 3.3 Collect release measurements on an idle host and publish the raw data.
- [ ] 3.4 Review the final integration sequence before registration in the superproject.
