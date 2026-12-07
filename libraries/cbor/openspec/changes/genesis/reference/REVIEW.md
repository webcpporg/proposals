# Final implementation review

The independent whole-branch review examined commits 21fc101 through 0587bfb,
the approved specification, the implementation plan and its execution decisions.
It reported four Important findings, no Critical findings and no Minor findings.
The author addressed the four findings in one correction pass. There was no
second independent review; regression tests and the full verification matrix
provide the evidence for the corrections.

## Findings and corrections

| Finding | Correction | Observed verification |
| --- | --- | --- |
| The date formatter narrowed milliseconds to days before checking its supported calendar range | Check the original millisecond instant against years 0000 and 10000 before `floor<days>` | Both signed day-wrap regressions failed before the correction and passed afterward; the public document boundary cases pass |
| Fragment mapping restarted at the first chunk and did not charge mapping headers against the operation budget | Continue forward from the cached chunk, count each actual mapping-header examination and propagate the first physical resource error through every reader | The old implementation counted zero of 66 examined headers and missed exhaustion inside an argument; both regressions now pass, as do nested projections and a budget sweep |
| Fuzz verification covered readers but omitted semantic, encoder and DOM surfaces | Add separate bounded targets for known tags and embedded CBOR, encoder state transitions, and both DOM adapters | Missing-target verification failed first; all four targets then completed 50000 LibFuzzer executions each under ASan/UBSan, with seed 1511506096 |
| Incremental acceptance omitted rejected fixtures, bytewise delivery and multipart delivery | Run every imported fixture through every bipartition, bytewise delivery and two multipart patterns, comparing semantic traces and complete diagnostics | The missing acceptance helper failed first; the complete acceptance executable now passes all 7266 transport variants |

The date finding needed a qualification: the public document representation already
rejects the very large millisecond inputs used in the review's initial reproducer.
The wraparound was reproduced directly through the internal formatter. Public
tests also verify that the largest dates document can represent are rejected when
they exceed the CBOR adapter's four-digit calendar-year mapping. This correction
strengthens the formatter's own contract and portability; it is not evidence that
those out-of-domain values were accepted through the current public document API.

Incremental trace comparison preserves completed semantic events and the complete
error code, stage, physical offset, item offset and path. Transport-part bytes from
an unfinished string are excluded from the semantic comparison, as specification
A14 permits transport-part events to depend on buffer boundaries. Successful runs
also compare consumed bytes; a failed write does not expose a successful progress
value.

The full 18-executable suite passed ASan/UBSan after these corrections. See
[VALIDATION.md](VALIDATION.md) for platform, lint, documentation and corpus results.

## Review boundaries

The reviewer left two policy questions to the implementer. The corpus imports the
pinned RFC/WG and QCBOR fixture groups documented in its manifest, rather than every
test from every researched project. The remaining interoperability risk is made
explicit in the acceptance accounting. Automated documentation checks passed;
visual browser inspection was blocked by local-file access policy and remains
unmeasured. These decisions are recorded in [DECISIONS.md](DECISIONS.md).

No Minor findings were deferred. No implementation finding remains open.
