# Implementation decisions

Ruling: Execute inline without another approval gate - the owner approved the design and explicitly authorized complete implementation - no public acceptance or publication is implied.

Ruling: Use Git worktree fallback - the native application call did not return and was cancelled - the checkout remains isolated but is managed with Git.

Ruling: Preserve the reviewed design unchanged in reference/spec.md - approval is recorded separately - its original review-draft front matter remains historical.

Task 1 Ruling: runtime option and path-depth production tests belong to Task 3, the first public read consumer; the foundation only declares their storage policy.

Task 4 Ruling: move the item descriptor into views/item.hpp and make view.hpp the convenience header - avoids header cycles while keeping each traversal component independently includable - public names and behavior remain unchanged.

Task 9 Ruling: share the generic wire scanner with a bounded logical fragment reader; run optional semantic traversal using an explicit combined container/embedded stack. No payload concatenation or recursive calls are introduced.

Task 10 Ruling: add an optional codecs encode_for_size intermediate write to preserve size-query observation through nested compositions; retain existing fallback behavior, secret arithmetic and noexcept contracts. The generic operation_entry hook still executes exactly once per public conversion.

Task 12 Ruling: use borrowed caller spans for fragmented payloads, large coefficient digits and deterministic order; fixed inline numeric scratch covers common bignums. A missing external construction context is rejected by constraints, never changed to owned storage. Document numeric cohorts are normalized by its public APIs, so the mapping preserves exact value rather than original wire quantum.

Task 14 Ruling: keep the user prohibition on manually editing changelogs; the new guide omits a handwritten changelog appendix. Release tooling can add history when a release is authorized. No generated file is edited directly.

Task 14 Ruling: move document-only numeric/date helpers under adapters/detail, preserving a checked DOM-free core boundary. Backport the optional compile-diagnostic alone argument into the isolated superproject tooling, because pinned secure tests otherwise prevent the lint compilation database from loading. Record the narrow patch beside the codecs patch.

Task 14 Ruling: the pinned codecs tests also require the Bitcoin Core base58 fixture target absent from the older isolated superproject base. Extend the recorded build-prerequisite patch with that data-only declaration and record its exact commit; preserve all dependency tests instead of excluding them from lint.

Task 14 Ruling: ignore assertion macro internals when measuring test cognitive complexity; actual test control flow retains the threshold of 25. Core aggregate analysis retains every check. Allocation hook declarations alone suppress inconsistent standard-library parameter names because libc++ and libstdc++ use different reserved identifiers.

Task 14 Ruling: use OpenSpec 1.10.0 pinned in CI, rather than the globally installed 1.16.1; all strict roots pass with the declared toolchain. Proposal text checks will run on the delivery files because ignored local analysis logs contain machine paths and are not proposal content.

Task 14 Ruling: the plan requests whole-branch review after all tasks; record implementation verification first, then perform that review before marking the final delivery complete. Test/fuzz breadth remains an explicit review item, not an assumed coverage claim.
