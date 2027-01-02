## MODIFIED Requirements

### Requirement: Superproject: Prerequisites and pinned versions
The prerequisites SHALL be: Boost 1.93 or newer installed, and, for a library that links a compiled Boost library, Boost's sources of the same version; b2 (B2 5.6.2 measured); a C++23 compiler; Python 3.9 or newer; for WebAssembly, wasi-sdk 34 and wasmtime 50.0.1; for components, wit-bindgen 0.62.0 and the `wasi:http` WIT of WASI 0.2.12 and 0.3.0 (the `wit/deps` directories of the Rust crates `wasip2` 1.0.4 and `wasip3` 0.9.0); for the documentation, Node, MrDocs 2026.9.29 and clang++; for a library's oracle lane, Node and npm; for the lint, the separately pinned clang-tidy 24 and wasi-sdk 34's clang-format and clang++ with the wasip2, wasip3 and (when a library declares it) emscripten toolsets; for emscripten, Emscripten 6.0.11 from emsdk and Node; for trystero, libsecp256k1 0.8.0, libdatachannel 0.24.6 and OpenSSL 3 until webcpp builds them from `third_party/`. Each toolchain MUST be installed by hand and configured in `user-config.jam`, until webcpp bundles the toolchains.

#### Scenario: The pins of the CI
- **WHEN** the CI's actions are read
- **THEN** they install Boost 1.93.0, wasi-sdk 34, the separate clang-tidy 24 for lint and tools, wasmtime 50.0.1, wit-bindgen 0.62.0, the WASI WIT of crates `wasip2` 1.0.4 and `wasip3` 0.9.0, MrDocs 2026.9.29, Emscripten 6.0.11 and Node 26.7.0

#### Scenario: A toolset registered by hand
- **WHEN** `user-config.jam` holds the lines of the regions `wasi-sdk`, `wasip2` and `wasip3` of `tools/ci/wasi-sdk.jam`
- **THEN** b2 knows the toolsets `clang-wasip2` and `clang-wasip3` built against wasi-sdk, and `WASI_SDK` is poked to wasi-sdk's directory

### Requirement: Superproject: Machine-local setup and where tools are found
`.local/` SHALL be git-ignored and hold what one machine needs: `.local/user-config.jam`, `.local/wasi-sdk/`, `.local/clang-tidy/`, `.local/mrdocs/`, `.local/wit-bindgen/`, `.local/wasi-wit/p2` and `p3`, `.local/emsdk` with Emscripten's cache in `.local/emscripten-cache`, `.local/boost-source`, and trystero's `.local/secp256k1-native`, `.local/secp256k1-emscripten`, `.local/libdatachannel` and `.local/openssl`. A tool the build looks up itself MUST be taken from the path its `-s` option gives on b2's command line (never the environment), else from `.local/`, else from `PATH`: `-sMRDOCS`, `-sWIT_BINDGEN`, `-sWASI_WIT_P2` and `-sWASI_WIT_P3`, `-sWASMTIME` (looked up when a served test runs), `-sWASI_SDK` (for a component a script builds) and `-sWEBCPP_EMSDK`. When a tool is needed and not found the build stops, naming it and every place it looked; a native `b2 test` needs none of the component tools.

#### Scenario: wit-bindgen is looked up only when needed
- **WHEN** `b2 test` runs with the host's toolset
- **THEN** wit-bindgen, the WIT and wasmtime are never looked for

#### Scenario: A missing tool is named
- **WHEN** `b2 toolset=clang-wasip2 testing.launcher=wasmtime libs/wasi/test` runs on a machine without wit-bindgen
- **THEN** the build stops naming wit-bindgen, `-sWIT_BINDGEN=<path>`, `.local/wit-bindgen/wit-bindgen` and `PATH`

### Requirement: Lint: Invocation, scope and verdict
`tools/lint/lint.sh --clang-format <path> --clang-tidy <path> [--shard K/N]` SHALL lint the superproject and every library of `libs/` that is a repository of its own (a directory with `.git`, so a local `git init` counts) on what git tracks and what it would track (untracked, not ignored), so a new file is linted before it is added, and nothing under `third_party/libs/`, which keeps its own style and licence; a symbolic link is not read. The formatter MUST come from WASI SDK 34. The analyser MUST come from the independent clang-tidy 24 pin. A different LLVM major is a usage error. It prints each rule's section as `== <rule> ==`, ends with `lint: clean` and exit 0 when every rule passes, or with `lint: failed: <rule>` for each rule that failed and exit 1, and exits 2 on a usage error (an unknown argument, a missing or non-executable tool, a malformed `--shard`, or a root that is not a git repository). The twenty-seven rules are `shipped source integrity`, `clang-format`, `clang-tidy`, `io_context::run`, `fluent chains`, `returns *this`, `em dash`, `JSON literals`, `licence notice`, `banned word`, `no clock, disk or network`, `entropy sources`, `raw b2 rules`, `Doc Comments`, `Pyright`, `Python line length`, `Python blank lines`, `Jam comment width`, `path.exists native`, `octal escapes`, `javascript unformatted`, `include boundaries`, `bare throw`, `Doc Comment code spans`, `changelog form`, `canary pins` and `nodiscard results`, in the order of the script, with the rest of the rules running after a failure.

#### Scenario: A clean tree
- **WHEN** `tools/lint/lint.sh --clang-format <wasi-sdk>/bin/clang-format --clang-tidy .local/clang-tidy/bin/clang-tidy` runs on a tree with no finding
- **THEN** it ends with `lint: clean` and exits 0

#### Scenario: A usage error
- **WHEN** `--shard 3/2` is given
- **THEN** the lint prints "--shard 3/2: K is greater than N" and exits 2

#### Scenario: A new file is linted before it is added
- **WHEN** an untracked, non-ignored `.hpp` has no licence notice
- **THEN** the rule `licence notice` fails naming it

#### Scenario: TIDY-001 Refuse an older analyser
- **GIVEN** a valid SDK formatter and a clang-tidy reporting LLVM 23
- **WHEN** the user supplies both paths to the shared lint
- **THEN** the command names the required LLVM version and exits 2

### Requirement: Lint: clang-tidy and its compilation database
The rule `clang-tidy` SHALL analyse, with every warning an error, the compilation database `tools/lint/compile_commands.py` writes from b2's dry runs (`b2 -n -a`, since b2 5.5.3's `--command-database` writes nothing), one per target the libraries declare: every test and example natively, with every program an own lane builds on that target, or on none (a served component, which only its lane builds), and each source that no native program compiles with the command of the first target that compiles it (wasip2, wasip3, else emscripten). The lint MUST locate the SDK's `clang++` beside the selected clang-format. A WASIp2 or WASIp3 command MUST name wasi-sdk's `clang++`, use that target's `--target` and carry the SDK's `share/wasi-sysroot` explicitly in the database, with no host target or SDK. The dry run first generates the bindings the commands include (so the lint needs wit-bindgen and the WIT). An emscripten command names Emscripten's `em++`, which clang-tidy cannot run, and is analysed with wasi-sdk's `clang++` in its place after the words `em++ <its options> --cflags` prints (target `wasm32-unknown-emscripten`, the sysroot in Emscripten's cache, the `-iwithsysroot` directories, the words of its exceptions), less the settings of em++ alone. Findings are reported in a library's public headers, in the headers of its tests and examples and in those of its JavaScript module, never in Boost's, the standard library's or a dependency's (`HeaderFilterRegex: '(^|/)(include/webcpp|libs/[^/]+/(test|example|js))/'`). A WebAssembly command whose compiler is neither wasi-sdk's `clang++` nor, on emscripten, Emscripten's `em++`, a declared target whose toolset is not configured, a file of two kinds of compiler, and a served program in no own lane MUST fail it by name.

#### Scenario: A WebAssembly command with another compiler
- **WHEN** a dry run's WebAssembly command names a compiler that is not wasi-sdk's `clang++`
- **THEN** the lint fails by name, because it would analyse the command as a native one

#### Scenario: Boost is not analysed
- **WHEN** Boost's header triggers a clang-tidy check
- **THEN** it is not reported, since the header filter covers only webcpp's headers and its tests, examples and JavaScript module

#### Scenario: TIDY-002 Keep the SDK when the analyser is elsewhere
- **GIVEN** clang-format in the SDK and a clang-tidy installed under a separate prefix
- **WHEN** the lint constructs native, WASIp2 and WASIp3 entries
- **THEN** each WASI entry retains its WASI target and names the WASI sysroot
- **AND** the native entry receives no WASI sysroot

#### Scenario: TIDY-003 Keep Emscripten's target settings
- **GIVEN** a source built only with Emscripten and its exception mode
- **WHEN** the compilation database replaces the driver for analysis
- **THEN** the command uses the SDK compiler with the Emscripten target, cache sysroot, include paths and exception options
- **AND** it receives no WASI sysroot

### Requirement: CI: The lint job
The job `lint` SHALL run `tools/lint/lint.sh` in twelve shards (`--shard 1/12` to `12/12`, a matrix whose job names show `Lint (K/N)`), with wasi-sdk 34's clang-format and clang++, the independently installed clang-tidy 24, Node, Clang 18 as b2's default toolset and the wasip2 and wasip3 toolsets after it (`matrix.py register clang-18 wasip2 wasip3`), wit-bindgen and the WASI WIT, which the WASI dry runs of the compilation database need; when the plan's `has-emscripten` is `true`, the emscripten toolset after them and emsdk without its system libraries; when `lint-external` is `true`, the external libraries built with Clang 18 (libsecp256k1 for emscripten too when `has-emscripten` is); and the full history (`fetch-depth: 0`) of the superproject and of the library, since the banned-word rule reads every commit.

#### Scenario: The history is fetched whole
- **WHEN** the lint job checks out
- **THEN** it uses `fetch-depth: 0`, so the banned-word rule can read every commit

#### Scenario: TIDY-004 Reuse the selection across libraries
- **WHEN** either the superproject or a library starts the reusable lint workflow
- **THEN** each shard supplies the pinned analyser and the SDK formatter to the same lint script

### Requirement: CI: The tools job and actionlint
The job `tools`, for the superproject only (`if: inputs.library == ''`), SHALL run every `tools/**/*_test.py` in eight shards with Clang 18 and the wasip2, wasip3 and emscripten toolsets, wasi-sdk, the same clang-tidy 24 as the lint job, wasmtime, wit-bindgen, the WASI WIT, emsdk, Node and MrDocs, each failure named; the tests of the emscripten target share the cache the emsdk action restores; a suite run by `harness.run_cases` runs its slice of cases in every shard and every other suite runs whole in one shard, in turn. The job `actionlint` MUST download actionlint 1.7.12, checked against its SHA-256, and run it on every workflow of the superproject and of `libs/*` with `.github/actionlint.yaml` (which declares the self-hosted-runner label `ubuntu-26.04`, a GitHub image GA since 2026-09-17 that actionlint 1.7.12 predates); it also runs clean locally before a workflow change is committed.

#### Scenario: A workflow with a typo
- **WHEN** a workflow references an undefined input
- **THEN** actionlint fails the job, naming the file and line

#### Scenario: TIDY-005 Exercise the shared analyser in the tools job
- **WHEN** a tools shard runs a lint integration test
- **THEN** it exercises the separate clang-tidy and the SDK formatter used in the lint job

## ADDED Requirements

### Requirement: Lint: Pin and verify the standalone analyser

The superproject SHALL install clang-tidy from LLVM revision
`f11cb31a3155f587beacc7903020b8e565d7b01f` under `.local/clang-tidy/` using
`tools/ci/actions/clang-tidy/install.sh`. On supported Linux hosts it SHALL
verify each Ubuntu Noble package against the pinned SHA-256 value before
extraction. A source build MUST use the archive of the same revision and
verify its SHA-256 before extraction. A failed verification MUST stop the
installation. Neither installation path may replace the SDK.

#### Scenario: TIDY-006 A damaged package
- **GIVEN** one downloaded package differs from the pinned checksum
- **WHEN** the installer checks the archive
- **THEN** installation fails before extracting that package or publishing the new installation

#### Scenario: TIDY-007 Build on another host
- **WHEN** a contributor selects `install.sh --source`
- **THEN** the installer builds clang-tidy from the checked LLVM source archive and installs its resource headers alongside the tool

### Requirement: Lint: Check the two corrected diagnostics

The regression suite SHALL accept a deliberate `explicit(false)`
conversion and a reference template argument with no redundant source
parentheses. The suite MUST exercise both diagnostics on real violations
with warnings treated as errors. Tool failure alone does not satisfy a
negative case.

#### Scenario: TIDY-008 Intentional conversion and template reference
- **WHEN** the analyser checks the unmodified reference probe with the project configuration
- **THEN** it reports neither `misc-explicit-constructor` nor `readability-redundant-parentheses` and exits successfully

#### Scenario: TIDY-009 An unmarked conversion
- **WHEN** the declaration omits the deliberate `explicit(false)` marker
- **THEN** the analyser rejects the conversion with `misc-explicit-constructor` as an error

#### Scenario: TIDY-010 Real parentheses
- **WHEN** the input encloses a return expression in redundant parentheses
- **THEN** the analyser rejects that expression with `readability-redundant-parentheses` as an error
