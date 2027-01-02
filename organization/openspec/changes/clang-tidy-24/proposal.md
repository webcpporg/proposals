## Why

WASI SDK 34 supplies three programs used by the lint. Two of them, clang-format
and clang++, still supply the intended formatting and target behaviour. Its
clang-tidy reports a deliberate `explicit(false)` conversion as missing
`explicit`. It also reports parentheses around a reference template argument
where the source contains none. Acting on the first suggestion can change
overload resolution. Acting on the second can remove a necessary token.

LLVM has corrected both diagnostics. Selecting that analyser separately
lets every library keep the checks enabled and keeps the WebAssembly
compilers, headers and formatter fixed.

## What Changes

- Select clang-tidy 24 from LLVM revision
  `f11cb31a3155f587beacc7903020b8e565d7b01f`. This is a development revision.
- Install the pinned analyser for both lint and tools shards. Verify the
  SHA-256 of each Ubuntu 24.04 x86-64 or arm64 package before extraction. Provide a
  source build at the same revision for other hosts.
- Keep the existing lint command line. Locate the WASI compiler beside
  clang-format. Preserve the target sysroot for WASI and the one reported
  by Emscripten for Emscripten commands.
- Check the analyser version and exercise both fixes, including cases where
  the two rules still have to reject code. Keep warnings as errors.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `organization` covers prerequisites, local tool paths, lint invocation,
  compilation databases and the two CI jobs. The new installation and
  regression requirements belong to the same capability.

## Impact

- **Kind:** organization, shared development tools and CI.
- **Implementation:** [superproject](https://github.com/webcpporg/webcpp),
  shared installer, lint and compilation database, reusable workflow,
  integration tests and developer documentation.
- **Status:** draft. The [isolated probe](reference/STATUS.md) records
  local measurements. Project-wide lint and the supported hosts need
  separate evidence.
- **Consumers:** all libraries using the shared lint. Building or consuming
  a library adds no dependency on clang-tidy. Contributors need the new
  analyser before running the lint or the tool tests that exercise it.
