# Integration plan

This change can proceed independently of Bitcoin Genesis. The [source](source/) is a standalone
acceptance fixture. Keep the production build in the existing superproject and Hash projects.

## Task 1. Establish a failing consumer suite

1. Register [test.cpp](source/test.cpp) and [keyed_test.cpp](source/keyed_test.cpp) through
   `libs/hash/test/Jamfile` and its `hash-run` rule. Use the prior default provider as the
   differential oracle. Before implementation the optional header must be missing.
2. Add a test consumer without the optional target and another with a mismatched commitment or
   configuration. Require a compile-time diagnostic and a link-time canary failure respectively.
3. Turn [guard_test.cpp](source/guard_test.cpp) into the backend's timing coverage and wipe
   cases. Add forced initialization and update failures. Exercise discarded hashers and
   invalid sizes. A guard refusal preserves output. A failure after work starts clears it.
4. Add the three ownership cases from [run.sh](source/run.sh) to the one-copy regression
   tests. Verify a combined executable actually uses the kernel, and a minimal [SHA-256
   consumer](source/single.cpp) retains no other hash engines. Add a consumer using ctaes.
5. Register [the MuHash3072 tests](source/muhash3072_test.cpp) with the accumulator
   header and private source. Verify the SHA-256 initializer is shared with digest engines
   even when an accumulator is created first.

## Task 2. Provision the dependency

1. In `third_party/Jamfile` reuse the existing Bitcoin path and source pin. Keep a missing
   checkout diagnostic local to the target that needs it. Inspect the upstream manifest and
   per-architecture options at that pin. Build from unmodified sources with the approved
   third-party recipe and record licenses, flags and selected files.
2. Implement a single build choice for the final program. For a standalone consumer select the
   crypto objects. For the combined profile use the crypto objects from the kernel alone and
   compile [bridge.cpp](source/bridge.cpp) with kernel dispatch. Reject mixed configurations.
3. Add the optional native shared profile only on platforms with tested export lists and loader
   paths. Confirm all required kernel functions are available and the private Core ABI stays
   hidden. Run upstream self-tests and the target-specific suites before enabling a profile.

## Task 3. Integrate WebCpp Hash

1. In `libs/hash/build.jam` add the optional target, its availability define and canary.
   Install the [backend](source/include/webcpp/hash/backends/bitcoin_crypto.hpp) and its
   [private declarations](source/include/webcpp/hash/detail/bitcoin_crypto_bridge.hpp).
   Use the normal include boundary and header-alone checks, including a consumer with exceptions
   disabled. The Core bridge keeps its own exception handling.
2. Move capability declarations to the library's canonical registry, update
   `doc/capabilities.json` and keep all default selections. Each HMAC gains the six HKDF
   combinations across the three operations and two input forms. Preserve the existing
   synchronous guards and test async forwarding independently.
3. Run B2 tests, examples, negative cases, sanitizer and lint lanes. Check the oracle vectors and
   provider limits in [STATUS.md](STATUS.md). Decide keyed support after reviewing the pin's
   internal temporary-buffer handling.

## Task 4. Record the delivery

1. Add the consumer example to the Hash guide and document legacy digests, target availability,
   erasure limits and the explicitly selected Jamfile dependency. Regenerate derived tables with
   the project's own tools.
2. Record the implementation commits and CI evidence in the appropriate repositories. Adopt the
   provider from Bitcoin Genesis only when the target is available and the ownership tests pass.
   Keep the [Crypto candidate list](inventory.md) outside this change.
