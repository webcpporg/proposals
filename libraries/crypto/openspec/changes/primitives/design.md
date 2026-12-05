## Open questions for the owner

None: the owner answered the one question of the first draft (where the stream cipher's concept
and its free forms live) on 2026-11-30, owner decision 5, and added RFC 8439's raw Poly1305 and
named its purpose namespace on 2026-12-01, owner decision 6, and the same day freed the stream
cipher's concept from ChaCha20's shape, owner decision 7.

## Context

This change builds on what crypto's `main` will hold when it starts, all merged before it:

- **crypto/uniform-types** (on `main`): the AEAD contract `secret_key_encryption::aead::cipher`
  and its free forms, the boxes' `authenticated_box`, the factories named by their input
  (`from_key`, `crypto::from_key<C>`), the names of owner decision 14 of 2026-11-23
  (`ciphers::aead<Family, B>` renamed `ciphers::basic_chacha20_poly1305<Family, B>`, `iv` renamed
  `nonce`, `associated_data`, `secret_key_encryption::aead`).
- **crypto's asynchronous family, part A** (on `main`): `<webcpp/crypto/async.hpp>`, the four forms
  of every cheap operation (unified-sign's D9: member and free, synchronous and asynchronous),
  each asynchronous member declared in its class and defined in `async.hpp`, completing by a post
  to the caller's executor on a synchronous backend (`detail::complete_by_post`); the browser's
  backend of part B not built yet, `detail::asynchronous_backend_v` false for every shipped
  backend, and every construction WebCrypto lacks refused on a backend for which it is true
  (`detail::refuse_aead_on_asynchronous_backend`, foundation D6).
- **crypto/data-independent-timing and webcpp::secure** (on `main`): `secure::timing_guard` as the
  first statement of every public function that calls a backend, each backend's
  `test/timing_coverage_<backend>_test.cpp`, `secure::erase_secret`, `secure::secret<N>`,
  `secure::declassify`.
- **crypto/formats** (implementing now): `crypto::formats`, `crypto::signing_schemes`,
  `crypto::verification_policies`, the typed `secp256k1::xonly_public_key`, and crypto's
  dependency on webcpp::codecs (its R32). This change uses none of its interfaces but codecs'
  base64 in one test, and starts from its merged head.
- **codecs' Q1 and crypto/hpke** (queued before this change): hpke adds
  `error::message_limit_reached = 21`; neither touches ChaCha20 (see "The queue").

ChaCha20 as it is on crypto's `main`: inside `ciphers::basic_chacha20_poly1305<Family, B>` alone
(`<webcpp/crypto/ciphers/aead.hpp>`, the aliases in `ciphers/chacha20_poly1305.hpp`), the family
`chacha20_poly1305` on libsodium (`crypto_aead_chacha20poly1305_ietf_*_detached`, the default on
every target), BearSSL (`br_poly1305_ctmul_run` or `ctmulq`, given `br_chacha20_ct_run` or its SSE2
code, `detail::bearssl_chacha20()`) and OpenSSL (`EVP_CIPHER` "ChaCha20-Poly1305", native, wasip2
and wasip3), refused on ctaes and secp256k1 by the generated `WEBCPP_CRYPTO_DETAIL_REFUSE_*`
macros. Each backend's engine is `detail::aead_state<Family, B>` and `detail::aead_engine<Family,
B>` (`init`, `seal`, `open`, `move`, `reset`), declared in `detail/engines.hpp`. The three
backends' raw ChaCha20 differ where its 32-bit block counter ends: libsodium's
`crypto_stream_chacha20_ietf_xor_ic` calls `sodium_misuse()`, which aborts the program, when the
initial counter is above 2^32 minus the message's blocks (`stream_chacha20.c`); BearSSL's
`br_chacha20_ct_run` wraps the counter silently to 0 (`chacha20_ct.c`); OpenSSL's provider carries
it into the nonce's first word (`cipher_chacha20_hw.c`).

Poly1305 as it is on crypto's `main`: inside the AEADs and boxes alone, never reachable by itself.
The three backends' raw Poly1305 differ in what they offer: libsodium has the one-time
authenticator itself, `crypto_onetimeauth_poly1305(out, in, inlen, key)` with the 32-byte key
r || s (`onetimeauth_poly1305.c`); OpenSSL has it as the `EVP_MAC` "POLY1305" (a provider MAC on
native, wasip2 and wasip3, the key given to `EVP_MAC_init`, a 16-byte output); BearSSL has
Poly1305 only inside its AEAD, `br_poly1305_ctmul_run`, which derives the one-time key from
ChaCha20's block 0 itself and so cannot authenticate under a caller's key. webcpp::hash's
`hash::mac` (`<webcpp/hash/mac.hpp>`) computes HMAC, KMAC, SipHash and BLAKE2's keyed tags, whose
keys are reusable; a program compares a tag with `secure::constant_time_equal`.

## Intent

A protocol that fixes its own construction reads as the protocol does:

```cpp
namespace ciphers = webcpp::crypto::ciphers;
namespace unauthenticated_encryption = webcpp::crypto::unauthenticated_encryption;

// NIP-44 version 2's encryption, keys from HKDF, ChaCha20 from block 0 (in a program, not in crypto).
auto cipher = ciphers::chacha20<>::from_key(chacha_key.bytes());        // a secure::secret<32>'s bytes, or 32 bytes
auto const sealed = cipher->apply_keystream(chacha_nonce, padded, 0);    // padded is ciphertext after
auto const same = unauthenticated_encryption::apply_keystream(*cipher, chacha_nonce, padded, 0);   // decrypts it again
```

Four properties motivate it: a protocol's bytes (the keystream from the counter it names, with no
tag), one contract on every backend (the same bytes, the same refusals, no abort and no silent
wrap where the counter ends), crypto's conventions (a type per algorithm, its backend a template
parameter, `result<>` errors, the key wiped, the timing guard, the four forms), and no misuse
dressed as safety: the guide says that ChaCha20 authenticates nothing and that a program wants
`chacha20_poly1305` unless its protocol fixes another construction.

A protocol that authenticates with Poly1305 under a key it derives for one message reads the same
way (owner decision 6):

```cpp
namespace authenticators = webcpp::crypto::authenticators;
namespace single_use_key_authentication = webcpp::crypto::single_use_key_authentication;

// A one-time key r || s, derived for this message alone (e.g. ChaCha20's block 0, as
// chacha20-poly1305@openssh.com derives it); never used for a second message.
auto const tag = authenticators::poly1305<>::authenticate(one_time_key, ciphertext);         // result<digest<16>>
auto const same = single_use_key_authentication::authenticate<authenticators::poly1305<>>(one_time_key, ciphertext);
auto const checked = single_use_key_authentication::verify<authenticators::poly1305<>>(
    one_time_key, ciphertext, received_tag);                                                 // authentication_failed on a mismatch
```

## Goals / Non-Goals

**Goals:** RFC 8439 section 2.4's ChaCha20 with a caller's initial block counter, in place; one
type over libsodium, BearSSL and OpenSSL, libsodium the default on every target; a concept every
stream cipher satisfies and its free form; the counter's end refused before any backend runs, with
an error of its own; the four forms, the asynchronous ones on a native backend, every form refused
at compile time on a backend that completes by itself; the timing guard, the constant-time lane,
dudect, no heap; RFC 8439's vectors, the backends' agreement and NIP-44 version 2's end-to-end
vectors. RFC 8439 section 2.5's Poly1305 (owner decision 6): one type over libsodium (the
default) and OpenSSL, refused at compile time on BearSSL, ctaes, secp256k1 and the browser; a purpose
namespace whose name warns that the key is used once, its concept and its free forms, the four
forms; the tag compared in constant time; the same guard, constant-time and heap rules; RFC 8439's
section 2.5.2 and Appendix A.3 vectors and the backends' agreement; a test that composes RFC 8439
section 2.8's AEAD from the two raw pieces and finds `chacha20_poly1305`'s bytes, across every
backend combination (D17).

**Non-goals:** NIP-44 itself (its padding, its HMAC, its payload, its key derivation stay in a
program or a later Nostr library; the tests compose it only to prove the cipher); the original
ChaCha20 (8-byte nonce, 64-bit counter), XChaCha20 and HChaCha20, Salsa20 and XSalsa20 (each joins
as a family when a consumer needs it, R1); a keystream that continues across calls at a byte
offset, and a separate output span (R4); AES-CTR or another stream mode of the
block cipher (AES-CTR is the motivating future consumer of the concept's shape, owner decision 7,
queued as a later crypto change); a WebCrypto implementation (WebCrypto has no ChaCha20 and no Poly1305). For
Poly1305 (owner decision 6): GMAC, Poly1305-AES, UMAC and VMAC, GHASH and POLYVAL; FSChaCha20 and
BIP 324's packet cipher (they belong to a future webcpp::bitcoin); HOTP and TOTP, the one-time
passwords; an incremental Poly1305 (init, update, final) and a keyed Poly1305 object (R21).

**Anti-goals:** a default initial counter the reader cannot see at the call (R2); a counter that
wraps, carries or aborts; anything that presents the raw cipher as authenticated encryption; a
Poly1305 key that an object keeps and a second message could reuse (R21); a tag compared with
`==`.

## Approaches

**A. Only an AEAD option** (`chacha20_poly1305` with a flag that skips the tag). The AEAD derives
its Poly1305 key from block 0 and encrypts from block 1, so its keystream is not NIP-44's from
block 0 under the same key, and a flag that drops authentication on an AEAD is the misuse this
library avoids. Rejected.

**B. A free function only, `chacha20_xor(key, nonce, counter, data)`.** It reads well for one call
but holds no key across calls (BearSSL and libsodium take the key per call, OpenSSL keys a context
once), has no backend parameter, and breaks the shape of every other cipher (a type, `from_key`, a
keyed object, its members). Rejected.

**C. A type per backend function, as libsodium spells it (`chacha20_ietf_xor_ic`).** Not spelled
out, and a name per counter width. Rejected.

**D (chosen).** A type `ciphers::basic_chacha20<Family, Backend>` shaped as
`basic_chacha20_poly1305` (owner, 2026-11-23): `from_key`, `apply_keystream(nonce, data,
initial_counter)`, a concept `stream_cipher` and its free form, the four forms, three backends.

For Poly1305 (owner decision 6): **E. A tag of `hash::macs`, beside HMAC**, rejected: `hash::mac`'s
keys are reusable, and a one-time key among them would read as one more MAC. **F (chosen).** An
algorithm type `authenticators::poly1305<Backend>` with static members, in a purpose namespace
whose name says the key is used once, `single_use_key_authentication`.

## Owner decisions (2026-11-23 to 2026-12-01, binding)

1. **A small change "primitives" after formats (2026-11-23)**: `ciphers::basic_chacha20` and
   `ciphers::chacha20`, RFC 8439's raw stream cipher; the factory `from_key`;
   `apply_keystream(nonce12, data, initial_counter)`; a concept `stream_cipher`, not an AEAD; a
   counter overflow error; the backends libsodium, OpenSSL and BearSSL; native only where the
   browser's backend is concerned; RFC 8439's and NIP-44's end-to-end vectors, NIP-44 itself
   staying out of crypto.
2. **The x-only key leaves this change (2026-11-24)**: the typed `secp256k1::xonly_public_key`
   moves into crypto's `formats` change (its task 2.6); this change keeps the raw ChaCha20 alone.
3. **The final names of 2026-11-23** (owner decision 14 and the renames of uniform-types):
   `ciphers::basic_chacha20_poly1305`, `secret_key_encryption::aead`, `nonce`,
   `associated_data`, factories named by their input; this design follows them (`from_key`,
   `nonce_bytes`, no `iv`).
4. **The queue (2026-11-30)**: codecs, formats, codecs' Q1, hpke, primitives, backend-concepts,
   part B, the owner's pause.
5. **A purpose namespace of its own, `crypto::unauthenticated_encryption` (2026-11-30, answering
   the first draft's Q1; the owner's words: "Vamos de unauthenticated_encryption").** Neither
   `secret_key_encryption` nor `ciphers`: a new namespace, sibling of `secret_key_encryption` and
   `public_key_encryption`, holds the concept `unauthenticated_encryption::stream_cipher` and the
   free forms `unauthenticated_encryption::apply_keystream(cipher, ...)` and
   `unauthenticated_encryption::async_apply_keystream(executor, cipher, ...)`, in
   `<webcpp/crypto/unauthenticated_encryption/stream_cipher.hpp>` (the asynchronous one in
   `async.hpp`). The type stays `ciphers::basic_chacha20<Family, B>` and `ciphers::chacha20<B>`.
   The reasons: uniform-types' owner decision 13 names a namespace by what its contract is for;
   `secret_key_encryption` keeps its promise that what it holds encrypts and authenticates;
   `ciphers` stays the algorithms alone; the namespace's name itself warns the reader. The name
   `stream_encryption` is deliberately left free for a future authenticated chunked construction
   (libsodium's secretstream, the STREAM construction). The namespace has a page of its own in the
   guide, which says when to use it (a protocol that brings its own authentication, as NIP-44 with
   its HMAC) and points to `secret_key_encryption` as the normal path. The AES block cipher stays in
   `ciphers`, untouched.
6. **RFC 8439's raw Poly1305 joins this change, in a purpose namespace of its own,
   `crypto::single_use_key_authentication` (2026-12-01; the owner's words: "Prefiro
   single_use_key_authentication").** Poly1305, the one-time authenticator of RFC 8439 section 2.5
   (a 32-byte one-time key r || s, a 16-byte tag), lives in crypto, not in `hash::mac`, because its
   key must never be reused while HMAC's and KMAC's keys are reusable; the purpose namespace's name
   carries that warning. The owner chose `single_use_key_authentication` over
   `one_time_authentication`, which a reader would confuse with the one-time passwords HOTP and
   TOTP. The namespace holds the concept `single_use_key_authenticator` and the free forms
   `authenticate<A>(key, message) -> result<tag>` and `verify<A>(key, message, tag) -> result<>`
   (the tag compared in constant time through `secure::constant_time_equal`, a mismatch an error),
   and the asynchronous forms `async_authenticate` and `async_verify` in `async.hpp`, after crypto's
   four forms as closely as the shape allows: there is no keyed object, the key enters every call,
   deliberately, and there is no `from_key`. The algorithm type is
   `crypto::authenticators::poly1305<Backend = the default backend>`, `key_size` 32, `tag_size` 16.
   The backends: libsodium's `crypto_onetimeauth_poly1305` (the default) and OpenSSL's `EVP_MAC`
   "POLY1305"; BearSSL refused at compile time (it has Poly1305 only inside its AEAD,
   `br_poly1305_ctmul_run`, which derives the key itself), ctaes and secp256k1 refused as ChaCha20
   is, the browser's backend refused at compile time (WebCrypto has no Poly1305). ChaCha20's
   conventions hold: the timing guard first, the key wiped where crypto holds a copy, no heap,
   `noexcept`, the constant-time lane and dudect, the timing coverage per backend, RFC 8439's
   section 2.5.2 and Appendix A.3 vectors, the backends' agreement. The guide has a page for the
   namespace: the key is used once; for a reusable key, `hash::mac` (HMAC); for one-time passwords
   (HOTP, TOTP), not this. Non-goals: GMAC, Poly1305-AES, UMAC and VMAC, GHASH and POLYVAL,
   FSChaCha20 (a future webcpp::bitcoin's), HOTP and TOTP; there will be no webcpp::otp, and the
   page says only that HOTP and TOTP are not what this namespace does, pointing to no library. The
   same day the owner added a composition test (the owner's words: "Então vamos colocar, tanto
   chacha cru, quanto o teste de composição"): RFC 8439 section 2.8's AEAD built in a test from the
   raw ChaCha20 and Poly1305 this change adds, its ciphertext and tag equal byte for byte to
   `ciphers::chacha20_poly1305`'s (D17); a test only, the AEAD keeps its backends' combined
   functions (R27). The owner then made it the full cross-backend matrix (the owner's words: "Pode
   virar sim a matriz"): the raw ChaCha20 on libsodium, BearSSL and OpenSSL, times Poly1305 on
   libsodium and OpenSSL, times ChaCha20-Poly1305 on libsodium, BearSSL and OpenSSL, 18
   combinations in one type-parameterised test, a failure naming its combination; BearSSL joins
   through its raw ChaCha20 and its AEAD. The budget grows by about 6 hours for Poly1305 and under
   one for the composition test, to about 24 in all.
7. **The stream cipher's concept reads the algorithm's own shape (2026-12-01; the owner's words:
   "Pode ser, ajusta já o concept").** The concept `unauthenticated_encryption::stream_cipher` and
   its free forms `apply_keystream` and `async_apply_keystream` are not fixed to ChaCha20's shape
   (a 12-byte nonce, a 64-byte block, a 32-bit block counter): they read the algorithm's own
   `Cipher::nonce_size`, `Cipher::block_size` and `Cipher::counter_type`, the names
   `basic_chacha20` already exposes and that follow crypto's convention for an AEAD's
   `key_size`, `nonce_size` and `tag_size`. The counter's end is computed from the algorithm's
   counter width and block size by one helper of the concept's header,
   `detail::counter_overflows<BlockSize>(data_size, initial_counter)`, which every stream cipher's
   `apply_keystream` calls, so that the refusal stays `counter_overflow`, before any backend runs
   (D2, D3, R28). The motivating future consumer is AES-CTR (`ciphers::aes128_ctr<B>` and
   `ciphers::aes256_ctr<B>` over `detail::basic_aes_ctr<KeySize, B>`: a 16-byte counter block that
   protocols split differently between nonce and counter, a 16-byte block), queued as a later crypto
   change with ML-KEM-768 and P-384/P-521, not implemented here; the original ChaCha20 (an 8-byte
   nonce, a 64-bit counter) and XChaCha20 (a 24-byte nonce) would fit the same way. ChaCha20 keeps
   exactly its API and behaviour (nonce 12, block 64, `std::uint32_t` counter). A test-only stand-in
   stream cipher of another nonce size, block size and counter type proves at compile time that it
   satisfies the concept, and that the free forms and the counter's refusal work for it
   (`stream_cipher_shape_test`, D9). The budget grows by under one hour, to about 25 in all.

The standing rules of every library apply (the owner's, recorded in the workspace and in the
guidelines): a library builds without exceptions and may throw where they are available (no
blanket no-throw rule; ChaCha20 allocates nothing and its functions are `noexcept`); public names
are spelled out, an algorithm's proper name staying as it is (`chacha20`); no two-word naming
rule; MSVC verification is 14.3 and 14.5 x64 debug, plus arm64 on 14.5 for the DIT and timing
tests only; a fix round verifies scoped (the affected tests on one lane and the lint; a special
lane only when its subject changed), every lane runs on a task's first implementation and on the
final head; sizes and speed are measured on release builds only; every new secret operation holds
`secure::timing_guard`; every defect a lane shows is fixed, nothing goes to known failures.

## Decisions

### D1. The family and the types

```cpp
// <webcpp/crypto/ciphers/stream_cipher.hpp>
namespace webcpp::crypto::families {
struct chacha20 {                                                  // forward-declared by the generated table
    static constexpr std::size_t key_size = 32;
    static constexpr std::size_t nonce_size = 12;                  // RFC 8439 section 2.3
    static constexpr std::size_t block_size = 64;
    using counter_type = std::uint32_t;                            // RFC 8439's 32-bit block counter
    static constexpr std::uint64_t max_message_size = std::uint64_t{1} << 38U;  // 2^32 blocks from counter 0
};
}
namespace webcpp::crypto::ciphers {
template <class Family, class Backend>
class basic_chacha20 {
public:
    using backend_type = Backend;
    using family_type = Family;                                    // the capability table's family
    using name_type = Family;
    using counter_type = typename Family::counter_type;
    static constexpr std::size_t key_size = Family::key_size;
    static constexpr std::size_t nonce_size = Family::nonce_size;
    static constexpr std::size_t block_size = Family::block_size;
    static constexpr std::uint64_t max_message_size = Family::max_message_size;

    [[nodiscard]] static boost::system::result<basic_chacha20> from_key(std::span<std::uint8_t const> key_bytes) noexcept;
    template <class Executor, class CompletionToken>
    static auto async_from_key(Executor const&, std::span<std::uint8_t const> key_bytes, CompletionToken&&);

    [[nodiscard]] boost::system::result<void> apply_keystream(std::span<std::uint8_t const> nonce_bytes,
                                                              std::span<std::uint8_t> data_bytes,
                                                              counter_type initial_counter) noexcept;
    template <class Executor, class CompletionToken>
    auto async_apply_keystream(Executor const&, std::span<std::uint8_t const> nonce_bytes,
                               std::span<std::uint8_t> data_bytes, counter_type initial_counter, CompletionToken&&);

    basic_chacha20(basic_chacha20&&) noexcept;                     // the source wiped and empty
    basic_chacha20& operator=(basic_chacha20&&) noexcept;
    basic_chacha20(basic_chacha20 const&) = delete;
    basic_chacha20& operator=(basic_chacha20 const&) = delete;
    ~basic_chacha20();                                             // wipes the key
private:
    friend struct detail::async_access;
    basic_chacha20() noexcept = default;
    detail::stream_state<Family, Backend> state_{};
    bool keyed_ = false;
};
}
// <webcpp/crypto/ciphers/chacha20.hpp>
namespace webcpp::crypto::ciphers {
template <class Backend = default_backend_t<families::chacha20>>
using chacha20 = basic_chacha20<families::chacha20, Backend>;
}
```

`basic_chacha20` refuses a `Family` that is no stream family first, in one `static_assert`
("ciphers::basic_chacha20 takes a stream family: families::chacha20"), with placeholder sizes
after it (`detail::stream_sizes<Family, false>`), as `basic_chacha20_poly1305` does.
`ciphers/stream_cipher.hpp` holds the family's definition, `detail::stream_family`,
`detail::stream_sizes`, the primary `detail::stream_engine` (the generated refusal and fail-closed
stubs) and the class, and includes `unauthenticated_encryption/stream_cipher.hpp` (the concept
and its free form, D3), as `ciphers/aead.hpp` includes `secret_key_encryption/aead.hpp`; it
includes no backend.
`ciphers/chacha20.hpp` holds the alias, includes `stream_cipher.hpp` and, when the program links
the default, the default's backend header (`WEBCPP_CRYPTO_DETAIL_DEFAULT_CHACHA20_SODIUM`), and
checks the concept on `detail::concept_check_backend`, as `chacha20_poly1305.hpp` does. A key
given as a `secure::secret<32>` (an HKDF's or an agreement's output) reaches the span by its
`bytes()`: a secret converts implicitly only to a fixed-extent span, and HPKE gives its keys the
same way.

### D2. `apply_keystream`: the contract

`apply_keystream(nonce_bytes, data_bytes, initial_counter)` XORs into `data_bytes`, in place, the
keystream of RFC 8439 section 2.4 under the object's key and `nonce_bytes`, its first block the
block of counter `initial_counter`. Encryption and decryption are this one call. Its order:

1. `secure::timing_guard` first; on a backend that completes by itself, the refusal (D6).
2. The guards, none of which reads a byte of the spans, in this order: `invalid_state` (moved
   from), `invalid_nonce_size` (not `nonce_size` bytes), `counter_overflow` when the data needs
   more blocks than the counter has left, decided by `detail::counter_overflows<block_size>(
   data_bytes.size(), initial_counter)` (D3, owner decision 7): with `blocks = ceil(size /
   block_size)` computed in 64 bits and `w` the counter's width in bits, refused exactly when
   `blocks > 2^w - initial_counter`, which for ChaCha20 (64-byte blocks, a 32-bit counter) is
   `blocks > 2^32 - initial_counter` (R6). A refusal leaves `data_bytes` untouched.
3. Empty data: success, no backend call (R7).
4. The nonce copied into an array of `nonce_size` bytes (12 for ChaCha20) of the function's own,
   so that it may lie inside `data_bytes` (R5); then the engine's `apply`.
5. A backend's failure zeroes `data_bytes` (`secure::erase_secret`) and returns its error
   (`backend_failure`), as an AEAD's failed seal does: neither the plaintext nor bytes that look
   encrypted are left (R8).

`counter_overflow` is the only length error: data longer than `max_message_size` from counter 0
is a counter overflow too, and `message_too_long` is never returned (R6). `data_bytes` of
`2^32 - initial_counter` whole blocks, the last block of the counter, is accepted on every
backend. The keystream of a call from counter c over n blocks followed by a call from c + n
continues it, so a program that processes whole blocks continues a stream by the counter (R4).

### D3. The concept and its free forms: `crypto::unauthenticated_encryption` (owner decision 5)

```cpp
// <webcpp/crypto/unauthenticated_encryption/stream_cipher.hpp>: needs no backend, includes no cipher
namespace webcpp::crypto::detail {
// The counter's end, from the algorithm's block size and counter width (owner decision 7): true
// exactly when data_size bytes need more BlockSize-byte blocks than Counter has left from
// initial_counter, the first block included. Computed in 64 bits, with no sum that can wrap.
template <std::size_t BlockSize, std::unsigned_integral Counter>
    requires(BlockSize > 0 && std::numeric_limits<Counter>::digits <= 64)
[[nodiscard]] constexpr bool counter_overflows(std::uint64_t data_size, Counter initial_counter) noexcept {
    std::uint64_t const blocks = data_size / BlockSize + (data_size % BlockSize != 0 ? 1U : 0U);
    std::uint64_t const blocks_after_first = std::uint64_t{std::numeric_limits<Counter>::max()} - initial_counter;
    return blocks != 0 && blocks - 1 > blocks_after_first;
}
}
namespace webcpp::crypto::unauthenticated_encryption {
template <class Cipher>
concept stream_cipher =
    requires(Cipher& keyed_cipher, std::span<std::uint8_t const>& key_bytes,
             std::span<std::uint8_t const> const& nonce_bytes, std::span<std::uint8_t>& data_bytes,
             typename Cipher::counter_type initial_counter) {
        { Cipher::key_size } -> std::convertible_to<std::size_t>;
        { Cipher::nonce_size } -> std::convertible_to<std::size_t>;
        { Cipher::block_size } -> std::convertible_to<std::size_t>;
        typename Cipher::counter_type;
        requires std::unsigned_integral<typename Cipher::counter_type>;
        requires std::numeric_limits<typename Cipher::counter_type>::digits <= 64;
        requires(Cipher::block_size > 0);
        { Cipher::from_key(key_bytes) } -> std::same_as<boost::system::result<Cipher>>;
        { keyed_cipher.apply_keystream(nonce_bytes, data_bytes, initial_counter) }
            -> std::same_as<boost::system::result<void>>;
    };

template <stream_cipher Cipher>
[[nodiscard]] boost::system::result<void> apply_keystream(
    Cipher& keyed_cipher, std::span<std::uint8_t const> nonce_bytes, std::span<std::uint8_t> data_bytes,
    typename Cipher::counter_type initial_counter) noexcept(noexcept(...));   // holds the guard, calls the member
}
```

The concept reads the algorithm's own shape (owner decision 7): `nonce_size`, `block_size` and
`counter_type` are the algorithm's, never ChaCha20's 12, 64 and `std::uint32_t`, and the free forms
take `typename Cipher::counter_type` and a nonce span of any length, which the member checks against
its own `nonce_size`. The free forms name no backend and no member of the algorithm but
`apply_keystream` (and `async_apply_keystream`, D6), so a stream cipher of another shape, as
AES-CTR will be, works through them unchanged. The counter's end is the one helper
`detail::counter_overflows`, in this header (it needs no backend), which every stream cipher's
`apply_keystream` calls after `invalid_state` and `invalid_nonce_size`; the guard order stays the
member's, since only the member can see a moved-from object. A counter is a standard unsigned
integer of at most 64 bits (R28). `stream_cipher_shape_test` (D9) pins all of it with a test-only
stand-in.

No AEAD, box or block cipher satisfies `stream_cipher`, and `ciphers::chacha20<B>` satisfies
neither `secret_key_encryption::aead::cipher` nor `secret_key_encryption::authenticated_box`; a
test pins all four. `crypto::from_key<ciphers::chacha20<>>(key)` already serves it
(`factories.hpp`, unchanged). `<webcpp/crypto/config.hpp>` declares the namespace
`crypto::unauthenticated_encryption` beside the others, so that a name used without its header is
a missing member of the namespace. The generator's namespace list (`crypto.json`'s `namespaces`)
gains `unauthenticated_encryption`, from which the guide's namespace tables
(`doc/generated/namespace-unauthenticated_encryption.adoc` and the table "The namespaces by
purpose") are written. The include boundaries (crypto's `meta/include-boundaries.json`, if it
lists the purpose namespaces' headers) give `unauthenticated_encryption/` the same rule as
`secret_key_encryption/`: no backend and no cipher header. The name `stream_encryption` stays free
for a future authenticated construction over chunks (owner decision 5).

### D4. The engines

`detail/engines.hpp` declares two more traits, `template <class Family, class Backend> struct
stream_state;` and `stream_engine;`, and crypto's `AGENTS.md` names them among the traits a
backend's header supplies (ten, from eight). An engine has `init(state&, key_bytes) ->
result<void>`, `apply(state&, std::span<std::uint8_t const, Family::nonce_size> nonce_bytes,
typename Family::counter_type initial_counter, std::span<std::uint8_t> data_bytes) ->
result<void>` (for ChaCha20 a 12-byte span and a `std::uint32_t`), `move(target, source)` and
`reset(state&)`, every one `noexcept`, `apply` called with checked sizes and a non-empty span:

| Backend | State | `init` | `apply` | Fails |
|---|---|---|---|---|
| libsodium | `std::array<unsigned char, 32>` key | `sodium_ready()`, copy | `crypto_stream_chacha20_ietf_xor_ic(data, data, size, nonce, counter, key)`, in place (libsodium's contract allows `c == m`) | never past the guards; libsodium's own `sodium_misuse` is unreachable (R6) |
| BearSSL | `std::array<std::uint8_t, 32>` key | copy | `detail::bearssl_chacha20()(key, nonce, counter, data, size)`, its SSE2 code where present, `br_chacha20_ct_run` under the seam `WEBCPP_CRYPTO_DETAIL_BEARSSL_PORTABLE` | never |
| OpenSSL | one `EVP_CIPHER_CTX*`, keyed once for "ChaCha20" fetched by name | `openssl_context(..., "ChaCha20", key, ...)`, as ChaCha20-Poly1305's | a 16-byte IV, the counter little-endian then the nonce (OpenSSL's `ChaCha20` IV), set by `EVP_CipherInit_ex(context, nullptr, nullptr, nullptr, iv, 1)`, as GCM's engine sets its nonce, then `EVP_CipherUpdate` in pieces of 2^30 bytes, whole 64-byte blocks, the last one shorter (its length is an `int`, R18) | `backend_failure`, the error queue left as GCM's engine leaves it |

libsodium's and BearSSL's read their backend's canary first, as the AEAD engines do; OpenSSL has no
canary, and its engine reads none; `move` copies and wipes (libsodium,
BearSSL) or moves the pointer (OpenSSL); `reset` wipes the key or frees the context
(`EVP_CIPHER_CTX_free` cleanses the key) and then wipes the state with `secure::erase_secret`. The
state of a backend whose header does not specialise it is empty, and its engine is the family's
generated refusal.

### D5. The capability table, the default, the refusals

`doc/tables/crypto.json` gains the family `chacha20` (group `ciphers`, since 0.2, measured
"keystream of 16 KiB", header `<webcpp/crypto/ciphers/chacha20.hpp>`, the name `chacha20` of type
`ciphers::chacha20<{backend}>`), its backends with ChaCha20-Poly1305's targets and lanes
(libsodium and BearSSL on every target, OpenSSL on native, wasip2 and wasip3; the constant-time
lane's cells as D8 says), its operation entry in `ciphers` (`from_key`,
`basic_chacha20::async_from_key`, `apply_keystream`, `basic_chacha20::async_apply_keystream`, the
free `apply_keystream` and `async_apply_keystream`, with each backend's tests), its default
(libsodium on every target, R9) and its message tests in `fixes`. The generator then writes, never
by hand: the family's forward declaration and `WEBCPP_CRYPTO_DETAIL_REFUSE_CHACHA20(Backend)` in
`detail/capabilities.hpp` (ctaes and secp256k1 "have no ChaCha20", a header not included, the
default not linked, an unknown backend, each naming the backends and targets that have it),
`default_backend_t<families::chacha20>` and `WEBCPP_CRYPTO_DETAIL_DEFAULT_CHACHA20_SODIUM` in
`detail/defaults.hpp`, the alias `/webcpp/crypto//chacha20-default` in `build.jam`,
`supports_v<families::chacha20, B>` and its cells in `test/capabilities_test.cpp`, and the guide's
generated tables. The superproject's crypto Jamfile fixtures gain `chacha20_default` (the alias
links libsodium on every target).

### D6. The asynchronous forms and the browser

The class declares `async_from_key` and `async_apply_keystream`; `<webcpp/crypto/async.hpp>`
defines them (a post of the synchronous call through `detail::complete_by_post`, completing with
`void(boost::system::error_code, basic_chacha20)` and `void(boost::system::error_code)`), and adds
the free `unauthenticated_encryption::async_apply_keystream(executor, cipher, nonce_bytes, data_bytes,
initial_counter, token)`, which calls the member; `crypto::async_from_key<Cipher>` takes a
`stream_cipher` besides an AEAD and a secret box, its refusal text naming all three. The object
and the spans are the caller's until the completion; a guard's refusal leaves the data untouched,
a backend's failure zeroes it, as the synchronous call does.

WebCrypto has no ChaCha20. Every member of `basic_chacha20`, synchronous or asynchronous, on a
backend whose `detail::asynchronous_backend_v` is true, calls first, after its guard,
`detail::refuse_stream_cipher_on_asynchronous_backend<Backend>()` in `detail/asynchronous.hpp`; the
free forms, which name no backend (owner decision 7), meet the same refusal through the member they
call, so every form, member or free, stops the build with that one `static_assert`, which says: "webcpp::crypto: WebCrypto has no ChaCha20: no form of the raw
stream cipher, synchronous or asynchronous, runs on the browser's backend; name a native backend
for it." (R10). Message tests pin it with a stand-in backend, as `open_asynchronous_backend` does.
On such a backend the engine's generated refusal is not expanded (`detail::stream_refusal` is empty
there, and so are the AEADs', the secret boxes' and the boxes' refusals): a kept `from_key` result
destroys an object, whose destructor names the engine after the member's refusal, which speaks for
that backend alone (`from_key_chacha20_asynchronous_backend` pins it).
On Emscripten the default (libsodium compiled to wasm) runs every form, as ChaCha20-Poly1305's
does.

### D7. The error value

`crypto::error::counter_overflow = 22`, message "the data needs more blocks than the stream
cipher's counter has left after the initial counter", in the category `webcpp.crypto`; its line
in `error_test.cpp` and in the guide's errors page. 22 follows hpke's
`message_limit_reached = 21` in the queue; the values are fixed and never reused (R12).

### D8. The timing guard and constant time

Every function of D1, D3 and D6 holds `secure::timing_guard` first; `test/timing_coverage_sodium_test.cpp`,
`timing_coverage_bearssl_test.cpp` and `timing_coverage_openssl_test.cpp` each cover
`chacha20<B>`'s `from_key`, `apply_keystream`, the free `crypto::from_key` and
`unauthenticated_encryption::apply_keystream`, and the two asynchronous forms (a new
`webcpp::test::cover_stream_cipher` in `test/support/timing_coverage.hpp`, beside `cover_aead`);
arm64 14.5 runs them. The constant-time lane (Linux) runs the keystream on BearSSL and on
libsodium under memcheck and MemorySanitizer (`test/constant_time/paths.hpp`, the key and the data
marked secret, the result read), and OpenSSL's under memcheck alone (`ctgrind_test.cpp`, as
ChaCha20-Poly1305's seal); dudect measures BearSSL's keystream natively and on wasip2
(`dudect_test.cpp`, a case `chacha20_keystream`, two classes of key, the all-zero key against
random keys, the data and nonce fixed). The `lane` cells of the family in `crypto.json` are
ChaCha20-Poly1305's: libsodium memcheck and msan, BearSSL memcheck, msan and dudect (native,
wasip2), OpenSSL memcheck.

### D9. The tests and the vectors

- **RFC 8439's vectors**, in `test/support/stream_cipher_checks.hpp`, run by one test per backend
  (`chacha20_sodium`, `chacha20_bearssl` with its portable twin `chacha20_bearssl_portable`,
  `chacha20_openssl`): section 2.3.2's block (the keystream of 64 zero bytes at counter 1), section
  2.4.2's encryption (counter 1), Appendix A.1's five keystream blocks and A.2's three encryptions
  (counters 0, 1 and 42), each decrypted back; the guards in their order; the boundary (counter
  2^32 - 1 with 64 bytes accepted and equal across backends, with 65 bytes `counter_overflow` and
  the data untouched; counter 2^32 - 2 with 128 bytes accepted); the nonce inside the data; empty
  data; a moved-from object; the key as a `secure::secret<32>`.
- **The backends' agreement**, `agreement_chacha20` (and its Emscripten and portable twins, as
  `agreement_chacha`): libsodium, BearSSL and OpenSSL on the same random keys, nonces, counters
  (0, 1, random, 2^32 - 1 minus the blocks) and lengths (0 to 1 KiB, block edges, 64 KiB) give the
  same bytes, and two calls continuing by the counter equal one call.
- **NIP-44 version 2's end-to-end vectors** (R13): paulmillr/nip44's `nip44.vectors.json`, the
  vectors NIP-44's text names with its SHA-256, as a test-data submodule of the superproject
  `third_party/libs/nip44`, read through `WEBCPP_TEST_NIP44`; the test's own NIP-44
  (`test/support/nip44.hpp`, test only) composes the conversation key (secp256k1's `agree` on
  the peer's x with even y, `hash::hkdf_extract` with the salt "nip44-v2"), the message keys
  (`hash::hkdf_expand`, 76 bytes: the ChaCha20 key, its nonce, the HMAC key), the padding,
  ChaCha20 from counter 0, HMAC-SHA256 over the nonce and the ciphertext, and codecs' base64; the
  sections `valid.get_conversation_key`, `valid.get_message_keys`, `valid.encrypt_decrypt` (each
  payload encrypted and decrypted) and `valid.encrypt_decrypt_long_msg` (the plaintext's and the
  payload's SHA-256), on each of the three backends.
- **The concepts and the forms**: `stream_cipher_concepts_test` (D3's four facts, the four forms
  give the same bytes), `stream_cipher_shape_test` (owner decision 7: a test-only stand-in,
  `webcpp::test::stand_in_stream_cipher`, with a 16-byte key, an 8-byte nonce, a 16-byte block and
  a `std::uint8_t` counter, its `apply_keystream` calling `detail::counter_overflows` as ChaCha20's
  does; at compile time it satisfies `stream_cipher`, both free forms are callable with its own
  nonce and counter types, and `static_assert`s pin `detail::counter_overflows` at its bound
  (16 bytes at counter 255 accepted, 17 refused; 4096 bytes from 0 accepted, 4097 refused), at
  ChaCha20's (64 bytes at 2^32 - 1 accepted, 65 refused, 128 at 2^32 - 2 accepted) and at a 64-bit
  counter's (65 bytes at 2^64 - 1 refused, the largest `std::uint64_t` size from 0 accepted with
  64-byte blocks); at run time the free forms give the member's bytes, refuse ChaCha20's 12-byte
  nonce with `invalid_nonce_size` and 17 bytes at counter 255 with `counter_overflow`, the data
  untouched, and `crypto::from_key` makes one; it links no backend), `async_stream_cipher_test` (the asynchronous forms with a callback,
  `use_awaitable` where the build has coroutines, `deferred`; an error completion's empty object
  refusing with `invalid_state`).
- **No heap**: `allocation_sodium`, `allocation_bearssl` and `allocation_openssl` gain the
  keystream (OpenSSL's `from_key` allocates through OpenSSL's memory functions, as
  ChaCha20-Poly1305's does; `apply_keystream` allocates nothing on any backend).
- **Message tests**, each with its `crypto.json` `fixes` entry and its `test/msvc/` twin:
  `chacha20_not_a_family`, `chacha20_unknown_backend`, `chacha20_on_ctaes`,
  `chacha20_default_not_linked`, `chacha20_header_not_included`,
  `apply_keystream_asynchronous_backend`, `async_apply_keystream_asynchronous_backend`,
  `async_from_key_chacha20_asynchronous_backend`, `apply_keystream_not_a_stream_cipher` (the free
  form given an AEAD), `from_key_chacha20_asynchronous_backend` (a kept `from_key` result, D6),
  `async_from_key_aead_without_member` and `async_from_key_stream_cipher_without_empty` (the free
  `async_from_key`'s own refusals), and the changed text of `async_from_key`'s refusal; the final
  round's `from_key_chacha20_poly1305_asynchronous_backend`, `from_key_secretbox_asynchronous_backend`
  and `from_keys_box_asynchronous_backend` pin the AEADs', the secret boxes' and the boxes' silent
  engine refusals alike.

### D10. The guide, the example, sizes and speed

A section "ChaCha20, the raw stream cipher" in `doc/chacha.adoc` after ChaCha20-Poly1305's: what
it is and is not (no authentication; use `chacha20_poly1305` unless a protocol fixes its own
construction, as NIP-44 does), the call, the counter and its overflow, the nonce rule, the backends
and the default, the four forms, the browser; a pitfall list (a nonce reused under one key reveals
the XOR of two plaintexts; a bit flipped in the ciphertext flips the same bit of the plaintext; a
protocol's MAC must cover the nonce and the ciphertext). A page of its own,
`doc/unauthenticated_encryption.adoc` ("Unauthenticated encryption:
`webcpp::crypto::unauthenticated_encryption`", included after `secret_key_encryption.adoc`),
says what the namespace is for: a protocol that brings its own authentication (NIP-44, with its
HMAC over the nonce and the ciphertext), never a program's own messages, for which
`secret_key_encryption` is the normal path; it holds the concept, the free forms, a generic
function over the concept and the generated namespace table. `doc/secret_key_encryption.adoc`'s
table of the namespaces by purpose gains the row, `doc/ciphers.adoc` names ChaCha20 among the
algorithms and points to the page, `doc/errors.adoc` the new value, `doc/async.adoc` the forms,
`doc/p2p.adoc` a paragraph on NIP-44 composed from webcpp's pieces. The example
`example/chacha20_keystream.cpp` with its `.expected` runs RFC 8439 section 2.4.2. `crypto.json`
gains a rule ("ChaCha20 authenticates nothing") and a use case. The sizes programs
`test/sizes/chacha20_{sodium,bearssl,openssl}.cpp` and the bench cells (`bench/operations.hpp`'s
`keystream<C>`, `throughput.cpp`'s three cells) are added; their numbers come from release builds
only (R16).

### D11. Poly1305: the family and the type (owner decision 6)

```cpp
// <webcpp/crypto/authenticators/poly1305.hpp>
namespace webcpp::crypto::families {
struct poly1305 {                                                  // forward-declared by the generated table
    static constexpr std::size_t key_size = 32;                    // r || s, RFC 8439 section 2.5
    static constexpr std::size_t tag_size = 16;
};
}
namespace webcpp::crypto::authenticators {
template <class Backend = default_backend_t<families::poly1305>>
class poly1305 {
public:
    using backend_type = Backend;
    using family_type = families::poly1305;                        // the capability table's family
    using name_type = families::poly1305;                          // the algorithm supports_v reads
    using result_type = boost::hash2::digest<16>;                  // the AEADs' and boxes' tag type
    static constexpr std::size_t key_size = families::poly1305::key_size;
    static constexpr std::size_t tag_size = families::poly1305::tag_size;

    [[nodiscard]] static boost::system::result<result_type> authenticate(
        std::span<std::uint8_t const> key_bytes, std::span<std::uint8_t const> message_bytes) noexcept;
    [[nodiscard]] static boost::system::result<void> verify(
        std::span<std::uint8_t const> key_bytes, std::span<std::uint8_t const> message_bytes,
        std::span<std::uint8_t const> tag_bytes) noexcept;
    template <class Executor, class CompletionToken>
    static auto async_authenticate(Executor const&, std::span<std::uint8_t const> key_bytes,
                                   std::span<std::uint8_t const> message_bytes, CompletionToken&&);
    template <class Executor, class CompletionToken>
    static auto async_verify(Executor const&, std::span<std::uint8_t const> key_bytes,
                             std::span<std::uint8_t const> message_bytes,
                             std::span<std::uint8_t const> tag_bytes, CompletionToken&&);

    poly1305() = delete;                                           // an algorithm, never an object (R21)
};
}
```

`authenticators` is a new namespace of algorithms, the sibling of `ciphers`, declared in
`<webcpp/crypto/config.hpp>`; Poly1305 is no cipher, so it does not join `ciphers` (R20).
`authenticators/poly1305.hpp` holds the family's definition, `detail::authenticator_refusal`, the
primary `detail::authenticator_engine` (the generated refusal and a fail-closed stub) and the
class, includes `single_use_key_authentication/authenticator.hpp` (the concept and its free forms,
D13), as `ciphers/stream_cipher.hpp` includes `unauthenticated_encryption/stream_cipher.hpp`, and,
when the program links the default, the default's backend header
(`WEBCPP_CRYPTO_DETAIL_DEFAULT_POLY1305_SODIUM`), and checks the concept on
`detail::concept_check_backend`. One header holds what ChaCha20 splits in two, because Poly1305 has
one family and no `basic_` template (R22). A key given as a `secure::secret<32>` reaches the span
by its `bytes()` (D1).

### D12. `authenticate` and `verify`: the contract

`authenticate(key_bytes, message_bytes)` gives RFC 8439 section 2.5's tag of `message_bytes` under
the one-time key `key_bytes` (r || s, r clamped by the algorithm, not by the caller). Its order:

1. `secure::timing_guard` first; on a backend that completes by itself, the refusal (D15).
2. `invalid_key_size` for a key of another size than 32, reading no byte. No other guard: every
   message length is accepted, the empty message too (its tag is s).
3. The engine's `authenticate` into a zeroed `result_type`; on a backend's failure the tag is
   zeroed again and the error returned.

`verify(key_bytes, message_bytes, tag_bytes)`:

1. The guard; the refusal (D15).
2. `invalid_key_size`, then `invalid_tag_size` for a tag of another size than 16, reading no byte.
3. The tag computed as `authenticate` computes it, into a local `result_type`; a backend's failure
   returns its error, never `authentication_failed`.
4. `secure::constant_time_equal(computed_tag, tag_bytes)`, the verdict declassified with
   `secure::declassify` where crypto first branches on it, the computed tag wiped with
   `secure::erase_secret`, then `authentication_failed` on a mismatch, success on a match (as
   BearSSL's AEAD open compares, `backends/bearssl.hpp`).

The errors are crypto's existing values (R23): `invalid_key_size` (1), `invalid_tag_size` (3),
whose text already names "`open` or `verify`", and `authentication_failed` (6), what every AEAD's
and box's `open` returns for a tag that does not match; and the backends' (`backend_failure`, and on
OpenSSL `memory_functions_not_installed` and `errc::not_enough_memory`). No error value is added.
Nothing is written into the caller's spans; the key, the message and the tag may overlap.

The key: crypto takes it as a span and copies it nowhere. libsodium reads it from the caller's
bytes and wipes its own state (`crypto_onetimeauth_poly1305_final`); OpenSSL copies it into its
MAC context, which `EVP_MAC_CTX_free` cleanses, in the same call. The one secret copy crypto holds
is `verify`'s computed tag, wiped before it returns. The caller's key is the caller's to wipe (a
`secure::secret<32>` does it).

### D13. The concept and its free forms: `crypto::single_use_key_authentication` (owner decision 6)

```cpp
// <webcpp/crypto/single_use_key_authentication/authenticator.hpp>: needs no backend, includes no algorithm
namespace webcpp::crypto::single_use_key_authentication {
template <class Authenticator>
concept single_use_key_authenticator =
    requires(std::span<std::uint8_t const> const& key_bytes, std::span<std::uint8_t const> const& message_bytes,
             std::span<std::uint8_t const> const& tag_bytes) {
        { Authenticator::key_size } -> std::convertible_to<std::size_t>;
        { Authenticator::tag_size } -> std::convertible_to<std::size_t>;
        typename Authenticator::result_type;
        { Authenticator::authenticate(key_bytes, message_bytes) }
            -> std::same_as<boost::system::result<typename Authenticator::result_type>>;
        { Authenticator::verify(key_bytes, message_bytes, tag_bytes) } -> std::same_as<boost::system::result<void>>;
    };

template <single_use_key_authenticator Authenticator>
[[nodiscard]] boost::system::result<typename Authenticator::result_type> authenticate(
    std::span<std::uint8_t const> key_bytes, std::span<std::uint8_t const> message_bytes) noexcept(noexcept(...));
template <single_use_key_authenticator Authenticator>
[[nodiscard]] boost::system::result<void> verify(
    std::span<std::uint8_t const> key_bytes, std::span<std::uint8_t const> message_bytes,
    std::span<std::uint8_t const> tag_bytes) noexcept(noexcept(...));
// Catch-alls, requires(!single_use_key_authenticator<Authenticator>), one static_assert each:
// "webcpp::crypto: single_use_key_authentication::authenticate takes a single-use key
// authenticator (authenticators::poly1305); a reusable key's MAC is webcpp::hash::mac (HMAC)."
}
```

The four forms (unified-sign's D9) without a keyed object (R21): the "member" forms are the
algorithm type's static members, `poly1305<B>::authenticate`, `verify`, `async_authenticate` and
`async_verify`; the free forms are `single_use_key_authentication::authenticate<A>`, `verify<A>`,
`async_authenticate<A>` and `async_verify<A>`, the type an explicit template argument, each holding
its guard and calling the static member. crypto's existing pairs have the same shape where an
operation has no object: `K::async_generate(executor, token)` and `C::async_from_key(executor,
key_bytes, token)` are static members, and their free forms `crypto::async_generate<K>` and
`crypto::async_from_key<C>` name the type and call them. There is no `from_key`, no
`crypto::from_key<A>` and no `async_from_key`: `crypto::from_key<authenticators::poly1305<>>`
stops the build with `factories.hpp`'s existing refusal, unchanged.

No AEAD, box, stream cipher or webcpp::hash MAC satisfies `single_use_key_authenticator`, and
`authenticators::poly1305<B>` satisfies neither `unauthenticated_encryption::stream_cipher` nor
`secret_key_encryption::aead::cipher`; a test pins them. `<webcpp/crypto/config.hpp>` declares the
namespaces `single_use_key_authentication` and `authenticators`; `crypto.json`'s `namespaces` gains
`single_use_key_authentication`, from which its generated table and the row of "The namespaces by
purpose" are written; the include boundaries give `single_use_key_authentication/` the rule of
`secret_key_encryption/` (no backend, no algorithm header).

### D14. Poly1305's engines, the table, the default, the refusals

`detail/engines.hpp` declares `template <class Family, class Backend> struct authenticator_engine;`,
and `AGENTS.md` names it among a backend's traits (eleven, from ten). It has no state trait: an
engine is one static function, `authenticate(std::span<std::uint8_t const, 32> key_bytes,
std::span<std::uint8_t const> message_bytes, std::span<std::uint8_t, 16> tag_bytes) ->
result<void>`, `noexcept`, called with checked sizes.

| Backend | `authenticate` | Fails |
|---|---|---|
| libsodium | `read_canary`, `sodium_ready()`, `crypto_onetimeauth_poly1305(tag, message, size, key)`; an empty message passed as a pointer to a byte of the engine's own with length 0 (R24) | never (libsodium returns 0) |
| OpenSSL | `openssl_memory_guard()` (no canary: OpenSSL has none, and its engine reads none), `ERR_set_mark()`, `EVP_MAC_fetch(nullptr, "POLY1305", nullptr)`, `EVP_MAC_CTX_new`, `EVP_MAC_init(context, key, 32, nullptr)`, `EVP_MAC_update(context, message, size)` (a `size_t`, no pieces), `EVP_MAC_final(context, tag, &written, 16)` with `written == 16`, `EVP_MAC_CTX_free` (which cleanses the key) and `EVP_MAC_free`, `ERR_pop_to_mark()` | `memory_functions_not_installed`, `errc::not_enough_memory` (a null context), `backend_failure` (a null fetch or a failed call) |

`doc/tables/crypto.json` gains the family `poly1305` (group `authenticators`, since 0.2, measured
"tag of 16 KiB", header `<webcpp/crypto/authenticators/poly1305.hpp>`, the name `poly1305` of
type `authenticators::poly1305<{backend}>`), its backends (libsodium on native, wasip2, wasip3 and
Emscripten; OpenSSL on native, wasip2 and wasip3; the lane cells of D16), its operation entries (the
static members and the free forms, in `single_use_key_authentication`), its default (libsodium on
every target, R25) and its message tests in `fixes`. The generator writes the forward declaration,
`WEBCPP_CRYPTO_DETAIL_REFUSE_POLY1305(Backend)` (BearSSL, ctaes and secp256k1 "have no Poly1305", a
header not included, the default not linked, an unknown backend, each naming libsodium, OpenSSL and
their targets), `default_backend_t<families::poly1305>`, `WEBCPP_CRYPTO_DETAIL_DEFAULT_POLY1305_SODIUM`,
the alias `/webcpp/crypto//poly1305-default`, `supports_v<families::poly1305, B>` and its cells, and
the generated tables. BearSSL's reason (its Poly1305 is inside its AEAD alone and derives its key
itself) is in the family's backend note where the generator's table carries one, and on the guide's
page in any case. The superproject's crypto fixtures gain `poly1305_default`.

### D15. Poly1305's asynchronous forms and the browser

`<webcpp/crypto/async.hpp>` defines the two static members through `detail::complete_by_post`,
completing with `void(boost::system::error_code, result_type)` (on an error the zeroed tag, as
`async_seal`'s) and `void(boost::system::error_code)`, and adds the free
`single_use_key_authentication::async_authenticate<A>(executor, key_bytes, message_bytes, token)`
and `async_verify<A>(executor, key_bytes, message_bytes, tag_bytes, token)`, with catch-alls as
D13's; its header comment lists them. The spans are the caller's until the completion.

WebCrypto has no Poly1305. Every form, synchronous or asynchronous, static member or free, on a
backend whose `detail::asynchronous_backend_v` is true, calls first, after its guard,
`detail::refuse_single_use_key_authenticator_on_asynchronous_backend<Backend>()`, whose one
`static_assert` says: "webcpp::crypto: WebCrypto has no Poly1305: no form of the single-use key
authenticator, synchronous or asynchronous, runs on the browser's backend; name a native backend for
it." Message tests pin it with a stand-in backend, as D6's do. On Emscripten the default (libsodium
compiled to wasm) runs every form.

### D16. Poly1305's guard, constant time, tests and page

- **The guard**: every function of D11, D13 and D15 holds `secure::timing_guard` first;
  `timing_coverage_sodium_test.cpp` and `timing_coverage_openssl_test.cpp` cover each through a new
  `webcpp::test::cover_single_use_key_authenticator<A>` (a matching and a mismatching `verify`
  included); arm64 14.5 runs them.
- **Constant time**: the constant-time lane runs `authenticate` and `verify` on libsodium under
  memcheck and MemorySanitizer (`paths.hpp`, the key, the message and the tag marked secret, the
  tag checked with `carries_mark<Checker>(tag)`, `verify`'s verdict declassified by crypto itself,
  D12) and on OpenSSL under memcheck alone (`ctgrind_test.cpp`); dudect (`dudect_sodium_test.cpp`)
  measures `poly1305_authenticate` (the all-zero key against random keys, the message fixed) and
  `poly1305_verify` (the right tag with its last byte flipped against the right tag with its first
  byte flipped, both failing, the key and the message fixed, which measures crypto's comparison,
  the probe of one that exits early) natively and on wasip2. A matching tag against a mismatching
  one would measure the public verdict's return path, success against `authentication_failed`
  (|t| 32.71 natively), not the comparison: as the AEAD open case of `dudect_test.cpp`, both
  classes fail.
- **Vectors**, `test/support/authenticator_checks.hpp`, run by `poly1305_sodium` and
  `poly1305_openssl`: RFC 8439 section 2.5.2 and Appendix A.3's eleven vectors, each through
  `authenticate`, `verify` and the free forms; the guards in their order; a tag with one bit flipped
  in each byte `authentication_failed`; a message with one bit flipped `authentication_failed`; the
  key as a `secure::secret<32>`; the empty message (its tag is s).
- **Agreement**, `agreement_poly1305` (and its Emscripten twin against the support's portable
  reference, written from RFC 8439 section 2.5's pseudocode): libsodium and OpenSSL on 2000 random
  keys and lengths (0 to 1 KiB, 15, 16, 17, 64 KiB) give the same tag, equal to the reference's.
- **The concepts**: `authenticator_concepts_test` (D13's facts, the four forms give the same tag
  and the same errors, a generic function over the concept); `async_authenticator_test`.
- **No heap**: `authenticate` and `verify` allocate nothing on libsodium; on OpenSSL nothing
  through `operator new`, the MAC context through OpenSSL's memory functions alone (R26).
- **Message tests**, each with its `fixes` entry and `test/msvc/` twin: `poly1305_on_bearssl`,
  `poly1305_on_ctaes`, `poly1305_unknown_backend`, `poly1305_default_not_linked`,
  `poly1305_header_not_included`, `authenticate_not_a_single_use_key_authenticator` (a hash MAC's tag
  or an AEAD given to the free form), `verify_not_a_single_use_key_authenticator`,
  `async_authenticate_not_a_single_use_key_authenticator`,
  `async_verify_not_a_single_use_key_authenticator`, `from_key_poly1305`,
  `authenticate_asynchronous_backend`, `verify_poly1305_asynchronous_backend` (Ed25519 already had
  `verify_asynchronous_backend`), `async_authenticate_asynchronous_backend`,
  `async_verify_asynchronous_backend`.
- **The page**: `doc/single_use_key_authentication.adoc` ("Single-use key authentication:
  `webcpp::crypto::single_use_key_authentication`", included after
  `unauthenticated_encryption.adoc`) opens with the rule: the key is used once, for one message, and
  a second message under it lets an attacker forge tags; for a reusable key, `hash::mac` (HMAC);
  one-time passwords (HOTP, TOTP) are not what this namespace does, and the page points to no
  library for them (there will be no webcpp::otp, owner decision 6). Then the call, `verify` and its constant-time
  comparison, the backends and BearSSL's absence, the four forms, the browser, the generated
  namespace table, a generic function over the concept. `secret_key_encryption.adoc`'s table of the
  namespaces by purpose gains the row; `chacha.adoc` points to it beside the raw ChaCha20;
  `crypto.json` gains a rule ("a Poly1305 key authenticates one message") and a use case; the
  example `poly1305_one_time_tag` runs section 2.5.2; the sizes programs
  `test/sizes/poly1305_{sodium,openssl}.cpp` and the bench cells (`one_time_tag<A>`, a tag of 16 KiB) are added,
  their numbers from release builds only (R16).

### D17. RFC 8439's AEAD composed from the raw pieces, as a cross-backend matrix (owner decision 6)

`test/support/composition_checks.hpp`'s `check_rfc8439_composition<StreamBackend,
AuthenticatorBackend, AeadBackend>()`, run by one type-parameterised test,
`composition_rfc8439`, over every combination, builds RFC 8439 section 2.8's AEAD from this
change's pieces:

- `poly_key`: the first 32 bytes of `ciphers::chacha20<StreamBackend>`'s keystream at counter 0
  (section 2.6);
- the ciphertext: the plaintext through `apply_keystream` from counter 1;
- the tag: `authenticators::poly1305<AuthenticatorBackend>::authenticate(poly_key, aad || pad16 ||
  ciphertext || pad16 || le64(aad_len) || le64(ct_len))`;

and asserts that the ciphertext and the tag equal, byte for byte,
`ciphers::chacha20_poly1305<AeadBackend>`'s `seal` of the same key, nonce, aad and plaintext. The
matrix: the raw ChaCha20 on libsodium, BearSSL and OpenSSL, times Poly1305 on libsodium and
OpenSSL, times ChaCha20-Poly1305 on libsodium, BearSSL and OpenSSL, 18 combinations natively,
wasip2 and wasip3; on Emscripten, without OpenSSL, the 4 combinations of libsodium and BearSSL. Each
combination runs the same cases: section 2.8.2's vector (also checked against the RFC's bytes), then
the same random keys and nonces over every message length of 0, 1, 15, 16, 17, 63, 64, 65, 255 and
1024 bytes with every aad length of 0, 1, 12, 16 and 17. A failure names its combination (the three
backends, the case, the lengths) in the test's message. BearSSL joins through its raw ChaCha20 and
its AEAD; it has no raw Poly1305. The matrix proves that the two raw pieces are the ones inside
every backend's AEAD (the counter, the key derivation, the padding), a fact no vector of either
piece shows alone. It partly overlaps the backends' agreement tests (`agreement_chacha20`,
`agreement_poly1305`, `agreement_chacha`), which already show the backends equal piece by piece,
but it localises a failure better: a broken cell names the one backend of the one piece or AEAD
that differs, where an agreement failure says only that the backends disagree.

## Rulings

Each says what was ruled, why, and the cost if the ruling is wrong.

- **R1. `basic_chacha20<Family, Backend>` takes the family, with `families::chacha20` its only one
  today** - why: it mirrors `basic_chacha20_poly1305<Family, Backend>`, the owner's named model,
  and leaves the original ChaCha20 (8-byte nonce, 64-bit counter) and XChaCha20 (24-byte nonce)
  room to join as families with their own `counter_type`, which the concept reads - cost if
  wrong: an alias `basic_chacha20<Backend>` is one line; callers use `chacha20<B>` either way.
- **R2. `initial_counter` is a mandatory parameter, with no default** - why: the owner's signature
  names it; RFC 8439 says the counter is usually 0 or 1, and the two protocols that use it differ
  (NIP-44 starts at 0, the AEAD's encryption at 1), so a default would hide the one choice that
  makes the bytes right - cost if wrong: a default argument added later breaks no caller.
- **R3. The counter is `std::uint32_t`, the family's `counter_type`** - why: RFC 8439 section 2.3
  fixes 32 bits; a wider type would accept values no backend can start from - cost if wrong:
  none for RFC 8439's family.
- **R4. In place only; no separate output span, no keystream that continues across calls at a
  byte offset** - why: the owner's signature; every cipher of crypto works in place; whole blocks
  continue by the counter (D2), and NIP-44 and the AEAD encrypt each message in one call - cost if
  wrong: a stateful form is a later addition with no change to this one.
- **R5. The nonce is copied before any write, so that it may lie in `data`** - why: one contract on
  every backend, whatever each reads first (BearSSL and OpenSSL read it first today, libsodium
  too, but none documents it); `nonce_size` bytes, 12 for ChaCha20 - cost if wrong: none.
- **R6. crypto refuses the counter's end itself, before any backend, with `counter_overflow`, at
  exactly libsodium's bound (`blocks > 2^32 - initial_counter`, `detail::counter_overflows` at
  ChaCha20's 64-byte block and 32-bit counter), and never `message_too_long`** -
  why: the three backends disagree past it (libsodium aborts the program, BearSSL wraps to block
  0, which repeats keystream, OpenSSL carries into the nonce, which is another nonce's keystream);
  a value error before the call makes the three agree and keeps libsodium's abort unreachable; one
  error for "not enough keystream" is clearer than two - cost if wrong: renaming the value.
- **R7. Empty data succeeds after the guards and calls no backend** - why: an empty span's
  `data()` may be null, which no backend should be given; the result is the same everywhere - cost
  if wrong: none.
- **R8. A backend's failure zeroes the data** - why: ChaCha20-Poly1305's seal does the same, for
  the same reason (a partial XOR leaves neither the input nor a usable output); only OpenSSL can
  fail - cost if wrong: none.
- **R9. libsodium is the default on every target** - why: it is ChaCha20-Poly1305's default
  ("one library for the ChaCha20 constructions on every target"), so a program that uses both
  links one library; libsodium's ChaCha20 is constant time in C on every target - cost if wrong:
  one line of `crypto.json`, rerun.
- **R10. The raw cipher's refusal on a backend that completes by itself is its own
  (`refuse_stream_cipher_on_asynchronous_backend`), not the AEAD's** - why: the AEAD's text names
  "ChaCha20-Poly1305, XChaCha20-Poly1305, secret box or crypto_box" and "only AES-GCM seals and
  opens", which would mislead a reader of a keystream error, and changing it would change every
  message test that pins it - cost if wrong: one more text in part B's list of refusals.
- **R11. The four forms, the asynchronous ones included, as ChaCha20-Poly1305's** - why:
  unified-sign's D9 gives every cheap operation that calls a backend its four forms, and the
  dispatch of 2026-11-30 asks the raw cipher to match the AEAD's wiring; the AES block cipher,
  the other building block, has no asynchronous form today, an inconsistency this change does not
  touch (listed in "Risks") - cost if wrong: removing two declarations and their definitions.
- **R12. `counter_overflow` is 22, whatever merges first** - why: hpke's design already names
  `message_limit_reached = 21`, and the queue puts hpke first; if this change merged first, 21
  stays hpke's and no merged text moves - cost if wrong: a gap at 21 until hpke merges.
- **R13. NIP-44's vectors are a test-data submodule, and NIP-44 is composed only in
  `test/support/nip44.hpp`; the `invalid` sections are not run** - why: the owner keeps NIP-44 out
  of crypto; the vectors are the ones NIP-44's text pins by SHA-256, kept as wycheproof's are (a
  pinned submodule after its licence check, never compiled); the invalid sections test NIP-44's
  own parsing and MAC checks, the protocol's code, not the cipher - cost if wrong: running them is
  a loop in the test.
- **R14. No fuzz target** - why: ChaCha20 parses nothing; the lane's rule is a target per decoder
  - cost if wrong: one target.
- **R15. The concept and the free forms are in `crypto::unauthenticated_encryption`, their header
  `unauthenticated_encryption/stream_cipher.hpp`, which `ciphers/stream_cipher.hpp` includes** -
  why: owner decision 5; the split mirrors the AEAD's (`ciphers/aead.hpp` the class,
  `secret_key_encryption/aead.hpp` the contract) - cost if wrong: none, the owner chose it.
- **R16. The bench cells and the sizes programs are added; their numbers are written only from
  release builds, the sizes by the delivery's sizes lane, the throughput by the owner's release
  measurement pass** - why: the owner's rule; the generator writes "not measured yet" until then -
  cost if wrong: none.
- **R17. The spec adds requirements and modifies none** - why: nothing of an existing requirement
  changes (ChaCha20-Poly1305, the AEAD contract, the error values already defined) - cost if
  wrong: none.
- **R18. OpenSSL's `apply` feeds `EVP_CipherUpdate` pieces of 2^30 bytes, whole 64-byte blocks,
  the last one shorter (`detail::openssl_chacha20_piece`, given to `openssl_update`, whose default
  stays GCM's and ChaCha20-Poly1305's `INT_MAX / 16 * 16`)** - why: its length is an `int`; the
  context keeps the keystream's position between pieces, and the guards have already kept the whole
  call within the counter; whole blocks make each piece start a block, and the release agreement
  test's 2^30 + 64 bytes cross exactly one piece's end - cost if wrong: none.
- **R19. `from_key` takes a span, which a `secure::secret<32>` gives by its `bytes()`** - why:
  the AEADs' factories do the same; a second overload would be a second path to test; a secret
  converts implicitly only to a fixed-extent span, not to the dynamic span `from_key` takes (Task
  3's ruling) - cost if wrong: none.
- **R20. The algorithm namespace `crypto::authenticators`, the header
  `<webcpp/crypto/authenticators/poly1305.hpp>`, the purpose header
  `<webcpp/crypto/single_use_key_authentication/authenticator.hpp>`** - why: owner decision 6 names
  `crypto::authenticators::poly1305`; the layout is the ciphers' (`ciphers/<algorithm>.hpp` the type,
  `<purpose>/<contract>.hpp` the concept and the free forms, the second included by the first), and
  the purpose header is named by its concept's noun, as `secret_key_encryption/aead.hpp` and
  `unauthenticated_encryption/stream_cipher.hpp` are - cost if wrong: a header renamed before
  release.
- **R21. No keyed object: the key enters every call, and there is no `from_key`** - why: owner
  decision 6; an object that held a Poly1305 key would invite the second message the key must never
  see, while one call per key makes the single use visible at each call; the four forms map to
  static members and free forms, as `async_generate` and `async_from_key` already do (D13); the
  same reason keeps out an incremental init, update and final, which would need a state holding the
  key - cost if wrong: a keyed or incremental form is an addition that changes no call of these.
- **R22. `poly1305<Backend>` is a class template of its own, with no `basic_poly1305<Family,
  Backend>`** - why: R1's reason for ChaCha20's family parameter (the original ChaCha20, XChaCha20)
  has no Poly1305 counterpart in scope: Poly1305-AES is a non-goal, and a second authenticator would
  be another type satisfying the concept - cost if wrong: an alias over a `basic_` template later,
  with no change for callers of `poly1305<B>`.
- **R23. No new error value: `invalid_key_size`, `invalid_tag_size` and `authentication_failed`**
  - why: `authentication_failed` is what every AEAD's and box's `open` returns when a tag does not
  match, and `invalid_tag_size` already documents a tag given to `verify`; a reader handles a failed
  Poly1305 tag as a failed open; a backend's failure keeps its own error, so that a broken backend
  never reads as a forgery - cost if wrong: a value added later (23 or above).
- **R24. An empty message is accepted, and its engine never passes a null pointer** - why: RFC 8439
  defines the tag of every message, the empty one's being s; an empty span's `data()` may be null,
  which no backend should be given - cost if wrong: none.
- **R25. libsodium is Poly1305's default on every target** - why: ChaCha20's and ChaCha20-Poly1305's
  default (R9), so that a program composing ChaCha20 and Poly1305 links one library; libsodium's
  Poly1305 is constant time in C on every target, Emscripten included, where OpenSSL is not built -
  cost if wrong: one line of `crypto.json`, rerun.
- **R26. On OpenSSL each call allocates its MAC context through OpenSSL's memory functions** - why:
  there is no keyed object to hold a context (R21), and `EVP_MAC` has no stack form; it is the
  allocation OpenSSL's `from_key` already makes for every cipher, never through `operator new`, and
  `WEBCPP_CRYPTO_OPENSSL_MEMORY_RESOURCE`'s guard applies - cost if wrong: a cached fetched `EVP_MAC`
  per thread, a later optimisation measured on release builds.
- **R27. Of record: `ciphers::chacha20_poly1305` keeps calling each backend's combined function;
  its composition from the raw pieces is a test, never its implementation** - why: owner decision 6;
  the backends' AEADs are fused single passes over the data and audited as one construction, and
  BearSSL, the AEAD's third backend, cannot compose alone (no raw Poly1305); the matrix (D17) pins
  that the two paths agree on every backend combination without making the AEAD depend on the pieces - cost if wrong: none, the AEAD is
  unchanged.
- **R28. The stream cipher's shape is the algorithm's: `nonce_size`, `block_size` and
  `counter_type`, a standard unsigned integer of at most 64 bits, and the counter's end computed
  from them by `detail::counter_overflows`** - why: owner decision 7; AES-CTR (a later crypto
  change, with ML-KEM-768 and P-384/P-521), the original ChaCha20 (an 8-byte nonce, a 64-bit
  counter) and XChaCha20 (a 24-byte nonce) must join without a change to the concept or the free
  forms; the names are the ones `basic_chacha20` already exposes and that crypto's AEADs use
  (`key_size`, `nonce_size`, `tag_size`); one helper keeps every algorithm's refusal the same
  error at the same kind of bound; 64 bits keeps the arithmetic in `std::uint64_t`, where a span's
  size already lives - cost if wrong: an AES-CTR whose protocol increments the whole 16-byte block
  as a 128-bit counter (SP 800-38A's generic increment) needs a wider counter, which that change
  adds to the concept as a widening that breaks no algorithm already satisfying it.

## A NIP-44 message, in a program

```cpp
namespace ciphers = webcpp::crypto::ciphers;
namespace hash = webcpp::hash;

// keys: 76 bytes of HKDF-Expand(conversation_key, nonce): the ChaCha20 key, its nonce, the HMAC key.
auto cipher = ciphers::chacha20<>::from_key(std::span(keys).first<32>());
std::span<std::uint8_t> padded = ...;                                   // u16 length, message, zeros
if (auto const done = cipher->apply_keystream(std::span(keys).subspan<32, 12>(), padded, 0); !done) {
    return done.error();                                                 // counter_overflow never, for 65 KiB
}
// then HMAC-SHA256(hmac_key, nonce || ciphertext) and base64(0x02 || nonce || ciphertext || mac).
```

## Allocation analysis

| Operation | Heap | Stack |
|---|---|---|
| `from_key` on libsodium, BearSSL | none | the object (32 bytes of key) |
| `from_key` on OpenSSL | OpenSSL's context, through OpenSSL's memory functions | the object (a pointer) |
| `apply_keystream`, every backend | none | the 12-byte nonce copy; OpenSSL's 16-byte IV |
| the asynchronous forms | the completion's own (Asio's handler allocation, recycled) | as above |
| Poly1305's `authenticate`, `verify` on libsodium | none | the tag; `verify`'s computed tag; libsodium's state |
| Poly1305's `authenticate`, `verify` on OpenSSL | the MAC context, through OpenSSL's memory functions, freed in the call (R26) | the tag; `verify`'s computed tag |

## The queue

- **hpke needs nothing from primitives, and primitives nothing from hpke.** hpke composes
  `ciphers::chacha20_poly1305` (the AEAD) through `secret_key_encryption::aead::cipher`, never the
  raw keystream; primitives uses none of hpke's names. They share files only (`error.hpp`, where
  hpke takes 21 and primitives 22; `async.hpp`; `crypto.json` and its generated files; the timing
  coverage tests; `paths.hpp`), which a serial order keeps free of conflicts. The order hpke then
  primitives stays; primitives could run first or beside hpke with no change to either design
  (R12), at the cost of merging those shared files.
- **backend-concepts after primitives** (as queued): its catalogue (its D4) gains one capability,
  `detail::backend::stream_cipher<Engine, Family>` (`init`, `apply`, `move`, `reset`) for
  `stream_engine<families::chacha20, B>` on libsodium, BearSSL and OpenSSL, with its
  `crypto.json` capability cell, and a second, `detail::backend::authenticator<Engine, Family>`
  (`authenticate`) for `authenticator_engine<families::poly1305, B>` on libsodium and OpenSSL;
  nothing else of it changes. Running backend-concepts first would make this change write those
  concepts itself; the queue's order costs backend-concepts two more rows and is kept.
- **part B** (the browser backend) lists ChaCha20 and Poly1305 among the constructions WebCrypto
  lacks; their refusals are this change's (D6, D15), and part B's wording of "sync refuses on the
  browser" covers them.
- **hpke** shares one more file with this change, `config.hpp` (the two new namespaces), which the
  serial order keeps free of conflicts.
- **AES-CTR after primitives** (owner decision 7): a later crypto change, queued with ML-KEM-768
  and P-384/P-521, adds `ciphers::aes128_ctr<B>` and `ciphers::aes256_ctr<B>` over
  `detail::basic_aes_ctr<KeySize, B>` as stream ciphers of their own shape (a 16-byte block, the
  16-byte counter block split between nonce and counter as its protocols fix); it satisfies this
  change's concept and uses its free forms and `detail::counter_overflows` unchanged (R28).

## Risks / Trade-offs

- **A raw stream cipher invites misuse.** It authenticates nothing; the guide's section opens with
  that, the rule in `crypto.json` says it, its namespace's name and page say it (owner decision 5),
  and the AEAD stays the documented default.
- **The counter's end is a new refusal** a program meets only past 256 GiB from counter 0, or near
  2^32 with a high initial counter; the tests reach it with 65 bytes at counter 2^32 - 1.
- **libsodium aborts past its bound**: crypto's guard is at the same bound, and the boundary test
  runs on libsodium, so a mistake in the guard shows as an abort in that test, not in a program.
- **The NIP-44 vectors come from a third party**: pinned, licence checked, SHA-256 compared with
  the value NIP-44's text states; never compiled.
- **The AES block cipher has no asynchronous form** while ChaCha20 gets one (R11): a gap of the
  block cipher's, recorded for the owner, not changed here.
- **A Poly1305 key reused forges tags.** crypto cannot see a second use of a key it never holds;
  the namespace's name (owner decision 6), the absence of a keyed object (R21), the page's opening
  rule and `crypto.json`'s rule say it, and the page points a reusable key to `hash::mac`.
- **BearSSL has no Poly1305 a program can key**, so a program on BearSSL alone composes Poly1305
  from libsodium or OpenSSL; the refusal names both.

## Migration Plan

No caller changes. After crypto's `formats`, codecs' Q1 and `hpke` merge: the superproject's
test-data submodule, then crypto's types, backends, forms, tests and pages on branch
`crypto/primitives` of webcpporg/crypto and of the superproject, and this change's branch of
webcpporg/proposals; every lane locally on each task's first implementation and on the final head;
merged by the stream under the owner's standing instruction; one CI run at the end. Then
backend-concepts, whose catalogue gains the stream cipher's and the authenticator's capabilities.
