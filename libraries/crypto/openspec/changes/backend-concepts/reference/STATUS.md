# webcpp::crypto backend-concepts: where the implementation stands

2026-12-05: tasks 1.1, 1.2, 2.1, 2.2 and 2.3 built and reviewed clean, on the primitives change's
head; `origin/main` (primitives merged) merged into the three branches before 3.1, the full lanes
green on the merged head; 3.1, 3.2 and 4.1 built and reviewed clean; `origin/main` merged again
for 4.2; the final whole-branch review clean after two fix rounds; 4.2's final lanes green on
crypto `4ad34c8` / superproject `03a2fbd`; the pull requests' CI green (webcpporg/crypto#31,
webcpporg/webcpp#71, webcpporg/proposals#44), the merge the coordinator's.

## The bases

| Repository | Branch | Base |
| --- | --- | --- |
| webcpporg/crypto | `crypto/backend-concepts` | `c638dbf` (primitives, `crypto/primitives`); `origin/main` merged at `96c2f82` |
| webcpporg/webcpp | `backend-concepts` | `34ea790` (primitives' superproject); `origin/main` merged at `ec4af9b` |
| webcpporg/proposals | `crypto/backend-concepts` | `origin/main`, with this change's text from `629bfb3` (the device-backends planning branch, the newest); `origin/main` merged at `91cfe2a` |

## Rulings made while building

- **The plan's text is the device-backends planning branch's (`629bfb3`)**: the newest, carrying
  browser-backend's and device-backends' amendments to D3 and D6; `origin/main` has the 2026-11-23
  text without them. Cost if wrong: two amendment notes to drop.
- **`stream_cipher` and `authenticator` join D4** (the primitives change's 7.4 note), with the
  engines' operations as built. Cost: none.
- **`gcm_incremental_open` is not a concept of its own**: the incremental open is GCM's `start`,
  `run` and `check`, which `gcm` already requires. Cost: none.
- **No `base64` concept**: base64 moved to webcpp::codecs and the PEM engine is gone; R4's
  `base64_engine` is not built. Cost if wrong: one concept to add if crypto takes an encoding
  engine back.
- **The `box` concept names the sizes as constants** (24-byte nonce, 16-byte tag): the box family
  types are tags without sizes. Cost: none.
- **Task 1.1's "message tests for a missing operation" are a run test of stand-ins**: a compiler's
  concept-failure notes differ between Clang, GCC and MSVC versions, so `-verify` on them would
  pin one compiler's wording; `backend_concepts_symmetric_test` and `backend_concepts_boxes_test`
  prove each requirement with a stand-in that lacks it. The plain-words messages are task 3.2's, which name the capability.
  Cost if wrong: message tests to add in 3.2.
- **1.1-I2: `block_cipher` and `gcm` take no `KeySize`** (D4 wrote `block_cipher<E, KeySize>`,
  `gcm<E, KeySize>`): `init` takes the key as a dynamic span the public type has sized, so no
  expression of the concept could check a key size; the engine is one class per key size and the
  tests assert the concept for each (16, 24, 32). Cost if wrong: a `key_size` member on every block
  and GCM engine, and the parameter back.
- **1.1-M1: `box` takes no family**: both families share the sizes and their types are tags without
  them, so a `Family` parameter would be unchecked. Cost: none.
- **1.1-M2: kx and the sealed box follow the engines' names** (`seed_keypair`, `client`, `server`,
  the four-argument `open`), not D4's (`derive_from_seed`, `client_session_keys`,
  `server_session_keys`, `open(recipient, sealed, out)`): the concepts are written against the real
  engines (D1). Cost if wrong: renaming three engine functions in task 2.1.
- **1.1-I1: every requirement has a negative stand-in**: `test/support/backend_stand_in.hpp` makes a
  stand-in a class template over a defect (one operation missing, not noexcept or of another
  result; one parameter of another size or type), and `rejects_every_defect` and
  `rejects_every_shape` assert the concept refuses each. A by-value counter of any integer type
  converts, wider or narrower, so `stream_cipher` checks only that the family's `counter_type`
  converts to the engine's; the width is the family's, pinned by the public type.
  Cost: none.
- **1.1-M7: D5's diagnostic is task 3.2's**: tasks.md 3.2 now owns a message test of the
  diagnostic naming the concept and the missing operation.
- **1.1-M10: BearSSL's refusing `block_engine` already satisfies `block_cipher`** (its templated
  members have explicit return types, and the requires-expression never instantiates the refusal's
  body), so task 3.1's specialization marker (R7) is load-bearing, not a convenience; 3.1 adds a
  test that `block_engine<bearssl, N>` carries no marker. The `Engine::state&` without `typename`
  in requires parameters needs the MSVC 14.3/14.5 run before delivery.
- **1.2: the key concepts live in one header per curve** (`ed25519.hpp`, `x25519.hpp`,
  `p256.hpp`) over the shared `keys.hpp` (`key_import`, `key_generate`, `key_public`,
  `key_export`), with the same operation names on every curve: `import_secret`, `generate`,
  `public_key`, `export_secret`. `public_key` and `export_secret` return `result<void>`: an opaque
  key's backend may fail or refuse at run time. Cost: none.
- **1.2: the key engines are reshaped in task 2.1, not now**: P-256's `public_point` and `scalar`
  become `public_key` and `export_secret` and it gains `move`; Ed25519's `seed_keypair` and `seed`
  become `import_secret` and `export_secret`, its `public_key` returns `result<void>` and it gains
  `move`; X25519's stateless `base` and `agree` become a state-based engine (`import_secret`,
  `generate`, `public_key`, `export_secret`, `agree(state, peer, out)`), which the opaque key of
  D3 needs. Until then the test asserts the shipped engines whose shape already matches
  (Ed25519's verifying and Ed25519ph on libsodium; P-256's points, verifying and DER on BearSSL).
  Cost if wrong: none, the rename is the plan's 2.1.
- **1.2: a use concept requires a `stateful_engine`** (a key engine has `move` and `reset`), but
  Ed25519ph's hashing state, which holds no secret and no handle, needs no `move`. Cost: none.
- **1.2: the asynchronous concepts take the executor and token types as parameters** and constrain
  neither noexcept nor the result (both the token's `async_result`), so `asynchronous.hpp` needs no
  asio include; the test shows each operation's absence and a wrong executor type are refused; a
  real asynchronous engine is asserted in task 2.3's opaque backend. Cost: none.
- **1.2: `entropy_source` is a concept over a type with a static `fill`**; today's source is the
  free function `fill_from_system`, which task 2.1 wraps in `detail::system_entropy` and asserts.
  Cost: one small struct.
- **1.2: every curve size is a named constant** in its header (`ed25519_signature_size`,
  `p256_point_size`, ...); `x25519_key_size` moved from `boxes.hpp` to `x25519.hpp`, which
  `boxes.hpp` includes. Cost: none.
- **1.2: `p256_point` has `valid_point` and `decompress`, no `compress`** (D4 listed validate,
  compress, decompress): compressing is the parity of y in a prefix byte, which the public type
  does on bytes it has, with no backend call. Cost if wrong: one operation to add.
- **2.1: the formats engines dissolve into `detail::rfc8410`**: RFC 8410's SubjectPublicKeyInfo
  and PKCS#8 for Ed25519 and X25519 are a fixed prefix and the 32-byte key, so encoding and
  decoding need no backend; the SPKI codecs lose their `Backend` parameter, and PKCS#8's encoding
  reads the secret through the key engine's `export_secret`, so a backend that refuses export
  refuses PKCS#8 too (D6's export trait). `ed25519_formats_engine` and `x25519_formats_engine` and
  their refusals are gone. Cost: none.
- **2.1: X25519's engine is state-based**: `x25519_state<Name, Backend>` holds the key (libsodium's
  `secret_key`), and the key pair calls `import_secret`, `public_key`, `export_secret`,
  `agree(state, peer, out)`, `move` and `reset`. `x25519_access::secret_bytes`, which crypto_kx
  and crypto_box read, reads `state_.secret_key`: those constructions are libsodium's alone, whose
  state holds the bytes. Cost if wrong: kx and box read through `export_secret` instead.
- **2.1: an engine's `move` copies the state, then wipes the source**; a key pair's move
  constructor is the engine's `move`, its move assignment `reset` then `move`, and its destructor
  `reset`, on every curve. Cost: none.
- **2.1: a crypto_kx key pair on a backend without crypto_kx holds no X25519 key pair**: X25519's
  special members now call its engine, whose refusal would follow kx's own (ruling C22 wants the
  one message), so the refused key pair holds an empty placeholder. Cost: none.
- **2.1: the shipped backends have no engine `generate`**: a key is still drawn from
  `random_device` and imported (`import_secret`), the entropy policy of one source and no backend
  generator; a backend's own generation is task 2.3's (R3), for a backend that keeps its keys.
  Cost: none.
- **2.1: the sized symmetric families live in `detail/families.hpp`** (ChaCha20-Poly1305 and its
  two variants, ChaCha20, Poly1305, both secret boxes), which their public headers include: a
  backend header includes none of those, and D5's assertions read the families' sizes. The names
  and the public headers are unchanged. Cost: none.
- **2.1: `detail::system_entropy`** wraps `fill_from_system` as an `entropy_source`, asserted in
  `detail/entropy.hpp`; `random_device::fill` draws through it. The concept's contract names
  `errc::not_supported` beside `entropy_unavailable` (an Emscripten audio worklet has no source).
  Cost: none.
- **2.1 review: a public key's RFC 8410 formats are a row of their own, on no backend**
  (`ed25519_public_formats`, `x25519_public_formats` in `crypto.json`), beside the key pair's
  formats on libsodium; `generate.py` names no default for an operation that runs on no backend,
  and `rfc8410_no_backend` links none and round-trips both SPKIs (review M1, M2). Cost: none.
- **2.1 review: `x25519_access::secret_bytes` refuses a backend whose state lacks `secret_key`**
  by name (`x25519_state_holds_secret_key`), so a kx or box key pair of another backend stops with
  that sentence, not a member-access error (review M3). Cost: none.
- **2.1 review: libsodium's header includes each concept header in the section that asserts it**
  (review M4). Cost: none.
- **2.1 lint: the `<windows.h>` max-macro parentheses in `counter_overflows` (primitives' code,
  unchanged on main) carry the suppression with its reason, as `random_device` does**, and
  `system_entropy`'s Doc Comment names no entropy API (the lint's clock, disk and network rule).
  Cost: none.
- **2.2: one specialization per tag of `detail::backend::secp256k1_capabilities`** (key, point,
  ecdsa, schnorr, recoverable, ecdh, tweak, ellswift, musig, silent_payments), the curve's headers
  reaching them through `secp256k1_engine_of<Capability>`, fixed to `backends::secp256k1`: the curve
  has one backend, so its public types take no backend parameter (D8 moves the calls, not the API).
  D8's import, generate, public and export are one `key` engine, as every other curve's key engine
  is. Cost if wrong: a backend parameter on the curve's types when a second backend comes.
- **2.2: the engines name their native types** (`key_state`, `point`, `xonly_point`, MuSig2's
  caches, nonces, sessions and signatures, silent payments' recipients, summaries and found
  outputs), and the public layer holds them: the opaque classes keep their layout, the curve's
  headers reach libsecp256k1 only through `backends/secp256k1.hpp` and call none of its functions. The backend header
  asserts every engine reads the `key` engine's state and holds the `point` engine's types. Cost:
  none.
- **2.2: the context's storage stays in the public layer**: `secp256k1_import` requires
  `context_size`, `valid_secret` and `start(state, storage, seed)`, the key pair allocating
  `context_size()` bytes from its memory resource and the engine creating the context in them, so
  that the memory option and the no-allocation test are unchanged and no engine allocates (D8). The
  engine's `reset` wipes and destroys, the key pair returns the storage. Cost: none.
- **2.2: the use engines read a `key_state const&`**, the key pair's context and keypair together;
  only the tweak engine's `key_xonly_add` writes one. Cost: none.
- **2.2: concepts beyond D4's list**: `secp256k1_point` (parse, serialize, compare, x-only), and
  `secp256k1_ecdsa_forms` (compact validity, low S, DER), which the formats header and the verifier
  policies need; `secp256k1_import`'s context functions. Cost if wrong: two concepts to fold.
- **2.2: pointer arrays are spans of the C API's pointer type**: silent payments' outputs and
  found outputs are `span<T*>`, as libsecp256k1 takes `T**`; the rest are `span<T const* const>`.
  Cost: none.
- **2.2: `recover` returns the key of any S**: refusing a high S is the caller's, as
  libsecp256k1's own recovery leaves it; the public function still refuses one first. Cost: none.
- **2.2 review: the secp256k1 engines check what libsecp256k1 would misread** (M2): ECDSA's
  `sign` refuses extra entropy of a size other than 0 or 32 (`backend_failure`), `from_der` an
  empty view, as `recover` refuses an id above 3; the public functions refuse all three first, so
  no public behaviour changes. The scan runs the self test again (M3). Cost: none.
- **2.3: `generate()` asks the engine first on every curve with a generate concept** (Ed25519,
  X25519, P-256): a private `generated()` calls the engine's `generate` when it satisfies
  `*_generate`, else draws from `random_device` and imports, as before (R3). The shipped backends
  have no `generate`, so their path is unchanged. secp256k1 has one backend and no generate: R3
  is not wired there. Cost if wrong: one branch on secp256k1 when a backend draws its keys.
- **2.3: the asynchronous engine reaches a key pair's work through `detail::async_access`**,
  already every key pair's friend: `generated<Keypair>()`, `agreed(key_pair, peer)` and P-256's
  `signed_digest(key_pair, digest)`, each the synchronous member's work without its guard and its
  refusal on a backend that completes by itself (P-256's and X25519's `agree` now call a private
  `agreed`). Part B's engine needs the same doors. Cost if wrong: the doors change with part B.
- **2.3: the opaque backend's keys are BearSSL's and libsodium's states in its table**, so that
  its signatures and agreements are checked against the shipped backends; it draws the key
  itself. The handle is a slot index; the table has eight slots per curve and is not thread-safe
  (one test drives it). Its asynchronous form runs the same engines and posts through
  `complete_by_post`. Cost: none.
- **3.1: the specialisation marker is a variable template beside the engine**,
  `detail::specialized_engine_v<Engine>`, not D5's member `is_specialization`: the reverse check
  asks it of every capability's engine on every shipped backend, a family's refusing primary
  among them, and reading a member instantiates the class, whose body is the refusal, which would
  stop the check's own build. The variable template's specialisations never instantiate the
  engine. Each backend header states its markers after its D5 assertions; BearSSL's refusing
  `block_engine` has none, and a mutation that gives it one fails `capabilities_test` (its
  templated members meet `block_cipher`, ruling 1.1-M10). Cost: none.
- **3.1: one tag per capability, in `crypto::capabilities`**: the key capabilities keep the
  catalogue's names (`p256_export`, `ed25519_to_x25519`, ...), P-256's DER is `p256_ecdsa_der`
  (the concept `ecdsa_der`), and a family whose one capability is a concept other families share
  (`aead`, `authenticated_box`, `box`, `block_cipher`, `stream_cipher`, `authenticator`) names its
  tag after itself (`capabilities::chacha20_poly1305`, `capabilities::aes_block`), so that
  `supports_capability_v` answers one family's cell. Cost: none.
- **3.1: a capability's kind decides what `supports_v` counts** (R8): `import`, `generate`,
  `public`, `export` (Ed25519's `ed25519_to_x25519` among them, ruling 1.2-M1), `use`, which
  `supports_v` counts, and `auxiliary`, operations on public values the types need that are no
  algorithm's use: P-256's `p256_point` and `p256_ecdsa_der`, secp256k1's `point`, its ECDSA
  signature forms and its tweaks. secp256k1's uses are ECDSA and Schnorr signing and verifying,
  recoverable signatures and ECDH; ElligatorSwift, MuSig2 and silent payments are families of
  their own, each its one use. The generator refuses a cell that lacks a use of one of its
  family's algorithms; P-256's digest and message forms stand for each other (`either`), so either
  counts (ruling 1.2-I2). A capability of several engines (GCM's and the block cipher's three key
  sizes) is present exactly where all of them meet it. Cost if wrong: a kind changed in
  `crypto.json`.
- **3.1: the secret-key traits are generated into `detail` and read by `crypto::`** in
  `supports.hpp`, the header of `supports_v` (device-backends' D1 names `<webcpp/crypto/capabilities.hpp>`,
  which crypto does not have; that change moves them if it keeps the name), from a backend row's
  `exports_secret_keys` and `imports_secret_keys`, true unless the row says false; a type that is
  no backend of the table, the test-only opaque backend among them, has both false. The generator
  refuses a row whose cells contradict its traits, and one that imports nothing and does not
  generate a family's keys (device-backends' D1 check, taken here). `capabilities_test` checks
  them against the engines: a backend whose trait is false has no engine meeting an export (or
  import) concept; one whose trait is true has a family's exports wherever it has its import, and
  its import wherever it has its public key. Cost: none.
- **3.1: the two-way check is a fold over `detail::shipped_backends`** (a `backend_list` of the
  five tags): one class per backend whose assertions compare, on a backend the target links, each
  capability's count of engines that are marked and meet the concept with its cell. A dropped cell
  (BearSSL's `p256_export`) and a marker on a refusal (BearSSL's `block_engine`) each fail it, by
  mutation. The cells the engines gave: BearSSL's P-256 without `p256_generate` and the message
  forms, libsodium's Ed25519 and X25519 and libsecp256k1's keys without `*_generate`.
  `supports_header_free` asks `supports_v`, `supports_capability_v` and the traits with no backend
  header and no library. Cost: none.
- **3.1 review: a public tag's comment speaks a program's terms** (review 3.1 I1, D10): each
  capability carries a `text` in `crypto.json` (`p256_export`: "`secret()`, `pkcs8` and the
  private PEM of a P-256 key pair"), which its tag's comment says; the concept it names is the
  generated test's alone, and the generator refuses a capability without a text or one naming
  `detail::`. Cost: none.
- **3.1 review: a cell has its uses in one form** (review 3.1 M1): a capability that may stand for
  another (`either`) names its `form` (P-256's `digest`, `message`), partners two forms; the
  generator refuses a cell in which no one form has every use (signing a digest and verifying a
  message alone), which `supports_v` would otherwise count. Cost: none.
- **3.1 review: entropy and the asynchronous concepts have no tag yet** (review 3.1 M3): the
  capabilities are those of the shipped backends; `entropy_source` and `async_*` get their tags and
  cells with the first backend of the table that has them, part B's browser backend; the test-only
  opaque backend is outside the table (R6). `crypto.json`'s comment says the same. Cost: none.
- **3.1 review: generate_test's capability cases did not run** (found folding review 3.1): task
  3.1's six cases were defined and not listed in `CASES`; they are listed, and generate_test now
  refuses a case it defines and does not list. `supports_header_free` asks a public type,
  `ciphers::aes256_gcm`, and generate.py checks that its guards name every tag of `backends`
  (review 3.1 M5). Cost: none.
- **3.1: `llms.txt` was stale after task 2.3** (its `generate()` comments): regenerated in a commit
  of its own; every task now runs `generate.py --check` with its lanes. Cost: none.
- **3.2: an assertion speaks only to a marked engine**: each member asserts its capability under
  `if constexpr (detail::specialized_engine_v<engine>)`, and calls the engine in an `if constexpr`
  branch that `detail::capability_usable_v` opens, so a refused member adds no error of its own. A
  family's primary engine is unmarked: its generated refusal speaks, as D9 orders. A test's
  unmarked stand-in is taken at its word, as task 3.1's two-way check takes it. No class-scope
  constant asks a concept: it would instantiate a refusing primary wherever the class is named
  (`supports_v` among them). Cost: none.
- **3.2: the capability is asserted alone, not inside `||`**: clang explains a failed concept (its
  notes name the concept and the operation the engine lacks, D5's diagnostic) only for a bare
  concept-id; under `!marked || concept` it prints the expression and stops. Hence the
  `if constexpr` guard above, and one `if constexpr` per family in the helpers of the families
  that share an engine template (`aead_capability_checked`, `secretbox_capability_checked`,
  `box_capability_checked`). Cost: none.
- **3.2: a message says "this backend"**: a `static_assert` message is a literal in C++20 and
  cannot name its template argument; the compiler's instantiation notes name the backend and the
  member. Every message names a capability by its public tag, `crypto::capabilities::p256_point`,
  `crypto::capabilities::chacha20`, curves and families alike, and a secret-key trait as
  `crypto::imports_secret_keys_v` (review 3.2 M6). Cost: none.
- **3.2: the symmetric families and the boxes ask one helper per family**
  (`gcm_capability_checked`, `stream_capability_checked`, `poly1305_capability_checked`, ...,
  beside each family's primary engine), from every public member that calls the engine:
  `from_key`, `seal`, `open`, the incremental members of GCM, `encrypt` and `decrypt` of AES's
  block, `apply_keystream`, Poly1305's `compute`, `from_keys`, crypto_kx's `derive_from_seed` and
  `session`. Moves and the destructor call `move` and `reset`, which every capability requires
  (`stateful_engine`), and assert nothing. Cost: none.
- **3.2: the secret-key traits are asked first, each by its own message, then the capability**
  (D3's and D6's amendments, 1.2-M2): `detail::secret_keys_enter_v<Engine, Backend>` and
  `detail::secret_keys_leave_v` (`detail/secret_keys.hpp`) read the backend's
  `imports_secret_keys_v` and `exports_secret_keys_v` for a marked engine and are true otherwise;
  the capability's assertion is conditioned on the trait holding, so one message speaks. An
  Ed25519 key pair's `to_x25519()` asks the export trait (1.2-M1); `generate()` without a
  backend's own generation asks the import trait and `*_import` ("neither *_generate nor
  *_import"); `async_from_secret` on a backend that completes by itself asks the import trait
  before its engine's `async_import_secret`. Message tests `opaque_keys_kept` and
  `opaque_async_from_secret` show the order: the trait's errors alone. Cost: none.
- **3.2: a key pair's private formats are refused for a kept key first** (D3's amendment, the
  formats change's D7): `*_private_formats_v` is false where a marked engine's secret neither
  enters nor leaves the backend, and the new `refusal_reason::private_kept_raw` (`raw`) and
  `private_kept_pkcs8` (`pkcs8` and `pem(pkcs8)`) name the two traits, each format with a sentence
  a test can tell apart (review 3.2 M1); they speak before `private_on_asynchronous`, WebCrypto's
  reason, on a backend that is both (the opaque backend's asynchronous form). One reason covers both
  directions, as the formats' reasons do: a backend that takes keys and gives none, or the reverse,
  has no private format, since encoding and decoding are one pair. Cost if wrong: one reason per
  direction.
- **3.2: P-256's sign and verify of a message take the engine's message form when it has one**
  (1.2-I2, review 3.2 I1, the coordinator's ruling): `sign_message` and `verify_message` when the
  engine has `p256_ecdsa_message_signing` or `_verifying`, else the message's SHA-256 on the digest
  form; the signature is made low S either way, and the policy is checked before either. A
  prehashed digest asserts the digest form alone; an engine with neither form, for a message, gets
  one message that names both. So `sign` and `verify` agree with `supports_v`, which counts a
  message signed on either form. `detail::p256_signing_checked<Engine, Prehashed>` and
  `p256_verifying_checked` ask it once per engine and kind of input. Run test
  `p256_message_form` signs and verifies a message on the test-only
  `test/backends/message_only.hpp` (the message reaches the engine whole, the S comes back low, a
  high S is refused before the engine); message test `p256_prehashed_message_only` shows the
  prehashed refusal, once though crypto's function and the member each ask it. Cost: none.
- **3.2: a refusal is said once per engine, whatever the call shape** (review 3.2 M2): the
  verifications and the DER codec ask a helper per engine, as the families do
  (`p256_verifying_checked`, `ed25519_verifying_checked`, `ed25519ph_verifying_checked`,
  `p256_der_checked`), not an assertion inside a function template over the policy and the input.
  Cost: none.
- **3.2: the asynchronous members assert their engine's `async_*` concept** (review 3.2 M4): on a
  backend that completes by itself, `async_from_key`, `async_generate`, `async_sign`,
  `async_verify` (P-256's and Ed25519's), GCM's `async_seal` and `async_open` and the two
  `async_agree` each assert `async_import_key`, `async_generate`, `async_sign`, `async_verify`,
  `async_seal`, `async_open` or `async_agree`, by a message that names it, and call the engine only
  in the branch it opens; the other branch, never compiled into a program, completes through
  `detail::refused_by_engine` with the operation's own result, so the assertion is the build's only
  error. Every asynchronous backend specialises `async_engine`, so no mark is asked. Message test
  `opaque_async_engine_missing` pins it: Ed25519's `async_verify` on the opaque backend's
  asynchronous form, whose engine verifies P-256 alone, stops with the assertion alone (re-review
  3.2 N2). Cost: none.
- **3.2: secp256k1's members assert no capability**: its one backend is libsecp256k1, every other
  refused by `secp256k1_refuses_others` before any engine is named (`secp256k1_engine` has no
  primary), and the backend header's D5 assertions prove every capability its cell promises;
  message test `secp256k1_other_backend_first` shows the refusal alone (review 2.2 M5). Cost if
  wrong: a second secp256k1 backend adds the members' assertions.
- **3.2: one message test per area of the capability tests** (keys, symmetric, boxes,
  asynchronous, secp256k1): `p256_operation_named` (D5's diagnostic: the assertion, the concept
  and the missing `decompress` as notes, ruling 1.1-M7), `chacha20_capability_missing`,
  `secretbox_capability_missing`, `opaque_async_from_secret`, `secp256k1_other_backend_first`;
  with `opaque_keys_kept` and `p256_prehashed_message_only`. Each runs `alone`, with an MSVC twin
  and a fix in `crypto.json`. The fix texts name no test-only backend, and speak in the program's
  terms: a capability the table promises and the engine lacks is "a defect of the backend, not of
  the program: report it" (review 3.2 M5). Cost: none.
- **4.1: the guide's catalogue is generated**: `generate.py` writes `generated/capabilities.adoc`
  from `crypto.json`'s capability cells, each family's capabilities with their tag, kind, text and
  the backends whose cell has them (targets named where fewer than the backend's own; "none yet"
  for a capability no shipped backend has, `p256_generate` and the message forms among them), and
  each backend's two secret-key traits; `generate_test` checks the page. The chapter on backends
  ("What a backend has, operation by operation") states what `supports_v` counts, a partial cell,
  `supports_capability_v`, P-256's two forms, the keys that never leave their backend and the
  promises every backend keeps, and says the backend interfaces are crypto's own (D10).
  `choosing_backend.adoc` names both traits of the table in place of "has the algorithm". Cost:
  none.
- **4.1: the reference's Doc Comment faults found by the page's build are fixed with it**: the
  three briefs of `supports.hpp` (1.2's) held several sentences, and `secp256k1_same_key_state`,
  `secp256k1_same_point` and `secp256k1_same_xonly_point` (2.2's) had no brief; the lanes build no
  page, so only the documentation's build saw them. 4.2 builds the page with the lanes. Cost: none.
- **4.1-I1: the contract names each backend's allocations**: the chapter's promise "no backend
  allocates through the program's allocators" was false for libsecp256k1, whose key pair allocates
  its signing context in the `std::pmr::memory_resource` the program gives `from_secret` or a
  decode. The bullet now names each backend against the facts page: BearSSL, ctaes and libsodium
  allocate nothing; OpenSSL a cipher's context through its own allocator (or
  `openssl_memory_resource()` under `WEBCPP_CRYPTO_OPENSSL_MEMORY_RESOURCE`), its failure an error
  value; libsecp256k1 in the program's resource, whose failure is the resource's to report. The
  re-review (N1) found the lead "no backend allocates through the C++ heap" false too, since the
  default resource is the heap: the bullet now leads with "what a backend allocates is named
  in its row". OpenSSL's facts row (in `crypto.json`) and the chapter name Poly1305's MAC
  context, made and freed at each call, as `backends/openssl.hpp` documents. Cost: none.
- **4.1-I2: `imports_secret_keys_v` covers a key pair's secret alone**: the code consults it in a
  key pair's `from_secret`, `async_from_secret` and private decodes, never in a cipher's
  `from_key`; the brief now says so, matching the chapter. Whether a backend that keeps its keys
  should refuse a cipher's raw key too is the device backends' question, raised with them, not
  decided here. Cost: none.
- **4.1-M5: the secret-key traits are a generated page of their own**: `generate.py` writes
  `generated/secret-key-traits.adoc`, one table whose headers name the two traits, included in
  "Keys that never leave their backend", where the traits are explained; `capabilities.adoc` is the
  catalogue's one table. `generate_test` checks both pages. Cost: none.
- **1.2-I1: the asynchronous concepts mirror `async.hpp`'s calls exactly**: the executor as
  `Executor const&`; a key pair, a public key, a signature, a scheme and a policy as const
  lvalues; the views as const lvalues of dynamic extent; the AEAD as a mutable lvalue (its
  `async_seal` and `async_open` are non-const); the token forwarded; `from_secret`, `from_key` and
  `generate` as member templates. `backend_concepts_asynchronous` proves each with a stand-in that
  takes it otherwise (another or a mutable executor, a mutable object, an rvalue AEAD, a
  fixed-extent view, another token, a non-template member); a mutation back to a by-value
  executor fails the test. The header states the contract the concepts cannot (views valid until
  the completion, the guard held by the public function, the completion posted, never inline,
  errors as `crypto::error`, allocation through the handler's allocator). Cost: none.
- **1.2-I2: P-256 signs and verifies in a digest form or a message form**: browser-backend's D3
  gives its synchronous P-256 engine `sign(state, message, signature)`, WebCrypto hashing the
  message with SHA-256, and WebCrypto cannot sign a digest; so beside `p256_ecdsa_signing` and
  `p256_ecdsa_verifying` (the digest, BearSSL's form) come `p256_ecdsa_message_signing`
  (`sign_message(state, message, signature)`, fallible) and `p256_ecdsa_message_verifying`
  (`verify_message(point, message, signature)`, fallible: `invalid_signature` when it does not
  verify, another error when the backend fails, which WebCrypto can). A backend has either form or
  both. Task 3.1's cells name the form an engine has; `supports_v` counts signing and verifying a
  message as supported with either form, and a prehashed digest only with the digest form, which
  3.2's assertion for a prehashed input checks, so that a message-only backend (WebCrypto) refuses
  it by name (1.2-fix review N1). Task 3.2's fix wires the public functions to the message form
  (review 3.2 I1); the delivery's note to part B names `p256_ecdsa_message_signing` and
  `p256_ecdsa_message_verifying` and their functions `sign_message` and `verify_message`, which its
  browser engine takes in place of `sign` and `verify` (N2). The forms differ by name on purpose: a
  32-byte digest view converts to a view of any length, so a test shows an engine whose `sign` takes
  any length satisfies the digest concepts and never the message ones (N4). The test proves a WebCrypto-like
  engine satisfies the message form and not the digest one, and BearSSL's the reverse. Cost if
  wrong: two concepts to drop.
- **1.2-I3: `ed25519ph<E, KeyEngine>`** (D4 wrote `ed25519ph<E>`): `sign` and `sign_digest` read
  the key's state, which is the Ed25519 key engine's, so the concept names that engine to type the
  parameter. Cost: none.
- **1.2-I3: `async_import_secret` and `async_import_key`** (D4 wrote one `async_import<E, A>`
  behind both): a key pair is made from a secret by `from_secret<Keypair>`, a cipher from a key by
  `from_key<Cipher>`, two calls of different names, so two concepts, named alike after what they
  import. Browser-backend lists `async_import` among the names it assumes and follows a rename
  (its text: "this change follows them"); the delivery's note to part B names the two. Cost: none.
- **1.2-I3: no `async_export`**: browser-backend's owner decision 6 makes every key of a backend
  that completes by itself non-extractable, and its list of assumed concepts excludes it by name;
  `async.hpp` has no caller. The concept comes back with the first backend that exports
  asynchronously, its shape then fixed by that caller. Cost if wrong: one concept to add.
- **1.2-fix review: the catalogue is corrected in place** (D4's P-256, Encoding and Asynchronous
  rows, the formats paragraph, D6's paragraph on export, the proposal's list), the As-built notes
  keeping the approved wording; `async.hpp` states the reason for no asynchronous export itself, not
  another change's decision number (N3, N5). Cost: none.
- **1.2-M1: `ed25519_to_x25519`'s `x25519_secret` is an export in all but name**: the concept's
  doc says the derived secret leaves the backend and is refused wherever `ed25519_export` is; task
  3.1's export trait governs it too. Cost: none.
- **1.2-M2: the amendments' traits are owned by tasks 3.1 and 3.2** (generation and the two-way
  check; the order of diagnostics), now named there. Cost: none.
- **1.2-M3: the four key concepts take no curve**: `*_import`, `*_generate` and `*_export` are the
  same constraint on every curve over the shared `secret_key_size`, and only `*_public` differs;
  `keys.hpp` and each curve header say so, and the family a table cell carries tells the curves
  apart (3.1). Cost: none.
- **1.2-M4: `entropy_source`'s contract** (no state, so concurrent calls from any thread; no
  allocation; a library source reads its canary first) is in `entropy.hpp`. Cost: none.
- **1.2-M5: `decompress` stays a backend operation, unlike `compress`**: compressing writes the
  parity of y into a prefix byte, on bytes the public type has; decompressing is a field square
  root mod p, arithmetic a backend that holds keys in hardware may supply and the public type
  cannot do without big-number code of its own. Cost if wrong: one operation moved to the public
  type, with that arithmetic.
- **1.2-M6: every dynamic view and the parity byte have a wrong-shape stand-in** (Ed25519's
  `message_bytes`, Ed25519ph's `piece_bytes`, DER's `der_bytes`, P-256's message views and
  `parity_prefix`). Ed25519 has no opaque-key case: D3 asks P-256 and X25519. Cost: none.
- **1.2-M7: every stand-in numbers its operations from `first_op`**, so none reads as `move_op`
  or `reset_op`. Cost: none.
- **1.2-M9: MSVC 14.3/14.5 is on the delivery checklist** (`ledger.md`) for the
  `requires(Engine::state ...)` parameters without `typename` and `KeyEngine::state const&`.
  Cost: none.
- **Final review M3: `async_from_secret` asks the import trait whatever its engine has**: the
  trait's assertion was `imports || imports_secret_keys_v`, so an asynchronous engine with
  `from_secret` on a backend that keeps its keys would have imported one; it now asserts the trait
  first and alone, then the engine's `async_import_secret`, and calls the engine only under both.
  Message test `kept_async_engine_imports` (with its MSVC twin) gives such an engine to a backend
  of its own and expects the trait's message alone; it fails on the code before the fix. Cost:
  none.
- **Final review M4: `can_sign` and `can_verify` ask the curve's digest form for a prehashed
  input**: `detail::signs_digest_v<Keypair, Scheme>` and `verifies_digest_v<PublicKey, Scheme>`
  (`signing.hpp`), true unless the curve's header says otherwise; P-256's are true where the engine
  is unmarked or has `p256_ecdsa_signing` (`_verifying`), as `p256_signing_checked` asks it.
  `async_sign` keeps `input_valid_v` as its own check, so that on a synchronous message-only
  backend a prehashed digest reaches `sign`'s own message (`p256_prehashed_message_only`).
  `p256_message_form` asserts both concepts on the message-only stand-in. Cost: none.
- **Final re-review N1: the digest-form query is a query**: `signs_digest_v` and
  `verifies_digest_v` of P-256 formed `p256_ecdsa_signing<Engine>` even for an unspecialised
  engine, so `can_sign` and `can_verify` of a prehashed digest stopped the build on a backend
  without P-256 (libsodium) and on the default key pair without its backend's header, where at
  `2fdc397` they answered. `detail::p256_signs_digest` and `p256_verifies_digest` (`consteval`)
  form the concept only for a specialised engine; `p256_message_form` asserts both queries on
  libsodium and on the default key pair, and fails to compile on the code before the fix (Clang
  and GCC 15). Cost: none.
- **Follow-up, not this stream: archiving needs `libraries/crypto/openspec/specs/crypto`**:
  OpenSpec 1.16's validation says an archive would refuse this change's `## MODIFIED
  Requirements`, since no crypto change was ever archived and the spec does not exist yet; CI's
  1.10.0 passes. Whoever archives crypto's first change creates the spec (or turns the MODIFIED
  requirements into ADDED ones). Cost: none here.
- **Final review M5: the public-key formats have a use case of their own**: `crypto.json`'s use
  case for Ed25519's and X25519's key formats lists the key pair's operations
  (`ed25519_formats`, `x25519_formats`), and a new one, "read or write an Ed25519 or X25519 public
  key ... with no backend: raw or SPKI", lists the public-key rows, so `llms.txt` promises no
  PKCS#8 of a public key. Cost: none.

## Verification

- Task 1.1 (crypto `c0e05f4`, superproject `53ea243`): `backend_concepts_symmetric` (with and
  without exceptions) and the three headers compiled alone, green on Clang, GCC 15, wasip2 and
  Emscripten; the macOS clang-tidy and the Linux lint clean. MSVC not run yet.
- Task 1.1's review fixes (crypto `1106124`, superproject `0678e27`): `backend_concepts_symmetric`
  and `backend_concepts_boxes` (with and without exceptions) green on Clang, GCC 15, wasip2 and
  Emscripten; the three headers compiled alone; the macOS clang-tidy clean.
- Task 1.2 (crypto `834ed23`, superproject `a869c00`): `backend_concepts_keys` and
  `backend_concepts_asynchronous` (with and without exceptions), with the symmetric and boxes tests
  and the ten `detail/backend` headers compiled alone, green on Clang, GCC 15, wasip2 and
  Emscripten; the macOS clang-tidy clean.
- Task 2.1 (crypto `4f35e9d`, `f9123d3`, `669165c`; superproject `5042a34`, `9967677`,
  `da064d5`): every crypto test, the four backend headers' D5 assertions and the new
  `backend_concepts_keys` assertions on the shipped engines, green on Clang (the whole suite), GCC
  15, wasip2 and Emscripten; the macOS clang-tidy and the Linux lint clean.
- Task 2.1's review fixes (crypto `96ae0bd`, superproject `fcc1b0a`): the whole suite on Clang,
  with `keypair_engine_failure` and `rfc8410_no_backend` new and mutation-checked; the generated
  table files regenerated and `generate_test.py` passing; the macOS clang-tidy and the Linux lint
  clean.
- Task 1.2's review fixes (crypto `c083588`, superproject `f4bfddd`): `backend_concepts_keys` and
  `backend_concepts_asynchronous` green on Clang, each new requirement mutation-checked (a
  by-value executor, a fixed-extent message view); the macOS clang-tidy and the Linux lint clean.
  GCC 15, wasip2 and Emscripten run again on the final head (scoped fix round).
- Task 2.1's re-review minors (crypto `8823fbb`, `98ab701`; superproject `cee8f8b`, `b6aafc9`):
  the x25519 mock tests and `keypair_engine_failure` green on Clang; the macOS clang-tidy and the
  Linux lint clean.
- Task 1.2's second review fixes (crypto `b84dd2f`, superproject `b6aafc9`):
  `backend_concepts_keys` and `backend_concepts_asynchronous` green on Clang; the macOS clang-tidy
  and the Linux lint clean.
- Task 2.2 (crypto `2eba99c`, superproject `b2de91d`): every crypto test on Clang, GCC 15, wasip2
  and Emscripten, with `backend_concepts_secp256k1` new (every capability's concepts asserted on
  libsecp256k1's engines, and on stand-ins that fail them with any one operation or shape wrong),
  the concept header compiled alone, and the no-allocation, constant-time and wipe tests unchanged
  and green; the macOS clang-tidy and the Linux lint clean.
- Task 2.3 (crypto `9e896b2`, superproject `a0e0666`): every crypto test on Clang, GCC 15, wasip2
  and Emscripten, with `opaque_backend` new (with and without exceptions); the macOS clang-tidy and
  the Linux lint clean.
- Task 2.2's review minors (crypto `d2482e5`, superproject `c37a20f`): every crypto test on Clang,
  `backend_concepts_secp256k1` on GCC 15 too, its new run-time guards mutation-checked (the entropy
  size and the recovery id); the macOS clang-tidy and the Linux lint clean.
- Task 2.3's review fixes (crypto `ff217b7`, superproject `1e30171`): re-review approved; the
  affected tests on Clang, the macOS clang-tidy and the Linux lint clean.
- `origin/main` merged before 3.1 (crypto `96c2f82`, superproject `ec4af9b`): every crypto test on
  Clang, GCC 15, wasip2 and Emscripten.
- Task 3.1 (crypto `369a04c`, superproject `986c78c`) and its review fixes (crypto `0aa2f31`,
  superproject `c5843e7`): every crypto test on Clang, GCC 15, wasip2 and Emscripten, the
  generated `capabilities_test` among them; `generate.py --check` and `generate_test.py` (with the
  capability cases now in `CASES`); the macOS clang-tidy and the Linux lint clean.
- Task 3.2 (crypto `7cec9aa`, superproject `7040141`), its review fixes (crypto `db9fa30`) and
  minors (crypto `ca53123`): every crypto test on Clang, GCC 15, wasip2 and Emscripten for 3.2, the
  whole suite on Clang for its fixes (0 failed), the message tests with their MSVC twins
  registered; the macOS clang-tidy and the Linux lint clean.
- Task 4.1 (crypto `4cf9cb1`) and its review fixes (crypto `87889e1`, `2fdc397`): the page built
  with its Doc Comment and rendered checks, `generate.py --check`, `generate_test.py`; the macOS
  clang-tidy clean and the Linux lint clean at `4cf9cb1` (the fixes' Linux lint is 4.2's full
  one).
- The final review's fixes (crypto, after `2fdc397`): the affected message tests, `p256_message_form`,
  `signing`, `opaque_backend` and `backend_concepts_asynchronous` on Clang, the new message test
  failing on the code before the fix; `generate.py --check`, `generate_test.py` and the Jamfile
  tools tests; the macOS clang-tidy. Task 4.2's full lanes (Clang, GCC 15, wasip2, wasip3,
  Emscripten, MSVC 14.3 and 14.5, the constant-time lane, both full lints) run on the final head.
- Task 4.2's final lanes, local (crypto `b56e53a`, superproject `021fd63`): Clang 820, GCC 15
  584, wasip2 767, wasip3 748, Emscripten 489, 0 failed, with crypto's tests, examples and bench; hash's examples and
  `openssl_one_copy` on Clang; the C suites on four toolsets; the page; `generate.py --check`,
  `generate_test.py` and the tools tests; the five-lane report; the full macOS lint clean; Mac
  dudect at release green, the planted leak found; the constant-time Linux lane (status 0); the
  full Linux lint CLEAN; MSVC 14.5 arm64 timing set green; MSVC 14.3 (747 passed) and 14.5 with a
  fresh third-party build (828 passed) found one defect, `p256_message_form`'s C4267 (a `size_t`
  assigned to a byte, since 3.2), fixed in crypto `fa3ed86` and rerun green on both.
- The pull requests' CI: webcpporg/webcpp#71's Site job found the capability catalogue's five
  header cells without a scope (html-validate's wcag/h63: the family's title spanning its rows
  makes the table complex), which the local lanes do not check; the family column became a header
  column (crypto `4ad34c8`), the page rebuilt and the site's html-validate run on it locally,
  clean. Then green: crypto#31's CI (run 47590120338, at `4ad34c8`) and webcpp#71's (run
  47590120690, at `03a2fbd`), every lane and the site.
