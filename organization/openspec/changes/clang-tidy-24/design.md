## Context

The lint gets compilation commands from B2. Its analyser reads those
commands using Clang libraries linked into the analyser. The path of the
analyser previously doubled as a way to find the WASI compiler. Giving
the script a standalone clang-tidy can therefore silently change how it
finds headers, even when the source and the target have not changed.

## Goals and non-goals

Use a single reproducible analyser selection across the superproject and
its libraries. Retain the current compiler and formatter selections,
existing lint coverage, header filters, failing verdicts and exception
modes. This proposal makes no change to a library API, the C++ language
level, a dependency gitlink or the release status of any library.

## Decisions

### D1. Pin the analyser by source revision

Select LLVM `f11cb31a3155f587beacc7903020b8e565d7b01f` for clang-tidy 24.
The two upstream corrections cover
[explicit conversion intent](https://github.com/llvm/llvm-project/commit/b3aee63b6f31f6ec839e0c2087cbbd21573fb4bb)
and [implicit parentheses in the syntax tree](https://github.com/llvm/llvm-project/commit/448badfab126bdee384360a9355fa707068203c2).
Following a moving nightly would let two builders reach different
verdicts. Replacing the entire WASI SDK would also change the compiler,
formatter and target headers.

On Ubuntu 24.04 x86-64 and arm64, the action uses fixed packages from the Noble
LLVM archive, verified individually with the project's SHA-256 download
helper before extraction. Other hosts can build the same source revision
with the installer's `--source` option. The version and behaviour checks
can detect an incompatible executable. A matching version string alone
cannot establish which source revision produced a binary.

### D2. Keep each target's headers

The lint still takes `--clang-format` and `--clang-tidy`. The former
locates the SDK's clang++ sibling. A WASIp2 or WASIp3 compilation command
carries the corresponding target and uses the SDK's `share/wasi-sysroot`.
This makes the sysroot independent of where clang-tidy itself is installed.
An Emscripten command gets its target, sysroot, include options and
exception settings from `em++ --cflags`. Giving all commands one global
sysroot would mix incompatible C and C++ headers. Native commands retain
their own configuration.

### D3. Check the two rules in both directions

The [reference translation unit](reference/probe.cpp) contains an
intentional implicit conversion and a reference template argument.
Both must pass. Two separate builds remove the declaration of intent or
add actual redundant parentheses. Each must produce the corresponding
error. Merely obtaining a zero exit on the first input would also pass
if both rules were accidentally disabled. An unrelated compiler error
on a negative input cannot prove that its rule is active.

### D4. Use the same installer in both jobs

Every lint shard and the superproject's tools job need the selection.
Otherwise a tool test could still use the SDK's analyser while a library
used the new one. Keep the shared workflow, including the per-library
entry point. Keep ordinary build jobs independent of the new download.

## Risks and migration

1. Reproduce the old findings. Test both negative controls and the
   version guard before switching the shared invocation.
2. Verify the installer, then the native and two WebAssembly command
   families. Check a mixed tree with both exception modes.
3. Run the lint and tools suites on the migrated checkout. Record each
   genuine diagnostic under its owning component. A passing version
   check or reduced probe cannot establish a clean project.
4. Exercise the source build on other hosts, including macOS and Windows.
   Record compiler versions, architectures and outstanding findings.
5. If packages become unavailable, build the same revision from source.
   A rollback should revert analyser selection and workflow integration
   together. A fallback to an arbitrary system binary would hide drift.

The modified requirements reflect the existing Boost and Wasmtime pins,
the 27 lint rules and the 12 lint shards of the checked-out superproject.
This change does not direct any unrelated tool upgrade or downgrade.

## Open questions

O1. When a stable LLVM release includes both fixes, which release should
replace this development revision after repeating the same tests?
