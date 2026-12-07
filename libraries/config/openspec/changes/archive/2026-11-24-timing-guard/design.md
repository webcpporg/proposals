## Context

Two copies of one guard exist today (crypto's `data-independent-timing` change, built 2026-11-20,
and hash's, which copied it):

- `libs/crypto/include/webcpp/crypto/detail/timing.hpp`: `WEBCPP_CRYPTO_DETAIL_TIMING_COVERED` on
  `__aarch64__` under `__APPLE__` or `__linux__`; `dit_bit` (bit 24); `write_dit(value)`
  (`msr s3_3_c4_c2_5` then `isb`, with a `memory` clobber); `cpu_has_dit()`, read once per process
  (`sysctlbyname("hw.optional.arm.FEAT_DIT")` on Apple systems, `getauxval(AT_HWCAP) & HWCAP_DIT`
  on Linux); `dit_is_set()` (`mrs`, only where the CPU has DIT); `timing_guard`, not copyable or
  movable, which sets DIT when the CPU has it and it is clear and clears it on exit only when it
  set it; the seam `WEBCPP_CRYPTO_DETAIL_TIMING_ENTERED(where)`, under which the constructor
  takes a `std::source_location` and runs the seam first, and which a program's build never
  defines.
- `libs/hash/include/webcpp/hash/detail/timing.hpp`: the same, with `WEBCPP_HASH_*` names and a
  constructor `timing_guard(bool engaged = true)`: a disengaged guard sets nothing and fires no
  seam, for functions keyed only by their arguments (BLAKE2b with or without a key).
- `libs/crypto/test/timing_hash_interop_test.cpp` nests the two guards in both orders and checks
  that each leaves DIT as it found it and that both report the same `cpu_has_dit()`.
- Users of the free functions outside the guard: crypto's `test/constant_time/dudect.hpp`, which
  prints whether the CPU has DIT, and the benches of both libraries.
- The gap: on Windows on ARM64 the guard is an empty class. crypto's design D7 left it out (no
  documented way to ask Windows, no machine). The owner's Windows 11 ARM64 VM has FEAT_DIT, and a
  user-mode thread can set it (found on 2026-11-22 with the windows-lane tool).

## Goals / Non-Goals

**Goals:** one guard for every webcpp library, behaving exactly as both copies do, with hash's
`engaged` flag; one seam; Windows on ARM64 covered; crypto and hash migrated in the same change,
so that no copy remains when codecs is built.

**Non-goals:** a public API for programs (a program that wants DIT for its own code sets it as
Apple documents); x86's DOITM (a kernel setting); WebAssembly (the engine decides); changing which
functions hold a guard; the barrier measurement crypto's design left open (which barrier each
write needs), which stays crypto's open item and applies to config's guard when done.

## Owner decision (2026-11-24, binding)

One DIT guard, moved into webcpp::config and shared by crypto, hash and codecs, in a separate small
change that lands before codecs is implemented; codecs uses config's guard and keeps no copy.

## Decisions

### D1. The header and its names

`<webcpp/detail/timing_guard.hpp>`, include guard `WEBCPP_DETAIL_TIMING_GUARD_HPP`, namespace
`webcpp::detail`, in config's repository beside `<webcpp/config.hpp>` (which it includes first)
and `<webcpp/version.hpp>`. Not under `webcpp/config/`: config's names are the collection's own
(`WEBCPP_*`, not `WEBCPP_CONFIG_*`), so its shared internals are `webcpp::detail` and
`WEBCPP_DETAIL_*`, as its macros are `WEBCPP_*`. `<webcpp/config.hpp>` does not include it: a
library includes it where it guards, and a program that includes only config's headers gets no
type. Names:

```cpp
namespace webcpp::detail {
[[nodiscard]] bool cpu_has_dit() noexcept;   // FEAT_DIT, read once per process; false where not covered
[[nodiscard]] bool dit_is_set() noexcept;    // PSTATE.DIT of this thread; false where not covered
class timing_guard {                         // not copyable, not movable
public:
    explicit timing_guard(bool engaged = true) noexcept;     // + std::source_location under the seam
    ~timing_guard();
};
}
// WEBCPP_DETAIL_TIMING_COVERED: defined where the guard acts.
// WEBCPP_DETAIL_TIMING_ENTERED(where): the seam, defined by a test before its first include.
```

`dit_bit` and `write_dit` stay inside the header as now (`webcpp::detail`), for the guard alone.

Rejected: a public `webcpp::timing_guard` (a promise to programs nobody asked for; the guard's
contract is webcpp's internal one); one copy in crypto that hash includes (hash would include
another library's `detail`, against the dependency's direction, and codecs would depend on
crypto).

### D2. Behaviour: the copies' own, with `engaged`

The guard is crypto's, plus hash's `engaged` flag: an engaged guard runs the seam (in a test's
build), then sets DIT if the CPU has it and it is clear, and remembers to clear it; its destructor
clears DIT only if it set it. A disengaged guard does nothing, the seam included. Nesting follows:
an inner guard finds DIT set and does nothing, so DIT stays set until the outermost guard that set
it ends, in any order of libraries (crypto inside hash, hash inside crypto, codecs inside either),
and a program that set DIT itself keeps it. DIT is a thread's state; a guard never changes another
thread's. The writes keep their `memory` clobber and `isb`.

### D3. One seam, the library told by the source file

`WEBCPP_DETAIL_TIMING_ENTERED(where)` replaces both libraries' seams. A test that defines it
receives every engaged guard's `std::source_location`; crypto's and hash's coverage tests, which
need "the first guard the call enters is its function's own", keep reading `function_name()`, and
a test that counts one library's guards alone filters by `file_name()` (`webcpp/crypto/`,
`webcpp/hash/`, `webcpp/codecs/`). Builder's call B1: the alternative, a library tag argument on
every guard, would put a parameter in every guarded function for tests alone.

### D4. Coverage by target

| Target | `WEBCPP_DETAIL_TIMING_COVERED` | FEAT_DIT detection | Register access |
| --- | --- | --- | --- |
| arm64, Apple systems | yes | `sysctlbyname("hw.optional.arm.FEAT_DIT")`, once | `mrs`/`msr s3_3_c4_c2_5`, `isb` |
| arm64, Linux and Android | yes | `getauxval(AT_HWCAP) & HWCAP_DIT`, once | as above |
| arm64, Windows (`_M_ARM64`, not `_M_ARM64EC`), MSVC and clang-cl | yes (new) | D5 | `_ReadStatusReg`, `_WriteStatusReg` of `ARM64_SYSREG(3, 3, 4, 2, 5)`, `__isb(_ARM64_BARRIER_SY)` |
| x86, x86-64, ARM64EC, WebAssembly, anything else | no | none (`false`) | none; the guard is an empty class |

### D5. FEAT_DIT on Windows

Windows documents no `IsProcessorFeaturePresent` flag for DIT and no user-mode read of
`ID_AA64PFR0_EL1`. The guard reads the DIT register once per process inside `__try` and
`__except`, in a function of its own with no object that needs unwinding (MSVC refuses `__try`
beside one, C2712): on a CPU without FEAT_DIT the read is undefined and raises
`STATUS_ILLEGAL_INSTRUCTION` (0xC000001D), which the filter takes as "absent"; any other exception
continues its search. The result is cached in a function-local static. Builder's call B2, over the
registry's per-processor `CP 4020` value (`ID_AA64PFR0_EL1`, which LLVM reads but Microsoft does
not document, and which needs advapi32) and over leaving the gap. It needs `<excpt.h>` and
`<intrin.h>` only, not `<windows.h>`, and works with C++ exceptions on or off (structured
exception handling is not C++'s). The owner's Windows 11 ARM64 VM is the test machine (the
windows-lane tool, MSVC 14.3 and 14.5, arm64): the guard sets and restores DIT there, DIT survives
a sleep of the thread (Windows keeps PSTATE across a context switch), and dudect's X25519 case of
crypto runs there.

### D6. config's rules change

config's genesis made it macros only, with exactly two public headers. It becomes macros plus one
internal header: `<webcpp/config.hpp>` and `<webcpp/version.hpp>` stay preprocessor-only and
the only public headers; `<webcpp/detail/timing_guard.hpp>` is the one header that declares names,
all in `webcpp::detail`. The reserved names gain the macro family `WEBCPP_DETAIL_*` and the library
name `detail` (alone or followed by an underscore and more), which `tools/doc/libraries.py`
refuses. Chapter 3 of `CODING-GUIDELINES.md` says that a library never includes another library's
`detail` headers, but config's `webcpp/detail/`, which is the collection's. config still builds
and links nothing: the Apple, Linux and Windows calls are the system's C library and compiler
intrinsics.

### D7. The migration of crypto and hash

In the same change, on each library's branch:

- every `detail::timing_guard guard;` (crypto) and `detail::timing_guard guard{engaged};` (hash)
  becomes `webcpp::detail::timing_guard`, and both `detail/timing.hpp` are deleted, with no alias;
- the tests' seams (`test/support/timing_seam.hpp` in each) define `WEBCPP_DETAIL_TIMING_ENTERED`;
  the coverage tests, `timing_test`, `timing_unseamed_test`, hash's `timing_keyed_*` and
  `timing_during_test` keep their checks, filtering by source file where they count one library;
- crypto's `timing_hash_interop_test` is deleted: config's `timing_guard_nesting_test` nests guards
  as two libraries do (the nesting is now one class with itself), and crypto keeps one test that
  calls a guarded hash function inside a guarded crypto function and checks the seam's order and
  DIT after both;
- `dudect.hpp` and the benches call `webcpp::detail::cpu_has_dit()` and `dit_is_set()`;
- their pages' DIT paragraphs say the guard is config's and that Windows on ARM64 is covered.

### D8. config's tests

`timing_guard_test` (DIT set inside, as found after; a guard that finds DIT set leaves it set; a
disengaged guard does nothing; `cpu_has_dit()` stable across calls), `timing_guard_nesting_test`
(three levels, every order of engaged and disengaged), `timing_guard_seam_test` (the seam's
`function_name()` and `file_name()`, nothing fired by a disengaged guard, nothing named in a build
without the seam), `timing_guard_threads_test` (another thread's DIT unchanged, natively where the
build has threads), `timing_guard_windows_test` (D5, on the Windows ARM64 lane), and a header test
that `<webcpp/config.hpp>` and `<webcpp/version.hpp>` still declare no name. Every test runs on
every lane config runs, with its `_no_exceptions` twin; on a target not covered they check that
the guard is empty (`std::is_empty_v`) and that the functions answer `false`.

## Builder's calls

- **B1:** one seam, the library told by `file_name()` (D3).
- **B2:** FEAT_DIT on Windows by an SEH-guarded read of the register (D5).
- **B3:** the header's path `<webcpp/detail/timing_guard.hpp>` and the reserved `WEBCPP_DETAIL_*`
  (D1, D6).

## Risks / Trade-offs

- [config is no longer macros only] -> one internal header, never included by `config.hpp`; a
  program that includes config alone gets no name.
- [A Windows release changes the illegal-instruction behaviour] -> the probe fails closed (no
  DIT, an empty guard's effect); the Windows lane's test fails if a CPU known to have DIT reads as
  absent.
- [A crypto or hash test that counted its own guards miscounts nested foreign guards] -> the tests
  filter by source file (D3), and the nested crypto-over-hash test pins the order.

## Migration Plan

Branches `config/timing-guard` of webcpporg/config, webcpporg/crypto, webcpporg/hash, the
proposals and the superproject (the pointers); every local lane, the Windows ARM64 lane and the
Linux lint; merged before codecs' implementation starts; one CI at the end.

## Open Questions

None.
