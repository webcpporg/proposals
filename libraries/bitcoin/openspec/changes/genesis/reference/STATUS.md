# Native reference status

13 December 2026. Draft wrapper. The portable type exploration is in contracts/.
The new source/ tree is an executable C++20 reference with a separate native adapter.
Run build_kernel.sh and verify.sh as described in plan.md. The upstream migration
and the webcpp mainline release process remain independent of the reference results.

## Recorded on Linux x86-64

- GCC 14.2.0 and Boost 1.83 headers. Webcpp at 7553b4611f346f89b21aac408557b58171e77caa
  and config at 9fb4210bdd9099d0f825732daf9b34afa9f5e6e8.
- Core v32.1 at f0de87f040621468b956f01f526a43a010310501, built from
  the checked source tarball using CMake and Ninja. The shared library was
  compiled with C++ exceptions enabled. Its 136 exports match backend-api-map.md.
- The 13 historical contract probes passed. The live API has additional positive
  and rejection probes, including a deliberate missing-include control.
- Each of nine headers compiled alone. Unit, contract and acceptance programs
  passed with normal flags and again with -fno-exceptions -fno-rtti. All three
  also passed in the separate b2 harness. Example output matched.
- ASan and UBSan passed on the application with ASAN_OPTIONS=detect_leaks=0.
  LeakSanitizer failed to initialize its process inspection in this environment.
  Leak detection remains unverified. The linked Core binary was not instrumented.
- The 32 scenarios include runtime, compilation, build and review evidence.
  The matrix does not count document reviews as native tests. The queue test
  verifies loss before shutdown and safe drainage after close. Callback timing
  inside the destructor is not forced. The wrong-build test changes the ELF
  after recording the manifest. No other Core release was built.

## How to resume

Read plan.md and acceptance.md, then run verify.sh against a fresh kernel build.
The ten sections of ../tasks.md track the 52 production tasks. They stay open
until the corresponding changes are committed. The local draft does not record
an acceptance decision or a merged library. Open the dependency migration in
the parent before integrating the native target. The ordinary webcpp Jamroot
lanes, full project lint, generated API documentation, external CI, other
compilers and WebAssembly remain unverified. The native build needs storage,
threads, entropy and a correctly matched library. Never use a production
data directory for these tests.
