## Why

Boost.JSON 1.92.0 reports a smaller size to an upstream memory resource on release than it
requested on allocation. The regression matters to every library that uses
`boost::json::monotonic_resource` with a checking or size-sensitive allocator. Boost 1.93.0
fixes [issue 1179](https://github.com/boostorg/json/issues/1179). The project is also moving to
C++23. One baseline lets an installed library, its consumers and the tools that analyse its
headers use the same language mode.

## What Changes

- **BREAKING** Require Boost 1.93 or newer and a C++23 compiler for all webcpp libraries.
  Pin CI to Boost 1.93.0, including the sources used for static libraries.
- Configure the shared build, standalone checks, library metadata, documentation tooling,
  lint and examples for C++23 on native, WASI and Emscripten targets.
- Propagate Boost.Charconv from the shared Boost.JSON target.
- Update the installation instructions, site and proposal authoring context. Preserve
  historical measurements and source snapshots with their original versions.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `organization` covers prerequisites, the build, library rules, formatting and CI.
- `site` covers installation, compiler guidance and the library search query.

## Impact

- **Kind:** organization.
- **Implementation:** https://github.com/webcpporg/webcpp, its library and site submodules
  and the authoring contexts in https://github.com/webcpporg/proposals.
- **Status:** draft. Integration and the public decision are pending.
- **Consumers:** update the compiler mode, Boost headers and matching source tree together.
  Rebuild objects compiled against the previous headers.
