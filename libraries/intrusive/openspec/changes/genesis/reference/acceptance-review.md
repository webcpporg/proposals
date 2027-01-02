# Independent acceptance of WebCPP.Intrusive

This review asks whether a caller can use the proposed library while keeping
control of every record and buffer. It also tracks the broader migration so
that moving an obligation to a later review cannot make it disappear.

Start with [the Intrusive results](intrusive-acceptance.csv). Each row names
an assertion, its consumer, the evidence and any remaining obligation.
Use [the joint results](traceability.csv) when planning the migration.
Both tables use the same 376 identifiers. Each identifier contributes at
most once to each decision. Repeated configurations, fixtures, test
adapters and the four acceptance procedure scenarios add no identifiers.

## How to read a decision

For example, GEN-021 concerns copy, move, clear and reconstruction. If
two independent frontier counters could mutate the same slots, one counter
could describe a different set of peaks. The Intrusive test checks at
compile time that callers cannot copy or move the exclusive binding. It
then copies and moves **the view**, clears the binding, obtains fresh
iterators and rebuilds the prefix. A second buffer keeps its original
values. This satisfies the caller lifetime requirement. An owning object
still has to demonstrate that its independent copy survives destruction of
the source. The shared row keeps that clause open.

| Scope | Count | Intrusive decision | Joint decision |
|---|---:|---|---|
| Existing independent cases | 318 | Check current evidence | Same verdict |
| Configurable trees | 15 | TRE-001 through TRE-015, including operational traits and emitted code | Same verdict |
| Completed checks | 4 | CUT-008, CUT-009, CUT-010 and SHR-010 | Satisfied for the current set of clients |
| Shared clauses | 23 | Check caller behavior independently | Keep the owning comparison open |
| Owning behavior only | 12 | Outside Intrusive | Await owning types and allocation contracts |
| Final migration | 4 | Outside Intrusive | Await final destinations and installed distribution |

The [scope review](scope.csv) gives the decision on each of the 43 earlier
blocks. The primary denominator is 360. The other 16 rows are marked
`not_applicable` for this proposal only. The combined denominator stays 376.
A clean result for Intrusive leaves 39 joint obligations open. A result for
a shared clause says exactly what was observed on caller data.

| Shared requirement | Current observation | Still to demonstrate |
|---|---|---|
| GEN-020, GEN-021 | Fixed and guarded buffers, live views and independent bindings | Value ownership under copy and move |
| TOP-MIG-004, 006, 007 | Opposite include orders, delegated calls, isolated dependency closures | Third umbrella, owning delegation and its dependency edge |
| INT-001, 006, 007 | Graph traversal, const directory view and public digest composition | Same observations through owning interfaces |
| BST-001 | Options, storage and clients against published Boost 1.93 precedents | Corresponding allocator and value interface review |
| DOC-001 through DOC-005 | Five compiled protocol walkthroughs | Corresponding walkthroughs for owned values |
| SHR-001 through SHR-009 | Reusable assertions over two physical bindings | Run identical checks against owning bindings |

OWN-001 through OWN-010, BST-010 and CUT-005 require ownership. CUT-001,
CUT-002 and CUT-006 require retirement of the historical interfaces and a
complete installation. CUT-007 needs final destinations for the symbol
inventory. Its [315 rows](migration.csv) still include 96 partial mappings
and 14 deferrals. TOP-MIG-002 establishes that the inventory is complete.
It makes no claim that every API has a final replacement.

## CUT-009. Audit of the inherited identities

[The input review](inherited.csv) records the source annex, one-based
line, SHA-256 of the original UTF-8 line without its terminator, English
criterion, migration decision and any historical fields. [The reconciled
report](evidence/reconciled.csv) joins that review with the actual
assertion, test entry, evidence and both verdicts. The earlier source
document and the original acceptance ledger remain outside the proposal.

| Source | Identities | Historical evidence | Joint clauses still open |
|---|---:|---|---|
| Annex B | 150 | 50 generic, 20 for each of five profiles | GEN-020 and GEN-021 |
| Annex C | 120 | Twelve groups of ten criteria, no imported verdicts | TOP-MIG-004, TOP-MIG-006 and TOP-MIG-007 |

The historical report includes five ACC and two DEMO rows outside Annex B.
The checker accounts for these seven rows explicitly and never transfers a
historical pass. The historical report and the complete source are pinned
by digest in [the checker](controls/acceptance_review.py). Without access
to the originals it checks the frozen review. With both originals it also
checks all 270 source lines. For the first 150 cases it compares the digests
of the header and test locators, the spelling, expected behavior and verdict.

The audit records these important changes in meaning.

* GEN-002 preserves the basic Hash API, its error category and values 1
  through 9. Tree consumers have an explicit [migration path](migration.md).
* TOP-MIG-003 compares fresh program outputs with independent expected
  values for the BEP 52 file, two assets and the BIP 341 script and tweak.
  [The records](evidence/example-review.log) cover these specific inputs.
* TOP-MIG-009 supplies a mutable functor whose mutable overload fails.
  The verifier must select the const overload and reproduce the ordered
  operands and heights of the independently derived trace.
* TOP-MIG-004 and TOP-MIG-007 check both directions available today.
  Intrusive structural clients compile without Hash. Basic Hash compiles
  without Intrusive. Example providers use public Hash headers.
* TOP-MIG-006 observes forwarding bodies and ordered callback traces with a
  foreign table. TOP-MIG-008 distinguishes an operational provider failure,
  a malformed structural input and a well-formed proof mismatch.
* TOP-BGL-002 uses an indexed WebCPP diamond. It checks the partial order
  after reversing the finish order, leaving unrelated vertices unordered.

[Generic and graph controls](shared-tests.md) strengthen nine generic and
six topology cases. For example, GEN-024 now copies commitments from a
counted peak iterator into a custom output iterator and checks both returned
positions for all prefixes through seven leaves. TOP-APP-005 checks the
two named occurrences after a suspended traversal resumes.

## CUT-008. Independent protocol example replay

[The example report](profiles.md) gives source revisions, exclusions,
drivers and regeneration steps. The [summary](evidence/profile-summary.csv)
counts C++ input records in each exception mode separately. An accepted
negative vector means the implementation rejected it as expected.

| Profile | Sourced records per mode | Additional differential records | Examples of checked data |
|---|---:|---:|---|
| Bitcoin | 24 | 0 | Ten testnet blocks, two witness commitments, mutation flags |
| BitTorrent v2 | 47 | 0 | Nine file sizes at four piece lengths and eleven metadata fixtures |
| MLS | 128 | 0 | 2,036 positions, 3,178 hashes and 3,178 resolutions |
| Utreexo | 76 | 512 | Rust and Python inputs with 28 overlapping cases identified |
| MS-SMT | 8 | 0 | Commitments and sums, 1,001 inclusion and 10 absence checks |

Of the 283 sourced primary records, 275 are positive, six negative and
two incomplete. Four duplicated MLS operations are excluded explicitly.
The total of 795 records per mode counts executions including overlaps.
The auxiliary transparency corpus has another 685 records. The
[edge checks](evidence/profile-edges.log) compare a separate 178-line
transcript in each mode and eight reader diagnostics. They supplement
the original cases. [Changed expectations](evidence/profile-probes.csv)
test that the drivers actually compare results.

The [per-input ledger](evidence/profile-vectors.csv) records each verdict
and exclusion. [Compiler dependencies](evidence/profile-dependencies.csv)
identify the code used by each client. The scope is example interoperability.
The structural target exposes no protocol header. A consumer must add
the [example source directory](source/example/README.md) explicitly. The
[combined application](evidence/profile-clients.log) checks all six
namespaces together in five configurations. Its 30 values per configuration
are additional controls and are excluded from the record counts above.

## CUT-010. Independent consumers

[The installation review](install-check.md) binds 31 clients, 74 associations
between guide excerpts and programs and four host configurations to the
[installed files](evidence/install-manifest.csv) and [compiler dependencies](evidence/install-deps.csv).
A second build used the working dependencies. Check each matrix separately.
These checks address the current clients. Check the complete installed
distribution again after migration.

## TRE. Configuration and emitted code

The [configuration test](source/test/tree_test.cpp) checks type identity,
invalid settings, operation availability, order, references, failed appends,
external projections, dense refresh and reuse of sparse slots. The
[tree control](controls/tree_matrix.py) ties the guide's twenty cells to
the independent method probes and [observed trait values](evidence/tree-matrix.log).
[The teaching example](source/example/intrusive/examples/trees/tree.cpp)
has no digest dependency. The [C17 comparison](tree-comparison.md) tests the
public aliases with a real provider. It counts operations, compares machine
code and reports timings separately. TRE-011 through TRE-014 add independent
layout and record selection, dense combinations, slot lifetimes and keyed
rollback. TRE-015 [checks native disassembly](layout-assembly.md) on both
sides of the layout change. A relocation and its target are part of the
listing comparison.

## SHR-010. Implicit geometry and caller storage

[The two-file consumer](controls/borrowed.cpp) links with
[the reversed umbrella order](controls/borrowed_other.cpp). It checks
category identity across translation units and compares a public double
SHA-256 frontier with a level reduction and independent Bitcoin anchor.
The uninstrumented Hash internals remain outside the structural allocation
counter.

For each power-of-two leaf extent from 1 to 64 the test first offers one
too few slots, checks untouched data, then binds exactly the required
prefix. It checks every record, the two guards, conversion between logical
positions and heap offsets, and the response to an invalid edit. For the
frontier it checks exact capacity, rejection of the eighth append, view
lifetime and reconstruction. Handles are bounded by types containing only
the expected spans and metadata. The test counts ordinary scalar and array
`new` during those structural operations. It does not instrument C allocation,
over-aligned allocation or allocator behavior in a caller callback.

| [Observed bytes](evidence/borrowed.log) | Perfect geometry | Frontier handle | Dense handle | Dense unsigned slot |
|---|---:|---:|---:|---:|
| Linux x86-64 | 8 | 24 | 64 | 12 |
| WASIp2, WASIp3 and Emscripten wasm32 | 4 | 12 | 40 | 12 |

These are review measurements for the stated compilers. The external slots
are additional. The source uses arithmetic geometry, spans and a leaf count.
No adjacency pointer table is initialized. A future ABI can use different
sizes and will need its own recorded measurement.

## Checking the reports

Run the portable checks from this directory with Python 3.11 or later.
They read the saved evidence and never start a native or WebAssembly build.

```sh
python3 -B controls/acceptance_review.py
python3 -B controls/acceptance_test.py -v
python3 -B controls/profile_test.py -v
python3 -B controls/install_test.py -v
```

To compare with both original inputs, supply them explicitly.

```sh
python3 -B controls/acceptance_review.py --annex "$ANNEX" --historic "$OLD_TREE_CSV"
```

For a fresh run see [validation](validation.md). The [negative controls](controls/acceptance_test.py)
exercise changed or missing identities, overwritten evidence, wrong compiler,
duplicated delegation, failure markers, wrong modes, missing bindings and
empty lanes. The [input manifest](evidence/review-inputs.csv) detects later
changes. Fingerprints provide reproducibility checks. They do not attest
to a machine or initiate a rerun. A failed check means the stored verdicts
cannot be used for that checkout.

## Checking the public boundary

The [initial compiler and checker failures](evidence/separation-red.log)
show two independent problems. The new consumer could not find the local
adapter. The checker also accepted an example header in an installed header.
The [acceptance controls](controls/acceptance_test.py) introduce those
changes in temporary source copies. They check a misplaced adapter, a
quoted include, an unrelated library, a concrete profile alias and both
missing and unnecessary dependencies in the example registrations.
The [isolation runs](evidence/isolation.log) compile real consumers
without relying on name checks alone. The
[per-client dependency report](evidence/install-deps.csv) distinguishes
the purely structural linkage example from the ten digest clients.

### EXM-001 and EXM-002. Example headers are a local choice

These two checks refine CUT-010 without changing the inherited case count.
EXM-001 uses `test_target_roots` and `test_core_visibility` in
[install_test.py](controls/install_test.py). An application must opt in to
the example path even when it already uses WebCPP.Hash. The installation
probes check actual compiler visibility with and without the digest include
path. EXM-002 checks the [client record](evidence/profile-clients.log)
against the complete helper inventory, as well as the [individual program
outputs](evidence/install-results.csv). A [standalone translation
unit](evidence/profile-boundary.log) includes the Bitcoin header with quotes.
It uses two 32-byte transaction IDs and compares the raw parent against
two SHA-256 invocations in Python. Both delimiters select the same example
header when the consumer enables its include directory.
