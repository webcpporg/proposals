## RENAMED Requirements

- FROM: `### Requirement: Build: The check of Boost 1.92`
- TO: `### Requirement: Build: The minimum Boost version`

## MODIFIED Requirements

### Requirement: Superproject: The collection and its model
The organization SHALL be a superproject, `webcpporg/webcpp`, that plays the part of `boostorg/boost` for the GitHub organisation `webcpporg` (the equivalent of `boostorg`): every library is header-only C++23 under the Boost Software License 1.0, lives in a repository of its own, and is checked out in the superproject as a submodule under `libs/<name>`. webcpp brings to C++ the libraries that other languages use for the web, each ported at an exact version of an original and proven against it, or a library of webcpp's own, and serves three targets with a purpose each: `emscripten` (the browser), `wasip2` and `wasip3` (WASI components run by wasmtime and by clouds), and `native` (a program that integrates closely with its operating system). Every webcpp-authored file SHALL be BSL-1.0 and the copyright notice is "Copyright (c) 2026 WebCpp.org". The six generated OpenSpec skill documents in the proposals repository SHALL retain their upstream MIT licence and metadata, with the full upstream copyright and permission notice preserved in `THIRD_PARTY_NOTICES.md`.

#### Scenario: A reader asks what a target is for
- **WHEN** `AGENTS.md` chapter 1 and `README.md` are read for the targets
- **THEN** emscripten is the browser, wasip2 and wasip3 are WASI components run by wasmtime and by clouds, and native is a program that wants close integration with its operating system

#### Scenario: A library of the collection
- **WHEN** `libs/xactor` is inspected
- **THEN** it is a git repository of its own whose remote is `webcpporg/xactor`, checked out as a submodule of the superproject, with header-only C++23 headers under `include/webcpp/xactor/`

### Requirement: Superproject: Prerequisites and pinned versions
The prerequisites SHALL be: Boost 1.93 or newer installed, and, for a library that links a compiled Boost library, Boost's sources of the same version; b2 (B2 5.6.2 measured); a C++23 compiler and standard library; Python 3.9 or newer; for WebAssembly, wasi-sdk 34 and wasmtime 50 (50.0.1 measured); for components, wit-bindgen 0.62.0 and the `wasi:http` WIT of WASI 0.2.12 and 0.3.0 (the `wit/deps` directories of the Rust crates `wasip2` 1.0.4 and `wasip3` 0.9.0); for the documentation, Node, MrDocs 2026.9.29 and clang++; for a library's oracle lane, Node and npm; for the lint, wasi-sdk 34's clang-format, clang-tidy and clang++ with the wasip2, wasip3 and (when a library declares it) emscripten toolsets; for emscripten, Emscripten 6.0.11 from emsdk and Node; for trystero, libsecp256k1 0.8.0, libdatachannel 0.24.6 and OpenSSL 3 until webcpp builds them from `third_party/`. Each toolchain MUST be installed by hand and configured in `user-config.jam`, until webcpp bundles the toolchains.

#### Scenario: The pins of the CI
- **WHEN** the CI's actions are read
- **THEN** they install Boost 1.93.0, wasi-sdk 34, wasmtime 50.0.1, wit-bindgen 0.62.0, the WASI WIT of crates `wasip2` 1.0.4 and `wasip3` 0.9.0, MrDocs 2026.9.29, Emscripten 6.0.11 and Node 26.7.0

#### Scenario: A toolset registered by hand
- **WHEN** `user-config.jam` holds the lines of the regions `wasi-sdk`, `wasip2` and `wasip3` of `tools/ci/wasi-sdk.jam`
- **THEN** b2 knows the toolsets `clang-wasip2` and `clang-wasip3` built against wasi-sdk, and `WASI_SDK` is poked to wasi-sdk's directory

#### Scenario: A standalone example
- **WHEN** a user compiles a library example directly against the installed headers
- **THEN** the example requires C++23 mode and Boost 1.93 or newer, as it does under b2

### Requirement: Superproject: b2 facts
The build SHALL account for these measured b2 facts, which `AGENTS.md` chapter 6 records: every b2 run unsets `CPATH`, `CPLUS_INCLUDE_PATH` and `C_INCLUDE_PATH` (the Jamroot refuses to run while one is set); a verdict is built from scratch with `-a`; `$(` inside an action is b2's, not the shell's, so shell command substitution is written with backquotes; an action of more than one command opens with `set -e`; `<build>no` is conditioned on the toolset, never on a derived feature such as `<target-os>`; a syntax error in a Jamfile only prints, so a target "not found" means the first lines of output are read; a subproject's target is named with its project (`b2 libs/xactor/test//scheduler`); `testing.launcher` applies to every toolset of one request, so a wasm lane and a native lane are two runs; b2's emscripten toolset runs a test with node itself and `testing.launcher=node` is refused; with `--out-xml` b2 exits 0 even when a test fails and the report's exit status is the verdict (it needs `--dump-tests`); b2 5.6.2's `--command-database` writes nothing so the compilation database comes from `tools/lint/compile_commands.py` reading `b2 -n -a`; every `-s` and environment variable is a global that `ARGV` alone tells apart; a free feature plays no part in a target's build directory; wasm32-wasip2 and wasm32-wasip3 are no system b2 knows, so the Jamroot adds `<target-os>wasi` after the toolsets load; a checkout path with a space builds; a target named `release-<word>`, `debug-<word>` or `profile-<word>` is no target, so the release check is `check-release`.

#### Scenario: A shell with CPATH
- **WHEN** b2 runs in a shell that sets `CPATH`
- **THEN** the Jamroot stops with "CPATH is set; unset it, or the compiler reads headers from it before the configured Boost"

#### Scenario: A release target name
- **WHEN** a target is declared `release-check`
- **THEN** b2 reads it as the variant `release` with a subfeature and stops, which is why the target is `check-release`

### Requirement: Build: One Jamroot, no library Jamroot
The build SHALL be b2 with the superproject's `Jamroot` as the single build configuration, as Boost's is: a library has no Jamroot, is developed inside a checkout of the superproject, and its `libs/<name>/build.jam` is found by the Jamroot's glob `libs/*/build.jam` and registered as `/webcpp/<name>` (`use-project` and `build-project`). A library whose submodule is not checked out has no `build.jam` and is not registered. The Jamroot MUST set, for every target, `<cxxstd>23`, `<warnings>extra` and `<warnings-as-errors>on`, `<link>static` for `<target-os>wasi` and for emscripten, and default to the `debug` variant with the build directory `bin`.

#### Scenario: A library is registered by its build.jam
- **WHEN** `libs/idna/build.jam` exists
- **THEN** `/webcpp/idna//idna` is a target any Jamfile can name, and `libs/idna/test`, `libs/idna/example` and `libs/idna/doc` join the aggregates `test`, `example` and `doc`

#### Scenario: Warnings are errors
- **WHEN** a header of a library triggers a `-Wextra` warning in a test
- **THEN** the build fails, since `<warnings-as-errors>on` applies to everything

#### Scenario: An auxiliary compiler invocation
- **WHEN** a standalone script, lint tool, reference generator or benchmark compiles or analyses webcpp code outside b2
- **THEN** it selects C++23 mode for the same target as the equivalent b2 invocation

### Requirement: Build: The minimum Boost version
The Jamroot SHALL find the installed Boost through `boost.use-project` (the `using boost` of `user-config.jam`, else `BOOST_ROOT`, else the compiler's default include path), read the version of the configured Boost from its `boost/version.hpp` with `grep`, or `findstr` on Windows, and refuse any version older than 1.93 (`109300`) by compiling `tools/test/boost_version.cpp` as a configuration check cached by a name that holds Boost's directory and version. When Boost cannot be used the build MUST stop before it compiles anything and print the exact `using boost` line to add, naming the keg when a package manager's Boost is installed (`/opt/homebrew/opt/boost`, `/usr/local/opt/boost`, `/opt/local`, `/usr/local`, `/usr`); a Boost whose `#define BOOST_VERSION <number>` line cannot be read stops the build too, naming the directory. Boost's headers are system headers: `-isystem` on gcc, `--system-header-prefix=boost/` on clang and emscripten, `/external:I` and `/external:W0` on MSVC, which also defines `BOOST_ALL_NO_LIB`.

#### Scenario: Homebrew's Boost is not configured
- **WHEN** Boost 1.93.0 is installed in `/opt/homebrew/opt/boost` and no `using boost` names it
- **THEN** b2 stops with "Boost 1.93 or newer was not found" and prints `using boost : 1.93 : <include>/opt/homebrew/opt/boost/include <library>/opt/homebrew/opt/boost/lib ;`

#### Scenario: An older Boost
- **WHEN** the configured Boost is 1.92
- **THEN** b2 stops with "Boost 1.93 or newer is required, and Boost 1.92.0 was found in <directory>"

#### Scenario: The configured version passes the minimum
- **WHEN** the selected headers define `BOOST_VERSION` to 109300 or greater
- **THEN** the minimum version check succeeds and compiled dependencies still require sources of the selected version

### Requirement: Build: Boost's compiled libraries from its sources
A compiled Boost library that a webcpp library needs SHALL be built by webcpp from Boost's own sources for every target, as `/webcpp//boost_url`, `/webcpp//boost_charconv` and `/webcpp//boost_locale` (`tools/boost/Jamfile`, a project `/webcpp/boost-libraries`, each Jamroot alias checking the sources first), static and built once per variant; a library adds e.g. `<library>/webcpp//boost_url` to its target's usage requirements and never `/boost//url` (which would link the system's) nor `/webcpp/boost-libraries//boost_url`. The sources are a tree with Boost's `boost/version.hpp` and `libs/<library>/src` for each library, found at `-sBOOST_SOURCE=<dir>` on b2's command line (which wins), else `BOOST_SOURCE` as a `user-config.jam` `modules.poke` or the environment gives it, else `.local/boost-source`, which `bash tools/ci/actions/boost/install.sh source .local/boost-source` fills from the archive the CI uses, checked against its SHA-256 and marked by `.webcpp-boost-source`; the script replaces only a directory that holds the marker and refuses any other by name before downloading. When a target needs the tree and it is missing, its version is not the configured Boost's, the configured version is unknown (Boost on the default include path), or it lacks the library's sources, the build MUST stop naming why and the fix. Boost.Cobalt is not one of these libraries: webcpp's library Cobalt ships its own sources (`libs/cobalt/sources.json`) and builds them in its own project, `/webcpp/cobalt`, so neither the Jamroot nor `/webcpp/boost-libraries` declares a Cobalt target.

#### Scenario: lexical links Boost.URL
- **WHEN** `libs/lexical/build.jam` names `<library>/webcpp//boost_url`
- **THEN** `b2 libs/lexical/test` builds Boost.URL's sources once per variant and links them statically

#### Scenario: Sources of another version
- **WHEN** `.local/boost-source` holds Boost 1.92's sources and the configured Boost is 1.93.0
- **THEN** the build stops naming both versions

#### Scenario: A user's tree is never replaced
- **WHEN** `install.sh source <dir>` is given a directory with no marker, such as an installed Boost's include directory
- **THEN** it refuses by name and downloads nothing

### Requirement: Build: Boost.JSON, Boost.Test and the throw handler as objects
The Jamroot SHALL provide `/webcpp//boost_json` (a static library of `tools/boost_json.cpp`, which compiles Boost.JSON's definitions with `<boost/json/src.hpp>` in one translation unit, once per variant so that a user's `exception-handling=off` reaches it) and `/webcpp//throw_exception`; `tools/boost_test_runner.cpp` compiles Boost.Test's header-only framework as one object of a `webcpp.boost-test` suite, always with exceptions, so that the CI installs no compiled `unit_test_framework`. A library that needs Boost.JSON puts `<library>/webcpp//boost_json` in its target's usage requirements, as xstate's `build.jam` does. The `/webcpp//boost_json` target MUST propagate `/webcpp//boost_charconv` for the same target and exception variant.

#### Scenario: xstate links Boost.JSON
- **WHEN** a program names `/webcpp/xstate//xstate`
- **THEN** `/webcpp//boost_json` is built once per variant and linked statically

#### Scenario: A Boost.Test suite
- **WHEN** a Jamfile declares `webcpp.boost-test machine : machine_test.cpp ;`
- **THEN** the suite is built native only, whatever the Jamfile's targets, with the framework object, and run with `--log_level=error --color_output=no`

#### Scenario: Numeric conversion with Boost.JSON
- **WHEN** a program declares only `/webcpp//boost_json` for Boost.JSON and parses and serializes a floating-point number
- **THEN** it links with the matching Boost.Charconv implementation without naming another target

#### Scenario: A monotonic arena returns a dynamic block
- **WHEN** a consumer uses an upstream memory resource for `boost::json::monotonic_resource` and releases the arena
- **THEN** the upstream resource sees the same pointer, size and alignment for each deallocation as for the corresponding allocation

### Requirement: Library: meta/libraries.json
Each library's `meta/libraries.json` SHALL be Boost's file with webcpp's `"port-of"`: one object with `key` (equal to the directory's name), `name`, `authors` (`["R"]`), `description` (one sentence), `category` (a list of at least one string), `maintainers` (`["R <github.overboard312@passmail.net>"]`), `cxxstd` (`"23"`) and `port-of`, which is `null` for a library of webcpp's own and otherwise an object with `name`, `language`, `version`, `url` (an `https` URL) and `licence`. `name`, `description` and `port-of` are required, and every field of `port-of`; `tools/doc/libraries.py` MUST fail the doc build, naming the file and the field, otherwise, and a list of more than one object is an error (webcpp holds one library per directory).

#### Scenario: lexical's metadata
- **WHEN** `libs/lexical/meta/libraries.json` is read
- **THEN** its key is `lexical`, its category `["Parsing", "String"]`, its `cxxstd` `"23"` and its `port-of` `null`

#### Scenario: A port's metadata
- **WHEN** xstate's `port-of` is read
- **THEN** it names XState, TypeScript, 5.33.2, `https://github.com/statelyai/xstate` and MIT

#### Scenario: A malformed port-of
- **WHEN** a `port-of` lacks its `licence`
- **THEN** the doc build fails naming the file and the field

### Requirement: Library: The language and what a library builds on
A library SHALL be C++23 and header-only, and build on, in this order: what webcpp already has; then Boost; then the C++ Alliance's libraries; then the standard library; then a library from outside that follows Boost, the standard library and the standards of its field; then a C++ port of a very widely used C library; and only then an implementation of its own. The same order governs each function an implementation of its own writes (a hash is Boost.Hash2's before anything else, a JSON parser Boost.JSON's), and within Boost the newest library of a kind is preferred (Coroutine2 over Coroutine, Variant2 over Variant, Hash2 over ContainerHash for new hashing, Unordered's flat maps, Charconv over a hand-written conversion). A library from outside comes in after the owner's review with the reason in the library's documentation, and MUST be wrapped behind an interface that follows its counterpart in the standard library or Boost, so that it is an implementation detail the user never names and another implementation can replace it (trystero hides libdatachannel behind its backend interface, with the browser's WebRTC as the other backend). Every library is written to be taken to the web: its memory, I/O and scheduling are its user's to customize, and on emscripten it uses what the browser offers.

The public configuration MUST reject a compiler mode older than C++23 or Boost headers older than 1.93. The organization minimum SHALL govern current builds and examples even when a library's original specification shows an older command. Recorded build transcripts, results, patches and pinned upstream source snapshots MUST keep their original versions.

#### Scenario: An older library example
- **WHEN** a contributor builds a current example whose original proposal showed `-std=c++20`
- **THEN** they select C++23 and Boost 1.93 or newer, keeping the original proposal's recorded results unchanged

#### Scenario: A hash in a new library
- **WHEN** a library needs a hash
- **THEN** it uses Boost.Hash2 before any custom hash

#### Scenario: OpenSSL
- **WHEN** a library needs OpenSSL
- **THEN** it comes in after the owner's review with the reason in its documentation, because OpenSSL is the standard of its field

#### Scenario: An installed library sees old Boost headers
- **WHEN** a consumer compiles the public webcpp configuration with Boost 1.92.0
- **THEN** compilation fails with a diagnostic identifying the Boost 1.93 minimum

#### Scenario: The consumer selects an older language mode
- **WHEN** a program includes the public webcpp configuration in C++20 mode
- **THEN** compilation fails with a diagnostic identifying the C++23 requirement

### Requirement: Lint: clang-format and the shared style
The rule `clang-format` SHALL fail when any C++ file (`.cpp`, `.hpp`) is not formatted as the root `.clang-format` says (`clang-format --dry-run -Werror`): `Language: Cpp`, `BasedOnStyle: Google`, `Standard: c++23`, `ColumnLimit: 100`, `IndentWidth: 4`, `AccessModifierOffset: -4`, `ContinuationIndentWidth: 4`, `UseTab: Never`, `AllowShortFunctionsOnASingleLine: Inline`, `AllowShortIfStatementsOnASingleLine: Never`, `AllowShortLoopsOnASingleLine: false`, `AllowShortCaseLabelsOnASingleLine: true`, `DerivePointerAlignment: false`, `PointerAlignment: Left`, `IncludeBlocks: Preserve`, `SortIncludes: CaseSensitive`, `SeparateDefinitionBlocks: Always`, `EmptyLineBeforeAccessModifier: LogicalBlock` and `CommentPragmas: '^ IWYU pragma:|^ *\|'`. `clang-format -i` fixes it. A library's own `.clang-format` MAY inherit the root's with `InheritParentConfig` and add only what its code needs.

#### Scenario: A 101-column line
- **WHEN** a header holds a code line of 101 columns that clang-format would wrap
- **THEN** the rule fails with "some C++ files are not formatted; run clang-format -i on them"

#### Scenario: A table in a comment
- **WHEN** a comment line starts with `|`
- **THEN** clang-format neither splits it at the column limit nor joins it with the next

### Requirement: Lint: clang-tidy and its compilation database
The rule `clang-tidy` SHALL analyse, with every warning an error, the compilation database `tools/lint/compile_commands.py` writes from b2's dry runs (`b2 -n -a`, since b2 5.6.2's `--command-database` writes nothing), one per target the libraries declare: every test and example natively, with every program an own lane builds on that target, or on none (a served component, which only its lane builds), and each source that no native program compiles with the command of the first target that compiles it (wasip2, wasip3, else emscripten). A WebAssembly command MUST name wasi-sdk's `clang++` with that target's `--target`, to which the lint adds no host target or SDK, once the dry run of that target has generated the bindings its commands include (so the lint needs wit-bindgen and the WIT); an emscripten command names Emscripten's `em++`, which clang-tidy cannot run, and is analysed with wasi-sdk's `clang++` in its place after the words `em++ <its options> --cflags` prints (target `wasm32-unknown-emscripten`, the sysroot in Emscripten's cache, the `-iwithsysroot` directories, the words of its exceptions), less the settings of em++ alone. Findings are reported in a library's public headers, in the headers of its tests and examples and in those of its JavaScript module, never in Boost's, the standard library's or a dependency's (`HeaderFilterRegex: '(^|/)(include/webcpp|libs/[^/]+/(test|example|js))/'`). A WebAssembly command whose compiler is neither wasi-sdk's `clang++` nor, on emscripten, Emscripten's `em++`, a declared target whose toolset is not configured, a file of two kinds of compiler, and a served program in no own lane MUST fail it by name.

#### Scenario: A WebAssembly command with another compiler
- **WHEN** a dry run's WebAssembly command names a compiler that is not wasi-sdk's `clang++`
- **THEN** the lint fails by name, because it would analyse the command as a native one

#### Scenario: Boost is not analysed
- **WHEN** Boost's header triggers a clang-tidy check
- **THEN** it is not reported, since the header filter covers only webcpp's headers and its tests, examples and JavaScript module

### Requirement: CI: The lanes
The jobs `lanes` SHALL run `matrix.py lane <entry>` once per lane of the plan, which registers the lane's toolset in `.local/user-config.jam` with its version, prints the lane command and runs it, and uploads `<lane>.xml` as the artifact `lane-<id>`. The lanes are: `gcc-14` (ubuntu-24.04, `gcc-14`, in a container with no network), `gcc-15` (ubuntu-26.04), `clang-linux-18` (ubuntu-24.04, `clang-18` on libstdc++, in a container with no network), `clang-linux-22` (ubuntu-26.04, `clang-22` on libstdc++), `clang-darwin-<version>` (macos-15, Apple Clang, its version read from `clang++ -dumpversion`), `msvc-14.3` (windows-2022, Visual Studio 2022), `msvc-14.5` (windows-2025, Visual Studio 2026), `emscripten` (ubuntu-24.04, Emscripten 6.0.11 from emsdk with its system libraries built in the cache the action restores, and Node 26.7.0 through the wrapper of the emsdk action) and `wasip2` and `wasip3` (ubuntu-24.04, `clang-wasip2` and `clang-wasip3` with wasi-sdk 34, wasmtime 50.0.1, wit-bindgen 0.62.0 and the WASI WIT, for every library). The Clang lanes on libstdc++ stay because a regression of xactor's guarantee 28 is caught only there; the MSVC lanes add `address-model=64 embed-manifest-via=linker --abbreviate-paths` (b2 abbreviates each word of a toolset directory, and `msvc-14.3` and `msvc-14.5` are their own abbreviations, which `tools/ci/matrix_test.py` checks with b2's own rule).

Every lane that builds webcpp code SHALL select C++23 and use the pinned Boost headers. If a lane links compiled Boost dependencies, it MUST use the corresponding source release and target.

#### Scenario: A cross-compiled JSON consumer
- **WHEN** a WASI or Emscripten lane builds a webcpp program that links Boost.JSON
- **THEN** Boost.JSON and Boost.Charconv are built for that target and the program uses the C++23 language mode

#### Scenario: The lane list
- **WHEN** `tools/ci/matrix.py`'s `LANES` is read
- **THEN** it holds gcc-14, gcc-15, clang-linux-18, clang-linux-22, clang-darwin, msvc-14.3, msvc-14.5, emscripten, wasip2 and wasip3

#### Scenario: A lane run locally
- **WHEN** a contributor runs `python3 tools/ci/matrix.py lane '<entry>' -- --build-dir=bin/lane-gcc-15`
- **THEN** the lane runs exactly as the CI runs it, with the arguments after `--` handed to b2

### Requirement: CI: The actions of the repository
The CI SHALL install its tools with composite actions under `tools/ci/actions/`, each a script beside its `action.yml`: `boost` downloads `boost_1_93_0.tar.gz` from `https://archives.boost.io/release/1.93.0/source/` (the gzip archive, since Windows Server 2022's `tar.exe` has no bzip2) checked against SHA-256 `63439228b95bae035ca1c61c3e30fce9d85ffd1adb3ccb759ef99f017b9aa9c2`, builds b2 with `bootstrap`, installs Boost's headers (`--with-headers`, `--layout=system`, in `<prefix>/include/boost`) and b2 (`b2-install-layout=standard`, in `<prefix>/bin`) into a prefix cached per image, keeps beside them in `<prefix>/source` the archive's `boost/version.hpp`, every `libs/<library>/src` and the marker `.webcpp-boost-source`, writes the `using boost` line of `.local/user-config.jam` with the `modules.poke : BOOST_SOURCE` that names it, puts b2 on `PATH` on Linux, macOS and Windows, fails the action before caching when the prefix lacks the headers, b2 or the sources, and refuses an empty or relative prefix (b2 given an empty `--prefix` installs into `/usr/local`); `wasi-sdk` installs wasi-sdk 34 into `.local/wasi-sdk`; `wasmtime` installs wasmtime 50.0.1 on `PATH`; `mrdocs` installs MrDocs 2026.9.29 into `.local/mrdocs`; `node` sets up Node 26.7.0 with npm's cache keyed on the lock files of `tools/doc`, `tools/lint`, every library's `test/oracle` and the site's; `wit-bindgen` installs wit-bindgen 0.62.0 (the release's archive for the runner's system and processor, the program alone) into `.local/wit-bindgen`; `wasi-wit` installs the `wit/deps` directories of the crates `wasip2` 1.0.4 and `wasip3` 0.9.0 from `https://static.crates.io/crates/` into `.local/wasi-wit/p2` and `.local/wasi-wit/p3`, both replacing what an earlier install left.

#### Scenario: The Boost prefix on Windows
- **WHEN** the Boost action installs on Windows
- **THEN** the headers go to `<prefix>/include/boost` and b2 to `<prefix>/bin`, since Boost's default layout there is versioned and b2's portable layout ignores `--bindir`

#### Scenario: An empty prefix
- **WHEN** the action is given an empty prefix
- **THEN** it refuses, because b2 would otherwise install into `/usr/local`

#### Scenario: A runner still has the previous archive's prefix
- **WHEN** CI provisions Boost 1.93.0 on a runner with a cached 1.92.0 prefix
- **THEN** the action selects a distinct cache key and provides b2, headers and matching library sources from the pinned archive

### Requirement: CI: The emsdk action
The `emsdk` action SHALL install Emscripten 6.0.11 into `.local/emsdk` on Linux and macOS, x86-64 and arm64: the emsdk repository at the commit of its tag `6.0.11`, fetched by its hash with git (the install fails unless `HEAD` is the pinned commit, and keeps no `.git`), and every archive `emsdk install 6.0.11` installs from (the release's binaries, Node 24.19.0 and, on macOS, Python 3.13.3), each downloaded first and checked against the SHA-256 it records (emsdk checks none; it runs with `EMSDK_KEEP_DOWNLOADS=1`, under which an archive it downloads besides them fails the action, naming it, before `emsdk activate`); a release whose binaries hold no `install/emscripten/node_modules` fails before emsdk runs. It checks that `emcc --version` names `6.0.11 (a0014542110d6078c3a1a7941fa1ddb3a2281f16)`, installs `tools/ci/actions/emsdk/node.sh` as `.local/emscripten/node` (the node the toolset runs a program with, which refuses `--experimental-wasm-threads` without a word since the emscripten toolset in the b2 shipped with Boost 1.93 probes Node with that flag), gives the later steps `EM_CACHE` (`.local/emscripten-cache` by its resolved path, outside the emsdk) and warms that cache (it runs `emcc --version` once and fails unless `em++ --version` then says nothing more). On a cache miss it builds with `embuilder` the system libraries the lanes link (libc, libc++ and libc++abi in their debug, exception and noexcept variants, compiler-rt, dlmalloc, the unwinder and the default stubs); the emsdk and the cache are cached together, keyed on the version, the runner and the action's files; a job that only parses Emscripten's headers (docs, lint) gives `libraries: 'false'`. The toolset's lines are the regions `emsdk` and `emscripten` of `tools/ci/emsdk.jam`.

#### Scenario: A different commit of emsdk
- **WHEN** the fetched emsdk's `HEAD` is not the pinned commit
- **THEN** the action fails

#### Scenario: The node wrapper
- **WHEN** b2's emscripten toolset probes Node with `--experimental-wasm-threads`
- **THEN** `.local/emscripten/node` refuses the flag silently, so no output of b2 holds Node's error
