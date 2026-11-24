> **Withdrawn on 2026-11-24.** Superseded by webcpp::secure's genesis
> (`libraries/secure/openspec/changes/genesis/`): the guard lives in a library of its own, and
> webcpp::config stays macros only. Nothing of this change was pushed or merged.

## Why

webcpp::crypto and webcpp::hash each hold a copy of the same RAII guard that sets 64-bit ARM's
DIT (Data Independent Timing) bit around a secret computation and restores the thread's state
after it: `libs/crypto/include/webcpp/crypto/detail/timing.hpp` and
`libs/hash/include/webcpp/hash/detail/timing.hpp`, which differ only in hash's `engaged` flag and
in their seam's name. hash kept a copy because it depends on no other webcpp library and crypto's
`detail` headers are not its to include; a test of crypto (`timing_hash_interop_test`) keeps the
two in step. webcpp::codecs, whose genesis was approved on 2026-11-24, needs the same guard for
its secret operations and would have made a third copy.

On 2026-11-24 the owner decided that there is one guard, in webcpp::config, which every webcpp
library already includes first, shared by crypto, hash and codecs, in a small change that lands
before codecs is implemented. Both copies note a gap the move closes too: the guard is empty on
Windows on ARM64, although the owner's Windows 11 ARM64 machine has FEAT_DIT and a user-mode
thread can set it.

## What Changes

- **A new detail header of config, `<webcpp/detail/timing_guard.hpp>`**, namespace
  `webcpp::detail`: `timing_guard` (with hash's `engaged` flag, default true), `cpu_has_dit()`,
  `dit_is_set()`, the macro `WEBCPP_DETAIL_TIMING_COVERED` where the guard acts, and the seam
  `WEBCPP_DETAIL_TIMING_ENTERED(where)` a test defines. It is the collection's own internal
  header, which every webcpp library may include, never part of a program's interface.
- **Behaviour as built in crypto and hash, unchanged:** set DIT when the CPU has it and it is
  clear, clear it on exit only when this guard set it, so guards nest (crypto inside hash, hash
  inside crypto, codecs inside either) and a program that set DIT keeps it; `isb` after each
  write; nothing executed where the CPU has no DIT; an empty class on x86 and WebAssembly.
- **Windows on ARM64 covered** (`_M_ARM64`, MSVC and clang-cl; ARM64EC excluded): the register
  read and written with `_ReadStatusReg` and `_WriteStatusReg`, `__isb` after each write, and
  FEAT_DIT detected once per process by reading the register under structured exception handling
  (an illegal instruction means absent), since Windows documents no feature flag for DIT.
- **config stops being macros only**: its macros-only rule gains this one header, the reserved
  names gain `WEBCPP_DETAIL_*` and the library name `detail`, and config still builds and links
  nothing.
- **crypto and hash migrate in this change:** both `detail/timing.hpp` copies are deleted with no
  alias; every guarded function constructs `webcpp::detail::timing_guard`; the seams
  `WEBCPP_CRYPTO_DETAIL_TIMING_ENTERED` and `WEBCPP_HASH_DETAIL_TIMING_ENTERED` become config's one
  seam, the tests telling the libraries apart by the guard's source file; crypto's
  `timing_hash_interop_test` is replaced by config's own nesting test; the dudect harness and the
  benches read config's `cpu_has_dit()` and `dit_is_set()`.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `config`: no longer macros only; it ships webcpp's shared timing guard in
  `<webcpp/detail/timing_guard.hpp>`, and reserves `WEBCPP_DETAIL_*`.

## Impact

- **Kind:** own, as config's genesis.
- **Breaking:** no public name changes. crypto's and hash's `detail::timing_guard` and their seam
  macros, which are internal, are removed; neither library has a release.
- **Implementation:** webcpporg/config (the header, its tests and the page), webcpporg/crypto and
  webcpporg/hash (their guards' users, tests, harness and benches), the superproject's pointers
  and `CODING-GUIDELINES.md` (config's section in chapter 15, chapter 3's note that config's
  `webcpp/detail/` is the one `detail` a library may include from another, the reserved names).
- **Status:** withdrawn on 2026-11-24 by the owner (`decided` is the day of both the approval and
  the withdrawal). It was approved, built on local branches (config, hash, crypto, the
  superproject) and verified natively and once on the Windows ARM64 VM, then withdrawn before any
  push, in favour of a new library, webcpp::secure
  (`libraries/secure/openspec/changes/genesis/`), which holds the guard as a public API with
  crypto's `erase_secret`, `constant_time_equal`, `secret<N>` and declassify marker; config stays
  macros only. Archived unchanged otherwise, so the reasons and the design stay readable; its
  design (D1 to D8) is carried into secure's, renamed to `webcpp::secure` and `WEBCPP_SECURE_*`,
  and its config-only parts (the internal header, the reserved names) are dropped.
- **Other proposals:** lands before `libraries/codecs`'s genesis is implemented (codecs uses this
  guard and keeps no copy). The requirements of crypto's and hash's `data-independent-timing`
  changes stand as they are, with config's guard and seam in place of theirs; those proposals'
  texts take the new names when next revised, and hash's requirement "hash's guard is its own and
  agrees with crypto's" is superseded by this change.
