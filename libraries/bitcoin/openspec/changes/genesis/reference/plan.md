# Reproduce the reference and continue the integration

## Linux reference

Use GCC 14.2 (C++20), Boost 1.83 headers, GNU binutils, Python 3, git, curl,
CMake, Ninja and a working pthread implementation. Start in reference/. Use a
new temporary work directory. No existing chain data or external peer is needed.

```sh
export WORK="$(mktemp -d)"
export BOOST_INCLUDE=/usr/include
export WEBCPP="$WORK/webcpp"
git clone https://github.com/webcpporg/webcpp.git "$WEBCPP"
git -C "$WEBCPP" checkout 7553b4611f346f89b21aac408557b58171e77caa
git -C "$WEBCPP" submodule update --init libs/config
bash build_kernel.sh
bash verify.sh
SANITIZE=1 bash verify.sh
```

The build script checks the downloaded tarball hash before extraction. The manifest
is recorded after a fresh build. Its binary hash is local to that build. The verifier
checks the header hash, the complete dynamic export inventory and that manifest before
linking. This detects substitutions after the build. It does not attest arbitrary
third-party binaries. Keep the build tree and the manifest together.

## Stages corresponding to tasks.md

1. Review the pinned map and the source manifest. Inventory existing Bitcoin and
   secp256k1 users in the parent before changing any shared dependency.
2. Start with source/test/contracts.cpp and contracts/run_contract_checks.py.
   Confirm positive compilation before testing refusals and isolated includes.
3. Change source/include/webcpp/bitcoin/values.hpp against source/test/unit.cpp.
   Check amount bounds, arithmetic and the category types without the kernel.
4. Exercise native ownership in primitives.hpp. Rebuild with SANITIZE=1 after
   lifetime changes. Keep the public value entry point free of native headers.
5. Regenerate test/vectors.hpp with test/vectors.py. Check round trips,
   truncations and signed raw outputs in test/acceptance.cpp.
6. Check consensus.hpp with the two witness bodies, a deliberately mismatched
   prevout and the two actual script verdicts. Compare native transaction state.
7. Use chain.hpp with two fresh regtest managers. Check a header-only read,
   a side branch, reorganization, stale mutation, undo at 101 and reopen.
8. Keep queue storage alive through manager and context destruction. Inspect
   overflow counters after shutdown. Use test_clock.hpp only in a test process.
9. Compare the typed draft with the independent Python fixture and force
   duplicate inputs through the native structural validator.
10. Complete the parent third-party target before trying the integrated Jamfiles.
    Run b2, project lint, documentation and CI in both repositories. Record those
    separately from the local runs. Only mark a task when committed and verified.

The adjacent source tree is the code for these stages. Each shell command exits
nonzero on failure. The recorded run is in results/. The individual cases are
indexed by the scenario matrix. The original design and spec live one directory up.

## Native b2 cross-check

Install Boost.Build (tested with the Debian Boost 1.83 tools). Run
`bash b2_reference.sh` with the same environment. The script creates its
own temporary root and loads source/build.jam. Its local Boost and config
aliases point at the supplied headers. The parent webcpp CI and Jamroot are
independent integration targets. Do not install that temporary root in a library.

The acceptance program additionally verifies signed Legacy, SegWit and Taproot
fixtures from Bitcoin Core v32.1, src/test/kernel/test_kernel.cpp, then changes
one byte of the Taproot signature. All four outcomes and statuses are compared
with the native API. The upstream license is in source/LICENSE-BITCOIN.txt.
The other regtest branches and witness variants are generated offline.
