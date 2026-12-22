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
The prerequisites SHALL be: Boost 1.92 or newer installed, and, for a library that links a compiled Boost library, Boost's sources of the same version; b2 (B2 5.5.3 measured); a C++23 compiler; Python 3.9 or newer; for WebAssembly, wasi-sdk 34 and wasmtime 47 (47.0.3 measured); for components, wit-bindgen 0.62.0 and the `wasi:http` WIT of WASI 0.2.12 and 0.3.0 (the `wit/deps` directories of the Rust crates `wasip2` 1.0.4 and `wasip3` 0.9.0); for the documentation, Node, MrDocs 2026.9.29 and clang++; for a library's oracle lane, Node and npm; for the lint, wasi-sdk 34's clang-format, clang-tidy and clang++ with the wasip2, wasip3 and (when a library declares it) emscripten toolsets; for emscripten, Emscripten 6.0.11 from emsdk and Node; for trystero, libsecp256k1 0.8.0, libdatachannel 0.24.6 and OpenSSL 3 until webcpp builds them from `third_party/`. Each toolchain MUST be installed by hand and configured in `user-config.jam`, until webcpp bundles the toolchains.

#### Scenario: The pins of the CI
- **WHEN** the CI's actions are read
- **THEN** they install Boost 1.92.0, wasi-sdk 34, wasmtime 47.0.3, wit-bindgen 0.62.0, the WASI WIT of crates `wasip2` 1.0.4 and `wasip3` 0.9.0, MrDocs 2026.9.29, Emscripten 6.0.11 and Node 26.7.0

#### Scenario: A toolset registered by hand
- **WHEN** `user-config.jam` holds the lines of the regions `wasi-sdk`, `wasip2` and `wasip3` of `tools/ci/wasi-sdk.jam`
- **THEN** b2 knows the toolsets `clang-wasip2` and `clang-wasip3` built against wasi-sdk, and `WASI_SDK` is poked to wasi-sdk's directory

### Requirement: Build: One Jamroot, no library Jamroot
The build SHALL be b2 with the superproject's `Jamroot` as the single build configuration, as Boost's is: a library has no Jamroot, is developed inside a checkout of the superproject, and its `libs/<name>/build.jam` is found by the Jamroot's glob `libs/*/build.jam` and registered as `/webcpp/<name>` (`use-project` and `build-project`). A library whose submodule is not checked out has no `build.jam` and is not registered. The Jamroot MUST set, for every target, `<cxxstd>23`, and for MSVC the option `/std:c++23` itself (b2 5.5.3's msvc toolset maps `<cxxstd>` 14, 17, 20 and `latest` alone to an option), `<warnings>extra` and `<warnings-as-errors>on`, `<link>static` for `<target-os>wasi` and for emscripten, and default to the `debug` variant with the build directory `bin`.

#### Scenario: A library is registered by its build.jam
- **WHEN** `libs/idna/build.jam` exists
- **THEN** `/webcpp/idna//idna` is a target any Jamfile can name, and `libs/idna/test`, `libs/idna/example` and `libs/idna/doc` join the aggregates `test`, `example` and `doc`

#### Scenario: Warnings are errors
- **WHEN** a header of a library triggers a `-Wextra` warning in a test
- **THEN** the build fails, since `<warnings-as-errors>on` applies to everything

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
A library SHALL be C++23 and header-only, MUST use of C++23 only what the compiler and the standard library of every lane have (`CODING-GUIDELINES.md` chapter 4 lists what was measured missing), and build on, in this order: what webcpp already has; then Boost; then the C++ Alliance's libraries; then the standard library; then a library from outside that follows Boost, the standard library and the standards of its field; then a C++ port of a very widely used C library; and only then an implementation of its own. The same order governs each function an implementation of its own writes (a hash is Boost.Hash2's before anything else, a JSON parser Boost.JSON's), and within Boost the newest library of a kind is preferred (Coroutine2 over Coroutine, Variant2 over Variant, Hash2 over ContainerHash for new hashing, Unordered's flat maps, Charconv over a hand-written conversion). A library from outside comes in after the owner's review with the reason in the library's documentation, and MUST be wrapped behind an interface that follows its counterpart in the standard library or Boost, so that it is an implementation detail the user never names and another implementation can replace it (trystero hides libdatachannel behind its backend interface, with the browser's WebRTC as the other backend). Every library is written to be taken to the web: its memory, I/O and scheduling are its user's to customize, and on emscripten it uses what the browser offers.

#### Scenario: A hash in a new library
- **WHEN** a library needs a hash
- **THEN** it uses Boost.Hash2 before any custom hash

#### Scenario: OpenSSL
- **WHEN** a library needs OpenSSL
- **THEN** it comes in after the owner's review with the reason in its documentation, because OpenSSL is the standard of its field

### Requirement: Tests: Lanes
A lane SHALL build and run one library's tests and examples for one toolset, from scratch, and record what it built and ran: `b2 -a --dump-tests --out-xml=<lane>.xml toolset=<toolset> libs/<library>/test libs/<library>/example`, from the superproject's root; a wasip2 or wasip3 lane adds `testing.launcher=wasmtime` (which applies to every toolset of one b2 request, so a lane is always one toolset); an emscripten lane adds nothing. `--dump-tests` is required, since it lists every test, those the lane skips included, and the report refuses a file without it; with `--out-xml` b2 exits 0 even when a test fails, so b2's status is never the verdict. A lane is named after its target (`native`, `emscripten`, `wasip2`, `wasip3`) or after the directory b2 builds its toolset in (`gcc-14`, `gcc-15`, `clang-linux-18`, `clang-darwin-21`, `msvc-14.5`), the CI naming a native lane after its directory and a wasm or emscripten lane after its target; an own lane on a target is named `<target>.<library>.<lane>` (`wasip2.wasi.http`), a name no toolset directory takes. The report checks every name against the toolset directory the file records or exits 2 naming the lane, the directory and the names it may take; a lane that built nothing records no directory and is checked against the toolset its command line names.

#### Scenario: The lane command for wasip2
- **WHEN** a wasip2 lane of wasi runs
- **THEN** its command is `b2 -a --dump-tests --build-dir=bin/lane-wasip2 --out-xml=wasip2.xml toolset=clang-wasip2 testing.launcher=wasmtime libs/wasi/test libs/wasi/example`

#### Scenario: A lane named for the wrong toolset
- **WHEN** a lane is named `wasip2` but was built with gcc
- **THEN** the report exits 2 naming the lane, the directory and the names it may take

### Requirement: CI: The lanes
The jobs `lanes` SHALL run `matrix.py lane <entry>` once per lane of the plan, which registers the lane's toolset in `.local/user-config.jam` with its version, prints the lane command and runs it, and uploads `<lane>.xml` as the artifact `lane-<id>`. The lanes are: `gcc-14` (ubuntu-24.04, `gcc-14`, in a container with no network), `gcc-15` (ubuntu-26.04), `clang-linux-18` (ubuntu-24.04, `clang-18` on libstdc++, in a container with no network), `clang-linux-22` (ubuntu-26.04, `clang-22` on libstdc++), `clang-darwin-<version>` (macos-15, Apple Clang, its version read from `clang++ -dumpversion`), `msvc-14.5` (windows-2025, Visual Studio 2026), `emscripten` (ubuntu-24.04, Emscripten 6.0.11 from emsdk with its system libraries built in the cache the action restores, and Node 26.7.0 through the wrapper of the emsdk action) and `wasip2` and `wasip3` (ubuntu-24.04, `clang-wasip2` and `clang-wasip3` with wasi-sdk 34, wasmtime 47.0.3, wit-bindgen 0.62.0 and the WASI WIT, for every library). The Clang lanes on libstdc++ stay because a regression of xactor's guarantee 28 is caught only there; the MSVC lane adds `address-model=64 embed-manifest-via=linker --abbreviate-paths` (b2 abbreviates each word of a toolset directory, and `msvc-14.5` is its own abbreviation, which `tools/ci/matrix_test.py` checks with b2's own rule). MSVC 14.3 (Visual Studio 2022) MUST NOT be a lane: it has no `/std:c++23`.

#### Scenario: The lane list
- **WHEN** `tools/ci/matrix.py`'s `LANES` is read
- **THEN** it holds gcc-14, gcc-15, clang-linux-18, clang-linux-22, clang-darwin, msvc-14.5, emscripten, wasip2 and wasip3

#### Scenario: A lane run locally
- **WHEN** a contributor runs `python3 tools/ci/matrix.py lane '<entry>' -- --build-dir=bin/lane-gcc-15`
- **THEN** the lane runs exactly as the CI runs it, with the arguments after `--` handed to b2
