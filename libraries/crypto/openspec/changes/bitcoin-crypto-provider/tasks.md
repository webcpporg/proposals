## 1. Specify production acceptance tests

- [ ] 1.1 Port the [engine and frame checks](reference/source/test.cpp) to Crypto's normal harness. Add unsupported cells and failure injection.
- [ ] 1.2 Integrate the [CBC vectors and error cases](reference/source/cbc/cbc_test.cpp). Force upstream construction failures and verify erasure.
- [ ] 1.3 Port the [agreement test](reference/source/differential.cpp) using the project's pinned libsodium and extend guard coverage to every exposed path.
- [ ] 1.4 Keep the BIP 324, MuHash3072 and Merkle probes as downstream integration tests with a real kernel call.

## 2. Share the build graph

- [ ] 2.1 Reuse Hash's pinned third-party source and flags. Preserve Core's required assertions and license notices.
- [ ] 2.2 Add a single provider selector and a configuration canary. Test rejected pin, ABI and duplicate-owner combinations.
- [ ] 2.3 Verify the static default with separate Crypto, Hash, ctaes and kernel consumers. Check each shared profile's loader paths, ABI and exports.

## 3. Integrate the public interfaces

- [ ] 3.1 Add the backend, specializations and rows in the capability source. Regenerate tables and check defaults.
- [ ] 3.2 Register combined AEAD separately from the detached contract. Document nonce policy, borrowed output, failure and size rules.
- [ ] 3.3 Review CBC availability, external authentication and memory behavior on each pin. Keep disabled on unverified targets.
- [ ] 3.4 Move packet framing and Merkle reduction to their approved Bitcoin home. Confirm that Crypto alone stays independent.

## 4. Publish evidence

- [ ] 4.1 Run the upstream suites, platform matrix, lint, timing, erasure and allocation checks in the implementation repositories.
- [ ] 4.2 Record the measured target list, commit ids and CI outcomes. Update documentation and examples after acceptance.

The [reference status](reference/STATUS.md) records completed experiments. The boxes track
production work that has yet to be committed.
