## Why

The owner decided on 2026-12-16 that webcpp is C++23 and that MSVC 14.3 leaves the lanes
(`organization/openspec/changes/cxx23/`, which holds the reasons and the choices of the
implementation). This library's specification states C++20 in requirements of its own, which a
change of its own root corrects.

## What Changes

- The library is header-only C++23, and its `meta/libraries.json` says `"cxxstd": "23"`; its
  README, its page and its description say C++23 where they named the language.
- No behaviour and no public name of the library changes. Its code already compiled as C++23;
  it takes the concise forms clang-tidy asks of C++23 code (`#elifdef`, `contains`, lambdas
  without an empty parameter list), as the organization's change says.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `trystero`: the requirements "Library: A header-only port in its namespace", "Build: The library's metadata, licence files and ignore rules", "Docs: The README states what the library is and how it is used" are modified.

## Impact

- **Kind:** a port; the change is the organization's, applied to this library's text.
- **Implementation:** the library's branch `cxx23`, with the superproject's; see
  `reference/STATUS.md`.
- **Status:** accepted by the owner's decision of 2026-12-16.
