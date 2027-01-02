# Elements, projections and growth

This is the archived ELM experiment. Its source manifest, counts and
commands refer to that snapshot. See the [current review](quality.md)
for the mandatory Boost iterator rule, measured results and remaining
static analysis findings.


ELM-001 through ELM-008 belong to the local Genesis candidate. See the
[scenario index](evidence/elements/cases.csv), [current checks](evidence/elements/audit.log)
and [user guide](source/doc/trees.adoc). The previous comparison is REV-012.
All 63 header fingerprints in [the old input](evidence/elements/before.sha256)
match that revision's coverage input. The [new input](evidence/elements/after.sha256)
identifies the implementation measured here.

## Which element should I copy?

The primary sequence determines `value_type`. Choose a result buffer for
`std::ranges::copy` from the element it will receive. Choose the type of
a lookup payload from `stored_type`. A reference type describes the result
of dereference, including a computed position returned by value.

| Model | Primary dereference | What a full walk counts |
| --- | --- | --- |
| Incremental | Read-only subtree result | Set bits of the accepted leaf count |
| Dense reader or writer | Logical position by value | Positions covering a real leaf, even if a value is dirty or missing |
| MMR | Read-only postorder result | Leaves and completed parents |
| Sparse | Read-only commitment | Live records in the external storage |
| Compressed sparse | Read-only commitment | Physical records retained after compaction |
| Radix, burst, HAT, succinct | Borrowed terminal record | Keys, including terminals that have descendants |
| Linked tree | Record with the qualifications of the binding | Reachable elements in the chosen order |
| Linked graph vertex and edge ranges | Index or edge pointer by value | Vertices or one vertex's incidences in the selected direction |

Thirteen inputs give three peaks with heights 3, 2 and 0, 27 dense
positions in 31 slots, and 23 MMR entries. The dense reader needs a
position for an edit even before the first value is ready. Its old
`value_type` meant the application payload. Migrate that use to
`stored_type`. Generic readers accept an external single-type binding
through `trees::stored_value_t`. See the [compiled example](source/example/intrusive/examples/trees/tree.cpp)
and [the matrix of thirteen configurations](source/test/individual_traits.cpp).

The level and postorder growth traits each own one insertion. The level
operation builds a local carry and publishes it after success. The postorder
operation discards its provisional suffix on failure. The free algorithms
keep the one-pass range and projection logic. Each trait test rejects the
second parent after three leaves, compares the entire backing store and
counters, and retries the fourth leaf. Recovery preserves the successful
prefix. This guarantee does not roll back side effects in a user callback.

## Why traversal alone missed a defect

The earlier graph client copied a counter value before advancing. Boost.Graph
could visit the right vertices while a reference to the counter still changed
under an observer. A second issue was that a decrement expression alone did
not satisfy the standard bidirectional range contract. A traversal using
Boost's traversal tags did not instantiate the standard reverse view.

The [snapshot check](controls/iterator_snapshots.cpp) saves a reference and an
independent observation, increments, and inspects the saved result **before**
dereferencing another iterator. This ordering catches a mutable counter even
when the next dereference might restore a shared scratch buffer. The original
headers failed nine observations per compiler. Both new builds passed
[the same program](evidence/elements/snapshots.log). A second check retains
dense level contents and the position, value and address of each MMR peak
for one through sixteen leaves.

The graph now projects indices and edge addresses by value through
Boost.Iterator. An index lives independently of cursor movement. An edge
pointer still needs the caller's live record. The graph test instantiates
the reverse view on both incident lists, checks index arithmetic including
negative offsets and still runs Boost.Graph clients. It checks the C++23
iterator concept separately from the legacy category of a value projection.
Use the ranges algorithms for the published C++23 capabilities.

## How to catch regressions

1. Check [associated types](source/test/support/sequence_contract.hpp) for
   mutable and const bindings against both standard ranges and iterator traits.
   Check the actual dereference separately from its declared type.
2. Run [iterator laws](source/test/support/iterator_laws.hpp) on real
   sequences. Increment until the sentinel to count elements independently.
   A sized range can answer a distance query by consulting the same faulty
   size member. Compare independent copies and the old result of postfix
   movement. Exercise reverse traversal only for bidirectional iterators.
3. Exercise [linked traversal](source/test/linked_test.cpp),
   [graph projections](source/test/graph_test.cpp) and [editing](source/test/tree_test.cpp)
   explicitly. Compare values, record addresses or a projection of the prior
   result appropriate to its lifetime. A shared helper cannot infer the identity
   of an arbitrary proxy.
4. Regenerate the [member ledger](evidence/elements/members.csv) from the
   declarations and unit profiles. Inspect the [fifteen earlier gaps](evidence/elements/prior-gaps.csv).
   These coordinates refer to the preflight of the new interface before
   the missing member calls were added. All fifteen now have runtime evidence.
5. Check [fault detection](evidence/elements/faults.log) on private header
   copies. The cases change walk identity, negative indexing, a cursor error
   and an invalid distance. Each original test must pass and the changed copy
   must fail at its intended assertion.

The [first type probe](evidence/elements/initial-types.log) uses zero for
a mismatch. It exposed dense and qualified bindings. The current check
collects explicitly declared public-access methods and overloads in the
umbrella, including visible APIs of implementation types and two friend
operators. It matches a declaration's unique header and line to a positive
GCC function count in a test. Examples and benchmarks do not count towards
that requirement.

| Evidence | Declarations | Meaning |
| --- | ---: | --- |
| Executed | 477 | At least one specialization entered in a test |
| Negative | 106 | Deleted operations with rejection checks in compiled units |
| Construction | 6 | Explicit construction with no separate counter |
| Constant | 2 | Static dictionary construction and the error category |
| Total | 591 | Unique source declarations in the inventory |

A hit can be indirect. Implicit special members, operators inherited from
Boost and every possible template substitution are outside the declaration
count. The expression and behavior tests cover capabilities independently.
A new body with no hit, a missing binding instantiation and a deleted
execution record all fail the [member checker](controls/member_review.py).
The separate [individual checks](evidence/elements/individual.log) cover
algorithm overloads and operational traits, including six restricted
specializations checked only at the type boundary.

## What remained after optimization

Linux x86-64, Boost 1.93, GCC 14.2 and Clang 24 development build. The
[driver log](evidence/elements/runs.log) records versions and release flags.
The [metrics](evidence/elements/metrics.csv) count the bytes reachable in
the local assembly sections. This includes the outlined Clang history
helper. Identical listings include relocation records.

| Client | GCC bytes before and after | Clang bytes before and after | Changed |
| --- | ---: | ---: | --- |
| Level append | 211 | 406 | Neither listing |
| Postorder append | 392 | 682 | Neither listing |
| Vertex sum | 62 | 36 | GCC comparison and alignment only |
| Edge target sum | 64 | 45 | Neither listing |

All nine tree listings matched on each compiler. Neither graph loop has
a call instruction. The separate dense-cursor experiment compared the
native iterator, an ordinary Boost.Iterator facade, an explicitly tagged
facade and Boost.STLInterfaces. Each occupied 16 bytes. The native loop
used 45 instructions with GCC and 57 with Clang. The alternatives used
46 and 57 respectively. The plain facade failed the C++23 bidirectional
check. The tagged facade recovered traversal but lost nonthrowing
dereference and movement. The ELM snapshot retained the native dense cursor. These are local
observations about generated code, with no general throughput claim.

## Static analysis is a separate result

The code passed the build warnings and format checks. The stricter
[clang-tidy sample](evidence/elements/tidy.log) is open. With the WebCPP
configuration and an explicit filter covering the tested library and support
headers, 19 of 20 units produced findings. The [diagnostics](evidence/elements/tidy.csv)
group repeated locations by file, line, column and check. A line comparison
against the saved pre-review tree places 348 on unchanged lines and 48 on
changed lines. These are diagnostics, not 396 distinct runtime failures.

Of the 48 findings, 47 concern tests. Separate movement from assertions,
simplify the two larger helpers and check the optional depths and last
postorder slot explicitly before dereference when revising the tests.
The geometric test currently obtains its positions from a valid tree and
the MMR case checks both successful appends. Explicit guards would make a
broken prerequisite easier to diagnose without relying on those postconditions.

The remaining finding reports the vertex subscript that hides the Boost
proxy. In a [temporary experiment](evidence/elements/vertex-index.log) a
using-declaration kept the same warning. Removing the override broke
the C++23 random-access concept and the direct subscript type assertion.
QLT-002 subsequently moved the projection to a Boost transform iterator
with indexing generated by Boost.STLInterfaces.

## Coverage and reproduction

Both compilers ran 53 registered units, 14 supplemental programs and 31
examples. GCC recorded [4,517 of 4,519 lines](evidence/elements/gcc.csv),
5,334 of 5,597 generated function instances and 13,778 of 21,154 arcs.
The two [unexecuted lines](evidence/elements/gcc-missing.txt) reject an
unexpected empty optional in the forest. Keep both guards. The matching
C03, C04 and C05 decisions explain why supported construction preserves
engagement. Clang recorded 2,369 of 2,392 source outcomes. The
[23 missing outcomes](evidence/elements/gaps.csv) have the same expressions,
columns and sides as REV-012. Ten moved to new line numbers. No branch,
assertion or generated function was subtracted. The separate
[sanitizer check](evidence/elements/sanitizers.log) ran the 20 affected
unit programs with GCC ASan, UBSan and leak detection.

From this reference directory, use the [native setup](review12.md) with
`WEBROOT`, `BOOST_INCLUDE` and `PROFILE_RT`. Put GCC, the native-capable
Clang drivers and GNU objdump on PATH. Use fresh writable directories for
`work` and the profile outputs. Set `before` to REV-012's source/include.

```sh
python3 -B controls/native_coverage.py gcc "$work/gcc"
python3 -B controls/native_coverage.py clang "$work/clang"
python3 -B controls/member_review.py "$work/gcc"
python3 -B controls/individual_review.py --self-test
python3 -B controls/iterator_faults.py
python3 -B controls/iterator_comparison.py "$work/asm" --before "$before"
python3 -B controls/element_review.py --listings "$work/asm"
```

The historical REV-012 checker was [replayed](evidence/elements/rev012.log)
against its saved inputs. Use the ELM checker on the new source.
The final command checks the recorded measurements and compares the raw
assembly listings when supplied. It can run offline without the listings.
To inspect a different compiler's member ledger, pass `--write` and a
temporary CSV path to the member checker and review the differences before
replacing evidence. A different compiler can emit different function counters
and different instruction sequences.

## Integration

The [clean replay](evidence/elements/validation.log) used 207 build input
fingerprints. The [four debug runs](evidence/lanes.csv) and
[two release runs](evidence/release.csv) each include 63 isolated header
compilations, 53 unit programs with both exception settings and 31 examples.
The [focused checks](evidence/elements/selected-wasi.csv) selected 24 tests
in two modes per WASI target, including all 20 modified units. Count these
as earlier checks of the same programs. The [browser replay](evidence/browser.csv)
ran 137 programs after relinking for the web. The [staging audit](evidence/elements/installation.log)
compared 124 pairs of binaries for the example clients.

The [consumer replay](evidence/profile-summary.csv) covered 283 primary
records in each mode, 512 independent forest rebuilds, 685 auxiliary
transparency records and five deliberately changed transcripts. The
[protected C comparison](tree-comparison.md) covered seven inputs and
126 timing samples. The [acceptance ledger](intrusive-acceptance.csv)
keeps joint requirements separate. Its 360 passing and 16 inapplicable
Intrusive entries exclude the eight ELM scenarios. No review result here
constitutes approval, a release or a statement about another operating system.
