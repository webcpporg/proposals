# crypto formats Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** webcpp::crypto's vocabulary regrouped (`crypto::signing_schemes`,
`crypto::verification_policies`, `crypto::formats`), a mandatory verification policy on every
verification, low S as members of the ECDSA signatures, a typed secp256k1 x-only key, and one
`crypto::encode` / `crypto::decode` for every key and signature format, registered into
webcpp::codecs with PEM as codecs' armor; preceded in the same stream by webcpp::hash's
Base58Check over codecs.

**Architecture:** the stream runs hash's small change first (Tasks H1, H2, in hash's own plan),
then crypto in three groups. Group 1 changes the signing vocabulary in place (namespaces,
policies, low S) with every caller moved, so that the formats are built on the final names. Group
2 makes crypto depend on codecs: one generic header (`formats.hpp`, the tags, the list, the
verbs, the in-place PEM decode), proven on a toy type of the tests' own before any curve, then the
fuzz lane, then one task per curve registering `codecs::value_codec` specializations in its
`curves/<curve>/formats.hpp` and removing its old names, the typed x-only key before secp256k1's
formats, then PEM's old home deleted. Group 3 is the guide, the superproject and the delivery.

**Tech Stack:** C++20 header-only, b2 5.5.3, Boost 1.92 (System's `result`, Core's
LightweightTest, Hash2, JSON in tests), webcpp::codecs and webcpp::secure (merged), webcpp::hash,
libsodium, BearSSL, OpenSSL 3.5.9, libsecp256k1 (the superproject's pins), clang (Apple), gcc 15,
wasi-sdk 34 (wasip2, wasip3), Emscripten 6.0.11 with node's WebCrypto, MSVC 14.3 and 14.5 (the
owner's Windows 11 ARM64 VM), Valgrind, clang 18's MemorySanitizer and libFuzzer (Linux
container), dudect.

**Spec:** this change, `libraries/crypto/openspec/changes/formats/` of webcpporg/proposals at the
commit that adds this plan: `proposal.md`, `design.md` (owner decisions 1 to 22, D1 to D14, R1 to
R36, all binding), `specs/crypto/spec.md` (binding), `tasks.md`; and hash's change
`libraries/hash/openspec/changes/base58-with-checksum/` (its plan holds Tasks H1 and H2). Read
both designs before any task, and codecs' design and pages for the API crypto registers into
(`libraries/codecs/openspec/changes/genesis/design.md`, owner decisions 1 to 27;
`libs/codecs/doc/writing_a_format.adoc`, `results.adoc`, `tokens.adoc`, `composition.adoc`,
`secrecy.adoc`).

## Open for the owner

- **Q1 (design R24's cost line; changes codecs, not crypto):** codecs' `over` holds a decode's
  intermediate on the heap when the text's size is dynamic, so `codecs::decode` of
  `formats::pem(...)` from a `std::string_view` allocates, while `crypto::decode` decodes PEM in
  place in two steps (R24). Recommendation: a small codecs change after this one, letting `over`
  hold a decode's intermediate in place when the inner value codec states its decode bound,
  `max_decode_input_size` (owner decision 23, design R37; never `max_encoded_size`, which bounds
  the encoder's output), an intermediate longer than that refused before it is written, as no
  inner decoder accepts it; codecs would adopt crypto's name for the member,
  after which crypto's two steps become a forward. This plan does not depend on the answer and
  builds R24.

**Paths:** `$W` is the owner's workspace directory, the folder that holds `heavy.sh`,
`msvc-lane/`, `linux-lint/` and this stream's folder `formats/` (a plan in the proposals
repository names no machine path). `$S` is `$W/formats/webcpp`, the superproject worktree on
branch `crypto/formats`; its `libs/crypto` is on branch `crypto/formats` of webcpporg/crypto, its
`libs/hash` on branch `hash/base58-with-checksum` of webcpporg/hash; `libs/codecs`,
`libs/secure` and `libs/config` stay at their merged `main` and are never touched. Every command
runs from `$S`. Never create another worktree or tree.

**Commands:** `B2` means
`env -u CPATH -u CPLUS_INCLUDE_PATH -u C_INCLUDE_PATH b2 --user-config=.local/user-config.jam`.
The lanes:
- native: `B2 toolset=clang <targets>`; `B2 toolset=gcc-15 <targets>`
- wasip2: `B2 toolset=clang-wasip2 testing.launcher=tools/boost/asio-wasip2/run.sh <targets>`
- wasip3: `B2 toolset=clang-wasip3 testing.launcher=tools/boost/asio-wasip3/run.sh <targets>`
- Emscripten (node's WebCrypto oracles run here): `B2 toolset=emscripten <targets>`
- "the five local lanes" means all of the above over the task's targets (incremental while
  iterating; `-a` only in the delivery).
- MSVC, the essential set (owner's rule): `$W/heavy.sh formats $W/msvc-lane/run-lane.sh <14.3|14.5> --tree $W/formats/lane-tree [--arch arm64] -- <targets>`,
  read with `$W/msvc-lane/summarize.sh <14.3|14.5> <console>` (`new failures:` empty): x64 debug
  on 14.3 and 14.5 over the task's targets; arm64 on 14.5 only for the DIT and timing tests
  (`libs/crypto/test//timing libs/crypto/test//timing_sodium libs/crypto/test//timing_coverage_sodium libs/crypto/test//timing_coverage_bearssl libs/crypto/test//timing_coverage_secp256k1 libs/crypto/test//timing_coverage_openssl libs/crypto/test/constant_time//dudect`);
  no release. Commit, then `$W/formats/refresh-tree.sh`, before a run: the lane tree is built
  from committed heads.
- The constant-time and fuzz lanes on Linux: `$W/heavy.sh formats $W/formats/ct-run/linux.sh crypto <constant-time|fuzz>` (hash has neither; its Base58Check is checked in crypto's, Task 5).
- The generator: `python3 libs/crypto/doc/tables/generate.py` (and `--check`); the superproject's
  fixtures: `python3 tools/test/crypto_jamfiles_test.py`, `python3 tools/test/crypto_jamfiles_format_test.py`.
- A whole library from scratch, the full lints and the MSVC lane are heavy: only through
  `$W/heavy.sh formats <command>`.

**Which lanes a task runs (owner's rule):** a task's first implementation runs the five local
lanes over its targets, MSVC 14.3 and 14.5 x64 debug over its targets when its "Lanes" line names
MSVC, arm64 14.5's timing set when it adds or changes a guarded function, and the constant-time or
fuzz lane when its "Lanes" line names them. A fix round (review findings, a failing lane) runs
only the affected tests on one lane (native clang) and the lint, plus a special lane (MSVC,
constant-time, fuzz) only when the fix changed that lane's subject. Every lane runs again on the
final head (Task 14).

**The lint step of every task:** commit, then
`$W/formats/lint.sh $W/formats/lint-task<N>.log <every file the task touched, superproject-relative>`
(the macOS half, clang-format's check and clang-tidy from `.local/wasi-sdk/bin/` over the files'
translation units of the compilation database, then the Linux lint, `$W/linux-lint/run.sh --files`
on the lane tree, through heavy.sh); fix every finding of one run in the task's own commit
(`crypto: ... lint fix`), run once more; a task reaches review lint-clean. Format C++ first with
`.local/wasi-sdk/bin/clang-format -i <files>`. Deleted files are not passed.

## Preflight (the controller, before Task H1)

- [ ] webcpp::codecs is merged: `git -C $W/webcpp fetch origin` shows the superproject's
  `origin/main` with `libs/codecs` at codecs' merged `main`, and `.gitmodules` names it.
- [ ] `$S`: `git -C $W/webcpp worktree add $W/formats/webcpp -b crypto/formats origin/main`;
  `git -C $S submodule update --init libs/config libs/secure libs/codecs libs/hash libs/crypto`
  and the third-party submodules crypto's and hash's tests name (`third_party/libs/wycheproof`,
  `bips`, `bitcoin`, `secp256k1`, `bearssl`, `libsodium`, `openssl`, `ed25519-speccheck`,
  `xkcp`, Boost); `ln -sfn $W/webcpp/.local $S/.local`; `git -C $S/libs/crypto switch -c crypto/formats`;
  `git -C $S/libs/hash switch -c hash/base58-with-checksum`.
- [ ] Record in a new `reference/STATUS.md` of this change the base SHAs: superproject, crypto,
  hash, codecs, secure, config.
- [ ] The stream's tools (not committed), copied from `$W/codecs/` with `codecs` -> `formats`:
  `refresh-tree.sh` (its loop over `crypto` and `hash`), `lint.sh`, and `ct-run/linux.sh` and
  `inside.sh` (container `ct-formats`, volume `ct-formats-work`; the first argument names the
  library, the second the lane). Check `lint.sh` on H1's files before dispatching H2.

## Global Constraints

- English in files; never the em dash character, use "-"; commit messages with no trailer at all;
  never hand-edit CHANGELOG.md or generated files (`doc/generated/*`, `doc/llms.txt`,
  `detail/capabilities.hpp`, `detail/defaults.hpp`, the defaults' aliases in `build.jam`,
  `test/capabilities_test.cpp`, the Ed25519 cases' table: change `doc/tables/crypto.json` or the
  generator and run it); "Copyright (c) 2026 WebCpp.org" BSL-1.0 headers; heavy work only through
  heavy.sh; flaky tests and lint warnings are defects to fix; measurements only from release
  builds; never contact upstream projects; merge origin/main into branches, never rebase; no
  GitHub CI run until the final one.
- Commit subjects in each repository's style: `crypto: ...`, `hash: ...`; superproject
  `libs/crypto: the gitlink at <what> (<sha>)`, `tools: ...`, `third_party: ...`,
  `guidelines: ...`. Never `git add -A` or `git add libs` in the superproject.
- Names, verbatim from the design: namespaces `crypto::formats`, `crypto::signing_schemes`,
  `crypto::verification_policies`; tags `formats::raw`, `spki`, `pkcs8`, `der`, `pem`,
  `compressed`, `uncompressed`, `xonly` with types `raw_t<Form>`, `spki_t<Form>`, `pkcs8_t`,
  `der_t`, `pem_t<Inner>`, `default_form_t`, `compressed_t`, `uncompressed_t`, `xonly_t`;
  policies `low_s_only`, `any_s`, `canonical` (`low_s_only_t`, `any_s_t`, `canonical_t`);
  `curves::secp256k1::xonly_public_key`, `tweaked_xonly_key`; every public name spelled out, an
  algorithm's proper name as it is; no two-word naming rule.
- Removed with no alias, each in the task that removes it (design D8): the old scheme names in
  `crypto::`, `curves::ed25519::strict_t` and `strict`, the free `normalize_low_s` and `is_low_s`,
  `encode_spki`, `decode_spki`, `encode_pkcs8`, `decode_pkcs8`, `max_spki_size`,
  `max_pkcs8_size`, `spki_compressed_size`, `spki_uncompressed_size`, `to_der`, `from_der`,
  `max_der_size`, the free `tweak_xonly`, the span `verify` of `schnorr`, `pem.hpp`,
  `crypto::pem`, `detail::pem_engine`, `families::pem`, `/webcpp/crypto//pem-default`.
- Dependencies (R32): `/webcpp/crypto//crypto` gains `<library>/webcpp/codecs//codecs`; only
  `include/webcpp/crypto/formats.hpp` and the four `curves/<curve>/formats.hpp` include a codecs
  header (an include boundary in `meta/include-boundaries.json`, Task 4).
- codecs' API, used as merged: `codecs::value_codec<Format, Value>` (`output`, optional `secret`,
  `max_encoded_size`, `encoded_size`, `encode`, `decode`), `codecs::output_kind`,
  `codecs::encodable<V, F>`, `codecs::decodable<V, F>`, `codecs::encode`,
  `codecs::decode<Value>`, `codecs::encoded_size`, the buffer forms, `codecs::tokens`,
  `codecs::text<N>`, `bytes<N>`, `secret_text<N>`, `secret_bytes<N>` (`view()`, `size()`,
  `capacity()`, `clone()` on the secret ones), `codecs::over`, `codecs::formats::armor_t` and
  `armor(label)`, `codecs::error`, `codecs::result`. Never a `codecs::detail` name.
- Exceptions (the owner's standing rule): every library builds without exceptions and may throw
  where they are available; crypto's conversions and verifications stay `noexcept` (no allocator
  is involved); every test runs with exceptions on and off (`crypto-run`, `hash-run`).
- The guard: every new function that touches a secret or calls a backend holds
  `secure::timing_guard` first and joins its backend's timing coverage test
  (`test/timing_coverage_<backend>_test.cpp`); one that calls none is checked to enter none.
- `nodiscard-results` (crypto's `meta/lint.json`): every function of `include/` that returns
  `boost::system::result` is `[[nodiscard]]`.
- Every new message test has its `crypto.json` entry (`fixes`) and, where MSVC builds it, its
  `test/msvc/` twin, in the same commit; the generator names what is missing.
- The owner's VM: never shut it down, suspend or reconfigure it; `$W/msvc-lane/known-failures.txt`
  is never edited.

## Review Focus

1. **PEM as Windows and OpenSSL's tools write it.** A PEM with CRLF line ends, one with no final
   line feed, and one that `openssl ec -text` printed with explanatory text before BEGIN.
   Expected: the first two decode to the key; the third is `codecs::error::invalid_prefix`,
   never a key. Task 6 pins it for Ed25519 (`pem_variants` case of `formats_ed25519_sodium_test`),
   Task 8 for P-256.
2. **A compressed P-256 point that is no point.** x not below p, x whose x^3 - 3x + b is not a
   square, prefix 0x02 or 0x03 with 65 bytes, prefix 0x04 with 33. Expected: `invalid_public_key`
   (or `invalid_encoding` for a size no form has), never a point computed from a wrong root. Task
   8 pins all four on BearSSL and OpenSSL.
3. **A moved-from key pair given to a private format.** `encode(pkcs8, std::move(k))`'s source,
   `encode(raw, moved_from)`, `encode(pem(pkcs8), moved_from)`. Expected: `invalid_state`,
   nothing written to a span, no partial secret in a result. Tasks 6, 7, 8 and 10 pin it.
4. **An ECDSA signature out of range given to the new members and to DER.** r or s 0 or not below
   n, a recoverable id above 3. Expected: `is_low_s()` false, `low_s()` and
   `encode(der, ...)` `invalid_signature`, `recover` `invalid_signature`. Task 3 pins the
   members, Tasks 8 and 10 DER.
5. **A PEM whose payload is larger than the type's longest DER.** An RSA public key's PEM
   labelled `PUBLIC KEY` (294 bytes of DER) given to `decode<p256::public_key>(pem(spki), ...)`,
   and an armor with no payload. Expected: `invalid_encoding`, no heap, no write past the stack
   buffer. Task 4 pins it on the toy type, Task 8 on P-256.

## The files

| File | Holds | Task |
| --- | --- | --- |
| `include/webcpp/crypto/signing.hpp` | `signing_schemes`, `verification_policies`, `detail::all_policies`, the catch-alls | 1, 2 |
| `include/webcpp/crypto/detail/signature.hpp` | `basic_signature`'s `is_low_s()` and `low_s()` | 3 |
| `include/webcpp/crypto/formats.hpp` | the tags, the point forms, `pem`, the list, the check, the verbs, `max_encoded_size`, the in-place PEM decode | 4 |
| `include/webcpp/crypto/curves/<curve>/formats.hpp` | each curve's value codecs, `formats_of`, the members' definitions | 6, 7, 8, 10 |
| `include/webcpp/crypto/curves/secp256k1.hpp` | `xonly_public_key`, `tweaked_xonly_key` | 9 |
| `test/support/formats_toy.hpp` | the toy type and its value codecs, the stand-in text format | 4 |
| `test/support/format_checks.hpp` | the generic round-trip, every-form and no-heap checks each curve's test calls | 4 |
| `test/fuzz/` | the fuzz lane: `Jamfile`, `fuzz.mjs`, `target.hpp`, `libfuzzer_hooks.cpp`, `corpus/`, one target per decoder | 5, 6, 7, 8, 10 |

---

### Tasks H1 and H2: hash's Base58Check

Run as written in `libraries/hash/openspec/changes/base58-with-checksum/reference/plan.md`
(H1: the checksum and the format, with their tests; H2: the page and the registration). They
touch `libs/hash` and the superproject only; crypto's tasks do not consume them.

---

### Task 1: The scheme tags into `crypto::signing_schemes`

Model tier: standard (mechanical and wide). Covers tasks.md 1.1; owner decision 16, D1, R26. The
first task of the change.

**Files:**
- Modify (libs/crypto): `include/webcpp/crypto/signing.hpp`, `include/webcpp/crypto/config.hpp`,
  every header of `include/` that names a scheme tag or `prehashed` (`curves/*.hpp`, `async.hpp`,
  `keypair.hpp`, `detail/*.hpp`), and every caller: `test/*.cpp`, `test/messages/*`,
  `test/msvc/*`, `test/constant_time/*`, `test/sizes/*`, `example/*.cpp` (their `.expected` stay
  unless a printed name changes), `bench/*`, `doc/*.adoc` (not `doc/generated/`),
  `doc/tables/crypto.json` (the names in its notes), `README.md`, `AGENTS.md`.
- Modify (superproject): `tools/test/fixtures/crypto_jamfiles/{sign,sign_small,secp256k1_default,secp256k1_musig_default,ed25519_unknown_policy_on_emscripten,...}/*.cpp`, every fixture that names a scheme.
- Create: `test/signing_namespaces_test.cpp`, `test/messages/scheme_in_crypto_namespace/`.

**Interfaces:**
- Produces:

```cpp
// <webcpp/crypto/config.hpp>: declares, each documented,
namespace webcpp::crypto::formats {}
namespace webcpp::crypto::signing_schemes {}
namespace webcpp::crypto::verification_policies {}

// <webcpp/crypto/signing.hpp>
namespace webcpp::crypto::signing_schemes {
struct eddsa_t { explicit eddsa_t() = default; };          // and eddsa_prehashed_t, ecdsa_sha256_t,
                                                          // ecdsa_sha256_recoverable_t,
                                                          // ecdsa_keccak256_recoverable_t, schnorr_t
inline constexpr eddsa_t eddsa{};                         // ... schnorr
template <std::size_t N> struct prehashed;                // as today, with its four deduction guides
}
namespace webcpp::crypto::detail {
using all_schemes = scheme_list<signing_schemes::eddsa_t, signing_schemes::eddsa_prehashed_t,
                                signing_schemes::ecdsa_sha256_t, signing_schemes::ecdsa_sha256_recoverable_t,
                                signing_schemes::ecdsa_keccak256_recoverable_t, signing_schemes::schnorr_t>;
}
// unchanged in webcpp::crypto: can_sign, can_verify, sign, verify, async_sign, async_verify.
```

- [ ] **Step 1: Write the failing tests.** `signing_namespaces_test.cpp`:
  `static_assert(crypto::detail::is_scheme_v<crypto::signing_schemes::schnorr_t>)` for each of
  the six; `!std::is_default_constructible_v` from `{}` checked as
  `!std::is_convertible_v<decltype({}), signing_schemes::eddsa_t>` through a probe function; a
  P-256 key pair `sign(signing_schemes::ecdsa_sha256, signing_schemes::prehashed{digest})` equals
  `sign(signing_schemes::ecdsa_sha256, message)` with `digest` its SHA-256; a `requires` probe that
  `crypto::ecdsa_sha256` names nothing (`!requires { crypto::ecdsa_sha256; }` through a template
  over the namespace). `messages/scheme_in_crypto_namespace`: `key.sign(crypto::ecdsa_sha256, m)`
  is "no member named 'ecdsa_sha256' in namespace 'webcpp::crypto'" (clang's `-verify`).
  Register both in `test/Jamfile`, `test/messages/Jamfile` and `crypto.json`'s `fixes`.
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/crypto/test//signing_namespaces`:
  `signing_schemes` is not a namespace.
- [ ] **Step 3: Move the tags.** In `signing.hpp`, wrap the six types, their objects and
  `prehashed` (with its guides) in `namespace signing_schemes`; qualify their uses in
  `detail::all_schemes`, `scheme_traits`, `is_prehashed_v` and the concepts. Declare the three
  namespaces in `config.hpp`. Then move every caller (a compile of each lane is the check): a
  header writes `signing_schemes::ecdsa_sha256_t`; a test, example or page writes
  `namespace signing_schemes = webcpp::crypto::signing_schemes;` where it uses several, or the
  qualified name. Messages whose text names a tag (`verify`'s catch-all, each curve's
  `static_assert` texts) say `crypto::signing_schemes::...`; their message tests change with them.
  Rerun the generator.
- [ ] **Step 4: Run.** The five local lanes over `libs/crypto/test libs/crypto/example
  libs/crypto/bench`; `B2 libs/crypto/doc`; `python3 libs/crypto/doc/tables/generate.py --check`;
  `python3 tools/test/crypto_jamfiles_test.py`. Expected: pass. MSVC 14.3 and 14.5 x64 debug over
  `libs/crypto/test libs/crypto/example` (message texts changed). No arm64 (no guarded function
  changes).
- [ ] **Step 5: Commit, lint.** crypto: `crypto: the scheme tags and prehashed move to crypto::signing_schemes; the namespaces formats, signing_schemes and verification_policies are declared`; superproject: `tools: the crypto fixtures name the schemes in crypto::signing_schemes`. Lint step.

**Lanes:** the five local lanes, MSVC 14.3 and 14.5 x64 debug.

---

### Task 2: Mandatory verification policies

Model tier: most capable (a new contract on every verification, compile-time and run-time).
Covers tasks.md 1.2; owner decision 17, D9, R27, R28.

**Files:**
- Modify (libs/crypto): `include/webcpp/crypto/signing.hpp`, `curves/ed25519.hpp`,
  `curves/p256.hpp`, `curves/secp256k1.hpp`, `curves/secp256k1/musig.hpp` (its verification
  helpers if any take a scheme), `async.hpp`, `detail/p_curves.hpp` (the low-S comparison it
  already has), every caller of `verify`, `async_verify` and `recover` (tests, examples, benches,
  pages, the constant-time paths, the sizes programs), `meta/ed25519_cases.json`'s policy name if
  it names `strict`, `doc/tables/crypto.json`; the message tests that call `verify`
  (`verify_*`, `async_verify_*`, `ed25519_unknown_policy`) take a policy.
- Modify (superproject): the fixtures that verify.
- Create: `test/verification_policies_test.cpp`, `test/messages/verify_without_policy/`,
  `verify_secp256k1_any_s/`, `verify_eddsa_low_s_only/`, `verify_schnorr_any_s/`,
  `recover_any_s/`, `async_verify_without_policy/`, and their `test/msvc/` twins.

**Interfaces:**
- Consumes: Task 1's namespaces.
- Produces:

```cpp
namespace webcpp::crypto::verification_policies {
struct low_s_only_t { explicit low_s_only_t() = default; };
struct any_s_t { explicit any_s_t() = default; };
struct canonical_t { explicit canonical_t() = default; };
inline constexpr low_s_only_t low_s_only{};
inline constexpr any_s_t any_s{};
inline constexpr canonical_t canonical{};
}
namespace webcpp::crypto::detail {
template <class... Policies> struct policy_list {};
using all_policies = policy_list<verification_policies::low_s_only_t, verification_policies::any_s_t,
                                 verification_policies::canonical_t>;
template <class Type> inline constexpr bool is_policy_v;                 // from all_policies
// Declared beside each curve's verifier (design D9's table):
template <class Scheme, class Key> struct accepted_policies { using type = policy_list<>; };
template <class Policy, class Scheme, class Key> inline constexpr bool policy_accepted_v;
}
namespace webcpp::crypto {
// Every form, the policy second:
template <class Backend = ..., class Signature, class Input, class Policy>
[[nodiscard]] boost::system::result<void> verify(signing_schemes::ecdsa_sha256_t, Policy,
    Signature const&, Input const&, curves::p256::basic_public_key<Backend> const&) noexcept;
// ... the same order for eddsa, eddsa_prehashed, ecdsa_sha256 on secp256k1, schnorr; the members
// key.verify(scheme, policy, signature, input); async_verify(executor, scheme, policy, signature,
// input, key, token) and its member; curves::secp256k1::recover(scheme, policy, signature, input).
// can_verify gains the policy: can_verify<Scheme, Policy, Signature, Input, PublicKey>.
// The catch-all of today's arity (scheme, signature, input, key) stops the build:
//   "webcpp::crypto: verify takes a verification policy after the scheme:
//    crypto::verification_policies::low_s_only, any_s or canonical, as the scheme accepts."
}
```
  Each wrong-policy refusal is a `static_assert` with condition
  `detail::policy_accepted_v<Policy, Scheme, Key>` (so that the failed requirement names the
  types) and one fixed text per row of D9: secp256k1 ECDSA "crypto::signing_schemes::ecdsa_sha256
  on a secp256k1 key takes crypto::verification_policies::low_s_only"; P-256 "... on a P-256 key
  takes crypto::verification_policies::low_s_only or any_s"; Ed25519 "crypto::signing_schemes::eddsa
  and eddsa_prehashed take crypto::verification_policies::canonical"; Schnorr
  "crypto::signing_schemes::schnorr takes crypto::verification_policies::canonical"; recover
  "curves::secp256k1::recover takes crypto::verification_policies::low_s_only".
  `curves::ed25519::strict_t`, `strict` and the trailing `Policy verify_policy = Policy{}`
  parameters go; `detail::ed25519_verify<Backend, Policy>` keeps its body under `canonical_t`.

- [ ] **Step 1: Write the failing tests.** `verification_policies_test.cpp`:
  - P-256 on BearSSL and OpenSSL (`p256_data.hpp`'s RFC 6979 A.2.5 key and its "sample"
    signature with the section's high s): under `any_s` accepted; under `low_s_only`
    `invalid_signature`, and the BearSSL seam (`timing_seam.hpp`'s recorder) shows no backend
    entry for the refusal; its `r || n - s` accepted under both.
  - Wycheproof `ecdsa_secp256r1_sha256_p1363_test.json`, every case: `any_s` gives the file's
    verdict; `low_s_only` gives `invalid_signature` for every valid case whose s > (n - 1) / 2
    (computed in the test with `p256_data.hpp`'s n) and the file's verdict otherwise.
  - secp256k1: Wycheproof `ecdsa_secp256k1_sha256_bitcoin_test.json`, every case, its verdict
    under `low_s_only`; `ecdsa_secp256k1_sha256_p1363_test.json`'s valid high-S cases give
    `invalid_signature`.
  - recover: a signature of `sign(signing_schemes::ecdsa_sha256_recoverable, m)` recovers the
    key under `low_s_only`; the same with s -> n - s and the id's bit 0 flipped is
    `invalid_signature`; the Keccak scheme likewise (needs `/third_party//xkcp` as the existing
    `secp256k1_ethereum` test does).
  - Ed25519 under `canonical`: the twelve speccheck cases give `meta/ed25519_cases.json`'s
    verdicts (the existing `ed25519_speccheck_test.cpp` moves to `canonical`; this test checks
    one valid and one non-canonical-R case).
  - Schnorr under `canonical`: BIP340's `test-vectors.csv` row 0 accepted.
  - The asynchronous forms on Ed25519 and P-256 (the `async_25519_test`, `async_p256_test`
    callers): one call each with the policy.
  The six message tests: the text of each refusal above, one file each. Register all.
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/crypto/test//verification_policies`:
  `verification_policies` has no member `any_s`.
- [ ] **Step 3: Implement.** The tags, `all_policies`, `accepted_policies` specializations per D9
  beside each curve's verifier; the policy parameter in every form; `low_s_only` on P-256 checks
  `detail::p_curve_low_s<families::p256>` on the signature's s after the range check and before
  the engine; secp256k1's ECDSA already refuses high S (libsecp256k1); `recover` checks low S with
  `secp256k1_ecdsa_signature_normalize(ctx, nullptr, &parsed) == 0` on the compact signature
  before `secp256k1_ecdsa_recover`. The catch-alls: one per verb whose parameter list is today's
  arity, constrained on `detail::is_scheme_v<First>` and `!detail::is_policy_v<Second>`. Move
  every caller; P-256 callers that verify WebCrypto's or a passkey's signatures use `any_s`,
  those that verify crypto's own `low_s_only`; the pages say which and why. Rerun the generator.
- [ ] **Step 4: Run.** The five local lanes over `libs/crypto/test libs/crypto/example
  libs/crypto/bench`; the generator's check; the fixtures' tests. MSVC 14.3 and 14.5 x64 debug
  over `libs/crypto/test libs/crypto/example`; arm64 14.5's timing set (the guarded verifications
  changed); the constant-time lane (`$W/heavy.sh formats $W/formats/ct-run/linux.sh crypto constant-time`;
  verification reads public data, the paths' callers move). Expected: pass.
- [ ] **Step 5: Commit, lint.** crypto: `crypto: verify, async_verify and recover take a mandatory verification policy (low_s_only, any_s, canonical) each scheme declares; Ed25519's strict goes`; superproject: `tools: the crypto fixtures verify with a policy`. Lint step.

**Lanes:** the five local lanes, MSVC 14.3 and 14.5 x64 debug, arm64 timing set, constant-time.

---

### Task 3: Low S as members of the ECDSA signatures

Model tier: standard. Covers tasks.md 1.3; owner decision 17, D10, R29.

**Files:**
- Modify (libs/crypto): `include/webcpp/crypto/detail/signature.hpp`, `curves/p256.hpp`,
  `curves/secp256k1.hpp` (the tags' definitions and the free functions removed),
  `detail/p_curves.hpp`, every caller of `normalize_low_s` and `is_low_s` (the list:
  `bench/operations.hpp`, `test/{timing_coverage_secp256k1,secp256k1_ethereum,timing_coverage_bearssl,secp256k1_allocation,p256_wycheproof_bearssl,p256_ecdsa_bearssl,timing,p256_webcrypto_oracle,secp256k1_der,p256_openssl_oracle,allocation_bearssl,secp256k1,crypto_secp256k1}_test.cpp`,
  `test/constant_time/paths.hpp`, `example/{p256_sign,ecdsa_der,p256_handshake,bitcoin_sighash}.cpp`,
  `doc/{curves,p256,backends,p2p,secp256k1,wallets}.adoc`, `doc/tables/crypto.json`).
- Create: `test/signature_low_s_test.cpp`, `test/messages/low_s_on_ed25519/`.

**Interfaces:**
- Consumes: Task 2's `low_s_only`.
- Produces:

```cpp
// detail::basic_signature<Tag, Size>, the tags of the ECDSA signatures having
// `static constexpr bool ecdsa = true` and the static functions below (the others `ecdsa = false`):
[[nodiscard]] bool is_low_s() const noexcept requires Tag::ecdsa;
[[nodiscard]] boost::system::result<basic_signature> low_s() const noexcept requires Tag::ecdsa;
// Tag (each curve's header defines it):
//   static bool is_low_s(std::span<std::uint8_t const, Size>) noexcept;
//   static boost::system::result<std::array<std::uint8_t, Size>> low_s(std::span<std::uint8_t const, Size>) noexcept;
// secp256k1's recoverable tag flips bit 0 of byte 64 when it replaces s.
```

- [ ] **Step 1: Write the failing tests.** `signature_low_s_test.cpp`: for each of the three types,
  RFC 6979 A.2.5's high "sample" signature (P-256) and a secp256k1 signature of `sign` with its s
  replaced by n - s (`secp256k1_data.hpp`'s n): `is_low_s()` false, `low_s()` gives the original,
  `is_low_s()` true after; a low signature's `low_s()` equal to it; r = 0, s = 0, r = n, s = n each
  `is_low_s()` false and `low_s()` `invalid_signature`; the recoverable one: `low_s()` of the high
  form with its id's bit 0 flipped equals the original, and `recover(..., low_s_only, *low, m)`
  gives the signer's key; P-256's members enter no backend (the seam's recorder empty), secp256k1's
  enter libsecp256k1 under the guard (`timing_coverage_secp256k1_test.cpp` gains both members).
  `messages/low_s_on_ed25519`: `ed25519_signature.low_s()` does not compile (the constraint).
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/crypto/test//signature_low_s`: no
  member `is_low_s`.
- [ ] **Step 3: Implement** the members over the tags' statics (P-256's from today's
  `normalize_low_s` and `is_low_s` bodies on `detail::p_curve_*`; secp256k1's from today's free
  functions with the guard, the canary and the self-test), remove the free functions, move every
  caller (a caller of `normalize_low_s(sig)` writes `sig.low_s()`).
- [ ] **Step 4: Run.** The five local lanes over `libs/crypto/test libs/crypto/example
  libs/crypto/bench`; the generator's check. MSVC 14.3 and 14.5 x64 debug over the changed tests;
  arm64 14.5's timing set. Expected: pass.
- [ ] **Step 5: Commit, lint.** `crypto: is_low_s() and low_s() are members of the ECDSA signatures, a recoverable one flipping its recovery id; the free normalize_low_s and is_low_s go`. Lint step.

**Lanes:** the five local lanes, MSVC 14.3 and 14.5 x64 debug over the changed tests, arm64 timing set.

---

### Task 4: crypto on codecs: the formats vocabulary, the verbs and the in-place PEM decode

Model tier: most capable (the contract every curve task stands on). Covers tasks.md 2.1; D1, D2,
D3, D11, D13, R17 to R25, R32, R34, R35, R37, owner decision 23 (Task 4 owns the decode bound).

**Files:**
- Create (libs/crypto): `include/webcpp/crypto/formats.hpp`, `test/support/formats_toy.hpp`,
  `test/support/format_checks.hpp`, `test/formats_vocabulary_test.cpp`,
  `test/formats_verbs_test.cpp`, `test/formats_pem_test.cpp`, `test/formats_stand_in_test.cpp`,
  `test/messages/{format_refused_toy,pem_of_der,pem_of_raw,format_header_missing_toy,decode_bound_missing,decode_bound_differs}/`.
- Modify: `build.jam` (`<library>/webcpp/codecs//codecs` on `crypto`), `meta/include-boundaries.json`
  (a boundary: every header but `formats.hpp` and `curves/*/formats.hpp` must not include
  `webcpp/codecs`, why "only the formats headers register into codecs"), `meta/libraries.json`
  (codecs among the dependencies), `test/Jamfile`, `test/messages/Jamfile`, `doc/tables/crypto.json`,
  `AGENTS.md` (crypto depends on config, hash, secure and codecs).

**Interfaces:**
- Consumes: Task 1's namespaces; codecs as merged.
- Produces:

```cpp
// <webcpp/crypto/formats.hpp>: includes <webcpp/codecs.hpp>, <webcpp/codecs/armor.hpp>,
// <webcpp/secure/erase_secret.hpp>, <webcpp/secure/timing_guard.hpp>, crypto's config and error;
// no curve, no backend.
namespace webcpp::crypto::formats {
struct default_form_t { explicit default_form_t() = default; };
struct compressed_t   { explicit compressed_t() = default; };
struct uncompressed_t { explicit uncompressed_t() = default; };
struct xonly_t        { explicit xonly_t() = default; };
inline constexpr compressed_t compressed{};
inline constexpr uncompressed_t uncompressed{};
inline constexpr xonly_t xonly{};

template <class Form = default_form_t>
struct raw_t {
    static constexpr std::string_view name = "raw";
    explicit raw_t() = default;
    template <class Other> requires detail::is_point_form_v<Other>
    [[nodiscard]] constexpr raw_t<Other> operator()(Other) const noexcept;
};
template <class Form = default_form_t>
struct spki_t {                                   // name "spki"; operator() takes compressed or uncompressed only
    static constexpr std::string_view name = "spki";
    explicit spki_t() = default;
    template <class Other> requires (detail::is_point_form_v<Other> && !std::is_same_v<Other, xonly_t>)
    [[nodiscard]] constexpr spki_t<Other> operator()(Other) const noexcept;
};
struct pkcs8_t { static constexpr std::string_view name = "pkcs8"; explicit pkcs8_t() = default; };
struct der_t   { static constexpr std::string_view name = "der";   explicit der_t() = default; };
inline constexpr raw_t<> raw{};
inline constexpr spki_t<> spki{};
inline constexpr pkcs8_t pkcs8{};
inline constexpr der_t der{};

template <class Inner> using pem_t = codecs::over<codecs::formats::armor_t, Inner>;
struct pem_builder_t {
    explicit pem_builder_t() = default;
    // armor(detail::pem_label_v<Inner>) over Inner{}; another Inner stops the build with
    // "webcpp::crypto: PEM carries a DER key: pem(formats::spki) or pem(formats::pkcs8)".
    template <class Inner> [[nodiscard]] constexpr pem_t<Inner> operator()(Inner inner) const noexcept;
};
inline constexpr pem_builder_t pem{};

template <class Format, class T>
inline constexpr std::size_t max_encoded_size = codecs::value_codec<Format, T>::max_encoded_size;
// The decode bound (owner decision 23, R37): the longest encoded input the value codec's decode accepts.
template <class Format, class T>
inline constexpr std::size_t max_decode_input_size = codecs::value_codec<Format, T>::max_decode_input_size;
}
namespace webcpp::crypto::detail {
// True only where a change has ruled that the bounds differ (none in this change; the tests' toy).
template <class Format, class T> inline constexpr bool bounds_may_differ_v = false;
// Called beside every formats_of declaration, once per pair that decodes:
//   static_assert(requires { codecs::value_codec<F, T>::max_decode_input_size; },
//       "webcpp::crypto: a value codec that decodes states max_decode_input_size, its decode bound");
//   static_assert(bounds_may_differ_v<F, T> || max_decode_input_size<F, T> == max_encoded_size<F, T>,
//       "webcpp::crypto: the decode bound equals max_encoded_size until a change rules otherwise");
template <class Format, class T> consteval bool check_bounds() noexcept;
}

namespace webcpp::crypto::detail {
template <class... Formats> struct format_list {};
using all_formats = format_list<formats::raw_t<>, formats::spki_t<>, formats::pkcs8_t, formats::der_t,
                                formats::pem_t<formats::spki_t<>>, formats::pem_t<formats::pkcs8_t>>;
template <class... Forms> struct form_list {};
template <class Form> inline constexpr bool is_point_form_v;   // the four form types
template <class Format> struct base_format;                    // raw_t<F> -> raw_t<>, spki_t<F> -> spki_t<>, pem_t<spki_t<F>> -> pem_t<spki_t<>>
template <class Format> using base_format_t = typename base_format<Format>::type;
template <class Format> inline constexpr bool is_format_v;     // base_format_t<Format> in all_formats
template <class T> struct formats_of { using type = void; };   // each curve's formats.hpp specializes it
template <class T> using formats_of_t = typename formats_of<T>::type;
template <class Format, class T> struct forms_of { using type = form_list<formats::default_form_t>; };
template <class Inner> inline constexpr std::string_view pem_label_v;   // "PUBLIC KEY" for spki_t<F>, "PRIVATE KEY" for pkcs8_t
template <class Format, class T, class List> inline constexpr bool format_refused = false;
enum class curve_id : unsigned char { none, ed25519, x25519, p256, secp256k1 };
template <class T> inline constexpr curve_id curve_of_v = curve_id::none;  // each curve's main header specializes it
template <class T> inline constexpr bool formats_declared_v = !std::is_void_v<formats_of_t<T>>;
// The pair's own sentence, specialized by the curves (D3): a fixed text chosen by an enum.
enum class refusal_reason : unsigned char { none, no_der_ed25519_bip340, no_der_recoverable,
                                            xonly_into_public_key, private_on_asynchronous };
template <class Format, class T> inline constexpr refusal_reason refusal_reason_v = refusal_reason::none;
template <class Value, class Format, class Text>
[[nodiscard]] codecs::result<Value> decode_pem(Format const& format, Text const& text) noexcept;  // R24
}

namespace webcpp::crypto {
// Checks the pair (below), then returns codecs::encode(format, value, rest...).
template <class Format, class Value, class... Rest>
[[nodiscard]] auto encode(Format const& format, Value const& value, Rest&&... rest)
    noexcept(noexcept(codecs::encode(format, value, std::forward<Rest>(rest)...)));
// Checks the pair, then detail::decode_pem<Value> for a pem_t format with a text, else
// codecs::decode<Value>(format, input).
template <class Value, class Format, class Input>
[[nodiscard]] codecs::result<Value> decode(Format const& format, Input const& input) noexcept;
}
```
  The check, in both verbs, for a `Value` whose `curve_of_v` is not `none` and a `Format` that is
  a crypto format: first, per curve, `static_assert(curve_of_v<V> != curve_id::ed25519 || formats_declared_v<V>, "webcpp::crypto: include <webcpp/crypto/curves/ed25519/formats.hpp> to encode or decode this type")`
  (four, one per curve); then the reason's sentence when `refusal_reason_v` is not `none` (texts
  of design D3, and for `private_on_asynchronous` "webcpp::crypto: this key pair's secret lives in
  WebCrypto: export it with WebCrypto's exportKey, which this backend does not offer
  synchronously"); then
  `static_assert(!format_refused<detail::base_format_t<Format>, V, formats_of_t<V>>, "webcpp::crypto: this type has no such format; the formats it has are the format_list named in this assertion")`,
  `format_refused` being true when the base format is not in the type's list or the form not in
  `forms_of`; then the codecs pair must be `codecs::encodable` (or `decodable`). A `Value` crypto
  does not own is passed to codecs untouched.
  `decode_pem`: holds `secure::timing_guard` when `codecs::value_codec<Inner, Value>::secret`;
  `std::array<std::uint8_t, max_decode_input_size<Inner, Value>> der{}` (the decode bound,
  never `max_encoded_size`: owner decision 23); calls the buffer form
  `codecs::decode(format.outer, text, std::span<std::uint8_t>(der))`; an
  `codecs::error::output_too_small` becomes `crypto::error::invalid_encoding`, any other armor
  error is returned unchanged; then `codecs::decode<Value>(format.inner, std::span(der).first(n))`;
  `secure::erase_secret(der)` on every path when the inner value codec is secret. (`over` exposes
  its links as members `outer` and `inner`, as its value codec reads them.)

  The toy (`test/support/formats_toy.hpp`, namespace `webcpp::crypto::test`): `toy_key`, 8 public
  bytes, `toy_keypair`, 8 secret bytes (move-only, wiped), `toy_signature`, 4 bytes; their
  `formats_of`: key `format_list<raw_t<>, spki_t<>, pem_t<spki_t<>>>`, key pair
  `format_list<raw_t<>, pkcs8_t, pem_t<pkcs8_t>>`, signature `format_list<raw_t<>>`; `curve_of_v`
  `ed25519` for the three (the toy borrows a curve id to exercise the header check: a second
  translation unit includes `formats_toy.hpp` without the part that declares `formats_of`); value
  codecs: `raw` 8 bytes, `spki` a fixed 4-byte prefix `30 0a 30 00` then the 8 bytes (12),
  `pkcs8` the prefix `30 0a 02 00` then the 8 secret bytes (12, `secret = true`), strict (anything
  else `invalid_encoding`), whose decode also accepts a "version 2" of 16 bytes (`30 0e 02 01`, the
  8 secret bytes, `a1 02` and the secret's first 2 bytes, which must match), so that its
  `max_decode_input_size` is 16 while `max_encoded_size` is 12 and `bounds_may_differ_v` is true
  for that pair alone (the shape of the deferred PKCS#8 v2); every other toy pair states equal
  bounds; the stand-in text format `test::stand_in_text_t` (`name` "stand_in",
  a `value_codec` of `output_kind::text` for `toy_key`: the 8 bytes as 16 lower-case hex digits),
  added to a copy of the list, `test::all_formats_with_stand_in`.

  `format_checks.hpp` (used by Tasks 6 to 10), namespace `webcpp::crypto::test`:
  `template <class Format, class Value> void check_every_form(Format, Value const&, std::span<std::uint8_t const> expected)`
  (the free verb, `codecs::encode`, the member when `has_members`, the span form and
  `codecs::tokens::append_to` give `expected`; decode gives a value that encodes to it again; a
  span one element short is `codecs::error::output_too_small` and untouched);
  `template <class Format, class Value> void check_no_heap(Format, Value const&)` (encode and
  decode under `test/support/counting.hpp`'s counter: zero);
  `template <class Format, class Value> void check_strict(Format, std::span<std::uint8_t const> valid)`
  (every single-byte change and every truncation of `valid` either fails or decodes to a value
  that encodes back to the changed input); `template <class Format, class Value> void check_secret_result(Format, Value const&)`
  (the result type is `codecs::secret_bytes<N>` or `secret_text<N>`, is not copy-constructible,
  and secure's `WEBCPP_SECURE_TEST_WIPE_RECORD` sees its storage erased after a move).

- [ ] **Step 1: Write the failing tests.**
  - `formats_vocabulary_test.cpp`: `codecs::format<formats::raw_t<>>` and the five others;
    `formats::raw(formats::compressed)` is `raw_t<compressed_t>`; `spki(xonly)` is ill-formed (a
    `requires` probe); `pem(spki)` and `pem(spki(compressed))` have `outer.label() == "PUBLIC KEY"`,
    `pem(pkcs8)` `"PRIVATE KEY"`; `is_format_v` for the six bases and for `raw_t<compressed_t>`;
    `!is_format_v<int>`; `base_format_t<pem_t<spki_t<compressed_t>>>` is `pem_t<spki_t<>>`;
    the explicit constructors: a probe that `{}` does not convert to each tag.
  - `formats_verbs_test.cpp` over the toy: `check_every_form(formats::raw, key, bytes)`,
    `(formats::spki, key, prefix + bytes)`, `(formats::pkcs8, keypair, ...)`;
    `check_no_heap` of each; `check_strict` of `spki` and `pkcs8`; `check_secret_result` of
    `pkcs8` and `raw` on the key pair; `max_encoded_size<spki_t<>, toy_key> == 12` and
    `max_decode_input_size<spki_t<>, toy_key> == 12`; `max_decode_input_size<pkcs8_t, toy_keypair> == 16`
    and its 16-byte form decoding to the key pair, re-encoded as the 12-byte form;
    `check_bounds` on every toy pair; message `decode_bound_missing` (a toy value codec of a test
    format that decodes and states no `max_decode_input_size`: the first text) and
    `decode_bound_differs` (one with unequal bounds and no `bounds_may_differ_v`: the second); a moved-from
    `toy_keypair` encoded is `crypto::error::invalid_state` and a span untouched (Review Focus 3);
    `codecs::encodable<test::toy_key, formats::pkcs8_t>` false.
  - `formats_pem_test.cpp` over the toy: the PEM of the 16-byte "version 2" `pkcs8` decodes
    in place through `crypto::decode<toy_keypair>(pem(pkcs8), text)` (its buffer holds 16 bytes;
    a buffer sized by `max_encoded_size` would refuse it), and 17 bytes are `invalid_encoding`; `crypto::encode(formats::pem(formats::spki), key)` is
    `"-----BEGIN PUBLIC KEY-----\nMAowAAECAwQFBgcI\n-----END PUBLIC KEY-----\n"` for the key bytes
    `01 02 03 04 05 06 07 08` (the base64 of `30 0a 30 00 01 .. 08`, written in the test as
    `codecs::encode(codecs::formats::base64, ...)` of those 12 bytes as its oracle), capacity
    `codecs::value_codec<formats::pem_t<formats::spki_t<>>, test::toy_key>::max_encoded_size`;
    `crypto::decode` of that text, of its CRLF form and of it without the final line feed give the
    key; under the counter, `crypto::decode<toy_key>(pem(spki), std::string_view)` allocates
    nothing and `codecs::decode<toy_key>` of the same allocates (the documented difference, R24);
    a `CERTIFICATE` label `codecs::error::invalid_prefix`; explanatory text before BEGIN
    `invalid_prefix`; a payload of 294 bytes (an RSA SPKI's size, any bytes) under `PUBLIC KEY`
    `crypto::error::invalid_encoding` with no write past the buffer (ASan on the fuzz lane, the
    counter here) and the armor of no bytes `invalid_encoding` (Review Focus 5); `pem(pkcs8)`'s
    result is `secret_text<N>` and the decode's DER buffer is wiped (secure's
    `WEBCPP_SECURE_TEST_WIPE_RECORD` sees the 12 bytes erased); `crypto::decode` and
    `codecs::decode` give the same values and the same errors on every text of this test.
  - `formats_stand_in_test.cpp`: the stand-in format through `crypto::encode` and
    `crypto::decode<toy_key>` (`"0102030405060708"`), `format_refused` over
    `all_formats_with_stand_in` false for it, true for `der_t`, so that the room for JWK holds
    (R17).
  - Messages: `format_refused_toy` (`crypto::encode(formats::der, toy_key)`: the fixed text, and
    the requirement line naming `format_list<webcpp::crypto::formats::raw_t<...>`), `pem_of_der`,
    `pem_of_raw` (the PEM text), `format_header_missing_toy` (the include text).
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/crypto/test//formats_vocabulary`:
  `<webcpp/crypto/formats.hpp>` not found.
- [ ] **Step 3: Implement `formats.hpp`** with the interfaces above; `build.jam`, `meta/` and
  `AGENTS.md` as listed.
- [ ] **Step 4: Run.** The five local lanes over `libs/crypto/test`; the generator's check (the
  message tests' `fixes`); `git -C libs/crypto ls-files | sed "s|^|libs/crypto/|" | python3 tools/lint/rules.py include-boundaries` (the
  lint's rule, which also runs in the lint step). MSVC 14.3 and 14.5 x64 debug over
  `libs/crypto/test//formats_vocabulary libs/crypto/test//formats_verbs libs/crypto/test//formats_pem libs/crypto/test//formats_stand_in`.
  Expected: pass.
- [ ] **Step 5: Commit, lint.** `crypto: formats on codecs: the tags, the point forms, pem over codecs' armor, one list, the verbs with crypto's check and the in-place PEM decode, proven on a toy type`. Lint step.

**Lanes:** the five local lanes, MSVC 14.3 and 14.5 x64 debug over the new tests.

---

### Task 5: The fuzz lane

Model tier: standard. Covers tasks.md 2.2 and hash's tasks.md 1.2's lanes; R33, hash's design D4.

**Files:**
- Create (libs/crypto): `test/fuzz/Jamfile`, `test/fuzz/fuzz.mjs`, `test/fuzz/package.json`,
  `test/fuzz/package-lock.json`, `test/fuzz/target.hpp`, `test/fuzz/libfuzzer_hooks.cpp`,
  `test/support/fuzz_replay_main.cpp`, `test/fuzz/toy_pem_spki_fuzz.cpp`,
  `test/fuzz/corpus/toy_pem_spki/` (the texts of Task 4's PEM test, one file each).
  Hash's lanes (hash has none, hash's design D4): `test/fuzz/base58_with_checksum_fuzz.cpp` and its
  corpus (the base58 strings of Bitcoin Core's `key_io_valid.json`), and in
  `test/constant_time/paths.hpp` the secret decode of a 34-byte WIF payload's text and the secret
  encode of a 34-byte secret through `hash::formats::base58_with_checksum`, with a dudect case of
  the decode in `dudect_test.cpp` (two classes: two fixed WIF texts of one length); the tests name
  `/webcpp/hash//base58_with_checksum`.
- Modify: `test/Jamfile` (`build-project fuzz ;`), `.gitignore` (`test/fuzz/node_modules`),
  `doc/testing.adoc` (the lane), `$W/formats/ct-run/linux.sh` is the stream's (it already takes a
  lane argument).

**Interfaces:**
- Consumes: Task 4's verbs and toy.
- Produces: the rule `crypto-fuzz ( name : requirements * )`, codecs' `codecs-fuzz` with
  `crypto` names and `WEBCPP_TEST_CRYPTO_FUZZ_CORPUS`: a replay program `<name>_replay` (and
  `_no_exceptions`) on every lane over `corpus/<name>/*` and 4096 inputs of a fixed xorshift seed,
  and a libFuzzer program `<name>_fuzz` (clang on Linux, `-fsanitize=fuzzer,address,undefined
  -fno-sanitize-recover=all`, release, 60 seconds, driven by `fuzz.mjs`). `target.hpp`:
  `int crypto_fuzz_one(std::span<std::uint8_t const> input)` declared, each target defining it;
  the helpers `template <class Value, class Format> void fuzz_decode(Format, std::span<std::uint8_t const>)`
  (decode the input as bytes, or as text for a PEM format; on success encode again and require
  equality, PEM compared with its line ends made line feeds and a final line feed added; the
  counting `operator new` sees no allocation in the replay, ASan's hooks under libFuzzer; for a
  secret format, the wipe record shows every buffer of crypto's wiped), aborting on any failure.

- [ ] **Step 1: Write the targets** `toy_pem_spki_fuzz.cpp` (`fuzz_decode<test::toy_key>(formats::pem(formats::spki), input)`) and `base58_with_checksum_fuzz.cpp` (decode as text; on success encode equals the input), their corpora, and the constant-time path and dudect case above.
- [ ] **Step 2: Run, expect failure.** `B2 toolset=clang libs/crypto/test/fuzz//toy_pem_spki_replay`:
  the rule does not exist.
- [ ] **Step 3: Write the lane** from codecs' `test/fuzz/` (copied, renamed), and its section of
  `doc/testing.adoc`.
- [ ] **Step 4: Run.** The five local lanes over `libs/crypto/test/fuzz`; the fuzz lane
  (`$W/heavy.sh formats $W/formats/ct-run/linux.sh crypto fuzz`). Expected: the replay passes on
  every lane; libFuzzer runs 60 seconds a target with no finding; the constant-time lane
  (`... crypto constant-time`) passes with the new path, its planted leak still failing.
- [ ] **Step 5: Commit, lint.** `crypto: the fuzz lane on codecs' model, libFuzzer on Linux and a replay on every lane`. Lint step.

**Lanes:** the five local lanes over `test/fuzz`, the fuzz lane, the constant-time lane.

---

### Tasks 6 to 10: each curve (one pattern)

Each curve task, in its `curves/<curve>/formats.hpp`:
1. specializes `detail::curve_of_v` for its types in the curve's main header (Task 6 adds the
   specializations for every curve's types at once, so that the header check works from then on
   for all four);
2. specializes `codecs::value_codec` for each pair of design D4 (`output`, `secret` for the
   private ones, `max_encoded_size` and, for every pair that decodes, `max_decode_input_size`, equal
   to it today, with `detail::check_bounds<F, T>()` asserted beside `formats_of` for each such
   pair (owner decision 23), `encoded_size`, `encode`, `decode`), its bodies moved from
   today's `encode_spki`, `decode_spki`, ... and `detail::*_formats_engine`, each `noexcept`,
   holding `secure::timing_guard` where today's function did and in every secret one (R35);
3. specializes `detail::formats_of` (and `forms_of` where a point form exists) with a
   `static_assert` that each listed format is in `all_formats`, and `refusal_reason_v` for its
   pairs of D3;
4. defines its classes' members: each class declares, in the curve's main header,
   `template <class Format> [[nodiscard]] auto encode(Format const& format) const noexcept;` and
   `template <class Format, class Input> [[nodiscard]] static auto decode(Format const& format, Input const& input) noexcept;`
   (deduced return, defined in the formats header as `return crypto::encode(format, *this);` and
   `return crypto::decode<basic_keypair>(format, input);`);
5. removes the curve's old names (Global Constraints) and moves every caller in libs/crypto and
   the superproject's fixtures;
6. adds its fuzz targets, one per decoder of the curve (`<curve>_<format>_fuzz.cpp`,
   `<format>` one of `raw`, `spki`, `pkcs8`, `der`, `pem_spki`, `pem_pkcs8`), seeded from the
   task's vectors;
7. updates `test/constant_time/paths.hpp` and its suppressions where a secret path moved (PKCS#8
   encode and decode, a key pair's `raw`), and the timing coverage test of its backends for every
   new guarded function;
8. extends the "builds without X" tests (`test/default_*`, `crypto_openssl_alone_test`,
   `secp256k1_keccak_alone_test` and their kin) to include the curve's `formats.hpp`;
9. rewrites its formats example (`example/key_formats.cpp`, `p256_key_formats.cpp`,
   `secp256k1_key_formats.cpp`, `ecdsa_der.cpp`) and its page's formats section on the new names;
   `.expected` unchanged where the bytes are.

Steps of each: (1) write the failing tests listed in the task; (2) run one of them on native
clang, expect the failure named; (3) implement; (4) the five local lanes over
`libs/crypto/test libs/crypto/example libs/crypto/test/fuzz`, the generator's check, the
fixtures' tests, the constant-time and fuzz lanes, MSVC 14.3 and 14.5 x64 debug over
`libs/crypto/test libs/crypto/example`, arm64 14.5's timing set; (5) commit, lint step.

### Task 6: Ed25519's formats

Model tier: standard. Covers tasks.md 2.3; D4, D8, D11, R14.

**Files:** modify `include/webcpp/crypto/curves/ed25519.hpp`, `curves/ed25519/formats.hpp`, the
other three curves' main headers (`curve_of_v` only), `test/formats_25519_sodium_test.cpp`
(renamed `formats_ed25519_sodium_test.cpp`, its X25519 half moving in Task 7),
`test/formats_25519_openssl_oracle_test.cpp`, `test/formats_25519_webcrypto_oracle_test.cpp`,
`test/oracle_25519_test.cpp`, `example/key_formats.cpp`, `doc/ed25519.adoc`, `doc/formats.adoc`
(the Ed25519 rows), `test/messages/{der_on_ed25519,ed25519_formats_header_missing}/`, the fuzz
targets `ed25519_{raw,spki,pkcs8,pem_spki,pem_pkcs8}_fuzz.cpp`.

**Interfaces:**
- Consumes: Task 4 (`formats.hpp`, `format_checks.hpp`), Task 5 (`crypto-fuzz`).
- Both bounds, per pair (`max_encoded_size` = `max_decode_input_size`): public key `raw` 32,
  `spki` 44; key pair `raw` 32, `pkcs8` 48 (the deferred PKCS#8 v2 would make the decode bound 83);
  signature `raw` 64. The test asserts each through `formats::max_encoded_size` and
  `formats::max_decode_input_size`.
- Produces: `codecs::value_codec` of `raw_t<>`, `spki_t<>`, `pem` (through `over`) for
  `ed25519::public_key` (32, 44); `raw_t<>` (32, secret), `pkcs8_t` (48, secret) for
  `ed25519::basic_keypair<B>` on every non-asynchronous `B`; `raw_t<>` (64) for
  `ed25519::signature`; `formats_of<ed25519::public_key> = format_list<raw_t<>, spki_t<>, pem_t<spki_t<>>>`,
  key pair `format_list<raw_t<>, pkcs8_t, pem_t<pkcs8_t>>`, signature `format_list<raw_t<>>`;
  `refusal_reason_v<der_t, ed25519::signature> = no_der_ed25519_bip340`; the members.

- [ ] **Tests:** `formats_ed25519_sodium_test.cpp`: RFC 8410 section 10.3's key (the private
  key's PEM and the public key's, copied from the RFC's text with the section cited): decode the
  private PEM, its `public_key()` encodes to the RFC's public PEM, both re-encode byte for byte;
  `check_every_form`, `check_no_heap`, `check_strict` on `spki` and `pkcs8`,
  `check_secret_result` on `pkcs8`, `pem(pkcs8)` and the key pair's `raw` for that key;
  `encode(raw, kp)` equals `kp.secret()->bytes()` and `decode<ed25519::keypair>(raw, ...)` has its
  public key; Wycheproof's `ed25519_test.json` public keys through `raw` and `spki`; a version-2
  PKCS#8 (`30 53 02 01 01 ...` with the public key, the existing test's bytes) `invalid_encoding`;
  `pem_variants`: CRLF, no final line feed, text before BEGIN (Review Focus 1); a moved-from key
  pair through `pkcs8`, `raw` and `pem(pkcs8)` `invalid_state` (Review Focus 3). The OpenSSL
  oracle test (native): OpenSSL's `i2d_PUBKEY`, `i2d_PrivateKey` and `PEM_write_bio_PUBKEY` /
  `PEM_write_bio_PrivateKey` of a generated key equal `crypto::encode`'s, and crypto's decode
  OpenSSL's. The WebCrypto oracle (Emscripten): node's `exportKey('spki'|'pkcs8'|'raw')` decoded
  and re-encoded. Messages: `der_on_ed25519` (D3's sentence), `ed25519_formats_header_missing`.
  First failure: `formats_ed25519_sodium`, "no member named 'encode'" on `ed25519::public_key`.
- [ ] **Commit:** `crypto: Ed25519's formats are codecs value codecs, raw, spki, pkcs8 and pem over them; encode_spki, decode_spki, encode_pkcs8, decode_pkcs8 and their sizes go`.

**Lanes:** the pattern's.

### Task 7: X25519's formats

Model tier: standard. Covers tasks.md 2.4; D4, owner decision 13, R36.

**Files:** modify `curves/x25519.hpp`, `curves/x25519/formats.hpp`, create
`test/formats_x25519_sodium_test.cpp` (the X25519 half of the old `formats_25519_sodium_test`),
modify the two oracle tests' X25519 parts, `doc/x25519.adoc`, the fuzz targets
`x25519_{raw,spki,pkcs8,pem_spki,pem_pkcs8}_fuzz.cpp`.

**Interfaces:**
- Both bounds, per pair, equal: public key `raw` 32, `spki` 44; key pair `raw` 32, `pkcs8` 48 (83
  for the decode bound once PKCS#8 v2 is accepted); asserted by the test.
- Produces: value codecs for `x25519::public_key` (`raw` 32, `spki` 44) and
  `x25519::basic_keypair<B>` (`raw` 32 secret, `pkcs8` 48 secret); `formats_of` as Ed25519's
  public key and key pair; the members; `decode<x25519::public_key>(spki, ...)` gives the typed key.

- [ ] **Tests:** Wycheproof `x25519_asn_test.json` (its SPKI and PKCS#8 cases: valid ones decode
  and `agree` gives the file's shared secret, invalid ones `invalid_encoding`) and
  `x25519_pem_test.json` (through `pem(spki)` and `pem(pkcs8)`); RFC 7748 section 6.1's Alice key
  through `raw` and `pkcs8`, `agree` with Bob's gives the section's K; the common checks; the
  WebCrypto oracle (`deriveBits` agrees after a `pkcs8` round trip); a moved-from key pair
  `invalid_state`. First failure: `formats_x25519_sodium`, no `encode` on `x25519::public_key`.
- [ ] **Commit:** `crypto: X25519's formats over its typed keys; its old functions go`.

**Lanes:** the pattern's.

### Task 8: P-256's formats, the compressed point on every backend, DER

Model tier: most capable (new arithmetic on BearSSL, two backends). Covers tasks.md 2.5 and 2.9's
P-256 half; D5, D6, D7, R16, R34.

**Files:** modify `curves/p256.hpp` (`compressed()`, `curve_of_v`, members), `curves/p256/formats.hpp`,
`detail/p_curves.hpp` (the square root), `backends/bearssl.hpp` and `backends/openssl.hpp` (their
P-256 engines' decompression hooks), `test/p256_formats_bearssl_test.cpp`,
`test/p256_openssl_oracle_test.cpp`, `test/p256_webcrypto_oracle_test.cpp`,
`test/p256_wycheproof_bearssl_test.cpp` (DER through the format), `test/p256_keys_bearssl_test.cpp`
(compressed), `example/p256_key_formats.cpp`, `example/ecdsa_der.cpp`, `doc/p256.adoc`, the
message tests `der_short_name_removed_p256` (`p256::to_der` names nothing) and
`pkcs8_on_asynchronous_p256`, the fuzz targets
`p256_{raw,spki,pkcs8,der,pem_spki,pem_pkcs8}_fuzz.cpp`.

**Interfaces:**
- Produces:

```cpp
// curves::p256::basic_public_key<Backend>
[[nodiscard]] std::array<std::uint8_t, 33> compressed() const noexcept;   // 02 | 03 by y's parity, then x
// detail (p_curves.hpp), public data only, no backend:
template <class Family>
[[nodiscard]] bool p_curve_decompress(std::uint8_t prefix, std::span<std::uint8_t const, 32> x,
                                      std::span<std::uint8_t, 32> y) noexcept;  // false: x >= p or no root
```
  Both bounds, per pair, equal (the default forms decode the shorter compressed form too, within
  the same bound): `raw` 65, `raw(compressed)` 33, `raw(uncompressed)` 65, `spki` 91,
  `spki(compressed)` 59, `spki(uncompressed)` 91, key pair `raw` 32, `pkcs8` 138, signature `raw`
  64, `der` 72; asserted by the test.
  value codecs: `p256::basic_public_key<B>`: `raw_t<>` (65; decode 33 or 65), `raw_t<compressed_t>`
  (33), `raw_t<uncompressed_t>` (65), `spki_t<>` (91; decode 59 or 91), `spki_t<compressed_t>`
  (59), `spki_t<uncompressed_t>` (91); `forms_of` `form_list<default_form_t, compressed_t,
  uncompressed_t>` for `raw` and `spki`; key pair `raw_t<>` (32 secret), `pkcs8_t` (138 secret)
  for `B` with `!detail::asynchronous_backend_v<B>`, `refusal_reason_v<pkcs8_t, basic_keypair<B>>`
  `private_on_asynchronous` otherwise; `p256::ecdsa_signature`: `raw_t<>` (64), `der_t` (max 72,
  `encoded_size` from r and s: 6 + len(r) + len(s), each len the minimal big-endian length plus a
  leading zero when its top bit is set). The compressed SPKI is the 91-byte layout's
  AlgorithmIdentifier with `03 22 00` and the 33 bytes (59 in all; `detail::p256_spki_compressed_prefix`,
  26 bytes - the existing 26-byte prefix with the BIT STRING length `0x22` and the outer SEQUENCE
  length `0x39`).
  The square root: y = (x^3 - 3x + b)^((p + 1) / 4) mod p on fixed 32-byte limbs, y^2 checked
  against the right side (no root: false), then y negated when its parity differs from the prefix;
  the point then goes through `from_bytes`' validation. OpenSSL decompresses with
  `EC_POINT_oct2point` itself.

- [ ] **Tests:** `p256_formats_bearssl_test.cpp`: RFC 6979 A.2.5's key (`p256_data.hpp`) through
  every form, its `compressed()` equal to `uncompressed()`'s x with prefix `03` or `02` by y; the
  common checks; Wycheproof `ecdh_secp256r1_ecpoint_test.json`: every compressed public key decoded
  on BearSSL and OpenSSL gives the point the file's uncompressed cases hold, invalid ones
  `invalid_public_key`; Review Focus 2's four inputs; `ecdh_secp256r1_pem_test.json`'s public PEMs
  through `pem(spki)`; a PKCS#8 with `[0] parameters` (150 bytes) and one without `publicKey` (67)
  `invalid_encoding`; Review Focus 1 and 5 (an RSA SPKI PEM, 294 bytes of DER, from
  `ecdh_secp256r1_pem_test.json`'s neighbour file or generated by OpenSSL in the oracle test and
  kept in `test/data/rsa_public_key.pem`); DER: every case of `ecdsa_secp256r1_sha256_test.json`
  through `decode<ecdsa_signature>(der, ...)` gives the file's verdict on parse (a valid case's
  DER parses and re-encodes equal; a case flagged for BER or a leading zero `invalid_signature`),
  `encode(der, sig, span)` one byte short `codecs::error::output_too_small`, untouched; r = 0 and
  s = n `invalid_signature` (Review Focus 4). The OpenSSL oracle (native, both backends): keys,
  compressed points (`POINT_CONVERSION_COMPRESSED`), SPKIs, PKCS#8s and PEMs byte for byte. The
  WebCrypto oracle (Emscripten): `exportKey('raw'|'spki'|'pkcs8')` of a key imported from
  `crypto::encode(pkcs8, ...)`. A moved-from key pair `invalid_state`. Message
  `pkcs8_on_asynchronous_p256` with the stand-in asynchronous backend `async_p256_test.cpp`
  declares (`stand_in_async_backend`, `asynchronous_backend_v` true), moved by this task into
  `test/support/asynchronous_stand_in.hpp` and included by that test (D7's text). First failure: `p256_formats_bearssl`, no
  `compressed` on `basic_public_key`.
- [ ] **Commit:** `crypto: P-256's formats as codecs value codecs, the compressed point on every backend (a square root on BearSSL), the signature's raw and der; to_der, from_der and the size constants go`.

**Lanes:** the pattern's.

### Task 9: secp256k1's typed x-only public key

Model tier: most capable (libsecp256k1's x-only API, a type that must never be unset). Covers
tasks.md 2.6; owner decision 18, D12, R30.

**Files:** modify `curves/secp256k1.hpp` (the class, `tweaked_xonly_key`, `public_key::xonly()`,
the key pair's members, the free `verify` overloads, the free `tweak_xonly` removed),
`curves/secp256k1/musig.hpp` (`aggregate_key::xonly_public_key()`), `async.hpp` if it forwards
Schnorr; every caller (`test/{secp256k1_keys,secp256k1_xonly_tweak,timing_coverage_secp256k1,secp256k1_silent_payments,secp256k1_allocation,secp256k1_bip340,secp256k1_generate,secp256k1,synchronous_forms,secp256k1_musig,signing_curves}_test.cpp`,
`test/support/secp256k1_checks.hpp`, `test/constant_time/paths.hpp`,
`example/{musig_taproot,schnorr_sign,taproot_tweak,wallet_key,key_tweak,silent_payment}.cpp`,
`doc/{curves,secp256k1,wallets}.adoc`, `doc/tables/crypto.json`); create
`test/secp256k1_xonly_key_test.cpp`, `test/messages/{xonly_default_constructed,verify_schnorr_span_removed}/`.

**Interfaces:**
- Consumes: Task 2's `canonical`.
- Produces: design D12's declarations, verbatim, and:

```cpp
// curves::secp256k1::basic_keypair<Backend>
[[nodiscard]] boost::system::result<xonly_public_key> xonly_public_key() const noexcept;
[[nodiscard]] boost::system::result<int> xonly_parity() const noexcept;
// curves::secp256k1::public_key
[[nodiscard]] xonly_public_key xonly() const noexcept;
// curves::secp256k1::musig aggregate_key
[[nodiscard]] curves::secp256k1::xonly_public_key xonly_public_key() const noexcept;
// webcpp::crypto
template <class Backend = default_backend_t<families::secp256k1>, class Signature, class Input>
[[nodiscard]] boost::system::result<void> verify(signing_schemes::schnorr_t, verification_policies::canonical_t,
    Signature const&, Input const&, curves::secp256k1::xonly_public_key const&) noexcept;
template <> inline constexpr bool detail::verifies_with_v<curves::secp256k1::xonly_public_key, signing_schemes::schnorr_t> = true;
```
  A member and a free name `xonly_public_key` coexist in the key pair: the member returns the
  type spelled `::webcpp::crypto::curves::secp256k1::xonly_public_key` inside the class (the
  existing `public_key_type` pattern), with an alias `using xonly_public_key_type = ...;`.
  The class holds a `secp256k1_xonly_pubkey`; a private constructor from one, reached by
  `detail::secp256k1_access`.

- [ ] **Tests:** `secp256k1_xonly_key_test.cpp`: BIP340 `test-vectors.csv` (through
  `/third_party//bips`): each row's key by `from_bytes`, verdict by `key.verify(schnorr, canonical, sig, msg)`
  and by the free form; row 5 (a public key not on the curve) `invalid_public_key` at
  `from_bytes`; 31 and 33 bytes `invalid_public_key`; `<=>` of the rows' keys equals the order of
  their bytes (`std::ranges::lexicographical_compare`); BIP341 `wallet-test-vectors.json`, its 7
  `scriptPubKey` cases (TapTweak by `secp256k1_tagged_sha256`): `tweak_add` gives
  `tweakedPubkey`, `verify_tweak` succeeds and fails with the parity flipped, a tweak of 32 0xff
  `invalid_secret_key`; a key pair of an odd-y public key (search from `from_secret` of 0x01..
  until odd, in the test): `xonly_parity()` 1 and `xonly_public_key()` equal to
  `public_key()->xonly()`; a moved-from key pair `invalid_state` for both; MuSig2's
  `key_agg_vectors.json` valid cases' aggregate equals `expected` through `.bytes()`; the
  timing coverage gains every new function. Messages: `xonly_default_constructed`
  (`secp256k1::xonly_public_key k;` does not compile), `verify_schnorr_span_removed` (the span
  form names no overload). First failure: `secp256k1_xonly_key`, `xonly_public_key` is not a
  member of `curves::secp256k1`.
- [ ] **Steps 2 to 5** as the pattern (no fuzz target here: Task 10 adds `raw`'s). Commit:
  `crypto: secp256k1's x-only public key is a type: from_bytes, bytes, ordering, verify, tweak_add and verify_tweak; the key pair, the public key and MuSig2 give it; the free tweak_xonly and the span verify go`.

**Lanes:** the five local lanes, MSVC 14.3 and 14.5 x64 debug, arm64 timing set, constant-time.

### Task 10: secp256k1's formats

Model tier: standard. Covers tasks.md 2.7; D4, D5, D8.

**Files:** modify `curves/secp256k1.hpp` (`public_key::encoded<N>` renamed `serialized<N>`,
members, `curve_of_v` of `xonly_public_key`), `curves/secp256k1/formats.hpp`,
`test/secp256k1_formats_test.cpp`, `test/secp256k1_der_test.cpp`, `test/secp256k1_keys_test.cpp`,
the node `crypto` oracle under Emscripten (`test/secp256k1_node_oracle_test.cpp`, new, as the
P-256 WebCrypto oracle with node's `createPublicKey`, `createPrivateKey`, `export`),
`example/secp256k1_key_formats.cpp`, `doc/secp256k1.adoc`, messages
`xonly_into_public_key`, `der_on_recoverable`, `der_on_schnorr`, the fuzz targets
`secp256k1_{raw,spki,pkcs8,der,pem_spki,pem_pkcs8}_fuzz.cpp` and `secp256k1_xonly_raw_fuzz.cpp`.

**Interfaces:**
- Both bounds, per pair, equal: `raw` 65, `raw(compressed)` 33, `raw(uncompressed)` 65, `spki` 88,
  `spki(compressed)` 56, `spki(uncompressed)` 88, the x-only key's `raw` 32, key pair `raw` 32,
  `pkcs8` 135, `ecdsa_signature` `raw` 64 and `der` 72, `recoverable_signature` 65,
  `schnorr_signature` 64; `public_key`'s `raw(xonly)` is encode-only and states
  `max_encoded_size` 32 alone; asserted by the test.
- Produces: value codecs: `secp256k1::public_key`: `raw_t<>` (65; decode 33 or 65),
  `raw_t<compressed_t>` (33), `raw_t<uncompressed_t>` (65), `raw_t<xonly_t>` (32, encode only),
  `spki_t<>` (88; decode 56 or 88), `spki_t<compressed_t>` (56), `spki_t<uncompressed_t>` (88);
  `secp256k1::xonly_public_key`: `raw_t<>` and `raw_t<xonly_t>` (32); key pair `raw_t<>` (32
  secret), `pkcs8_t` (135 secret); `ecdsa_signature` `raw_t<>` (64), `der_t` (max 72, through
  `secp256k1_ecdsa_signature_serialize_der` and strict parsing, BIP66); `recoverable_signature`
  `raw_t<>` (65); `schnorr_signature` `raw_t<>` (64); `refusal_reason_v`:
  `<raw_t<xonly_t>, public_key>` for decode `xonly_into_public_key`, `<der_t, schnorr_signature>`
  `no_der_ed25519_bip340`, `<der_t, recoverable_signature>` `no_der_recoverable`.

- [ ] **Tests:** `secp256k1_formats_test.cpp`: the generator point's key (secret 1) through every
  form, `spki` now 88 bytes by default (secp256k1's default change, R1) and a stored compressed
  SPKI (56) still decoding; the common checks; Wycheproof `ecdsa_secp256k1_sha256_test.json`'s
  keys through `raw` and `spki`; a Nostr key of BIP340's row 0 through
  `decode<xonly_public_key>(raw(xonly), ...)` and back by `encode(raw, key)`;
  `encode(raw(xonly), public_key)` equals `public_key.xonly().bytes()`; DER: every case of
  `ecdsa_secp256k1_sha256_bitcoin_test.json` through `decode<ecdsa_signature>(der, ...)` (the
  file's BIP66 verdicts), a short span `output_too_small`, r = 0 `invalid_signature`; a moved-from
  key pair `invalid_state`. The node oracle (Emscripten): node's SPKI and PKCS#8 exports of a key
  imported from crypto's PKCS#8 equal crypto's bytes. Messages as listed. First failure:
  `secp256k1_formats`, no `encode` on `public_key`.
- [ ] **Commit:** `crypto: secp256k1's formats as codecs value codecs, uncompressed by default, the x-only key's raw, DER on the ECDSA signature; encode_spki and the size constants go`.

**Lanes:** the pattern's.

---

### Task 11: PEM's old home removed, the asynchronous stand-in

Model tier: standard. Covers tasks.md 2.8 and 2.9; D7, D8, R23.

**Files:**
- Delete (libs/crypto): `include/webcpp/crypto/pem.hpp`, `test/pem_mock_test.cpp`,
  `test/messages/pem_default_not_linked/`, its `test/msvc/` twin if any.
- Modify: `include/webcpp/crypto.hpp` (no `pem.hpp`; `formats.hpp` included),
  `doc/tables/crypto.json` (the family `pem`, its backend cells, its default and its message
  removed), then the generator rerun (`detail/capabilities.hpp`, `detail/defaults.hpp`,
  `build.jam`'s `pem-default`, `test/capabilities_test.cpp`, `doc/generated/*`, `doc/llms.txt`),
  `test/Jamfile`, `test/convenience_header_test.cpp`, `doc/backends.adoc`,
  `doc/choosing_backend.adoc`, `meta/include-boundaries.json`.
- Modify (superproject): delete `tools/test/fixtures/crypto_jamfiles/pem_default/` and
  `pem_default_not_linked_on_emscripten/`; their entries in the fixtures' list.
- Create: `test/formats_asynchronous_test.cpp` (compile-time checks over every curve with the
  stand-in backend), `test/messages/{pkcs8_on_asynchronous_ed25519,raw_on_asynchronous_x25519}/`.

**Interfaces:**
- Consumes: Tasks 6 to 10.
- Produces: nothing new; `families::pem` and `crypto::pem` gone.

- [ ] **Step 1: Write the failing tests.** `formats_asynchronous_test.cpp`: for each curve's key
  pair on `test/support/asynchronous_stand_in.hpp`'s backend (Task 8), `!codecs::encodable<K, formats::pkcs8_t>`,
  `!codecs::encodable<K, formats::raw_t<>>`, and the public key's `spki` encodable; the two
  messages (D7's text). `convenience_header_test.cpp`: `<webcpp/crypto.hpp>` gives
  `crypto::formats::pem` and no `crypto::pem::armour` (a `requires` probe).
- [ ] **Step 2: Run, expect failure:** `convenience_header`'s probe finds `crypto::pem::armour`.
- [ ] **Step 3: Delete and regenerate** as listed.
- [ ] **Step 4: Run.** The five local lanes over `libs/crypto/test libs/crypto/example`; the
  generator's check; `python3 tools/test/crypto_jamfiles_test.py` and
  `crypto_jamfiles_format_test.py`; MSVC 14.3 and 14.5 x64 debug over `libs/crypto/test`.
- [ ] **Step 5: Commit, lint.** crypto: `crypto: crypto::pem, pem.hpp and the family pem go, codecs' armor being PEM; the private formats refused on an asynchronous backend, checked on every curve`; superproject: `tools: the crypto fixtures of the pem family go`. Lint step.

**Lanes:** the five local lanes, MSVC 14.3 and 14.5 x64 debug.

---

### Task 12: The guide

Model tier: standard. Covers tasks.md 3.1.

**Files:** modify (libs/crypto) `doc/formats.adoc` (rewritten: the four forms, the table
generated from `detail::all_formats` through `crypto.json`'s new `formats` section, the point
forms, PEM over codecs' armor and the in-place decode, codecs' tokens and results, the before and
after of design "Before and after", the deferred JWK's chain), `doc/everyday.adoc`,
`doc/curves.adoc` (signing schemes and policies: D9's table; low S; the x-only key),
`doc/errors.adoc` (D13's categories), `doc/p2p.adoc` (Trystero's `low_s_only`, Nostr's x-only
key), `doc/wallets.adoc` (taproot through `tweak_add`, `verify_tweak`; WIF and addresses through
hash's `base58_with_checksum`), `doc/tables/generate.py` and `generate_test.py` (the formats
table: a row per type of D4 from a `formats` list in `crypto.json` that the generator checks
against `detail::all_formats` by compiling `test/formats_table_test.cpp`, which prints the list),
`doc/tables/crypto.json`, the changelog's source entry as crypto's `AGENTS.md` names it (never a
`CHANGELOG.md`); then the generator.

- [ ] **Step 1: Write the failing test:** `generate_test.py` gains the formats table's test
  (a `crypto.json` with a format missing from the compiled list fails with its name).
- [ ] **Step 2: Run** `python3 libs/crypto/doc/tables/generate_test.py`: fails.
- [ ] **Step 3: Write** the generator's table and the pages.
- [ ] **Step 4: Run** `B2 libs/crypto/doc doc` (the doc build runs `generate.py --check`),
  `python3 tools/doc/doc-check.py` over crypto's pages, the five local lanes over
  `libs/crypto/test//formats_table libs/crypto/example`. Expected: pass; every example's
  `.expected` matches.
- [ ] **Step 5: Commit, lint.** `crypto: the guide's formats, signing and x-only chapters on the new names, the formats table generated from the one list`. Lint step.

**Lanes:** the doc build and the five local lanes over the examples.

### Task 13: The superproject

Model tier: fast. Covers tasks.md 3.2.

**Files (superproject):** `CODING-GUIDELINES.md` (chapter 17's crypto state: on codecs; the
roadmap's crypto line; chapter 19's sizes only from the sizes lane's release build, if they
changed), `.gitmodules` unchanged, the gitlinks of `libs/crypto` and `libs/hash`.

- [ ] Run the sizes lane at `variant=release` (`B2 toolset=clang variant=release libs/crypto/test/sizes`)
  and `generate.py --sizes` if chapter 19 cites a crypto size that changed; commit crypto's
  `doc/tables/sizes.json` if it did.
- [ ] Commit the guidelines (`guidelines: crypto's formats on codecs, its policies and its x-only key`)
  and the gitlinks (`libs/crypto: the gitlink at the formats change (<sha>)`,
  `libs/hash: the gitlink at base58_with_checksum (<sha>)`). Lint step over the guidelines.

**Lanes:** the sizes lane (release) if a size changed.

### Task 14: The delivery (a checklist the controller runs)

Model tier: the controller; the final review by the most capable model.

- [ ] Every repository: `git fetch origin`; if `origin/main` moved (crypto, hash, superproject,
  proposals), merge it into the branch (never rebase), re-run the lanes it touches, commit.
- [ ] Commit everything; `$W/formats/refresh-tree.sh`.
- [ ] Lanes, each from scratch, one build directory each, through heavy.sh, over
  `libs/crypto/test libs/crypto/example libs/crypto/test/fuzz libs/hash/test libs/hash/example`:

```bash
B2="env -u CPATH -u CPLUS_INCLUDE_PATH -u C_INCLUDE_PATH b2 --user-config=.local/user-config.jam"
H="$W/heavy.sh formats"; T="libs/crypto/test libs/crypto/example libs/crypto/test/fuzz libs/hash/test libs/hash/example"
$H $B2 -a --dump-tests --build-dir=bin/lane-clang --out-xml=clang.formats.xml toolset=clang $T
$H $B2 -a --dump-tests --build-dir=bin/lane-gcc-15 --out-xml=gcc-15.formats.xml toolset=gcc-15 $T
$H $B2 -a --dump-tests --build-dir=bin/lane-wasip2 --out-xml=wasip2.formats.xml toolset=clang-wasip2 testing.launcher=tools/boost/asio-wasip2/run.sh $T
$H $B2 -a --dump-tests --build-dir=bin/lane-wasip3 --out-xml=wasip3.formats.xml toolset=clang-wasip3 testing.launcher=tools/boost/asio-wasip3/run.sh $T
$H $B2 -a --dump-tests --build-dir=bin/lane-emscripten --out-xml=emscripten.formats.xml toolset=emscripten $T
```
  (wasip2 and wasip3 with `WEBCPP_WASIP2_TEST_TIMEOUT=1800 WEBCPP_WASIP3_TEST_TIMEOUT=1800`);
  every test with its `_no_exceptions` twin.
- [ ] The own lanes: `$H $W/formats/ct-run/linux.sh crypto constant-time`,
  `$H $W/formats/ct-run/linux.sh crypto fuzz` (they hold hash's Base58Check path and target too);
  crypto's `c-suites` lane as its Jamfile names it;
  natively on this Mac the dudect programs.
- [ ] MSVC on the VM, the essential set: `run-lane.sh 14.3` and `14.5`, x64 debug, over
  `libs/crypto/test libs/crypto/example libs/hash/test`; `14.5 --arch arm64` debug over the
  timing set and `libs/hash/test//timing`. Each `summarize.sh`: `new failures:` empty.
- [ ] Docs and tools: `$B2 doc`; `generate.py --check`; `generate_test.py`;
  `python3 tools/test/crypto_jamfiles_test.py`, `crypto_jamfiles_format_test.py`,
  `hash_jamfiles_test.py`, `third_party_test.py`, `doc_test.py`; `python3 tools/ci/matrix_test.py`.
- [ ] The report: `python3 tools/report/report.py` over the XML files, every cell green.
- [ ] Lints: macOS full `$H tools/lint/lint.sh --clang-format .local/wasi-sdk/bin/clang-format --clang-tidy .local/wasi-sdk/bin/clang-tidy`;
  Linux full `$H $W/linux-lint/run.sh --full $W/formats/lane-tree`. Clean.
- [ ] The final whole-branch review (most capable model) over crypto, hash and the superproject;
  fixes in their own commits; the lanes a fix touches re-run (scoped), then the final head's lanes
  above again if a fix touched a header.
- [ ] The proposals: this change's and hash's `tasks.md` ticked, `.openspec.yaml` status
  `implementing` with `implementation:` the repositories, design and spec true to the build,
  `reference/STATUS.md` dated; `python3 tools/proposals.py readme` and `check` (0 problems);
  OpenSpec 1.10.0's `openspec validate --all --strict` in `libraries/crypto` and `libraries/hash`.
- [ ] Pull requests, in merge order: hash (`hash/base58-with-checksum`), crypto
  (`crypto/formats`), the superproject (both gitlinks at the merged `main`s, the fixtures, the
  guidelines), then the proposals; each merged with a merge commit by the stream under the
  owner's autopilot instruction; no CI gates them; one CI at the end on the superproject's `main`,
  every job green, and its failures fixed in follow-up commits on `main`'s branches as the
  autopilot rule says.
- [ ] HANDBACK: `$W/formats/HANDBACK.md` with the merged SHAs, the lanes' results, the findings
  of the final review and their fixes, the owner's Q1 if still open, and a message for the
  trystero-027 stream: the new names (`signing_schemes`, `verification_policies::low_s_only` for
  its peers' P-256 signatures, `signature.low_s()`, `formats::raw` for its keys) its phase 3
  adapts to (tasks.md 3.4).

## Self-review (the planner's)

- Spec coverage: the vocabulary (Task 1), policies (Task 2), low S (Task 3), the x-only key
  (Task 9), tags and list (Task 4), codecs registration and the four forms (Tasks 4, 6 to 10),
  valid pairs and diagnostics (Tasks 4, 6 to 11), DER (Tasks 8, 10), PEM over the armor (Tasks 4,
  6 to 8, 11), fuzzing (Tasks 5 to 10), the modified requirements (Tasks 2, 3, 6 to 10), the hash
  side (H1, H2). No requirement without a task.
- Names checked against crypto's `main` (`origin/main` at the plan's writing, 7b2c776):
  `from_secret`, `from_bytes`, `from_coordinates`, `secret()`, `public_key()`,
  `basic_signature<Tag, Size>`, `signature_access`, `detail::p_curve_low_s`,
  `detail::secp256k1_parse_compact`, `tweaked_xonly_key`, `basic_keypair::tweak_xonly`,
  `curves::ed25519::strict_t`, `families::pem`, `pem-default`, and against codecs at bb8d0f6:
  `value_codec`'s members, `armor_t`'s `operator()(std::string_view)` and `label()`,
  `over`'s `outer` and `inner`, `basic_base58`, `base58_checksum`.
