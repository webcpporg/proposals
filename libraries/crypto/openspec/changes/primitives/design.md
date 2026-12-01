## Open questions for the owner

None: the owner answered the one question of the first draft (where the stream cipher's concept
and its free forms live) on 2026-11-30, owner decision 5.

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

## Intent

A protocol that fixes its own construction reads as the protocol does:

```cpp
namespace ciphers = webcpp::crypto::ciphers;
namespace unauthenticated_encryption = webcpp::crypto::unauthenticated_encryption;

// NIP-44 version 2's encryption, keys from HKDF, ChaCha20 from block 0 (in a program, not in crypto).
auto cipher = ciphers::chacha20<>::from_key(chacha_key);                // a secure::secret<32>, or 32 bytes
auto const sealed = cipher->apply_keystream(chacha_nonce, padded, 0);    // padded is ciphertext after
auto const same = unauthenticated_encryption::apply_keystream(*cipher, chacha_nonce, padded, 0);   // decrypts it again
```

Four properties motivate it: a protocol's bytes (the keystream from the counter it names, with no
tag), one contract on every backend (the same bytes, the same refusals, no abort and no silent
wrap where the counter ends), crypto's conventions (a type per algorithm, its backend a template
parameter, `result<>` errors, the key wiped, the timing guard, the four forms), and no misuse
dressed as safety: the guide says that ChaCha20 authenticates nothing and that a program wants
`chacha20_poly1305` unless its protocol fixes another construction.

## Goals / Non-Goals

**Goals:** RFC 8439 section 2.4's ChaCha20 with a caller's initial block counter, in place; one
type over libsodium, BearSSL and OpenSSL, libsodium the default on every target; a concept every
stream cipher satisfies and its free form; the counter's end refused before any backend runs, with
an error of its own; the four forms, the asynchronous ones on a native backend, every form refused
at compile time on a backend that completes by itself; the timing guard, the constant-time lane,
dudect, no heap; RFC 8439's vectors, the backends' agreement and NIP-44 version 2's end-to-end
vectors.

**Non-goals:** NIP-44 itself (its padding, its HMAC, its payload, its key derivation stay in a
program or a later Nostr library; the tests compose it only to prove the cipher); the original
ChaCha20 (8-byte nonce, 64-bit counter), XChaCha20 and HChaCha20, Salsa20 and XSalsa20 (each joins
as a family when a consumer needs it, R1); a keystream that continues across calls at a byte
offset, and a separate output span (R4); a raw Poly1305; AES-CTR or another stream mode of the
block cipher; a WebCrypto implementation (WebCrypto has no ChaCha20).

**Anti-goals:** a default initial counter the reader cannot see at the call (R2); a counter that
wraps, carries or aborts; anything that presents the raw cipher as authenticated encryption.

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

## Owner decisions (2026-11-23 to 2026-11-30, binding)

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
given as a `secure::secret<32>` (an HKDF's or an agreement's output) converts to the span; a
temporary secret is refused by secret's own deleted conversion.

### D2. `apply_keystream`: the contract

`apply_keystream(nonce_bytes, data_bytes, initial_counter)` XORs into `data_bytes`, in place, the
keystream of RFC 8439 section 2.4 under the object's key and `nonce_bytes`, its first block the
block of counter `initial_counter`. Encryption and decryption are this one call. Its order:

1. `secure::timing_guard` first; on a backend that completes by itself, the refusal (D6).
2. The guards, none of which reads a byte of the spans, in this order: `invalid_state` (moved
   from), `invalid_nonce_size` (not `nonce_size` bytes), `counter_overflow` when the data needs
   more blocks than the counter has left: with `blocks = ceil(size / 64)` computed in 64 bits,
   refused exactly when `blocks > 2^32 - initial_counter` (R6). A refusal leaves `data_bytes`
   untouched.
3. Empty data: success, no backend call (R7).
4. The nonce copied into a 12-byte array of the function's own, so that it may lie inside
   `data_bytes` (R5); then the engine's `apply`.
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
result<void>`, `apply(state&, std::span<std::uint8_t const, 12> nonce_bytes, std::uint32_t
initial_counter, std::span<std::uint8_t> data_bytes) -> result<void>`, `move(target, source)` and
`reset(state&)`, every one `noexcept`, `apply` called with checked sizes and a non-empty span:

| Backend | State | `init` | `apply` | Fails |
|---|---|---|---|---|
| libsodium | `std::array<unsigned char, 32>` key | `sodium_ready()`, copy | `crypto_stream_chacha20_ietf_xor_ic(data, data, size, nonce, counter, key)`, in place (libsodium's contract allows `c == m`) | never past the guards; libsodium's own `sodium_misuse` is unreachable (R6) |
| BearSSL | `std::array<std::uint8_t, 32>` key | copy | `detail::bearssl_chacha20()(key, nonce, counter, data, size)`, its SSE2 code where present, `br_chacha20_ct_run` under the seam `WEBCPP_CRYPTO_DETAIL_BEARSSL_PORTABLE` | never |
| OpenSSL | one `EVP_CIPHER_CTX*`, keyed once for "ChaCha20" fetched by name | `openssl_context(..., "ChaCha20", key, ...)`, as ChaCha20-Poly1305's | a 16-byte IV, the counter little-endian then the nonce (OpenSSL's `ChaCha20` IV), set by `EVP_CipherInit_ex2(context, nullptr, nullptr, iv, 1, nullptr)`, then `EVP_CipherUpdate` in pieces of at most 2^30 bytes (its length is an `int`, R18) | `backend_failure`, the error queue left as GCM's engine leaves it |

Each reads its backend's canary first, as the AEAD engines do; `move` copies and wipes (libsodium,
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

WebCrypto has no ChaCha20. Every form of `basic_chacha20`, synchronous or asynchronous, member or
free, on a backend whose `detail::asynchronous_backend_v` is true, calls first, after its guard,
`detail::refuse_stream_cipher_on_asynchronous_backend<Backend>()` in `detail/asynchronous.hpp`,
whose one `static_assert` says: "webcpp::crypto: WebCrypto has no ChaCha20: no form of the raw
stream cipher, synchronous or asynchronous, runs on the browser's backend; name a native backend
for it." (R10). Message tests pin it with a stand-in backend, as `open_asynchronous_backend` does.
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
  give the same bytes), `async_stream_cipher_test` (the asynchronous forms with a callback,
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
  form given an AEAD), and the changed text of `async_from_key`'s refusal.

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
  too, but none documents it); 12 bytes - cost if wrong: none.
- **R6. crypto refuses the counter's end itself, before any backend, with `counter_overflow`, at
  exactly libsodium's bound (`blocks > 2^32 - initial_counter`), and never `message_too_long`** -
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
- **R18. OpenSSL's `apply` feeds `EVP_CipherUpdate` pieces of at most 2^30 bytes** - why: its
  length is an `int`; the context keeps the keystream's position between pieces, and the guards
  have already kept the whole call within the counter - cost if wrong: none.
- **R19. `from_key` takes a span, which a `secure::secret<32>` gives by its conversion** - why:
  the AEADs' factories do the same; a second overload would be a second path to test - cost if
  wrong: none.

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
  `crypto.json` capability cell; nothing else of it changes. Running backend-concepts first would
  make this change write that concept itself; the queue's order costs backend-concepts one more
  row and is kept.
- **part B** (the browser backend) lists ChaCha20 among the constructions WebCrypto lacks; its
  refusal is this change's (D6), and part B's wording of "sync refuses on the browser" covers it.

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

## Migration Plan

No caller changes. After crypto's `formats`, codecs' Q1 and `hpke` merge: the superproject's
test-data submodule, then crypto's types, backends, forms, tests and pages on branch
`crypto/primitives` of webcpporg/crypto and of the superproject, and this change's branch of
webcpporg/proposals; every lane locally on each task's first implementation and on the final head;
merged by the stream under the owner's standing instruction; one CI run at the end. Then
backend-concepts, whose catalogue gains the stream cipher's capability.
