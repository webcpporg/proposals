## Context

The superproject supplies the Jamroot, CI provisioning, lint and documentation commands used
by each library. A local override in Bencode would leave the shared Boost.JSON translation
unit and downstream consumers on potentially different Boost releases. It would also leave
tools parsing C++23 declarations in an older language mode.

## Goals and non-goals

Apply the same minimum to native, wasip2, wasip3 and Emscripten. Keep builds reproducible on
CI and permit newer compatible installations locally. Preserve the existing public APIs,
Cobalt's source provenance, historical benchmarks and archived proposal records. This change
does not implement the proposed Bencode parser or prescribe new C++23 facilities in libraries.

## Decisions

### D1. Require the upstream allocator fix

The [Boost.JSON release notes](https://www.boost.org/doc/libs/1_93_0/libs/json/doc/html/release_notes.html)
record the fix to `monotonic_resource::release`. The probe in `reference/resource.cpp` requests
eight bytes from an initially empty arena with a 1,024-byte first block. On x86-64 the upstream
resource sees 1,056 bytes allocated on both versions. Boost 1.92.0 reports only 1,024 on
release. Boost 1.93.0 reports 1,056. The probe compares pointer, byte count and alignment
without assuming a block header size. A local compensation would depend on Boost.JSON's
private block layout and on the Boost version. Use the fixed public implementation directly.

### D2. Separate the minimum from CI's pin

Use `BOOST_VERSION >= 109300` for discovery and compiler checks. Download the
[1.93.0 tarball](https://archives.boost.io/release/1.93.0/source/boost_1_93_0.tar.gz)
using the [published digest](https://archives.boost.io/release/1.93.0/source/boost_1_93_0.tar.gz.json).
Its bundled b2 reports 5.6.2. A C++23 object build with `--command-database` still produced
no compilation database on Linux. Keep the existing b2 dry-run extraction. The prerequisites
reflect the existing wasmtime 50.0.1 action. This migration leaves that runtime unchanged.

Invalidate caches tied to the previous archive. A later compatible local installation still
needs matching headers and sources. An equality check in every header would needlessly
reject such an installation. Cobalt is the exception. It ships the corresponding upstream
sources and enforces 1.93.0 headers to keep that implementation and its ABI in sync.

With `BOOST_ROOT` or `using boost` and `<root>`, WebCPP consumes an unpacked archive as
an include tree. In b2 5.6.2 the source project's generated `/boost//headers` is a non-file
target that fails the Unix link generator's type check. The installed-header configuration
avoids that failure. Compiled dependencies still come from the matching `BOOST_SOURCE`.

### D3. Link the shared JSON dependency once

Boost.JSON 1.93 uses Boost.Charconv for numeric conversion. Compiling `boost/json/src.hpp`
provides JSON definitions only. Express the dependency on `/webcpp//boost_charconv` at
`/webcpp//boost_json`. This keeps the target, toolchain and exception variant consistent
and avoids per-library fixes or an accidental host-library dependency during cross-compilation.
Programs using only Boost headers outside that dependency keep their existing source needs.

### D4. Require C++23 mode throughout

Use `<cxxstd>23` for b2 and the corresponding compiler mode for standalone tools. Use
`BOOST_CXX_VERSION` from Boost.Config, which handles `_MSVC_LANG` on MSVC. Reject values
through `202002L`.
Some compilers report an intermediate draft value in C++23 mode. Requiring `202302L` would
reject such compilers even when they build the entire project. A mode test cannot establish
support for a specific library facility. Test each newly used facility on every target.

B2 5.6.2 accepts `cxxstd=23` but omits its spelling for MSVC. The Jamroot supplies
`/std:c++23preview` for that toolset, requiring Visual Studio 2022 17.13 or newer.
Standalone WASI headers check the language mode directly to preserve their independence
from Boost.

## Risks and mitigations

- A stale CI prefix or an old Boost include path can mix versions. Check discovery, the
  compile probe, source agreement and cache invalidation independently.
- The static JSON target now requires matching Charconv sources. Exercise a consumer
  declaring only the JSON target and a headers-only target with no source tree.
- Some standalone scripts or metadata generators can bypass the Jamroot. Inspect their
  generated commands and exercise the public installation and the site's C++ instructions.
- Changing the baseline affects compiler diagnostics and performance measurements. Record
  new runs separately with their own versions and preserve earlier results.

## Migration

1. Provision the new archive, b2 and matched sources. Update the shared language and
   dependency checks before compiling library consumers.
2. Update each library's active metadata, standalone build commands and documentation.
   Rebuild in a clean output directory. Recheck both exception variants where supported.
3. Coordinate the library and site revisions with the superproject's submodule pointers.
   On integration, update the organization specification's purpose line and reconcile
   older open proposals as they resume. Preserve exact source snapshots and archives.
4. Require the repository checks on the integrated revisions before recording implementation
   and archiving the change. To roll back, restore the coordinated revisions and cache keys
   together. Rebuild the affected objects.

## Open questions

No open baseline selection. The cross-platform CI verdict remains a condition of integration.
