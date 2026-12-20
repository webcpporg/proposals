## 1. Contract

- [x] 1.1 Add a direct hook, input constraints and shared decode bounds.
- [x] 1.2 Test preflight order, operation entry, byte and text input, partial failure and reuse.
- [x] 1.3 Validate secret and declared format exclusions and the public guide example on all lanes.
- [x] 1.4 Support counted binary input without changing default character array semantics.
- [x] 1.5 Check saturated sizes before caller span capacity for byte and text value codecs.

## 2. Format adapters

- [x] 2.1 Share the native typed readers with all six Codecs adapters.
- [x] 2.2 Remove redundant complete conversion APIs and migrate their consumers.
- [x] 2.3 Verify nested allocation reuse, native isolation and complete conversion equivalence.

## 3. Qualification

- [ ] 3.1 Run the final native, Wasm, browser, sanitizer, lint and documentation checks.
- [ ] 3.2 Record release measurements and the migration impact.
