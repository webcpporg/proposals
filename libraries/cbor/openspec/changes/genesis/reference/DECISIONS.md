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

Final Ruling: full upstream-suite import is not required by the source-of-ideas list; implement the specified behavioral acceptance and publish exact corpus accounting. The cost if wrong is a missed interoperability edge beyond the imported fixture groups.

Final Ruling: retain the visual-inspection limitation rather than bypass browser policy. Automated documentation checks cover source and generated HTML; the remaining risk is an unmeasured visual rendering defect.

The final review's date finding was qualified during reproduction: document already
rejects the widest millisecond inputs. The formatter itself now checks the original
instant before narrowing, and both internal and public-boundary regressions pass.
See [REVIEW.md](REVIEW.md) for all four findings and their correction evidence.

## Consequences and remaining risks

This table follows the rulings above in their original order.

| Decision | Consequence or risk if the judgment is wrong |
| --- | --- |
| Execute the approved work inline | Authorization covers local implementation, not public acceptance, merging or publication |
| Use a Git-managed isolated checkout | The checkout needs explicit discovery in the application; it has now been attached to the conversation |
| Preserve the approved design's original text | Historical review-draft wording can be confused with current implementation status; STATUS.md records the latter |
| Test runtime options at their first consuming API | Foundation-only tests do not prove runtime enforcement; the reader tests provide that evidence |
| Separate item descriptors from the view convenience header | Header dependency mistakes could affect standalone inclusion; the header matrix checks this |
| Share bounded fragment and wire traversal | Mapping work and physical offsets are subtle; the final review added accounting, propagation and nested regressions |
| Extend codecs operation entry and size observation | Consumers must apply the pinned codecs patch; unpatched dependency versions are not supported by this reference |
| Use explicit adapter workspaces and document normalization | Exact numeric value is preserved, but original decimal wire quantum is not; undersized caller storage fails explicitly |
| Leave release history to release tooling | There is no handwritten changelog entry in this unreleased reference |
| Separate DOM helpers and backport diagnostic build support | Integration needs the recorded superproject patch, not only the CBOR source directory |
| Retain dependency fixtures in the lint build | The pinned Bitcoin Core fixture dependency must be available when reproducing the complete lint environment |
| Ignore assertion-macro internals for complexity | Macro-expanded assertion complexity is not measured; actual test control flow and core code retain the threshold |
| Validate with the CI-pinned OpenSpec version | A future toolchain upgrade may need metadata changes; compatibility with global 1.16.1 is not claimed |
| Review the complete branch after implementation checks | Corrections are verified by failing regressions followed by passing tests, not by a second independent review |
| Publish exact corpus scope | Unimported upstream and protocol suites may contain additional interoperability edge cases |
| Record the visual-inspection limitation | Generated documentation may have visual defects that automated checks do not detect |

No Minor review findings were deferred.
