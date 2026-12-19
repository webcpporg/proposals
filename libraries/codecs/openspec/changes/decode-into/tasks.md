## 1. Contract

- [x] 1.1 Add a direct hook, input constraints and shared decode bounds.
- [x] 1.2 Test preflight order, operation entry, byte and text input, partial failure and reuse.
- [ ] 1.3 Validate secret and declared format exclusions and the public guide example on all lanes.

## 2. Format adapters

- [ ] 2.1 Share the native typed readers with all six Codecs adapters.
- [ ] 2.2 Remove redundant complete conversion APIs and migrate their consumers.
- [ ] 2.3 Verify nested allocation reuse, native isolation and complete conversion equivalence.

## 3. Qualification

- [ ] 3.1 Run the final native, Wasm, browser, sanitizer, lint and documentation checks.
- [ ] 3.2 Record release measurements and the migration impact.
