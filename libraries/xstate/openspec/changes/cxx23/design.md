## Acceptance

The owner's decision of 2026-12-16 that webcpp is C++23 is the organization's
(`organization/openspec/changes/cxx23/design.md`, decisions D1 to D6). This change applies it to
the text of this library's specification and decides nothing of its own.

## Decisions

### D1. The specification says C++23 where it named the language

Every requirement that stated C++20, or `cxxstd` 20 in `meta/libraries.json`, states C++23. The
library's behaviour and public names are unchanged; its sources take the concise forms that
clang-tidy asks of C++23 code (the organization's decision D7).

- **Why:** a requirement that names a level the build no longer uses would be read as the
  library's own exception to the organization's rule.
- **Alternative rejected:** leaving the requirements to the organization's specification alone.
  A reader of this library's specification would still find C++20 in it.

### D2. The lanes named in "Library: Targets"

The requirement lists the compilers of the continuous integration. MSVC 14.3 leaves the list with
the organization's decision D2; nothing else of the requirement changes.
