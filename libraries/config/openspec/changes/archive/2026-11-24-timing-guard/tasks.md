# Tasks

Each task writes its tests first; the libraries build and their tests pass on every local lane at
the end of every task. A plan with code goes in `reference/plan.md` when the proposal is accepted.
Lands before webcpp::codecs is implemented (owner decision).

## 1. config

- [ ] 1.1 `<webcpp/detail/timing_guard.hpp>` on Apple systems and Linux, moved from crypto's copy with hash's `engaged` flag and the one seam; `timing_guard_test`, `timing_guard_nesting_test`, `timing_guard_seam_test`, `timing_guard_threads_test`, and the header test that config's two public headers still declare no name (D1, D2, D3, D8)
- [ ] 1.2 Windows on ARM64: the intrinsics, the SEH probe of FEAT_DIT, `timing_guard_windows_test`, run on the owner's Windows 11 ARM64 VM with MSVC 14.3 and 14.5 (D4, D5)
- [ ] 1.3 The reserved names (`WEBCPP_DETAIL_*`, the library name `detail`) in the page and `tools/doc/libraries.py`; config's page, `AGENTS.md` and changelog; `CODING-GUIDELINES.md` chapters 3 and 15 (D6)

## 2. The migration

- [ ] 2.1 crypto: every guard on config's, its `detail/timing.hpp` deleted, the seam support, coverage and timing tests on config's seam, `timing_hash_interop_test` replaced by the nested crypto-over-hash test, `dudect.hpp` and the benches, the page (D7)
- [ ] 2.2 hash: every guard on config's with its `engaged` argument, its `detail/timing.hpp` deleted, the seam support and its timing tests, the benches, the page (D7)

## 3. The delivery

- [ ] 3.1 Full local verification on every lane of config, crypto and hash (native clang and gcc 15, MSVC 14.3 and 14.5, the Windows ARM64 lane, wasip2, wasip3, Emscripten, the constant-time lane, the Linux lint), exceptions on and off; the review; pull requests; merge; one CI at the end
