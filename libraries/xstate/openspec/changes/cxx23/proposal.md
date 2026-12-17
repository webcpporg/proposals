## Why

The owner decided on 2026-12-16 that webcpp is C++23 and that MSVC 14.3 leaves the lanes
(`organization/openspec/changes/cxx23/`, which holds the reasons and the choices of the
implementation). This library's specification states C++20 in requirements of its own, which a
change of its own root corrects.

## What Changes

- The library is header-only C++23, and its `meta/libraries.json` says `"cxxstd": "23"`; its
  README, its page and its description say C++23 where they named the language.
- The lanes its requirement "Library: Targets" lists no longer hold MSVC 14.3, which left them with the same decision.
- No behaviour and no public name of the library changes. Its code already compiled as C++23;
  it takes the concise forms clang-tidy asks of C++23 code (`#elifdef`, `contains`, lambdas
  without an empty parameter list), as the organization's change says.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `xstate`: the requirements "Library: Header-only library in its namespace", "Library: Build target and dependencies", "Library: Targets", "Library: Metadata and licence" are modified.

## Impact

- **Kind:** a port; the change is the organization's, applied to this library's text.
- **Implementation:** the library's branch `cxx23`, with the superproject's; see
  `reference/STATUS.md`.
- **Status:** accepted by the owner's decision of 2026-12-16.
