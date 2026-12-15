## 1. Specify production acceptance tests

- [x] 1.1 Port the [engine and frame checks](reference/source/test.cpp) to Crypto's normal harness. Add unsupported cells and failure injection.
- [x] 1.2 Integrate the [CBC vectors and error cases](reference/source/cbc/cbc_test.cpp). Force upstream construction failures and verify erasure.
- [x] 1.3 Port the [agreement test](reference/source/differential.cpp) using the project's pinned libsodium and extend guard coverage to every exposed path.
- [x] 1.4 Keep the BIP 324, MuHash3072 and Merkle probes as downstream integration tests with a real kernel call.

## 2. Share the build graph

- [x] 2.1 Reuse Hash's pinned third-party source and flags. Preserve Core's required assertions and license notices.
- [x] 2.2 Add a single provider selector and a configuration canary. Test rejected pin, ABI and duplicate-owner combinations.
- [x] 2.3 Verify the static provider with Crypto, Hash, ctaes and kernel consumers. Check the shared reference on macOS arm64.

## 3. Integrate the public interfaces

- [x] 3.1 Add the backend, specializations and rows in the capability source. Regenerate tables and check defaults.
- [x] 3.2 Register combined AEAD separately from the detached contract. Document nonce policy, borrowed output, failure and size rules.
- [x] 3.3 Review CBC availability, external authentication and memory behavior on each pin. Keep disabled on unverified targets.
- [x] 3.4 Verify that Crypto works independently of the packet framing and Merkle fixtures.

## 4. Publish evidence

- [x] 4.1 Run the pinned upstream crypto and hash tests, the platform matrix and the library checks for lint, timing and memory handling.
- [x] 4.2 Record the measured target list, commit ids and CI outcomes. Update documentation and examples after acceptance.

The [implementation record](reference/STATUS.md) distinguishes production builds from
reference experiments. Moving the packet framing and Merkle fixtures into a Bitcoin library
remains separate work for [Bitcoin Genesis](https://github.com/webcpporg/proposals/pull/49).
