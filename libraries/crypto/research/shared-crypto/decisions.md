# Decisions and open questions

Status here describes the design conversation. Formal proposal status is separate.
The agreed constraints below apply to the new sequential contexts. Existing APIs retain
their contracts unless a later change reviews them explicitly.

## Goal and boundaries

Build the smallest reusable foundation for later protocol libraries. A future Noise library
should mostly orchestrate existing cryptographic operations. Keep I/O, frames, handshakes,
negotiation, replay, retransmission, persistence and protocol-specific key schedules in their
respective libraries. Communication protocols, P2P stacks and encrypted storage are fit tests.
Do not implement a complete protocol in this change.

Use C++20, a header-only public interface, the Boost Software License, small concepts,
explicit error values with exceptions on or off, caller-owned buffers, controlled allocation
and portable backend selection. Isolate Asio integration in the existing async layer. Avoid
a state machine framework for a handful of local invariants. Require a concrete second use
and a testable contract for new public abstractions. No proprietary cryptography.

## Current implementation

- [Symmetric ciphers](https://github.com/webcpporg/crypto/tree/4ba903fb/include/webcpp/crypto/ciphers)
  already provide AES-GCM, raw ChaCha20 and AEAD variants. AES-GCM uses BearSSL, OpenSSL or
  browser WebCrypto on supported targets. ChaCha20-Poly1305 has BearSSL, OpenSSL and sodium
  paths. Check the [generated capabilities](https://github.com/webcpporg/crypto/blob/4ba903fb/include/webcpp/crypto/detail/capabilities.hpp)
  for each variant. SecretBox, sealed boxes, X25519, Ed25519, secp256k1 and entropy APIs are
  existing building blocks. No assumption of universal target coverage follows.
- [HPKE context](https://github.com/webcpporg/crypto/blob/4ba903fb/include/webcpp/crypto/public_key_encryption/hpke/context.hpp#L480-L910)
  already owns a keyed AEAD, base nonce, sequence, exporter material and pending state.
  Its current 64-bit counter refuses at `UINT64_MAX`. It XORs the big-endian sequence into
  the low bytes of the base nonce. On a failed async seal it erases the pending output and
  leaves the sequence unchanged under an assumption of no ciphertext exposure. Preserve
  that observable behavior when evaluating reuse. Its test seam is no precedent for a
  public sequence setter.
- [HPKE labeled derivation](https://github.com/webcpporg/crypto/blob/4ba903fb/include/webcpp/crypto/public_key_encryption/hpke/key_derivation.hpp)
  already uses the [hash HKDF overloads](https://github.com/webcpporg/hash/blob/eace61b/include/webcpp/hash/hkdf.hpp)
  over input pieces. Reuse HMAC, HKDF, the SHA-2 family and supported BLAKE variants where a
  specification selects them. Verify snapshot semantics for each hash/backend combination.
- [`secure::secret<N>`](https://github.com/webcpporg/secure/blob/92de982/include/webcpp/secure/secret.hpp)
  forbids implicit copying, supplies `clone()` and wipes its own storage on move and
  destruction. A moved-from secret contains zeros. It has no validity bit. Wiping the
  object cannot reach arbitrary temporaries, registers or backend copies. Keep using
  `secure::erase_secret`, `secure::constant_time_equal`, `secure::timing_guard` and the
  existing verification mechanisms. No required change to `secure` at this stage.
- [`random_device::fill`](https://github.com/webcpporg/crypto/blob/4ba903fb/include/webcpp/crypto/random_device.hpp)
  supplies randomness. No generic random-nonce generator is planned. Any future random
  strategy needs an algorithm, entropy source, collision bound and per-key budget.
- Read the [foundation change](../../openspec/changes/foundation/design.md) alongside
  [primitives](../../openspec/changes/primitives/) and [HPKE](../../openspec/changes/hpke/).
  A roadmap entry alone is insufficient evidence of a public implementation.

## Agreed direction for sequential AEAD

| Subject | Decision and reason |
| --- | --- |
| Cipher | Reuse [`secret_key_encryption::aead::cipher`](https://github.com/webcpporg/crypto/blob/4ba903fb/include/webcpp/crypto/secret_key_encryption/aead.hpp#L51-L92). Avoid a new `keyed_cipher`. The underlying cipher accepts explicit nonces. A sequential context owns its sequence. |
| Ownership | Separate sending and receiving, move-only, exclusive use, no public secret export, cloning of live counters, arbitrary rewind or independent reset. A move leaves the source invalid. Direction-specific key wrappers belong with the code that knows the purpose. |
| Nonce | Separate encoding, counter ownership, consumption and limits. Use explicit widths, a small common contract and fixed byte storage first. Consider specialized integer implementations only with measurements. A 12-byte nonce can contain an 8-byte sequence. Test a 96-bit domain without depending on native wide integers. |
| Updates | Default to `preserve_sequence` when replacing a key. Permit reset only under a defined protocol rule with fresh material. Prepare and commit replacements without exposing rollback or a partially updated pair. |
| Inspection | Separate validated `inspect_sequence()` from the boolean predicates `reached()` and `exhausted()`. Invalid, moved-from and busy states cannot be treated as usable on the strength of a predicate alone. |
| Buffers | Preserve the agreed distinction between combined and detached operations, explicit in-place support and caller storage. Add `crypto::error::invalid_buffer_overlap`. Keep preflight deterministic, avoid writes on refusal and erase affected secret outputs on failure after processing starts. |
| Processing | Serialize use of a context. Keep validation, reservation, backend work and completion distinct. No sequence wrap. An authentication failure must not release unauthenticated plaintext. Account for failed attempts independently of successful delivery. |
| Limits | Keep application messages, protocol records, AEAD invocations, bytes or blocks and verification failures separate. The protocol specifies budgets, direction, epoch, connection-wide totals and time-based rotation. |
| Factories | `from_key` and `async_from_key` are public. Adoption of a freshly initialized cipher is internal only. Keep the existing free and member forms where applicable. No public adoption of arbitrary cipher state. |

The owner approved earlier overlap, validation-order, cancellation and limit decisions in the
discussion. This checkpoint preserves the known invariants. The exact overlap matrix, order of
individual errors, predicate truth table during pending work, numeric policy defaults and
per-stage cancellation outcomes need reconciliation before normative wording. Recover those
details from prior notes if available. Do not infer a precise rule from an option letter or
silently replace the prior decisions with HPKE behavior.

### Factory surface reviewed with the owner

Illustrative member declarations for the sending side. Use the analogous receiving type.
Namespace and header layout remain open.

```cpp
template<class Cipher, class NoncePolicy>
class aead_sender {
public:
    using key_type = webcpp::secure::secret<Cipher::key_size>;

    [[nodiscard]] static boost::system::result<aead_sender>
    from_key(key_type const& key, NoncePolicy policy) noexcept;

    [[nodiscard]] static boost::system::result<aead_sender>
    from_key(key_type&& key, NoncePolicy policy) noexcept;

    template<class Executor, class CompletionToken>
    static auto async_from_key(Executor const& executor,
                               key_type key,
                               NoncePolicy policy,
                               CompletionToken&& token);
};
```

- The synchronous `const&` form borrows through the call. The `&&` form must actually move
  from the argument at entry, including on failure. A cast alone leaves ownership unchanged.
- Async takes the secret by value at the public call. Pass `std::move(key)` to surrender it
  or `key.clone()` to keep the original. Never silently clone or borrow the original
  across suspension. The operation owns all required state before the public call returns.
  Review the same property for the nonce policy and any spans it contains.
- Use the existing Asio model and preserve the associated executor, allocator, cancellation
  slot, timing guard and posted completion. Prefer `as_tuple(use_awaitable)` where errors
  must be values. Completion gives an error code and a context, invalid on error.
- Initiation is single-use. Transfer an independent validity indicator on move. Consume it
  before calling the backend. A second attempt reaching a valid internal initiator returns
  `invalid_state`. Respect Asio's own restrictions on using a moved-from token. No zero-value
  sentinel and no new public operation type. A moved `std::optional` can remain engaged.
- On failure, cancellation or destruction before launch, the surrendered key stays consumed.
  Abandonment before launch performs no backend work. A cancellation request can lose a
  race with completion. Release temporary secrets under library control before invoking user
  code, including error paths. Avoid leaving a secret captured in the callable until a late
  Promise settles when the C++ bytes have already been consumed.
- Use direct storage by default. Never retain a pointer or span to a movable member across a
  move unless its address is independently stable. For a backend retaining input, use stable
  storage and the handler allocator where needed. No mandatory `shared_ptr`. Verify the key
  by a cryptographic result. See the [next decision](README.md#next-decision).
- [`crypto::from_key`](https://github.com/webcpporg/crypto/blob/4ba903fb/include/webcpp/crypto/factories.hpp#L72-L88)
  already forwards its arguments. The [async dispatcher](https://github.com/webcpporg/crypto/blob/4ba903fb/include/webcpp/crypto/async.hpp#L904-L977)
  accepts specific categories and a byte span. Use narrowly constrained overloads for the new
  contexts. Retain existing cipher APIs. Extending the ownership overloads to other families
  is a separate decision.

## Other agreed directions and working preferences

- **HKDF.** Public `hkdf_blocks` in `webcpp::hash` with one contiguous secure result is the
  agreed direction. Use one expansion and split consecutive full blocks. Bound output by
  RFC 5869's 255 blocks and guard size arithmetic. Keep purpose names and truncation rules
  in protocol code. Decide block views versus extraction for the move-only factory contract.
  A view must not outlive or cross a move of its owner. Repeated Expand with the same
  parameters yields the same first block.
- **Labels.** Reuse [`hash::byte_pieces`](https://github.com/webcpporg/hash/blob/eace61b/include/webcpp/hash/byte_pieces.hpp)
  where it fits. Its span list and the pointed-to bytes have distinct lifetimes. HPKE,
  TLS and MLS keep their own lengths, labels, suite identifiers and serialization.
  Investigate unkeyed hash snapshots before adding transcript wrappers. Keep hash state
  cloning separate from copying a live AEAD sequence.
- **Lightning.** Keep early HKDF-Extract inside a future `webcpp::lightning`. Use BOLT 8
  as a fit test. [Rotation and threat assumptions](protocols.md#noise-and-lightning)
  explain which secret is retained, when to expand and how to test direction changes.
- **SecretStream.** Prefer `webcpp::crypto::stream_encryption::secretstream`, push and
  pull contexts built on WebCPP primitives, with direct libsodium interoperability required.
  Investigate bringing HChaCha20 forward using the existing
  [sodium core](https://github.com/jedisct1/libsodium/blob/77e1ce5d6dee871c49ef211222ba18ef0c486bda/src/libsodium/include/sodium/crypto_core_hchacha20.h).
  Check raw stream block selection, Poly1305 input pieces, exact padding and memory
  requirements before settling on a backend. A direct C adapter compared with itself
  tests the adapter only. Holepunch framing remains a separate layer.
- **Protocol boundaries.** No universal KDF chain, transcript, replay window, ratchet or
  rekey policy has been authorized. Require evidence before sharing more than mechanics.
  No symmetric rekey by itself restores security after a full state compromise.

## Review backlog and evidence for later TDD

1. Resolve the placement of the lifetime contract. Freeze the factory matrix, include
   boundaries and secret ownership. Add a deliberately late-reading backend to the test plan.
2. Specify nonce encoding inputs and sequence widths. Exercise off-by-one limits and
   exhaustion with small counters, all-ones reservations and carry beyond 64 bits. Distinguish
   mathematical sequence space from permitted usage under a key.
3. Write transition and error-precedence tables. Include a cancellation before initiation,
   after submission, after a result is staged, and after commitment. Establish what can
   have escaped the process. Never reissue a possibly exposed key/nonce pair. Verify
   detached tags, in-place regions, shifted overlap, empty inputs and output erasure.
4. Use existing HPKE behavior and BOLT 8 as early fit tests. Keep HPKE's sequence ceiling,
   wire bytes, exporter and failure semantics unchanged unless separately approved. Evaluate
   internal extraction only after baseline regression tests. Keep protocol policy in the
   future Noise, Lightning, Signal, MLS and transport libraries.
5. Investigate independent increments for HKDF blocks, snapshots, HChaCha20 and
   SecretStream. Use published vectors first, then negative cases, differential tests,
   fuzzing, allocation accounting, exceptions on/off, timing guard coverage, constant-time
   tooling, cross-target size, stack, latency and throughput. Compare directly against the
   pure backend where this yields an independent oracle. Keep source revision and licensing
   with each imported fixture. Test against the project's b2 targets and generated docs.
6. Only after design sign-off, write the relevant OpenSpec changes, risk and threat model,
   reference material, capability and reuse matrices, acceptance criteria and incremental
   red/green/refactor plan. Keep future protocol prototypes scoped to proving API fit.
