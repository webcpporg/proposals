# Implementation plan

1. Reproduce [the fixture](STATUS.md) from a clean directory and confirm both link maps and
   known answers before adding a production row. Introduce an intentionally wrong canary and a
   duplicate AES provider in negative builds. Verify they fail for the intended reason.
2. Add provider selection in the superproject. Route `/third_party//ctaes` and the new alias to
   the same AES owner when both are present. Publish ctaes declarations and keep Core C++
   headers private. Select the kernel's existing initializer when the kernel is linked.
3. Bring [the adapter](source/include/webcpp/crypto/backends/bitcoin_crypto.hpp) into Crypto.
   Regenerate support and refusal tables. Test each algorithm through the public header and
   purpose-based interfaces. Document CBC and combined AEAD independently.
4. Bring the [BIP 324](source/include/webcpp/bitcoin/transport/bip324.hpp) and
   [Merkle](source/include/webcpp/bitcoin/merkle.hpp) consumers to the Bitcoin proposal for
   separate review. Test real network framing, key derivation and block verification there.
   Keep the accumulator with Hash so other applications can reduce partitions.
5. Record production evidence in the owning repositories, including platform exclusions,
   dependency notices, unsupported combinations, ABI policy, timing review and allocation
   measurements. Revisit the version pin separately.
